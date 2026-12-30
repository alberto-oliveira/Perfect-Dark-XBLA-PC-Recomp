// Perfect Dark XBLA PC Recomp - the detonator crossbow, "Demolition Bow" in the game.
//
// A crossbow whose bolts lodge in walls, objects and players (vanilla behaviour:
// bolts already stick), and whose secondary function detonates every bolt the
// player has fired, like the remote mine's detonator.
//
// How the game detonates remote mines (verified in the XBLA code):
//   - Pressing Detonate calls sub_8220D220(playernum), which sets bit `playernum`
//     of the u32 at kDetonatingMines. The game clears that word once a frame.
//   - Every weapon object is ticked by sub_82214A40 (weapon_tick in the N64
//     decomp). Its remote-mine branch explodes a mine whose owner's bit is set:
//     prop_explode(prop, type), then timer240 = -1 and the DELETING flag.
//   - A bolt is its own weapon object, weapon number kWeaponBolt; its owner is in
//     the top 4 bits of the object's `hidden` word, like a mine's.
// So the mod gives the bolt branch of the same tick the remote mine's check.
//
// Network play (checked with logs, 2026-11-14):
//   - Every PC makes its own copy of every bolt: a remote player's shot is
//     replayed locally (sub_82171430). In each copy the owner is the shooter's
//     player number on that PC.
//   - Every PC also replays a remote player's Detonate press (sub_8220D220 runs
//     for them too), so every PC knows when any player detonates.
//   - An explosion is made on one PC and sent to the others (explosion_create,
//     sub_821476E8 -> sub_822ABB20); they show it too (sub_822AFA30). The message
//     can name the prop that exploded (its sync id, prop+44) so the others delete
//     their copy, but bolts have no sync id (-1).
// So only the PC where the owner plays explodes the owner's bolts (one explosion,
// sent to everyone), and every other PC deletes its copies without an explosion
// of its own. Exploding the copies too showed each bolt's explosion twice.
// (Not every press is replayed: see "What the owner tells the other PCs".)
//
// Header-only, C++17. The game glue (settings, hooks) is in main.cpp.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "pd_net_msg.h"

