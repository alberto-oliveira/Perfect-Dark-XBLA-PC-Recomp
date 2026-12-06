// Simulant behaviours: small changes to how the multiplayer simulants (bots) think.
//
// Online, the host runs every simulant's brain (bot_tick sub_820C9150 takes its
// "owner" path there, 0x820C9248) and the joined PCs only show copies ("puppets") that
// follow what the host sends: position, velocity, facing, the held weapon, firing,
// cloak, hits and deaths (docs/research/simulants.md). So everything here runs on the
// host only, changes what a simulant decides, and needs no network code of its own:
// the joined PCs see the result through what the game already syncs.
//
// The behaviours (each has its own pd_sims_* setting, main.cpp):
//   - Retaliate: a simulant shot by someone it is not fighting turns on them.
//   - Sidestep: a simulant at a good distance from its target sidesteps while it
//     shoots, instead of standing still (the game never moves simulants sideways).
//   - Retreat: a badly hurt simulant backs off for a few seconds, once per life.
//   - Lose track: a simulant whose target disappears goes to where it last saw it
//     and searches there, instead of running straight to its real position (the
//     game's simulants always know where their target is).
//
// What lives where: this header has the offsets, the per-simulant state and the
// decisions that need no game function; main.cpp has the ticks, the game-function
// calls and the hook bodies (PdSims*). Header-only, like pd_slow.h.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

#include "pd_chr.h"
#include "pd_player.h"

namespace pd::sims {

namespace pl = pd::player;
namespace ch = pd::chr;

// ---- chrdata (N64 layout, checked on XBLA) --------------------------------------------
constexpr uint32_t kChrActionType = 7;   // s8 actiontype (ACT_*)
constexpr uint32_t kChrRadius = 36;      // f32
constexpr uint32_t kChrGround = 0xB8;    // f32 the floor under the chr
constexpr uint32_t kChrDamage = 256;     // f32 damage taken
constexpr uint32_t kChrMaxDamage = 260;  // f32 damage that kills (chr_damage compares them)
constexpr uint32_t kChrTeam = 293;       // u8
constexpr uint32_t kChrShield = 0x180;   // f32 cshield
constexpr uint32_t kChrTarget = 382;     // s16 the prop number it targets, -1 none
constexpr uint32_t kChrMyAction = 672;   // u8 the simulant's task (MA_AIBOT*)

// N64 actiontype values.
constexpr int8_t kActStand = 1;
constexpr int8_t kActGoPos = 15;

// The simulant's tasks (chr->myaction, N64 MA_AIBOT*).
constexpr uint8_t kMaMainLoop = 41;  // "choose a new task"
constexpr uint8_t kMaGetItem = 42;
constexpr uint8_t kMaGotoPos = 43;
constexpr uint8_t kMaRunAway = 45;   // unused by the game's simulant code: ours while we steer
constexpr uint8_t kMaAttack = 47;
constexpr uint8_t kMaFollow = 50;
constexpr uint8_t kMaDefend = 51;

// ---- aibot (N64 struct aibot) -------------------------------------------------------
// XBLA has 16 match chrs (8 players + 8 simulants) where the N64 has 12, so the per-chr
// arrays from +0x130 are longer and everything after them is 48 bytes further on
// (canbreakdefend/canbreakfollow at +524/+528, abortattacktimer60 at +520, all seen in
// bot_tick_unpaused).
constexpr uint32_t kAibotConfig = 4;              // the simulant config
constexpr uint32_t kAibotAttacking = 8;           // s16 attackingplayernum (a chr index)
constexpr uint32_t kAibotSpeedForwards = 108;     // f32 speedmultforwards
constexpr uint32_t kAibotSpeedSideways = 112;     // f32 speedmultsideways (the game: always 0)
constexpr uint32_t kAibotDistMode = 116;          // s8 distmode
constexpr uint32_t kAibotRotY = 164;              // f32 roty: the direction it moves in
constexpr uint32_t kAibotLookAngle = 176;         // f32 lookangle = theta: where it faces
constexpr uint32_t kAibotDistModeTtl = 208;       // s32
constexpr uint32_t kAibotGotoPos = 236;           // coord gotopos
constexpr uint32_t kAibotGotoRooms = 248;         // s16 gotorooms[8]
constexpr uint32_t kAibotFeud = 276;              // s32 feudplayernum
constexpr uint32_t kAibotTargetInSight = 296;     // bool (s32)
constexpr uint32_t kAibotAbortAttack = 520;       // s32 abortattacktimer60 (-1 = never)

// The simulant's config (116 bytes each): personality and difficulty.
constexpr uint32_t kConfigType = 111;
constexpr uint32_t kConfigDifficulty = 112;
constexpr uint8_t kTypePeace = 1;
constexpr uint8_t kTypeKaze = 4;
constexpr uint8_t kTypeFeud = 9;

// Distance modes (botcmd_tick_dist_mode): too close, good, too far, much too far.
constexpr int8_t kDistBackup = 1;
constexpr int8_t kDistOk = 2;
constexpr int8_t kDistAdvance = 3;
constexpr int8_t kDistGoto = 4;

// The props array (g_Vars+1372, 92 bytes a prop): chr+382 "target" is a prop's number
// in it (chr_get_target_prop sub_8210C258).
constexpr uint32_t kGVarsProps = pl::kGVars + 1372;
constexpr uint32_t kPropSize = 92;
inline int PropNumber(const uint8_t* base, uint32_t prop) {
  const uint32_t props = pl::LoadU32(base, kGVarsProps);
  return prop >= props ? int((prop - props) / kPropSize) : -1;
}

// g_Vars+76: lvupdate60freal, the frame's length in 60ths of a second.
constexpr uint32_t kClockFreal = pl::kGVars + 76;

// ---- Settings (host-only; main.cpp reads the pd_sims_* settings into this) ----------
struct Rules {
  bool retaliate = true;
  bool sidestep = true;
  int sidestep_min_difficulty = 1;  // 0 Meat .. 5 Dark: simulants below it never sidestep
  float sidestep_speed = 0.7f;      // share of the simulant's run speed
  bool retreat = true;
  float retreat_health = 0.3f;      // health left (0-1, shield not counted) that starts it
  float retreat_seconds = 4.0f;
  bool lose_track = true;
  float search_seconds = 4.0f;
  bool log = false;                 // [sims] lines for each decision
};
inline Rules g_rules;

// ---- Per-simulant state -----------------------------------------------------------
struct Sim {
  uint32_t chr = 0;  // the chr this state belongs to (reset when the slot changes)
  bool was_alive = false;

