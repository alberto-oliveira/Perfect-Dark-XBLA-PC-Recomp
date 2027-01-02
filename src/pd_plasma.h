// Perfect Dark XBLA PC Recomp - the Plasma Rifle, custom weapon 0x3F, a guest after Turok 2's.
//
//   - 1st function, Plasma Blast: a thick, nearly white green ray that explodes on whatever it meets. Slow and strong.
//     Every enemy its explosion reaches is coated with plasma for some seconds (Afterglow, below).
//   - 2nd function, Plasma Sniper: always scoped (Scope below), with a visor of its own (pd_plasma_visor.h). It shoots a
//     small, fast, dark green ball. Only a direct hit hurts; where it lands it leaves a Residue (below).
//
// The two feed each other:
//   - Afterglow: coated enemies are seen through walls in this gun's scope, cloaked or not. So: blast, then snipe.
//   - Residue: a Plasma Blast near a residue sets it off too, and that one others near it. So: snipe, then blast.
//
// The AR34's body (its skeleton, animations and reload) on the DY357's rules, with a trigger of our own as the PSG's.
// It eats the Charge Dart Rifle's Energy Cells (pd_dart.h), the other gun after Turok 2's: no ammo type of the game is free.
//
// Shots, residues and coats are not objects of the game. The PC that runs the shooter (the host, for simulants) decides what
// a shot hits, who is coated and what goes off, and tells the others; every PC flies and draws them by the same rules.
// Whoever is hurt takes the damage on the PC that runs them.
//
// Header-only, C++17. The game glue is in main.cpp, "The Plasma Rifle". Plan: docs/plans/plasma-rifle.md.
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <type_traits>
#include <vector>

#include "pd_dart.h"  // whose ammo it shares
#include "pd_net_msg.h"
#include "pd_plasma_visor.h"
#include "pd_player.h"
#include "pd_psg.h"
#include "pd_ricochet.h"  // Vec