namespace pd::crossbow {

// ---- Game addresses --------------------------------------------------------------

constexpr uint32_t kGVars = 0x82648BF8;
constexpr uint32_t kDetonatingMines = 0x82643AE0;  // g_PlayersDetonatingMines: bit n = player n detonates
constexpr uint32_t kPlayers = kGVars + 100;         // g_Vars players[8], u32 pointers
constexpr uint32_t kPlayerStats = kGVars + 132;     // 128 bytes a player; +112 = the player's config index
constexpr uint32_t kConfigs = 0x82641950;           // player configs, 216 bytes each
constexpr uint32_t kConfigGamertag = 75;            // the player's gamertag in a network match
constexpr uint32_t kConfigPad = 109;                // s8: its controller, -1 = a player on another PC
constexpr uint32_t kLevelFrames = kGVars + 0x0C;    // g_Vars lvframenum

constexpr uint8_t kWeaponCrossbow = 27;  // 0x1B
constexpr uint8_t kWeaponBolt = 86;      // 0x56, the object a fired crossbow bolt is

// The Detonator Crossbow: a custom weapon (pd_custom_weapons.h) made from the
// crossbow, whose secondary function is the remote mine's Detonate.
constexpr uint8_t kWeaponDetonator = 0x51;

// Its first function: the crossbow's Sedate, which hits a little and makes dizzy. Ours only plants the
// bolt: a fifth of the hit (a bolt in the chest takes 5% of a full health), and no dizziness.
//   - The hit and the dizziness belong to the bolt (weapon 86, the same for every bolt), not to the
//     bow: main.cpp PdCustomPower scales the hit of a Detonator bolt, and PdXbowDizzy keeps
//     chr_damage from blurring anyone with one (on this PC, and in the hit it sends).
constexpr float kBoltHit = 0.2f;
constexpr uint32_t kFuncName = 0x04;
constexpr uint16_t kTextPlant = 0x4C91;  // L_GUN_145 "Telescopic Sight" (no weapon uses it)
inline const char* const kPlantName = "Charge Bolt";

// Explosion types (rows of the table at 0x825CBC70; blast radius / damage radius / damage).
constexpr uint32_t kExplosionSmall = 22;   // the Phoenix's secondary: 100 / 200 / 0.25
constexpr uint32_t kExplosionMedium = 21;  // a SuperDragon grenade:   140 / 270 / 3.5
constexpr uint32_t kExplosionLarge = 13;   // a rocket:                200 / 400 / 4
constexpr uint32_t kExplosionTypeCount = 26;

// pd_xbow_explosion: "small", "medium", "large" or a table row 1-25. Anything
// else is medium.
inline uint32_t ParseExplosion(const std::string& text) {
  if (text == "small") return kExplosionSmall;
  if (text == "large") return kExplosionLarge;
  if (text == "medium" || text.empty()) return kExplosionMedium;
  char* end = nullptr;
  const long row = std::strtol(text.c_str(), &end, 10);
  if (end && *end == '\0' && row >= 1 && row < long(kExplosionTypeCount)) return uint32_t(row);
  return kExplosionMedium;
}

// ---- The host's explosion size ---------------------------------------------------
//
// Each bolt explodes on its owner's PC, so without this every player's bolts
// would use that player's own pd_xbow_explosion. Online, the host's counts: it
// sends it as a host blob (netplay::SetHostBlob, the channel the weapons mod's
// slots use) under its own key, and each joined PC uses what it last heard.
// The Detonator's power, fire rate and clip (pd_weapon_tuning.h) travel with it.
// The blast's strength travels with it (see "The bolts' own blast" below).
// Blob: [version][explosion type], then u16s (big-endian): power %, fire rate %, clip, blast
// radius, damage radius, damage x100.
constexpr uint32_t kBlobKey = 0x58424F57;  // "XBOW"
constexpr uint8_t kBlobVersion = 3;  // 2: power, fire rate and clip; 3: the blast's strength
constexpr int32_t kClip = 5;         // its clip as made (the crossbow's)

struct Rules {
  uint32_t explosion = kExplosionMedium;  // the blast's look (its row is copied into kOwnType)
  int32_t power = 100;      // its bolts' own hit, % (the explosion is `explosion`)
  int32_t fire_rate = 100;  // %
  int32_t clip = kClip;
  int32_t blast_radius = 120;   // units the damage reaches at once (0 = the look's own)
  int32_t damage_radius = 220;  // units it grows to over the blast (0 = the look's own)
  float damage = 0.3f;          // the blast's damage, as the table's (0 = the look's own)
  bool operator!=(const Rules& o) const {
    return explosion != o.explosion || power != o.power || fire_rate != o.fire_rate || clip != o.clip ||
           blast_radius != o.blast_radius || damage_radius != o.damage_radius || damage != o.damage;
  }
};

inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  std::vector<uint8_t> blob{kBlobVersion, uint8_t(r.explosion)};
  for (const int32_t v : {r.power, r.fire_rate, r.clip, r.blast_radius, r.damage_radius,
                          int32_t(r.damage * 100.0f + 0.5f)}) {
    const uint32_t u = uint32_t(std::clamp(v, 0, 0xFFFF));
    blob.push_back(uint8_t(u >> 8));
    blob.push_back(uint8_t(u));
  }
  return blob;
}

inline bool DecodeBlob(const std::vector<uint8_t>& blob, Rules* r) {
  if (blob.size() < 14 || blob[0] != kBlobVersion) return false;
  if (blob[1] < 1 || blob[1] >= kExplosionTypeCount) return false;
  r->explosion = blob[1];
  r->power = (blob[2] << 8) | blob[3];
  r->fire_rate = (blob[4] << 8) | blob[5];
  r->clip = (blob[6] << 8) | blob[7];
  r->blast_radius = (blob[8] << 8) | blob[9];
  r->damage_radius = (blob[10] << 8) | blob[11];
  r->damage = float((blob[12] << 8) | blob[13]) / 100.0f;
  return true;
}