  // Hits (from the hit hooks): who hit it last, how long ago, how many times in a row.
  int attacker = -1;        // chr index (g_MpAllChrPtrs)
  float since_hit60 = 1e9f;
  int hits_in_row = 0;
  float retaliate_cooldown60 = 0.0f;

  // Sidestep (the movement hook, every frame).
  int8_t dir = 1;            // +1 = its right side (chr_get_side_vector "side"), -1 left
  bool stepping = false;     // sidestepping this frame
  float flip_in60 = 0.0f;    // time left before it changes side
  float check_in60 = 0.0f;   // time left before the next wall/floor check
  float rest60 = 0.0f;       // both sides blocked: time before it tries again
  pl::Vec last_pos;
  int stuck_frames = 0;
  uint32_t move_frame = 0;   // the level frame of the last movement hook call

  // Retreat.
  bool retreat_used = false;  // once per life
  float retreat_left60 = 0.0f;
  float reflee_in60 = 0.0f;   // time left before the escape is picked again

  // Lose track: 0 = watching, 1 = going to the last seen spot, 2 = searching there.
  int track_phase = 0;
  uint32_t tracked = 0;      // the target chr it last saw
  pl::Vec seen_at;
  int16_t seen_rooms[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
  bool seen = false;
  float unseen60 = 0.0f;
  float search_left60 = 0.0f;
  pl::Vec target_was;        // the target's position last frame (teleport check)
  uint32_t target_was_chr = 0;
  float blind60 = 0.0f;       // "in sight" ignored after the target teleported
  float going_left60 = 0.0f;  // phase 1: time left to get there
  float moved_check60 = 0.0f; // phase 1: time left before the next "is it moving?" check
  pl::Vec moved_from;         // phase 1: where it was at the last check
  bool retried = false;       // phase 1: the route was asked for again after a stall

  // TEMP_SIMS probes.
  int forced_dir = 0;        // simprobe strafe: forced sidestep (0 = off)
  bool pinned = false;       // simprobe pin: its brain runs, but it does not move
  bool vanish = false;       // simprobe vanish: the local player teleports away once this
  pl::Vec vanish_to;         //   simulant has fought it (ATTACK, in sight) for a second
  float vanish_seen60 = 0.0f;
  bool has_heading = false;  // simprobe heading: the forced sidestep's facing (radians)
  float heading = 0.0f;
  bool held = false;         // simprobe hold: the brain is kept idle
  int orig_type = -1;        // simprobe hold: its personality before (held = PeaceSim, no target)
};
inline Sim g_sims[8];

// The state of simulant n for `chr`, started afresh when the slot holds another chr.
inline Sim& StateOf(int n, uint32_t chr) {
  Sim& s = g_sims[n];
  if (s.chr != chr) {
    s = {};
    s.chr = chr;
  }
  return s;
}

// A tiny random source (the decisions need no quality).
inline uint32_t Random() {
  static uint32_t x = 0x9E3779B9u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return x;
}
inline float RandomRange(float lo, float hi) { return lo + (hi - lo) * float(Random() % 1000) / 1000.0f; }

// How long a simulant keeps sidestepping one way (60ths of a second): harder ones
// change side sooner, which makes them harder to hit.
inline float SidestepSpell(int difficulty) {
  switch (difficulty) {
    case 0: case 1: return RandomRange(50.0f, 110.0f);
    case 2: return RandomRange(35.0f, 90.0f);
    case 3: return RandomRange(25.0f, 70.0f);
    default: return RandomRange(20.0f, 55.0f);
  }
}

// The game's side vector for "side" (chr_get_side_vector, N64 chraction.c): to the
// right of a chr facing theta. dir +1 = that side.
inline pl::Vec SideVector(float theta, int dir) {
  return {std::cos(theta) * float(dir), 0.0f, -std::sin(theta) * float(dir)};
}

// The chr index (g_MpAllChrPtrs) of a chr, -1 if it is not in the match.
inline int ChrIndexOf(const uint8_t* base, uint32_t chr) {
  for (int i = 0; i < ch::ChrCount(base); ++i) {
    if (pl::LoadU32(base, ch::kMpAllChrPtrs + uint32_t(i) * 4) == chr) return i;
  }
  return -1;
}
inline uint32_t ChrAtIndex(const uint8_t* base, int i) {
  return i >= 0 && i < ch::ChrCount(base) ? pl::LoadU32(base, ch::kMpAllChrPtrs + uint32_t(i) * 4) : 0;
}

inline uint8_t Difficulty(const uint8_t* base, uint32_t aibot) {
  const uint32_t config = pl::LoadU32(base, aibot + kAibotConfig);
  return ch::Plausible(config) ? base[config + kConfigDifficulty] : 2;
}
inline uint8_t Personality(const uint8_t* base, uint32_t aibot) {
  const uint32_t config = pl::LoadU32(base, aibot + kAibotConfig);
  return ch::Plausible(config) ? base[config + kConfigType] : 0;
}

// Health left, 0-1 (the shield not counted).
inline float HealthLeft(const uint8_t* base, uint32_t chr) {
  const float max = pl::LoadF32(base, chr + kChrMaxDamage);
  if (!(max > 0.0f)) return 1.0f;
  return std::clamp((max - pl::LoadF32(base, chr + kChrDamage)) / max, 0.0f, 1.0f);
}

// One line describing simulant n's state, for the `sims` test command.
inline std::string Describe(const uint8_t* base, int n) {
  const uint32_t chr = ch::Bot(base, n);
  const uint32_t aibot = ch::AibotOf(base, chr);
  if (!aibot) return "no simulant " + std::to_string(n);
  const Sim& s = g_sims[n];
  const pl::Vec at = pl::LoadVec(base, ch::PropOfChr(base, chr) + pl::kPropPos);
  char text[320];
  std::snprintf(text, sizeof(text),
                "sim %d at %.0f %.0f %.0f ground %.0f action %d act %d dist %d attacking %d insight %d target %d "
                "health %.2f type %d diff %d | side %.2f step %d dir %d | hit by %d %.0f ago x%d | retreat %.0f "
                "used %d | track %d unseen %.0f",
                n, at.x, at.y, at.z, pl::LoadF32(base, chr + kChrGround), int(base[chr + kChrMyAction]),
                int(int8_t(base[chr + kChrActionType])), int(int8_t(base[aibot + kAibotDistMode])),
                int(pl::LoadS16(base, aibot + kAibotAttacking)), int(pl::LoadU32(base, aibot + kAibotTargetInSight)),
                int(pl::LoadS16(base, chr + kChrTarget)), HealthLeft(base, chr), int(Personality(base, aibot)),
                int(Difficulty(base, aibot)), pl::LoadF32(base, aibot + kAibotSpeedSideways), s.stepping ? 1 : 0,
                int(s.dir), s.attacker, s.since_hit60 > 1e8f ? -1.0f : s.since_hit60, s.hits_in_row,
                s.retreat_left60, s.retreat_used ? 1 : 0, s.track_phase, s.unseen60);
  return text;
}

}  // namespace pd::sims
