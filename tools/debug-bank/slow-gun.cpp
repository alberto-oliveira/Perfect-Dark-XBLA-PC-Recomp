// Debug code of Chronos, the "Slow Gun" (branch slow-gun, src/pd_slow.h). Not built;
// kept only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Chronos: move the TEMP_SLOW debug code to the debug bank").
//
// What for:
// - pd_slow_probe (bool): also marked a vanilla Mauler's hits with the Slow Gun's marker
//   (disarm flag + blur code), probe P1: it showed the blur code travels in only 2 bits
//   and that only the victim's PC replays a hit (docs/research/custom-weapons.md).
// - pd_slow_test <tier 1-3>: slowed the local player as if hit (slow::Start, attacker
//   -1), then went back to 0. Used by the scenarios to stack hits without aiming.
// - [slow] log lines: each hit sent (weapon, function, charge, tier), each hit's entry
//   on the victim's PC, each Chronos hit (time, stacks, rewind, aged clip) or "already at
//   N stacks", charge steps (rounds taken), each shot (frame, rounds, charge, function),
//   tracer beams drawn (once a second), poison ticks (health before/after, attacker),
//   stolen time, aged clip, rewind (moved or not), the cure, "the slow is over", the
//   shot-replay hook (first player on the line), and the local player's state once a
//   second (time left, tier, attacker, alive/dead, health, poison, rounds, Chronos's
//   reserve, view angle, blur, breathing, sway, stacks, boost, clock hook counts).
// - PdHookSlowHitReceive: a log-only hook in the player-hit function sub_821274A0 right
//   after it loads the blur code (`lbz r10,375(r1)` at 0x821278C0), toml entry:
//
//     [[midasm_hook]]
//     address = 0x821278C4
//     name = "PdHookSlowHitReceive"
//     registers = ["r10", "r21", "r25", "r26", "r28", "r30"]
//
//   (r28 = the victim's chr, r21 = the attacker's prop). It was the first marker catch
//   point, before PdHookSlowHitEntry (0x821274A0) replaced it.
//
// The scenarios that used these (slow-probe, slow-r1, slow-tracer, slow-r2, slow-fire,
// slow-r3, slow-r4, slow-skin, slow-chronos) are in tools/debug-bank/slow-gun-scenarios/.
//
// Below: the cleanup's diff of src/main.cpp, src/pd_slow.h, src/perfect_dark_hooks.cpp
// and perfect_dark_config.toml ('-' lines were removed, '+' lines replaced them).

#if 0
--- a/perfect_dark_config.toml
+++ b/perfect_dark_config.toml
@@ -1029,12 +1029,4 @@ name = "PdHookSlowHitEntry"
 registers = ["r1", "r3", "r4", "r10"]
 
-# The player-hit function sub_821274A0 right after it loads the blur code (`lbz
-# r10,375(r1)` at 0x821278C0; r28 = the victim's chr, r21 = the attacker's prop), on the
-# PCs that receive a hit: a marker is noted and becomes 0 (no blur from the game).
-[[midasm_hook]]
-address = 0x821278C4
-name = "PdHookSlowHitReceive"
-registers = ["r10", "r21", "r25", "r26", "r28", "r30"]
-
 # The game's checks for the Mauler (weapon 6, N64 WEAPON_MAULER): the Slow Gun (a Magnum
 # underneath) answers as a Mauler, so its secondary charges as the Mauler's does
--- a/src/main.cpp
+++ b/src/main.cpp
@@ -2210,9 +2210,4 @@ constexpr uint32_t kPlayerBreathing = 416;                   // f32 player->bond
 constexpr uint8_t kPropTypePlayer = 6;                       // prop->type (N64 PROPTYPE_PLAYER)
 