// ---- The bolts' own blast ---------------------------------------------------------
// An explosion's strength is its row in g_ExplosionTypes (44 bytes a row, = the N64's
// struct explosiontype, explosions.c): at +0x14 blastradius, the radius the damage reaches
// at once; at +0x18 damageradius, the radius it grows to over the blast's duration (+0x1C,
// s16 frames); at +0x28 damage (the hit, with less further out). The look (flames, smoke,
// sound, duration) is the rest of the row.
// The Detonator's blast has a row of its own, kOwnType: a copy of the look's row (small,
// medium, large or a type) with the rules' three values written over it. Its own, because
// rewriting row 21 or 13 would change SuperDragon grenades and rockets too. Row 20 is a big
// blast no code of the game makes (in the N64 source, rows 10, 15, 19 and 20 have no name
// and no user). Every PC builds the row the same way from the rules in force (the host's
// online), so a bolt's explosion, made on its owner's PC and sent to the others by type,
// looks and hurts the same everywhere. (The Phantom made row 2 harmless the same way.)
constexpr uint32_t kOwnType = 20;
constexpr uint32_t kExplosionTable = 0x825CBC70;  // g_ExplosionTypes
constexpr uint32_t kExplosionRowSize = 44;
constexpr uint32_t kRowBlastRadius = 0x14;   // f32
constexpr uint32_t kRowDamageRadius = 0x18;  // f32
constexpr uint32_t kRowDamage = 0x28;        // f32

inline void StoreRowF32(uint8_t* base, uint32_t address, float value) {
  uint32_t bits;
  std::memcpy(&bits, &value, 4);
  for (int i = 0; i < 4; ++i) base[address + i] = uint8_t(bits >> (24 - 8 * i));  // big-endian
}
inline float LoadRowF32(const uint8_t* base, uint32_t address) {
  uint32_t bits = 0;
  for (int i = 0; i < 4; ++i) bits = (bits << 8) | base[address + i];
  float value;
  std::memcpy(&value, &bits, 4);
  return value;
}

// Writes kOwnType's row from the rules: the look's row, then the strength over it. Row 20's
// own bytes are kept from the first call, for a look of type 20 itself.
inline uint8_t g_own_row_original[kExplosionRowSize];
inline bool g_own_row_saved = false;
inline void InstallOwnRow(uint8_t* base, const Rules& r) {
  const uint32_t own = kExplosionTable + kOwnType * kExplosionRowSize;
  if (!g_own_row_saved) {
    std::memcpy(g_own_row_original, base + own, kExplosionRowSize);
    g_own_row_saved = true;
  }
  if (r.explosion == kOwnType) {
    std::memcpy(base + own, g_own_row_original, kExplosionRowSize);
  } else {
    std::memcpy(base + own, base + kExplosionTable + r.explosion * kExplosionRowSize, kExplosionRowSize);
  }
  if (r.blast_radius > 0) StoreRowF32(base, own + kRowBlastRadius, float(r.blast_radius));
  if (r.damage_radius > 0) StoreRowF32(base, own + kRowDamageRadius, float(r.damage_radius));
  if (r.damage > 0.0f) StoreRowF32(base, own + kRowDamage, r.damage);
}
inline Rules g_rules;  // the rules in use (this PC's, or the host's online)

// The explosion type this PC's Detonator bolts use: its own setting, or online
// on a joined PC the host's (medium until the host's is heard). Set each frame.
inline uint32_t g_explosion = kExplosionMedium;

// A prop: +0 u8 type, +4 its object (or chr), +24 its parent prop (what it is
// stuck in), +44 the sync id XBLA added (the same for a prop's copies on every
// PC; an explosion message names the prop it came from by it), +48 another
// network id XBLA added (-1 = none; -1 for bolts and mines).
constexpr uint32_t kPropType = 0;
constexpr uint32_t kPropObj = 4;
constexpr uint32_t kPropParent = 24;
constexpr uint32_t kPropSyncId = 44;
constexpr uint32_t kPropNetId = 48;
constexpr uint32_t kPropPos = 8;     // f32 x, y, z
constexpr uint32_t kPropRooms = 58;  // s16 rooms[], ending in -1