namespace pd::plasma {

namespace pl = pd::player;
using ricochet::Vec;

constexpr uint8_t kWeapon = 0x3F;        // pd_custom_weapons.h: the Target Amplifier's number (solo only)
constexpr uint8_t kChannel = 24;         // pd_net_msg.h
constexpr uint8_t kAr34 = 17;            // the weapon whose body and reload it has
constexpr uint32_t kAmmoType = dart::kAmmoType;  // the Charge Dart Rifle's: its name, and how many one carries, are set there
constexpr uint8_t kBlast = 0, kSniper = 1;  // its functions

// Texts that nothing shows in multiplayer, replaced at startup (the weapon's name is in pd_custom_weapons.h).
constexpr uint16_t kTextBlast = 0x4CBA;
constexpr uint16_t kTextSniper = 0x4CBB;
inline const char* const kBlastName = "Plasma Blast";
inline const char* const kSniperName = "Plasma Sniper";

// ---- The rules (the host's, pd_plasma_* in mod_settings.toml; full health = 8) ---------------------------------------
constexpr int kZooms = 3;
struct Rules {
  float hit = 4.0f;             // the bolt's own hit
  float blast = 1.5f;           // its explosion, at most
  int blast_reach = 180;        // units
  int speed = 7000;             // units a second
  float wait = 1.1f;            // until the next shot, seconds
  int cost = 2;                 // rounds
  float body = 3.0f;            // the ball's hit
  float head = 9.0f;
  int ball_speed = 9000;
  float ball_wait = 0.9f;
  int ball_cost = 1;
  float glow = 7.0f;            // Afterglow lasts this long, seconds
  float residue = 5.0f;         // a residue does
  int most = 2;                 // residues of one player
  float burst = 2.0f;           // the damage of one that goes off, at its middle
  int burst_reach = 180;
  bool chain = true;            // it sets off others
  float zoom[kZooms] = {3.0f, 6.0f, 12.0f};
  int walk = 40;                // % of the walking speed in the scope
  bool marks = true;            // the visor's marks ahead of enemies
  int clip = 8;
  int pickup = 20;              // rounds in a pickup
  float spread = 4.0f;          // how much Plasma Blast's shots spread (Plasma Sniper's never do)
};

// Every value in turn, with how many parts of one the message keeps (as pd_psg.h EachValue).
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.hit, 100), f(r.blast, 100), f(r.blast_reach, 1), f(r.speed, 1), f(r.wait, 100), f(r.cost, 1);
  f(r.body, 100), f(r.head, 100), f(r.ball_speed, 1), f(r.ball_wait, 100), f(r.ball_cost, 1);
  f(r.glow, 100), f(r.residue, 100), f(r.most, 1), f(r.burst, 100), f(r.burst_reach, 1), f(r.chain, 1);
  for (auto& z : r.zoom) f(z, 100);
  f(r.walk, 1), f(r.marks, 1), f(r.clip, 1), f(r.pickup, 1), f(r.spread, 100);
}
constexpr uint32_t kBlobKey = 0x504C534D;  // "PLSM"
constexpr uint8_t kBlobVersion = 2;
inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  std::vector<uint8_t> blob{kBlobVersion};
  EachValue(r, [&](const auto& v, int parts) {
    const int u = std::clamp(int(std::lround(float(v) * float(parts))), 0, 0xFFFF);
    blob.push_back(uint8_t(u >> 8));
    blob.push_back(uint8_t(u));
  });
  return blob;
}
inline bool DecodeBlob(const std::vector<uint8_t>& blob, Rules* r) {
  if (blob.size() != EncodeBlob(*r).size() || blob[0] != kBlobVersion) return false;
  size_t at = 1;
  EachValue(*r, [&](auto& v, int parts) {
    const int u = blob[at] << 8 | blob[at + 1];
    at += 2;
    v = std::remove_reference_t<decltype(v)>(float(u) / float(parts));
  });
  return true;
}
inline bool operator==(const Rules& a, const Rules& b) { return EncodeBlob(a) == EncodeBlob(b); }
inline bool operator!=(const Rules& a, const Rules& b) { return !(a == b); }
inline Rules g_rules;
inline uint32_t g_func_blast = 0, g_func_sniper = 0;
// Plasma Blast's spread, into its function, where the game looks for it (each frame; main.cpp PdPlayerAim uses it).
inline void ApplySpread(uint8_t* base) {
  if (g_func_blast) pl::StoreF32(base, g_func_blast + psg::kFuncSpread, g_rules.spread);
}

// What one shot of a function costs, never more than the clip holds.
inline int Cost(uint32_t function) { return std::clamp(function == kBlast ? g_rules.cost : g_rules.ball_cost, 1, std::max(1, g_rules.clip)); }
inline float Wait60(uint32_t function) { return (function == kBlast ? g_rules.wait : g_rules.ball_wait) * 60.0f; }

// ---- Its ammo: the Charge Dart Rifle's ------------------------------------------------------------------------------
// The AR34's ammo definition (which also says how the gun reloads) for the Dart Rifle's type. What a pickup or a crate gives is
// ours (g_rules.pickup: perfect_dark_hooks.cpp PdCustomPickupRounds).
template <typename Alloc>
inline void InstallAmmo(uint8_t* base, uint32_t weapons_table, uint32_t entry, Alloc alloc) {
  psg::InstallAmmo(base, weapons_table, kWeapon, kAr34, kAmmoType, entry, alloc);
}