-// TEMP_SLOW (probe P1): also mark a vanilla Mauler's hits, to see whether the marker
-// reaches the other PCs before the Slow Gun exists.
-REXCVAR_DEFINE_BOOL(pd_slow_probe, false, "PerfectDark",
-                    "TEMP_SLOW: mark vanilla Mauler hits with the Slow Gun's marker (probe)");
-
 // chr_damage just before it sends a player hit (sub_822ABD68 at 0x8212A598): `gset` is
 // the shot's gset (r22), `disarm` (r9) and `blur_code` (r10) what it sends, r3/r4 the
@@ -2222,12 +2217,8 @@ void PdSlowHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blu
   namespace slow = pd::slow;
   const uint8_t weapon = base[gset + slow::kGsetWeapon];
-  const bool probe = REXCVAR_GET(pd_slow_probe) && weapon == slow::kWeaponMauler;  // TEMP_SLOW
-  if (weapon != slow::kWeaponSlow && !probe) return;
+  if (weapon != slow::kWeaponSlow) return;
   if (slow::g_poisoning) return;  // the poison's own damage: not a new hit
   const uint32_t function = base[gset + slow::kGsetFunction];
   const uint32_t charge = base[gset + slow::kGsetCharge];
-  // TEMP_SLOW
-  REXLOG_INFO("[slow] send: weapon {} func {} charge {} disarm {} blur {} -> tier {} (attacker {}, victim {})", weapon,
-              function, charge, *disarm, *blur_code, slow::Tier(function, charge), r3, r4);
   *disarm = 1;
   *blur_code = slow::Tier(function, charge);
@@ -2235,5 +2226,5 @@ void PdSlowHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blu
   slow::g_boost_due += slow::StolenTime60(slow::g_rules, *blur_code);
   // The cure: a slowed shooter is freed of everything.
-  if (slow::Cure()) REXLOG_INFO("[slow] cure: hit someone, the slow is over");  // TEMP_SLOW
+  slow::Cure();
 }
 
@@ -2246,19 +2237,9 @@ void PdSlowHitEntry(uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_t r3, u
   const uint32_t blur_code = base[sp + 87];
   if (*disarm == 0 && blur_code == 0) return;
-  // TEMP_SLOW
-  REXLOG_INFO("[slow] entry: disarm {} blur {} r3 {} r4 {}{}", *disarm, blur_code, r3, r4,
-              slow::IsMarker(*disarm, blur_code) ? " -> Slow Gun hit" : "");
   if (!slow::IsMarker(*disarm, blur_code)) return;
   *disarm = 0;
   base[sp + 87] = 0;
   if (r4 != 0) return;  // the victim is not this PC's player (players[0])
-  if (!slow::Start(blur_code, int32_t(r3))) {
-    REXLOG_INFO("[slow] Chronos hit, tier {}: already at {} stacks, nothing changes", blur_code,
-                slow::g_state.stacks);  // TEMP_SLOW
-    return;
-  }
-  REXLOG_INFO("[slow] Chronos hit, tier {}: {:.1f} s of slow, {} stacks{}{}", blur_code,
-              slow::g_state.left60 / 60.0f, slow::g_state.stacks,
-              slow::g_state.rewind_due ? ", rewind" : "", slow::g_state.age_due ? ", aged clip" : "");  // TEMP_SLOW
+  slow::Start(blur_code, int32_t(r3));  // false (ignored) at the most stacks
 }
 
@@ -2275,20 +2256,7 @@ uint32_t PdSlowChargeDrain(uint8_t* base, uint32_t hand, uint32_t loaded, uint32
     return loaded;
   const int32_t drain = slow::ChargeDrain(int32_t(loaded), int32_t(level));
-  // TEMP_SLOW
-  REXLOG_INFO("[slow] charge step {}: {} rounds loaded, takes {}", level, loaded, drain);
   return drain > 1 ? uint32_t(int32_t(loaded) - (drain - 1)) : loaded;
 }
 