// Collision (the N64's lib/collision.c), for the scorch mark below.
// What the scorch ray can hit: the stage's walls and floors (CDTYPE_BG 0x20), doors
// (CDTYPE_DOORS 0x02) and glass/scenery (CDTYPE_PATHBLOCKER 0x10). Not CDTYPE_OBJS:
// the ray starts behind the bolt, so it would hit the bolt itself.
constexpr uint32_t kCdTypeSurfaces = 0x20 | 0x02 | 0x10;
constexpr uint32_t kPlayerProp = 188;  // a player's prop

// Prop types (N64 PROPTYPE_*).
constexpr uint8_t kPropTypeObj = 1;
constexpr uint8_t kPropTypeDoor = 2;
constexpr uint8_t kPropTypeChr = 3;
constexpr uint8_t kPropTypeWeapon = 4;
constexpr uint8_t kPropTypePlayer = 6;

// A weapon object: +64 `hidden` (bits 28-31 = owner player, 4 = DELETING),
// +92 weapon number, +95 the gun function that fired it, +98 s16 timer240.
// For a bolt the timer is -1 while it flies and 0 once it has landed.
constexpr uint32_t kObjModel = 24;
constexpr uint32_t kObjRealRot = 28;  // 3x3 f32 rows: the object's axes (times its scale)
constexpr uint32_t kObjHidden = 64;
constexpr uint32_t kObjWeaponNum = 92;
constexpr uint32_t kObjTimer240 = 98;
constexpr uint32_t kHiddenDeleting = 4;

// ---- Guest memory (big-endian) -------------------------------------------------

inline uint32_t LoadU32(const uint8_t* base, uint32_t address) {
  return (uint32_t(base[address]) << 24) | (uint32_t(base[address + 1]) << 16) |
         (uint32_t(base[address + 2]) << 8) | uint32_t(base[address + 3]);
}
inline int16_t LoadS16(const uint8_t* base, uint32_t address) {
  return int16_t((base[address] << 8) | base[address + 1]);
}

// The player number (0-7) that owns a weapon object (who fired or threw it).
inline int OwnerPlayer(const uint8_t* base, uint32_t obj) {
  return int(LoadU32(base, obj + kObjHidden) >> 28);
}

// The player number whose prop is `prop`, or -1 if it is no player's.
inline int PlayerOfProp(const uint8_t* base, uint32_t prop) {
  for (int i = 0; i < 8; ++i) {
    const uint32_t player = LoadU32(base, kPlayers + uint32_t(i) * 4);
    if (player && LoadU32(base, player + kPlayerProp) == prop) return i;
  }
  return -1;
}

// True if player `player` plays on this PC: its config's +109 is its controller
// number, -1 for a player on another PC.
inline bool IsLocalPlayer(const uint8_t* base, int player) {
  if (player < 0 || player > 7) return false;
  const uint32_t cfg = LoadU32(base, kPlayerStats + uint32_t(player) * 128 + 112);
  return cfg < 8 && int8_t(base[kConfigs + cfg * 216 + kConfigPad]) >= 0;
}

// Player `player`'s gamertag in a network match (its config's +75), or "".
inline std::string PlayerName(const uint8_t* base, int player) {
  if (player < 0 || player > 7) return "";
  const uint32_t cfg = LoadU32(base, kPlayerStats + uint32_t(player) * 128 + 112);
  if (cfg >= 8) return "";
  // The name ends at its first control character: a remote player's name is
  // followed by a line break.
  const char* name = reinterpret_cast<const char*>(base + kConfigs + cfg * 216 + kConfigGamertag);
  size_t length = 0;
  while (length < 16 && uint8_t(name[length]) >= 0x20) ++length;
  return std::string(name, length);
}