// ---- Its aim settings --------------------------------------------------------------------------------------------------
// A weapon's aim settings begin with the angle of its view while it aims, which the game reads each frame (sub_82185DD0). Ours
// are a copy, so that the scope can write there. Without the "manual zoom" flag the movement keys don't change the zoom.
constexpr uint32_t kDefAim = 0x24, kAimSize = 0x20, kAimFlags = 0x1C, kAimManualZoom = 1;
constexpr float kBlastFov = 40.0f;  // aiming with the blast: 1.5x
inline uint32_t g_aim_settings = 0;
template <typename Alloc>
inline void InstallAimSettings(uint8_t* base, uint32_t weapons_table, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4u), from = def ? pl::LoadU32(base, def + kDefAim) : 0;
  const uint32_t own = from ? alloc(kAimSize) : 0;
  if (!own) return;
  std::copy_n(base + from, kAimSize, base + own);
  pl::StoreF32(base, own, kBlastFov);
  pl::StoreU32(base, def + kDefAim, own);
  g_aim_settings = own;
}

// The explosion has a row of its own in the game's table (pd_crossbow.h kExplosionTable says what is in one): row 24, which
// only a cutscene of a solo mission uses. It is the rocket's, with our reach and damage.
constexpr uint32_t kBlastRow = 24, kRocketRow = 13;
constexpr uint32_t kBlastTable = 0x825CBC70, kBlastRowSize = 44;
constexpr uint32_t kRowBlastRadius = 0x14, kRowDamageRadius = 0x18, kRowSmoke = 0x24, kRowDamage = 0x28;
constexpr float kFirePart = 0.6f;   // how much of its reach is fire: glass breaks that far
constexpr float kBlastLook = 0.5f;  // how large it looks, beside the rocket's
inline void InstallBlast(uint8_t* base) {
  const uint32_t own = kBlastTable + kBlastRow * kBlastRowSize;
  std::copy_n(base + kBlastTable + kRocketRow * kBlastRowSize, kBlastRowSize, base + own);
  pl::StoreF32(base, own + kRowBlastRadius, float(g_rules.blast_reach) * kFirePart);
  pl::StoreF32(base, own + kRowDamageRadius, float(g_rules.blast_reach));
  for (const uint32_t look : {0x00u, 0x04u, 0x08u, 0x0Cu, 0x10u}) {  // how wide and high it burns, how fast that grows, its flames' size
    pl::StoreF32(base, own + look, pl::LoadF32(base, own + look) * kBlastLook);
  }
  pl::StoreF32(base, own + kRowDamage, g_rules.blast / 8.0f);  // for objects; people: BlastDamage, glass: main.cpp PlasmaBreaksGlass
  base[own + kRowSmoke] = 0;  // none: the rocket's hides for seconds whoever the blast coated, just when one wants to snipe them
}

// ---- The trigger (this PC's player) -----------------------------------------------------------------------------------
struct Trigger {
  bool was = false;
  bool blocked = false;  // held since before the gun was ready for it: it has to be let go first
  float wait60 = 0.0f;   // until the next shot,
  float whole60 = 1.0f;  // and how long that wait was (the visor's ring and the gun's coils show it)
  bool order = false;    // fire (the trigger's hook can't call the game, so the tick does it)
  int owed = 0;          // rounds of the last shot that the clip still has to give
};
// The game reloads as soon as the clip has too little for a shot, and would cut the recoil short. So the shot after which it
// will is paid for this much later.
constexpr float kPaysLate60 = 26.0f;
inline Trigger g_trigger;
// One look at the trigger. Held, it fires on and on. Returns what the gun is told: a click only when the clip has too little
// for a shot, so that it reloads (or, with nothing left, does what an empty gun does).
inline bool Press(Trigger& t, bool pressed, int rounds, int cost, bool idle) {
  const bool down = pressed && !t.was;
  t.was = pressed;
  if (!pressed) t.blocked = false;
  if (!pressed || t.blocked) return false;
  if (rounds < cost) return down;
  if (idle && t.wait60 <= 0.0f) t.order = true;
  return false;
}
// How far it has recharged, 0 to 1.
inline float Charge(const Trigger& t) { return 1.0f - std::clamp(t.wait60 / std::max(1.0f, t.whole60), 0.0f, 1.0f); }

