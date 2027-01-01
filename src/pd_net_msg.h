// A custom network message: any PC can send a few bytes to every other PC
// (docs/research/mechanics-probes.md, probe 1; proven there, permanent since the drone).
//
// The game has no free message type we could add, so ours rides on one it already has:
// the Lift call message (type 46). It is a C++ object of 120 bytes: the 112-byte
// message base, then two bytes the game fills in, +112 (the lift stop) and +113 (the
// lift). On the wire the game writes both as 8 bits each, and reads both back as 0/1.
//
// Ours is a real Lift call message with +112 = kMagic1 (the game only puts small stop
// numbers there) and +113 = a ticket into g_out, where the bytes wait to be written.
// Three hooks change the message's own functions (perfect_dark_config.toml):
//
//   write  sub_822B04C8  for ours: kMagic1, kMagic2, the length, the bytes
//   read   sub_822B0418  always replaced: reads the first two bytes as the game does;
//                        when they are kMagic1, kMagic2 it reads ours into g_in,
//                        otherwise it stores them as the game would (two 0/1 bytes)
//   handle sub_822B0368  for ours: moves the bytes to the inbox, touches no lift
//
// The game thread drains the inbox (Drain, from PdTestPlayerTick). The read and the
// handle may run on the network thread, hence the mutex.
//
// A packet is {channel, sender, sequence, data}: each mod picks a channel number, the
// way host blobs pick a key. Channels in use:
//   7  the drone (pd_drone.h): moves, beams, hits, destruction
//   8  Gemini (pd_gemini.h): bonds, echoes
//   9  the Shredder (pd_shredder.h): shots
//   10 the Charge Dart Rifle (pd_dart.h): charges, shots, hits, the coil
//   11 the Riposte (pd_riposte.h): the barrier, what it caught, lances
//   12 the PSG (pd_psg.h): orbs, what they touch, collapses
//   13 the Thunder Fence (pd_fence.h): nodes, who runs into a fence, overloads
//   14 the Scorpion (pd_scorpion.h): salvos, where they are, blasts
//   15 the orb launcher (pd_pulsar.h): orbs, where they are, bursts
//   16 the Hydra (pd_hydra.h)
//   17 the Swap Mine (pd_swap.h): mines that are gone
//   18 the gas weapon (pd_gas.h): mines, clouds, fire
//   19 the Demolition Bow (pd_crossbow.h): how many bolts are left, and that they were set off
//   20 the Argos (pd_argos.h): spiders, who looks at them, where they run, bursts
//   21 the Hijack (pd_hijack.h): what is turned, jammed, snatched, launched
//   23 the Hunter (pd_beetle.h): beetles that leave, where they are, their shots, their lasers
//   24 the Plasma Rifle (pd_plasma.h): shots, what they hit, who is coated, residues
// (1-6 were the mechanics probes' own, kept free for when they come back:
// tools/debug-bank/mechanics-probes/.)
//
// Packets are not ordered between channels, and a lost one may be sent again by the
// game, so every message must be safe to apply twice.
#pragma once

#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "pd_player.h"

namespace pd::netmsg {

// ---- Packing helpers (big-endian, as the game's own messages) ------------------------
inline void PutF32(std::vector<uint8_t>& out, float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  for (int i = 3; i >= 0; --i) out.push_back(uint8_t(u >> (i * 8)));
}
inline float GetF32(const uint8_t* p) {
  const uint32_t u = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}
// A gamertag: its length, then its bytes. Players are named by gamertag in packets,
// because player numbers differ between PCs (each PC puts its own player first).
inline void PutName(std::vector<uint8_t>& out, const std::string& name) {
  out.push_back(uint8_t(name.size()));
  out.insert(out.end(), name.begin(), name.end());
}
// Reads a name at in[*at], moving *at past it. False if the packet is too short.
inline bool GetName(const std::vector<uint8_t>& in, size_t* at, std::string* name) {
  if (*at >= in.size() || *at + 1 + in[*at] > in.size()) return false;
  name->assign(in.begin() + long(*at + 1), in.begin() + long(*at + 1 + in[*at]));
  *at += 1 + in[*at];
  return true;
}

// The messages of a mod that were already used here, by who sent them and their number: one that comes twice counts once.
// The numbers have 16 bits and start over after 65535, within minutes when a mod sends many. So the ones far behind a
// sender's newest are forgotten; otherwise, a new message with an old number would be thrown away.
class Seen {
 public:
  // True for a message that is new here.
  bool Add(const std::string& from, uint16_t number) {
    Sender& s = senders_[from];
    if (s.numbers.empty() || int16_t(number - s.newest) > 0) {
      s.newest = number;
      if (uint16_t(number - s.tidied) >= 1024) {
        s.tidied = number;
        std::erase_if(s.numbers, [&](uint16_t n) { return uint16_t(s.newest - n) > kKeep; });
      }
    }
    return s.numbers.insert(number).second;
  }
  void clear() { senders_.clear(); }