// What a prop is stuck in, for the logs: "nothing", "player 1 (Zqclient)",
// "object", "door", "chr" or "type N".
inline std::string DescribeParent(const uint8_t* base, uint32_t prop) {
  const uint32_t parent = LoadU32(base, prop + kPropParent);
  if (!parent) return "nothing";
  switch (base[parent + kPropType]) {
    case kPropTypePlayer: {
      const int player = PlayerOfProp(base, parent);
      return "player " + std::to_string(player) + " (" + PlayerName(base, player) + ")";
    }
    case kPropTypeObj: return "object";
    case kPropTypeDoor: return "door";
    case kPropTypeChr: return "chr";
    case kPropTypeWeapon: return "weapon";
    default: return "type " + std::to_string(base[parent + kPropType]);
  }
}

// ---- Detonation ---------------------------------------------------------------

// Bolts whose owner pressed Detonate but whose explosion could not be made yet
// (prop_explode fails while every explosion slot is in use), by prop, with the
// object they had (a freed prop can be reused by a new bolt). The game keeps a
// mine's pending explosion in its timer; a bolt's timer has other uses, so the
// mod keeps its own list, tried again at each tick until each one explodes.
// Emptied at each stage start.
inline std::map<uint32_t, uint32_t> g_pending;
// How many ticks each pending bolt has waited for an explosion slot, and the
// most it may wait (10 s at 60 ticks a second) before it is removed instead.
inline std::map<uint32_t, int> g_pending_tries;
constexpr int kMaxPendingTries = 600;

// The Detonator Crossbow's bolts, by object: only these explode on Detonate. A
// fire path tells which weapon fired (g_firing_weapon, set at its crossbow check
// just before it makes the bolt); each new bolt is then added or, for another
// crossbow's bolt made at a reused address, removed. Emptied at each stage start.
inline std::set<uint32_t> g_detonator_bolts;
inline uint32_t g_firing_weapon = 0;

// The light at the tail of each Detonator bolt, what shows of one stuck in a wall: a glow drawn over it
// (main.cpp PdXbowRender), pulsing when g_bolt_blink. 0xRRGGBB, or pd::custom::kNoTint = none. Set every
// frame from pd_xbow_bolt_tint / pd_xbow_bolt_blink (main.cpp).
inline uint32_t g_bolt_tint = 0xFF3030;
inline bool g_bolt_blink = true;
constexpr uint32_t kBoltBlinkFrames = 40;  // one pulse per 40 frames: 1.5 a second at 60

// The light's strength (0-1) at level frame `frame`: a smooth pulse between faint and full, or steady.
inline float BoltLight(uint32_t frame) {
  if (!g_bolt_blink) return 0.8f;
  const float phase = float(frame % kBoltBlinkFrames) / float(kBoltBlinkFrames);  // 0..1
  return 0.2f + 0.8f * (0.5f - 0.5f * std::cos(phase * 6.2831853f));              // 0.2..1..0.2
}

// Where the bolts are, for that light: noted at each bolt's tick (its prop), and, for one that sticks in
// a character, where its tail was when the game posed it (a prop inside another keeps no place of its own).
struct BoltPlace {
  uint32_t prop = 0, frame = 0;         // its prop, and the level frame it was ticked in
  uint32_t since = 0;                   // the level frame it was first ticked in
  float tail[3] = {}; uint32_t posed = 0;  // its tail in the world, and the level frame that is from
};
inline std::map<uint32_t, BoltPlace> g_bolt_places;  // by object
constexpr float kBoltTail = 0.1f;  // the light's place along the bolt's model, from its nock

// ---- What the owner tells the other PCs ---------------------------------------------------
// The game replays a player's shots on every PC, and so also a Detonate done with the trigger. But the
// shortcut (E+R, pad A+X) sets the bit on the owner's PC only: the explosions came from there, and the other
// PCs kept their copies of the bolts. With lag, a bolt could also stay behind on one PC alone. So the
// owner's PC tells the others, by message:
//   - that it set its bolts off: every copy there goes at once;
//   - how many bolts it has left, when that changes and twice a second while there are any. A PC that has more
//     of them for a while deletes the oldest ones. (Only copies older than a second: a new bolt's
//     shot can arrive before the message that counts it.)
constexpr uint8_t kChannel = 19;            // pd_net_msg.h
constexpr uint32_t kTellEvery = 30;         // level frames
constexpr uint32_t kExtraFor = 20;          // that long there must be too many
constexpr uint32_t kExtraOlderThan = 60;    // and that old must one be to go
constexpr uint32_t kForgetAfter = 300;      // a count not heard again for this long says nothing any more