// ---- The scope (this PC's player) -------------------------------------------------------------------------------------
// While it is open the game is told that the player aims, and the aim button steps the zoom. The game has just worked out its
// own answer (player + 296, at 0x820F34A0). There are two settings for the button: hold, where that answer is the button
// itself, and toggle, where each press turns round what stood there before, which is what we left.
constexpr float kOpens60 = 15.0f, kCloses60 = 8.0f;
// Between two things that the gun does (it changes its function, then reloads) it is idle for a frame or two. So the scope
// opens only after this long without anything that closes it, or it would blink there.
constexpr float kSettles60 = 6.0f;
struct Scope {
  bool on = false;
  float settled60 = 0.0f;
  int level = 0;
  float open = 0.0f;       // 0 to 1: how far it has opened (the visor)
  float step60 = 100.0f;   // since the last step of the zoom
  bool was = false;        // hold: the button at the last look
};
inline Scope g_scope;
// Once a frame. `ready`: the 2nd function is chosen and nothing is in the way. Returns whether the scope should be open.
inline bool Wanted(Scope& s, bool ready, float dt60) {
  s.settled60 = ready ? s.settled60 + dt60 : 0.0f;
  return ready && (s.on || s.settled60 >= kSettles60);
}
inline int g_zoom_from = 0;  // the zoom before the last step
// Returns what the game is told. `wanted`: the scope should be open now.
inline bool TakeAim(Scope& s, bool aims, bool toggles, bool wanted) {
  const bool button = aims, before = s.was;
  s.was = button;
  if (wanted != s.on) {  // it opens or closes: a button that is down already doesn't count
    s.on = wanted;
    return wanted || (button && !toggles);  // (closed with the button held: the player goes on aiming, without a frame in between)
  }
  if (!s.on) return aims;
  const bool pressed = toggles ? !button : button && !before;
  if (pressed) {
    g_zoom_from = s.level;
    s.level = (s.level + 1) % kZooms;
    s.step60 = 0.0f;
  }
  return true;
}
// The game keeps a view's zoom as its angle: 60 degrees is no zoom.
inline float ZoomFov(const Scope& s) { return 60.0f / std::clamp(g_rules.zoom[s.level], 1.0f, 60.0f); }