-// TEMP_SLOW: one line per Slow Gun shot (beam_create_for_hand), for the fire rate and
-// the charge: the level frame, the right hand's rounds, charge and function.
-void PdSlowShotLog(const uint8_t* base, uint32_t player) {
-  const uint32_t hand = player + pd::custom::kPlayerHands;
-  float charge;
-  const uint32_t bits = GuestU32(base, hand + pd::slow::kHandCharge);
-  std::memcpy(&charge, &bits, 4);
-  REXLOG_INFO("[slow] shot: frame {} rounds {} charge {:.2f} function {}", GuestU32(base, kGVarsLevelFrames),
-              GuestU32(base, hand + pd::slow::kHandLoadedAmmo), charge, base[hand + 3]);
-}
-
 // The Slow Gun's colours, from its settings (every frame).
 REXCVAR_DEFINE_STRING(pd_slow_charge_tint, "purple", "PerfectDark",
@@ -2333,6 +2301,4 @@ REXCVAR_DEFINE_DOUBLE(pd_slow_poison_seconds, 8.0, "PerfectDark",
 REXCVAR_DEFINE_DOUBLE(pd_slow_poison_damage, 0.3, "PerfectDark",
                       "Slow Gun: the damage of each poison tick (full health is about 8; 0.3 x 8 ticks = 30%)");
-// TEMP_SLOW: set to a tier (1-3) to slow the local player as if hit (then it goes back to 0).
-REXCVAR_DEFINE_INT32(pd_slow_test, 0, "PerfectDark", "TEMP_SLOW: slow the local player as if hit by this tier");
 
 REXCVAR_DEFINE_STRING(pd_slow_player_tint, "green", "PerfectDark",
@@ -2416,14 +2382,4 @@ void PdSlowFrame(uint8_t* base) {
   slow::g_player_tint = pd::custom::ParseTint(REXCVAR_GET(pd_slow_player_tint));
   PdSlowTick(base);
-  // TEMP_SLOW: how many Slow Gun beams were drawn (beam_render's colour hook), once a second.
-  static uint32_t last_drawn = 0;
-  static auto last_time = std::chrono::steady_clock::now();
-  if (std::chrono::steady_clock::now() - last_time > std::chrono::seconds(1)) {
-    last_time = std::chrono::steady_clock::now();
-    if (slow::g_beams_drawn != last_drawn) {
-      REXLOG_INFO("[slow] tracer beams drawn: {} (+{})", slow::g_beams_drawn, slow::g_beams_drawn - last_drawn);
-      last_drawn = slow::g_beams_drawn;
-    }
-  }
   const uint32_t charge = pd::custom::ParseTint(REXCVAR_GET(pd_slow_charge_tint));
   if (charge != pd::custom::kNoTint) slow::g_charge_colour = (charge << 8) | 0x7F;  // the Mauler's own alpha
@@ -2433,48 +2389,4 @@ void PdSlowFrame(uint8_t* base) {
 }
 
-// The player-hit function sub_821274A0 where it reads the blur code (0x821278C4, r10),
-// TEMP_SLOW (log only): on the PC that receives a hit: r28 = the victim's chr, r21 = the attacker's prop,
-// r30 = its second argument. Returns the code the game goes on with (0 for a marker).
-uint32_t PdSlowHitReceive(uint8_t* base, uint32_t code, uint32_t victim_chr, uint32_t attacker_prop,
-                          uint32_t r25, uint32_t r26, uint32_t r30) {
-  namespace slow = pd::slow;
-  namespace xbow = pd::crossbow;
-  if (code == 0) return code;
-  const int victim = xbow::PlayerOfProp(base, GuestU32(base, victim_chr + 28));  // chr+28 = its prop
-  const int attacker = xbow::PlayerOfProp(base, attacker_prop);
-  // TEMP_SLOW
-  REXLOG_INFO("[slow] receive: code 0x{:02X} victim {} ({}{}) attacker {} ({}) r25 {} r26 {} r30 {}", code, victim,
-              xbow::PlayerName(base, victim), xbow::IsLocalPlayer(base, victim) ? ", local" : "", attacker,
-              xbow::PlayerName(base, attacker), r25, r26, r30);
-  return code;
-}
-
-// TEMP_SLOW: the local player's state once a second in a match (slowed or not): the
-// slow, the right hand's rounds, the view angle and the blur.
-void PdSlowStateLog(uint8_t* base, uint32_t player) {
-  namespace slow = pd::slow;
-  static uint32_t last_second = 0;
-  const uint32_t second = GuestU32(base, kGVarsLevelFrames) / 60;
-  if (second == last_second) return;
-  last_second = second;
-  const slow::State& st = slow::g_state;
-  const uint32_t hand = player + pd::custom::kPlayerHands;
-  const uint32_t prop = GuestU32(base, player + pd::player::kProp);
-  const uint32_t chr = prop ? GuestU32(base, prop + 4) : 0;
-  const int32_t blur = chr ? int16_t((base[chr + kChrBlur] << 8) | base[chr + kChrBlur + 1]) : -1;
-  REXLOG_INFO("[slow] state: {:.1f} s left, tier {}, attacker {}, {} (health {:.3f}), poison {:.1f} s, rounds {}, "
-              "reserve {}, theta {:.1f}, blur {}, breathing {:.2f}, sway {:.1f}/{:.1f}, stacks {}, boost {}/{}, clock hooks: "
-              "move {} gun {}/{}",
-              st.left60 / 60.0f, st.tier, st.attacker, GuestU32(base, player + kPlayerIsDead) ? "dead" : "alive",
-              slow::LoadF32(base, player + kPlayerHealth), st.poison_left60 / 60.0f,
-              GuestU32(base, hand + slow::kHandLoadedAmmo),
-              GuestU32(base, player + slow::kPlayerAmmoHeld + slow::kAmmoType * 4),  // Chronos's reserve
-              slow::LoadF32(base, player + pd::player::kTheta), blur,
-              slow::LoadF32(base, player + kPlayerBreathing), slow::g_sway.theta, slow::g_sway.verta, st.stacks,
-              GuestU32(base, player + pd::player::kBoostTime), base[player + pd::player::kBoostOn],
-              slow::g_move_scaled, slow::g_gun_scaled, slow::g_gun_calls);
-  slow::g_move_scaled = slow::g_gun_scaled = slow::g_gun_calls = 0;
-}
-
 // The local player's slow, once a frame (game thread, at the frame's start, where the
 // frame clock is the real one): its timer runs while the player is alive, the blur is
@@ -2502,11 +2414,4 @@ void PdSlowTick(uint8_t* base) {
     }
   }
-  // TEMP_SLOW: the test setting starts a slow as a hit would.
-  if (const int32_t test = REXCVAR_GET(pd_slow_test)) {
-    REXCVAR_SET(pd_slow_test, 0);
-    slow::Start(uint32_t(std::clamp(test, 1, 3)), -1);
-    REXLOG_INFO("[slow] test: slowed as by a tier {} hit", test);
-  }
-  PdSlowStateLog(base, player);  // TEMP_SLOW
   // Rewind's history: where this PC's player is, each frame it is alive (a new life
   // starts a new history, so a rewind never goes back across a death).
@@ -2576,5 +2481,4 @@ void PdSlowTick(uint8_t* base) {
     st = {};
     slow::g_sway = {};
-    REXLOG_INFO("[slow] the slow is over");  // TEMP_SLOW
   }
   slow::g_aim_factor = slow::Factor(slow::g_rules.aim);
@@ -2611,5 +2515,4 @@ void PdSlowPlayerTick(PPCContext& ctx, uint8_t* base) {
     call.r1.u64 = ctx.r1.u32 - 0x600;
     call.r3.u64 = uint32_t(slow::g_boost_due);
-    REXLOG_INFO("[slow] stolen time: {:.1f} s of combat boost", slow::g_boost_due / 60.0f);  // TEMP_SLOW
     slow::g_boost_due = 0;
     sub_82178668(call, base);  // bgun_add_boost
@@ -2621,5 +2524,4 @@ void PdSlowPlayerTick(PPCContext& ctx, uint8_t* base) {
       SetGuestU32(base, player + pd::custom::kPlayerHands + h * pd::custom::kHandSize + slow::kHandLoadedAmmo, 0);
     }
-    REXLOG_INFO("[slow] aged clip: the loaded rounds are gone");  // TEMP_SLOW
   }
   if (st.rewind_due) {
@@ -2627,8 +2529,7 @@ void PdSlowPlayerTick(PPCContext& ctx, uint8_t* base) {
     slow::Place p;
     if (slow::PlaceAgo(int(slow::g_rules.rewind * 60.0f), &p)) {
-      const bool moved = TestTeleport(ctx, base, player, {p.x, p.y, p.z}, p.theta, p.room);
+      TestTeleport(ctx, base, player, {p.x, p.y, p.z}, p.theta, p.room);
       base[player + 16] = 0;
       base[player + 17] = 3;  // u16 visionmode 3: a frame of static
-      REXLOG_INFO("[slow] rewind to {:.0f} {:.0f} {:.0f}: {}", p.x, p.y, p.z, moved ? "moved" : "NOT moved");  // TEMP_SLOW
       slow::g_history_count = 0;  // the history starts again from there
     }
@@ -2656,5 +2557,4 @@ void PdSlowPoison(PPCContext& ctx, uint8_t* base) {
   SetGuestU32(base, scratch + 16, uint32_t(slow::kWeaponSlow) << 24);  // gset {weapon, 0, 0, primary}
   for (; st.poison_due > 0; --st.poison_due) {
-    const float before = slow::LoadF32(base, player + kPlayerHealth);
     PPCContext call = ctx;
     call.r1.u64 = scratch - 0x200;
@@ -2667,8 +2567,4 @@ void PdSlowPoison(PPCContext& ctx, uint8_t* base) {
     sub_8212DD90(call, base);  // chr_damage_by_dizziness
     slow::g_poisoning = false;
-    // TEMP_SLOW
-    REXLOG_INFO("[slow] poison tick: damage {:.2f}, health {:.3f} -> {:.3f}, attacker {} (prop 0x{:08X})",
-                slow::g_rules.poison_damage, before, slow::LoadF32(base, player + kPlayerHealth), st.attacker,
-                attacker_prop);
   }
 }
@@ -2720,8 +2616,4 @@ void PdSlowShotHit(PPCContext& ctx, uint8_t* base) {
   const rico::Vec to = RicoLoadVec(base, hand + rico::kHandHitPos) + dir * 20.0f;
   const int victim = SlowFirstPlayer(base, from, to, shooter);
-  // TEMP_SLOW
-  REXLOG_INFO("[slow] shot hook: shooter {}, first player on the line {} ({})",
-              pd::crossbow::PlayerOfProp(base, GuestU32(base, shooter + pd::player::kProp)), victim,
-              pd::crossbow::PlayerName(base, victim));
   if (victim < 0) return;
   const uint32_t tier = slow::TierOfCharge(slow::LoadF32(base, hand + slow::kHandCharge));
@@ -2740,5 +2632,4 @@ void PdSlowMoveClock(uint8_t* base) {
   if (!player || GuestU32(base, kGVarsCurrentPlayer) != player) return;  // only this PC's player
   slow::ScaleClock(base, slow::Factor(slow::g_rules.move), &slow::g_move_clock);
-  ++slow::g_move_scaled;  // TEMP_SLOW
 }
 
@@ -2748,5 +2639,4 @@ void PdSlowGunClock(uint8_t* base) {
   namespace slow = pd::slow;
   slow::g_gun_clock_scaled = false;
-  ++slow::g_gun_calls;  // TEMP_SLOW
   if (!slow::Active()) return;
   const uint32_t player = GuestU32(base, pd::player::kPlayers);
@@ -2754,5 +2644,4 @@ void PdSlowGunClock(uint8_t* base) {
   slow::ScaleClock(base, slow::Factor(slow::g_rules.fire), &slow::g_gun_clock);
   slow::g_gun_clock_scaled = true;
-  ++slow::g_gun_scaled;  // TEMP_SLOW
 }
 void PdSlowGunClockDone(uint8_t* base) {
--- a/src/pd_slow.h
+++ b/src/pd_slow.h
@@ -232,5 +232,4 @@ inline std::map<uint32_t, float> g_beams;   // beam address -> the shot's charge
 inline bool g_filling = false;              // beam_create_for_hand is filling a Slow Gun shot's beams
 inline float g_fill_charge = 0.0f;
-inline uint32_t g_beams_drawn = 0;          // TEMP_SLOW: beams drawn in its colour
 
 // beam_create (each beam it fills): noted for this shot, or no longer a Slow Gun beam.
@@ -561,5 +560,4 @@ inline void RestoreClock(uint8_t* base, const ClockScaler& c) {
 inline ClockScaler g_move_clock, g_gun_clock;
 inline bool g_gun_clock_scaled = false;
-inline uint32_t g_move_scaled = 0, g_gun_scaled = 0, g_gun_calls = 0;  // TEMP_SLOW: hook counts
 
 // ---- Who is slowed, as each PC sees it --------------------------------------------------
--- a/src/perfect_dark_hooks.cpp
+++ b/src/perfect_dark_hooks.cpp
@@ -69,10 +69,7 @@ void PdSlowHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blu
 void PdSlowHitEntry(uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_t r3, uint32_t r4);
 uint32_t PdSlowChargeDrain(uint8_t* base, uint32_t hand, uint32_t loaded, uint32_t level);
-void PdSlowShotLog(const uint8_t* base, uint32_t player);  // TEMP_SLOW
 void PdSlowMoveClock(uint8_t* base);
 void PdSlowGunClock(uint8_t* base);
 void PdSlowGunClockDone(uint8_t* base);
-uint32_t PdSlowHitReceive(uint8_t* base, uint32_t code, uint32_t victim_chr, uint32_t attacker_prop, uint32_t r25,
-                          uint32_t r26, uint32_t r30);
 
 namespace {
@@ -729,5 +726,4 @@ void PdHookRicoHandBeams(PPCRegister& r25, PPCRegister& r28, PPCRegister& r30) {
     const uint32_t hand = r28.u32 + pd::custom::kPlayerHands + r30.u32 * pd::custom::kHandSize;
     slow::g_fill_charge = slow::LoadF32(base, hand + slow::kHandCharge);
-    PdSlowShotLog(base, r28.u32);  // TEMP_SLOW
     r25.u64 = slow::kBeamTextureWeapon;
   }
@@ -770,5 +766,4 @@ void PdHookRicoBeamColour(PPCRegister& r25, PPCRegister& r29, PPCRegister& f29)
     base[r25.u32 + 3] = 0xFF;
     f29.f64 = f29.f64 * width;
-    ++pd::slow::g_beams_drawn;  // TEMP_SLOW
     return;
   }
@@ -808,11 +803,4 @@ void PdHookSlowHitEntry(PPCRegister& r1, PPCRegister& r3, PPCRegister& r4, PPCRe
 }
 
-// The player-hit function sub_821274A0 after it loads the blur code (0x821278C4, r10;
-// r28 = the victim's chr, r21 = the attacker's prop): a marker is noted and becomes 0.
-void PdHookSlowHitReceive(PPCRegister& r10, PPCRegister& r21, PPCRegister& r25, PPCRegister& r26,
-                          PPCRegister& r28, PPCRegister& r30) {
-  r10.u64 = PdSlowHitReceive(HookBase(), r10.u32, r28.u32, r21.u32, r25.u32, r26.u32, r30.u32);
-}
-
 // bgun_tick_mauler_charge (sub_82175F98) where a charge step takes a round (`addi
 // r10,r10,-1` at 0x821760A4; r10 = the rounds loaded, r11 = the hand's loadedammo[0] =
#endif