struct Told {
  std::string owner;     // a gamertag
  uint16_t number = 0;   // the sender's count of these messages: an older one that arrives later is left out
  uint8_t left = 0;      // the bolts the owner has
  bool set_off = false;  // it has just set off all it had
};
inline std::vector<uint8_t> Encode(const Told& t) {
  std::vector<uint8_t> out{uint8_t(t.number >> 8), uint8_t(t.number), t.left, uint8_t(t.set_off)};
  netmsg::PutName(out, t.owner);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Told* t) {
  if (in.size() < 5) return false;
  t->number = uint16_t(in[0] << 8 | in[1]);
  t->left = in[2];
  t->set_off = in[3] != 0;
  size_t at = 4;
  return netmsg::GetName(in, &at, &t->owner);
}

// The owner's side.
inline bool g_pressed = false;   // this PC's player has just pressed Detonate
inline uint16_t g_next_told = 1;
inline uint32_t g_told_frame = 0;
inline int g_told_left = 0;
// The others' side.
struct Heard {
  Told last;
  uint32_t frame = 0;        // when it was heard
  uint32_t extra_since = 0;  // since when there are too many here (0 = there are not)
};
inline std::map<std::string, Heard> g_heard;  // by owner
inline std::vector<Told> g_told_in;           // arrived, not looked at yet

// Player `n`'s bolts that are there on this PC, the oldest first.
inline std::vector<uint32_t> LiveBolts(const uint8_t* base, int n) {
  const uint32_t frame = LoadU32(base, kLevelFrames);
  std::vector<uint32_t> out;
  for (const auto& [obj, place] : g_bolt_places) {
    if (!g_detonator_bolts.count(obj) || frame - place.frame > 2 || OwnerPlayer(base, obj) != n) continue;
    if (!(LoadU32(base, obj + kObjHidden) & kHiddenDeleting)) out.push_back(obj);
  }
  std::sort(out.begin(), out.end(), [](uint32_t a, uint32_t b) { return g_bolt_places[a].since < g_bolt_places[b].since; });
  return out;
}

// ---- The bolt in the bow's channel (main.cpp XbowPoseBolt) -----------------------------
// The crossbow's skeleton leaves that bolt (joint 44) in its place whatever happens, and lets the string go
// ten frames after the shot. So this moves them:
//   - a shot: string and limbs snap forward in the frame the real bolt is made, and the one in the bow is
//     gone in that frame (shown any longer, it is a second bolt beside the real one);
//   - the next one rises from the slot in the channel's floor, a little ahead of its place, while the string
//     comes back; the string catches its nock and draws it back into place. The empty bow has none;
//   - a reload: the hand's bolt (joint 45, part 0x29) is hidden by the game once it is put down. The channel's
//     takes over right where the hand held it and slides back onto the string. It sinks into the slot as the
//     hand comes with the next one, and so does a bolt that was there before the reload.
// All places are measured from the gun's body (joint 33), in the mesh's units.
constexpr uint32_t kJointBody = 33, kJointString = 38, kJointBolt = 44, kJointHandBolt = 45;
constexpr uint32_t kPartHandBolt = 0x29;
constexpr float kStringLoose = -10.5f;   // the string's place along the gun: -13.9 drawn, 1 loose; further than this = let go
constexpr float kStringDrawn = -13.9f, kNockSeat = -13.3f;  // the string's and the bolt's tail's place when ready
constexpr float kSnap60 = 1.5f;          // the string's way forward after a shot, 60ths of a second
constexpr float kRiseAhead = 6.0f;       // how far ahead of its place the next one rises
constexpr float kFloorDrop = 1.9f;       // how far below its place it waits
constexpr float kSink60 = 9.0f;          // for how long it sinks for the hand's next one
constexpr float kSlide60 = 9.0f;         // for how long the hand's bolt slides back