// ---- The shots --------------------------------------------------------------------------------------------------------
constexpr float kBoltRadius = 10.0f, kBallRadius = 4.0f;
constexpr float kLife60 = 300.0f;     // a shot that meets nothing is gone after this
// The walk's input (pd_dart.h kMoveInput): the sticks as they are, what the walk takes from them (up to 75), and that it does.
constexpr uint32_t kMoveStickX = 112, kMoveStickY = 148, kMoveStrafe = 168, kMoveWalk = 172, kMoveByStick = 20;
constexpr float kFullStrafe = 36.0f, kFullWalk = 51.0f;  // from there on it is at full speed (measured)
constexpr float kHeadTop = 10.0f, kHeadHigh = 16.0f;  // the head: from this far below the top of a body to that far,
constexpr float kHeadWide = 12.0f;                    // and this thick around that (a body: ricochet::kPlayerRadius)
struct Shot {
  std::string owner;
  uint16_t id = 0;         // with `owner` it names the shot
  uint8_t function = kBlast;
  Vec at{}, was{}, from{}, dir{};
  Vec off{};               // it is drawn this far beside its place: it leaves the gun, not the eye
  Vec muzzle{}, line{};    // the ray's own line: from the muzzle to where the line of the sight ends,
  float way = 1.0f;        // this far from the eye, as far as one knows when it leaves
  bool lined = false;      // this PC's own: its line has been set from the gun as it is drawn in that frame
  float age60 = 0.0f;
  bool flying = true;
  float ended60 = 0.0f;    // since it ended: its trail fades
};
inline std::vector<Shot> g_shots;
inline float Radius(const Shot& s) { return s.function == kBlast ? kBoltRadius : kBallRadius; }
inline Shot* FindShot(const std::string& owner, uint16_t id) {
  const auto it = std::find_if(g_shots.begin(), g_shots.end(), [&](const Shot& s) { return s.id == id && s.owner == owner; });
  return it == g_shots.end() ? nullptr : &*it;
}
constexpr float kTrail60 = 40.0f;
// The blast is seen as the game's own Laser beam, larger and green: a streak this long that runs along a line fixed when it is
// fired. (Tied to the gun instead, as it was first, it swings like a stick when its shooter turns.)
constexpr float kRayLong = 700.0f;
// The beam is that of the Laser's 2nd function, the Stream: the same texture, without the round flare that the 1st one's has at
// its near end, which at this size would hide the target from whoever shoots.
constexpr int8_t kBeamType = -2;
// It is drawn in layers, one over the other. A beam's texture is blue at its edges, so a colour can only take from that.
struct BeamLook {
  uint32_t rgb;
  float width;  // half of it, units
};
constexpr BeamLook kBeamLooks[] = {{0x6AFF3C, 32.0f}, {0xB4FF9C, 20.0f}, {0xE4FFD8, 11.0f}};
constexpr int kBeams = int(sizeof(kBeamLooks) / sizeof(kBeamLooks[0]));
constexpr uint32_t kBeamSize = 44;  // struct beam (pd_ricochet.h)
inline uint32_t g_beam_pool = 0;    // one for each layer
inline float g_beam_grown = 1.0f;   // the one being drawn: narrower at the muzzle, or it would fill the view
inline const BeamLook* LookOfBeam(uint32_t beam) {
  const uint32_t i = (beam - g_beam_pool) / kBeamSize;
  return g_beam_pool && beam >= g_beam_pool && i < uint32_t(kBeams) ? &kBeamLooks[i] : nullptr;
}

// Does a line from `a` to `b` meet a body, and where: the head, or the rest? `along`: how far along the line, 0 to 1.
enum Part : uint8_t { kNoPart = 0, kBodyPart = 1, kHeadPart = 2 };
inline Part Meets(Vec a, Vec b, Vec feet, Vec top, float radius, float* along) {
  const Vec chin{top.x, std::max(feet.y, top.y - kHeadHigh), top.z}, brow{top.x, std::max(feet.y, top.y - kHeadTop), top.z};
  float s = 0.0f;
  const float head = kHeadWide + radius, body = ricochet::kPlayerRadius + radius;
  const bool meets_head = ricochet::SegmentDistance2(a, b, chin, brow, &s) <= head * head;
  if (meets_head) *along = s;
  // The rest of the body ends at the shoulders: a shot beside the head misses.
  const Vec shoulders{top.x, std::max(feet.y, chin.y - ricochet::kPlayerRadius), top.z};
  const bool meets_body = ricochet::SegmentDistance2(a, b, feet, shoulders, &s) <= body * body;
  if (meets_head) return kHeadPart;
  if (meets_body) *along = s;
  return meets_body ? kBodyPart : kNoPart;
}

// The explosions this PC owes the game, which has room for six at once: a few tries each.
struct Blast {
  std::string owner;
  Vec at{};
  int tries = 0;
};
constexpr int kTriesMost = 20;
inline std::vector<Blast> g_blasts;
// The game's explosion hurts for as long as its fire burns, so nobody could say by how much. Ours only hurts
// objects (OurFire, asked by PdHookPhantomBlast); the people are hurt once, by each PC for those it runs, and pushed away.
struct Fire {
  Vec at{};
  float left60 = 240.0f;
};
inline std::vector<Fire> g_fires;
inline bool OurFire(Vec at) {
  return std::any_of(g_fires.begin(), g_fires.end(), [&](const Fire& f) { return ricochet::Length(f.at - at) < 8.0f; });
}
// The explosion's harm this far away: all of it nearby, down to a fifth at the edge.
inline float BlastDamage(float away) {
  const float reach = float(std::max(1, g_rules.blast_reach)), near_by = reach * 0.25f;
  if (away >= reach) return 0.0f;
  return g_rules.blast * (1.0f - 0.8f * std::max(0.0f, away - near_by) / (reach - near_by));
}
constexpr float kPush = 2.2f;  // added to this PC's player's push (pd_sniper.h kPlayerPushX), at most