 private:
  static constexpr uint16_t kKeep = 8192;  // a message that comes twice comes within seconds: far fewer numbers than this
  struct Sender {
    uint16_t newest = 0;  // the newest number, and the one at which the old ones were last forgotten
    uint16_t tidied = 0;
    std::set<uint16_t> numbers;
  };
  std::map<std::string, Sender> senders_;
};

constexpr uint8_t kMagic1 = 0x5A;     // in +112 and first on the wire
constexpr uint8_t kMagic2 = 0xC3;     // second on the wire (where the lift number goes)
constexpr uint32_t kNetObject = 0x826646D4;  // the game's network object (a pointer)
constexpr uint32_t kMsgSize = 120;           // a Lift call message
constexpr size_t kMaxData = 200;             // per packet, after the 4-byte header

struct Packet {
  uint8_t channel = 0;
  uint8_t sender = 0;
  uint16_t seq = 0;
  std::vector<uint8_t> data;
};

// ---- State -------------------------------------------------------------------------
inline std::mutex g_mutex;
// Waiting to be written, by ticket (+113 of our sent messages). The game may write a
// message again if it was lost, so a ticket is kept until 256 newer ones replace it.
inline std::vector<uint8_t> g_out[256];
inline uint8_t g_out_next = 0;
// Read but not handled yet, by slot (+113 of our received messages).
struct Received {
  bool used = false;
  std::vector<uint8_t> bytes;
};
inline Received g_in[256];
inline uint8_t g_in_next = 0;
// Handled, for the game thread.
inline std::vector<Packet> g_inbox;
inline uint16_t g_seq = 0;
inline uint8_t g_sender = 0;  // this PC's sender number (the probe sets it)

// Counters for the logs.
inline uint32_t g_sent = 0, g_written = 0, g_write_full = 0, g_read = 0, g_short = 0, g_handled = 0;

// ---- Guest helpers -----------------------------------------------------------------
// The game's bit stream: {u32 bit, u32 byte, u8* buffer, u32 capacity bytes, ...}.
inline uint32_t StreamBitsLeft(PPCContext& ctx, uint8_t* base, uint32_t stream) {
  PPCContext call = ctx;
  call.r3.u64 = stream;
  sub_823246D8(call, base);  // capacity in bits
  const uint32_t cap = call.r3.u32;
  call = ctx;
  call.r3.u64 = stream;
  sub_823246C0(call, base);  // bits used
  return cap > call.r3.u32 ? cap - call.r3.u32 : 0;
}
inline uint32_t StreamRead(PPCContext& ctx, uint8_t* base, uint32_t stream, uint32_t bits) {
  if (StreamBitsLeft(ctx, base, stream) < bits) return 0xFFFFFFFF;
  PPCContext call = ctx;
  call.r3.u64 = stream;
  call.r4.u64 = bits;
  sub_82324910(call, base);
  return call.r3.u32;
}
// As the game's own writes do: make room (sub_821D27B0 grows the buffer), then write.
inline bool StreamWrite(PPCContext& ctx, uint8_t* base, uint32_t stream, uint32_t value, uint32_t bits) {
  PPCContext call = ctx;
  call.r3.u64 = stream;
  call.r4.u64 = bits;
  call.r5.u64 = 0;
  sub_821D27B0(call, base);
  call = ctx;
  call.r3.u64 = stream;
  call.r4.u64 = value;
  call.r5.u64 = bits;
  sub_823246E8(call, base);  // 0 = no room
  return call.r3.u32 != 0;
}
// A guest function called through a pointer (a vtable slot).
inline void CallGuest(PPCContext& call, uint8_t* base, uint32_t address) {
  PPCFunc* fn = REX_LOOKUP_FUNC(base, address);
  if (fn) fn(call, base);
}

// ---- Sending (game thread) ---------------------------------------------------------
// Sends one packet to every peer this PC has, as the game's Lift call send does
// (sub_822931C8): for each peer in the network object's peer map (an MSVC std::map: the
// head node at net+660, node +0 left / +4 parent / +8 right / +16 the peer / +21 "is
// the head"), if the peer is usable (its vtable slot 5), a new message, its delivery
// options (sub_822C7EB0, as the lift's: 300, -1), and the send (sub_822D81F0).
// Returns the number of peers it went to (-1 = not in a network session).
inline int Send(PPCContext& ctx, uint8_t* base, uint8_t channel, const uint8_t* data, size_t size) {
  namespace pl = pd::player;
  const uint32_t net = pl::LoadU32(base, kNetObject);
  if (!net) return -1;
  if (size > kMaxData) size = kMaxData;

  // The calls below are made on the thread's own context (`ctx` must be it, as
  // HookContext() gives it), not on a copy: the send writes the message at once, and our
  // write hook then takes the thread's context. With a copy, that context would still have
  // the stack pointer from before these calls, and the hook's calls would overwrite their
  // stack frames. Every register is put back at the end.
  const PPCContext saved = ctx;
  ctx.r3.u64 = net;
  sub_82283D20(ctx, base);  // in a network session?
  if ((ctx.r3.u32 & 0xFF) == 0) {
    ctx = saved;
    return -1;
  }

  uint8_t ticket;
  {
    std::lock_guard lock(g_mutex);
    ticket = g_out_next++;
    std::vector<uint8_t>& out = g_out[ticket];
    out.assign({channel, g_sender, uint8_t(g_seq >> 8), uint8_t(g_seq)});
    out.insert(out.end(), data, data + size);
    ++g_seq;
  }

  int peers = 0;
  const uint32_t head = pl::LoadU32(base, net + 660);
  uint32_t node = pl::LoadU32(base, head + 0);  // the leftmost node = begin
  for (int guard = 0; node != head && guard < 64; ++guard) {
    const uint32_t peer = pl::LoadU32(base, node + 16);
    ctx.r3.u64 = peer;
    CallGuest(ctx, base, pl::LoadU32(base, pl::LoadU32(base, peer) + 20));  // peer usable?
    if (ctx.r3.u32 & 0xFF) {
      ctx.r3.u64 = kMsgSize;
      sub_82531038(ctx, base);  // operator new
      const uint32_t msg = ctx.r3.u32;
      if (msg) {
        ctx.r3.u64 = msg;
        ctx.r4.u64 = kMagic1;
        sub_822B03C8(ctx, base);  // the Lift call constructor: +112 = kMagic1
        base[msg + 113] = ticket;
        ctx.r3.u64 = msg;
        ctx.r4.u64 = 300;
        ctx.r5.s64 = -1;
        sub_822C7EB0(ctx, base);  // delivery options, as the lift's
        ctx.r3.u64 = peer;
        sub_8234E510(ctx, base);  // the peer's id
        const uint32_t id = ctx.r3.u32;
        ctx.r3.u64 = net;
        ctx.r4.u64 = msg;
        ctx.r5.u64 = id;
        ctx.r6.u64 = 0;
        sub_822D81F0(ctx, base);  // send
        ++peers;
      }
    }
    // In-order next node (sub_822ABA78).
    const uint32_t right = pl::LoadU32(base, node + 8);
    if (!base[right + 21]) {
      node = right;
      while (!base[pl::LoadU32(base, node + 0) + 21]) node = pl::LoadU32(base, node + 0);
    } else {
      uint32_t parent = pl::LoadU32(base, node + 4);
      while (!base[parent + 21] && node == pl::LoadU32(base, parent + 8)) {
        node = parent;
        parent = pl::LoadU32(base, node + 4);
      }
      node = parent;
    }
  }
  ctx = saved;
  g_sent += peers;
  return peers;
}

// ---- The hooks ---------------------------------------------------------------------
// Write (sub_822B04C8 entry: r3 = the message, r4 = the stream). True = ours, written.
inline bool OnWrite(PPCContext& ctx, uint8_t* base, uint32_t msg, uint32_t stream, bool* ok) {
  if (base[msg + 112] != kMagic1) return false;
  std::vector<uint8_t> bytes;
  {
    std::lock_guard lock(g_mutex);
    bytes = g_out[base[msg + 113]];
  }
  bool good = StreamWrite(ctx, base, stream, kMagic1, 8) && StreamWrite(ctx, base, stream, kMagic2, 8) &&
              StreamWrite(ctx, base, stream, uint32_t(bytes.size()), 8);
  for (size_t i = 0; good && i < bytes.size(); ++i) good = StreamWrite(ctx, base, stream, bytes[i], 8);
  *ok = good;
  if (good) {
    ++g_written;
  } else {
    ++g_write_full;
  }
  return true;
}

// Read (sub_822B0418 entry: r3 = the message, r4 = the stream). Always replaces the
// game's read, which this repeats exactly for a real Lift call.
inline void OnRead(PPCContext& ctx, uint8_t* base, uint32_t msg, uint32_t stream) {
  const uint32_t a = StreamRead(ctx, base, stream, 8);
  const uint32_t b = StreamRead(ctx, base, stream, 8);
  if (a == kMagic1 && b == kMagic2) {
    const uint32_t size = StreamRead(ctx, base, stream, 8);
    std::vector<uint8_t> bytes;
    bool good = size != 0xFFFFFFFF && size >= 4;
    for (uint32_t i = 0; good && i < size; ++i) {
      const uint32_t v = StreamRead(ctx, base, stream, 8);
      good = v != 0xFFFFFFFF;
      bytes.push_back(uint8_t(v));
    }
    std::lock_guard lock(g_mutex);
    if (!good) {
      ++g_short;
      base[msg + 112] = 0;  // handled as a lift call to lift 0 stop 0: harmless (no lift found)
      base[msg + 113] = 0;
      return;
    }
    const uint8_t slot = g_in_next++;
    g_in[slot] = {true, std::move(bytes)};
    base[msg + 112] = kMagic1;
    base[msg + 113] = slot;
    ++g_read;
    return;
  }
  // The game's read: each byte becomes 0/1, a missing one 0.
  base[msg + 112] = (a != 0xFFFFFFFF && a != 0) ? 1 : 0;
  base[msg + 113] = (b != 0xFFFFFFFF && b != 0) ? 1 : 0;
}

// Handle (sub_822B0368 entry: r3 = the message). True = ours (no lift is touched).
inline bool OnHandle(uint8_t* base, uint32_t msg) {
  if (base[msg + 112] != kMagic1) return false;
  std::lock_guard lock(g_mutex);
  Received& r = g_in[base[msg + 113]];
  if (r.used && r.bytes.size() >= 4) {
    Packet p;
    p.channel = r.bytes[0];
    p.sender = r.bytes[1];
    p.seq = uint16_t(r.bytes[2] << 8 | r.bytes[3]);
    p.data.assign(r.bytes.begin() + 4, r.bytes.end());
    g_inbox.push_back(std::move(p));
    ++g_handled;
  }
  r.used = false;
  return true;
}

// The game thread: every packet that came in since the last call.
inline void Drain(const std::function<void(const Packet&)>& fn) {
  std::vector<Packet> packets;
  {
    std::lock_guard lock(g_mutex);
    packets.swap(g_inbox);
  }
  for (const Packet& p : packets) fn(p);
}

}  // namespace pd::netmsg