// A joint against the gun's body: three turning rows and its place, in the body's axes.
struct JointPose { float row[3][3]; float at[3]; };
// The limbs (34, 39) and the two joints of the string (38, 43) when it has just been let go, as the
// crossbow's own animation has them.
struct LoosePose { uint32_t joint; JointPose pose; };
constexpr LoosePose kLoose[] = {
    {34, {{{0.94f, 0, 0.35f}, {0, 1, 0}, {-0.35f, 0, 0.94f}}, {4.32f, -0.35f, 5.17f}}},
    {39, {{{0.94f, 0, -0.35f}, {0, 1, 0}, {0.35f, 0, 0.94f}}, {-4.39f, -0.35f, 5.19f}}},
    {38, {{{0.74f, 0, 0.68f}, {0, 1, 0}, {-0.68f, 0, 0.74f}}, {4.99f, -0.16f, 0.98f}}},
    {43, {{{0.74f, 0, -0.67f}, {0, 1, 0}, {0.67f, 0, 0.74f}}, {-5.70f, -0.13f, 1.05f}}},
};

struct Channel {
  bool known = false;
  int32_t ammo = 0;         // the bolts loaded, last frame
  bool shot = false;        // the bow was shot, and the next bolt is not in its place yet
  bool let_go = false;      // since that shot, the game's own string has gone forward too
  float shot60 = 0.0f;      // since the shot
  bool reloading = false;
  bool hand_was = false;    // the hand showed a bolt last frame
  JointPose hand{};         // where it was then (the bolt's own axes, and its tail)
  int seated = 0;           // bolts put down in this reload
  float slide60 = 1000.0f;  // since the hand put one down
  float up = 1.0f;          // the bolt: 0 = in the slot, 1 = in its place
};
inline Channel g_channel;

// ---- The bolt's own model (make_crossbow.py) ----------------------------------------
//
// A shot's definition holds the number of the model it throws (+0x40; the crossbow's: 0x121), and every
// path that makes a bolt reads it there, also the one that replays another player's shot (0x821715DC).
// So the Detonator's own copy of the crossbow's shot gets a model number that no arena uses, which
// loads our file. The normal crossbow's bolts keep theirs.
constexpr uint32_t kModelStates = 0x825F42E8;  // g_ModelStates: 8 bytes each: u32 loaded, u16 file, u16 scale
constexpr uint32_t kFuncProjectileModel = 0x40;
constexpr uint32_t kVanillaBoltModel = 0x121;
constexpr uint32_t kBoltModel = 0x1AC;
constexpr uint16_t kBoltFile = 0x316, kBoltMesh = 0x317;

// `shot`: the Detonator's primary function, already a copy of its own (pd_weapon_tuning.h OwnFunction).
inline bool InstallBolt(uint8_t* base, uint32_t shot) {
  if (!shot || LoadU32(base, shot + kFuncProjectileModel) != kVanillaBoltModel) return false;
  const uint32_t ours = kModelStates + kBoltModel * 8, game = kModelStates + kVanillaBoltModel * 8;
  base[ours + 4] = uint8_t(kBoltFile >> 8);
  base[ours + 5] = uint8_t(kBoltFile);
  std::memcpy(base + ours + 6, base + game + 6, 2);  // as large as the crossbow's
  base[shot + kFuncProjectileModel + 2] = uint8_t(kBoltModel >> 8);
  base[shot + kFuncProjectileModel + 3] = uint8_t(kBoltModel);
  return true;
}
inline void NamePrimary(uint8_t* base, uint32_t shot) {
  if (!shot) return;
  base[shot + kFuncName] = uint8_t(kTextPlant >> 8);
  base[shot + kFuncName + 1] = uint8_t(kTextPlant);
}

}  // namespace pd::crossbow