// ---- Afterglow: who is coated -------------------------------------------------------------------------------------------
struct Coat {
  std::string by;
  float left60 = 0.0f, whole60 = 1.0f;
};
inline std::map<std::string, Coat> g_coats;  // by whom it is on
inline const Coat* CoatOf(const std::string& who) {
  const auto it = g_coats.find(who);
  return it == g_coats.end() ? nullptr : &it->second;
}

// ---- Residue --------------------------------------------------------------------------------------------------------------
constexpr float kOffWall = 3.0f;
constexpr float kChain60 = 7.0f;  // from one burst to the next
struct Residue {
  std::string owner;
  uint16_t id = 0;       // its ball's
  Vec at{}, normal{};    // on a wall: where, and the way the wall faces
  std::string on;        // on a person: who,
  float high = 0.0f;     // how far up from the feet,
  float turn = 0.0f;     // and on which side: an angle from the way they face
  float age60 = 0.0f;
  float check60 = 0.0f;  // its owner's PC: since it looked whether the wall is still there
};
inline std::vector<Residue> g_residues;  // of everyone, the oldest first
inline Residue* FindResidue(const std::string& owner, uint16_t id) {
  const auto it = std::find_if(g_residues.begin(), g_residues.end(), [&](const Residue& r) { return r.id == id && r.owner == owner; });
  return it == g_residues.end() ? nullptr : &*it;
}
// A residue that a blast, or another residue, has reached: on the PC of whoever fired the blast, until it goes off.
struct Fuse {
  std::string owner, by;
  uint16_t id = 0;
  float left60 = 0.0f;
};
inline std::vector<Fuse> g_fuses;
// A burst's damage this far from its middle: half at the edge, none past it.
inline float BurstDamage(float away) {
  const float reach = float(std::max(1, g_rules.burst_reach));
  return away >= reach ? 0.0f : g_rules.burst * (1.0f - 0.5f * away / reach);
}

// ---- The messages ----------------------------------------------------------------------------------------------------------
enum Kind : uint8_t {
  kFired = 1,   // `owner` shot `id` (this message's number) from `a` along `b`; `value`: the function
  kBlown = 2,   // that bolt exploded at `a`; `who`: whom it hit, if anybody
  kLanded = 3,  // that ball ended at `a`; `b`: the wall's normal; `who`: whom it hit, `value`: their Part; `x`, `y`: where
                // its residue is on them (Residue::high, turn)
  kCoats = 4,   // `owner` coated `who`
  kBursts = 5,  // residue `id` of `owner` goes off at `a`, for the credit of `who`
  kFades = 6,   // residue `id` of `owner` is gone without a burst
};
constexpr uint8_t kFlagStays = 0x80;  // kLanded, in `value`: it leaves a residue
struct Message {
  Kind kind = kFired;
  uint8_t value = 0;
  uint16_t id = 0;
  Vec a{}, b{};
  float x = 0.0f, y = 0.0f;
  std::string owner, who;
  std::string from;  // the gamertag of the PC that sends it, and its count of messages
  uint16_t number = 0;
};
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind, m.value};
  for (const uint16_t v : {m.id, m.number}) out.push_back(uint8_t(v >> 8)), out.push_back(uint8_t(v));
  for (const float v : {m.a.x, m.a.y, m.a.z, m.b.x, m.b.y, m.b.z, m.x, m.y}) netmsg::PutF32(out, v);
  for (const std::string* s : {&m.owner, &m.who, &m.from}) netmsg::PutName(out, *s);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  size_t at = 6;
  if (in.size() < at + 8 * 4 + 3 || in[0] < kFired || in[0] > kFades) return false;
  m->kind = Kind(in[0]);
  m->value = in[1];
  m->id = uint16_t(in[2] << 8 | in[3]), m->number = uint16_t(in[4] << 8 | in[5]);
  for (float* v : {&m->a.x, &m->a.y, &m->a.z, &m->b.x, &m->b.y, &m->b.z, &m->x, &m->y}) {
    *v = netmsg::GetF32(&in[at]);
    if (!std::isfinite(*v)) return false;
    at += 4;
  }
  if (m->kind == kFired && m->value > kSniper) return false;
  return netmsg::GetName(in, &at, &m->owner) && netmsg::GetName(in, &at, &m->who) && netmsg::GetName(in, &at, &m->from);
}
inline uint16_t g_next_message = 1;
inline netmsg::Seen g_seen;  // the messages already used here
inline std::vector<Message> g_inbox;

// ---- How it looks ------------------------------------------------------------------------------------------------------------
constexpr uint32_t kLight = 0x8CFF6A;  // the blast's green
constexpr uint32_t kRay = 0xB4FF9C;    // its ray's: lighter
constexpr uint32_t kDark = 0x1FA83C;   // the sniper's
constexpr uint32_t kBall = 0x0F7A2A;   // its ball's: darker
constexpr uint32_t kBallCore = 0x59D67A;
constexpr uint32_t kPale = 0xE4FFD8;   // the hot middle of both
struct Flash {  // a burst of light that grows and fades; every impact leaves one
  Vec at{};
  uint32_t rgb = kLight;
  float size = 60.0f, life60 = 20.0f, age60 = 0.0f;
};
inline std::vector<Flash> g_flashes;

// The gun's recoil: the blast throws it back and up, and the view with it; the ball only nudges them.
constexpr float kKick60 = 20.0f;    // the gun is back in its place after this,
constexpr float kPunch60 = 34.0f;   // and the view after this
struct Kick {
  float age60 = 100.0f;    // since the shot
  uint8_t function = kBlast;
  float side = 0.0f;       // -1 to 1: where to, a little
  float turned = 0.0f;     // how far the view is turned up by it now, degrees
};
inline Kick g_kick;
// How far the view is up, degrees, this long after the shot: there in three frames, then slowly back.
inline float Punch(float age60, float most) {
  if (age60 >= kPunch60) return 0.0f;
  if (age60 < 3.0f) return most * age60 / 3.0f;
  const float t = 1.0f - (age60 - 3.0f) / (kPunch60 - 3.0f);
  return most * t * t;
}
constexpr float kPunchBlast = 2.6f, kPunchBall = 0.9f;  // (the ball's is divided by the zoom)

// The gun's model (tools/models/blender/plasma_model.py), in its own units; joint 33 is the AR34's body.
constexpr uint32_t kTexGun = 0xFA1, kTexSniper = 0xFA2;  // its texture, and the same with dark green lights
inline bool g_sniper_skin = false;                       // the 2nd is loaded, and wanted
constexpr float kBodyOrigin[3] = {28.4f, -7.2f, -6.5f};
constexpr float kMiddleX = 28.4f;
constexpr float kMuzzle[2] = {0.9f, 61.8f};              // y, z
constexpr float kCanister[4] = {4.0f, 2.45f, -15.4f, -6.0f};  // its axis's y, its radius, and from where to where it glows
constexpr uint32_t kDefPos = 0x2C;                       // in a weapon's definition: the gun's place in the view, x y z,
constexpr float kViewPos[3] = {12.8f, -26.4f, -36.5f};   // (the AR34's: 11.5, -25.7, -30.5) further off, so that its frame shows
inline void InstallView(uint8_t* base, uint32_t weapons_table) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4u);
  for (uint32_t i = 0; def && i < 3; ++i) pl::StoreF32(base, def + kDefPos + i * 4, kViewPos[i]);
}
constexpr uint32_t kSightOff = 6092, kSightOffOurs = 0x4000;  // the player's "no sight" reasons (sub_82178918), and ours

// Sounds: a shot has one or two of the game's at once, each at a pitch of its own (1 = as it is). Which ones are settings of this
// PC (pd_plasma_sound, pd_plasma_ball_sound), as no script can judge them. The first of each list is the default.
constexpr uint16_t kSoundStep = 0x8079;
constexpr uint16_t kLaser = 0x8043, kFarsightShot = 0x813E, kMaulerShot = 0x805B;  // (the Mauler's charged one)
constexpr uint16_t kRifleShot = 0x8058, kLauncherShot = 0x8073, kZap = 0x808C;     // the Sniper Rifle, a grenade launcher, the CamSpy being hit
struct ShotSound {
  const char* name;
  struct { uint16_t sound; float pitch; } parts[2];  // (0 = none)
};
constexpr ShotSound kBlastSounds[] = {
    {"beam_heavy", {{kLaser, 0.60f}, {kMaulerShot, 0.80f}}},  // the Laser, deep, with the Mauler's weight under it
    {"beam", {{kLaser, 0.55f}, {kLaser, 0.80f}}},          // the Laser alone, doubled
    {"beam_sharp", {{kLaser, 0.75f}, {kFarsightShot, 1.50f}}},
    {"cannon", {{kFarsightShot, 1.0f}, {kMaulerShot, 1.0f}}},  // the first version's
};
// The ball's: none of the first three has the Laser, which the blast has.
constexpr ShotSound kBallSounds[] = {
    {"bolt", {{kFarsightShot, 1.45f}, {kMaulerShot, 1.60f}}},  // a short, high crack of energy
    {"thump", {{kLauncherShot, 1.30f}, {kMaulerShot, 1.50f}}},
    {"rifle", {{kRifleShot, 1.15f}, {kZap, 1.50f}}},
    {"laser", {{kLaser, 1.0f}, {0, 1.0f}}},                // the first version's
};
template <size_t N>
inline const ShotSound& SoundOf(const ShotSound (&list)[N], const std::string& name) {
  for (const ShotSound& s : list) {
    if (name == s.name) return s;
  }
  return list[0];
}

// ---- The visor's own memory (pd_plasma_visor.h draws it) -----------------------------------------------------------------------
inline std::atomic<bool> g_menu{false};  // a menu is open (perfect_dark_app.h DrawPlasma): no scope
struct Walker {                          // how an enemy moves, smoothed
  Vec at{}, speed{};
  bool known = false;
  bool seen = false;  // nothing is in the way
};
inline std::map<std::string, Walker> g_walkers;
inline float g_hit60 = 99.0f;            // since a ball of this PC's player hit somebody
inline bool g_hit_head = false;
inline float g_ready60 = 99.0f;          // since the gun was charged again
constexpr float kMarkSpeed = 60.0f;      // slower than this, no mark: units a second
// Where a ball meets somebody who keeps going as they do.
inline Vec Ahead(Vec eye, Vec at, Vec speed) {
  Vec to = at;
  for (int i = 0; i < 3; ++i) to = at + speed * (ricochet::Length(to - eye) / float(std::max(1, g_rules.ball_speed)));
  return to;
}

inline void Reset() {
  g_trigger = {};
  g_scope = {};
  g_shots.clear(), g_blasts.clear(), g_fires.clear(), g_coats.clear(), g_residues.clear(), g_fuses.clear(), g_flashes.clear();
  g_inbox.clear();
  g_seen.clear();
  g_kick = {};
  g_walkers.clear();
  g_hit60 = g_ready60 = 99.0f;
  const std::lock_guard<std::mutex> lock(visor::g_mutex);
  visor::g_state = {};
}

}  // namespace pd::plasma
