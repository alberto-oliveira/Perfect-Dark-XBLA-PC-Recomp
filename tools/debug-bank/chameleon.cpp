// Debug code of the Chameleon (branch chameleon, src/pd_chameleon.h). Not built; kept only
// so the code can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Chameleon: move the TEMP_CHAM debug code to the debug bank").
//
// What for:
// - pd_cham_debug (bool): turned on the [cham] debug log lines:
//     - once a second, every player as this PC sees it: weapon, visionmode, X-ray ranges
//       (player+36/+40), devicesactive, cloaked (chr+20 bit 0x20000000), cloakpause
//       (chr+730), cloak fade byte (chr+737), Stillness speed, isdead (+224), loaded rounds;
//       and the Sonar Pulse's markers (x, y, metres, behind);
//     - once a second, from the local player's tick (PdTestPlayerTick, it needs ctx for the
//       game calls): whether a wall stands between this player's eyes and each other
//       player's chest (the Carom LX's RicoFindWallVisible) and how far: this is how test R1
//       told a through-wall hit from a plain one;
//     - each Chameleon hit the shooter's PC sends (PdSlowHitSend), and each Chameleon
//       attack with its level frame (PdHookChamAttack: the fire rate);
//   plus (always on) a "[cham] through-wall hit on player N" line in PdChamShotHit.
// - pd_cham_debug_nocloak / pd_cham_debug_noxray (bool): no cloak / no X-ray view for
//   Chameleon holders, so the model scenario (cham-skin) could photograph the gun in first
//   and third person (PdHookChamCloak, PdHookChamXray).
// No hooks or toml entries were debug-only.
//
// The scenarios that used these (cham-r1, cham-r2, cham-r3, cham-skin) are in
// tools/debug-bank/chameleon-scenarios/.
//
// Below: the cleanup's diff of src/main.cpp and src/perfect_dark_hooks.cpp ('-' lines were
// removed, '+' lines replaced them).

#if 0
diff --git a/src/main.cpp b/src/main.cpp
index 761c9c4..a1f93f6 100644
--- a/src/main.cpp
+++ b/src/main.cpp
@@ -2216,15 +2216,10 @@ constexpr uint8_t kPropTypePlayer = 6;                       // prop->type (N64
 // the shot's gset (r22), `disarm` (r9) and `blur_code` (r10) what it sends, r3/r4 the
 // attacker's and the victim's player numbers. A Slow Gun hit is sent as disarm + its
 // tier (pd_slow.h); any other hit goes as the game made it.
-REXCVAR_DECLARE(bool, pd_cham_debug);  // TEMP_CHAM (defined with the Chameleon's settings)
 void PdSlowHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blur_code, uint32_t r3, uint32_t r4) {
   namespace slow = pd::slow;
   const uint8_t weapon = base[gset + slow::kGsetWeapon];
   if (weapon == pd::cham::kWeapon) pd::cham::g_shot_hit_player = true;  // the game's own test hit a player
-  // TEMP_CHAM: every Chameleon hit this PC's shots make (shooter's PC).
-  if (weapon == pd::cham::kWeapon && REXCVAR_GET(pd_cham_debug)) {
-    REXLOG_INFO("[cham] debug hit sent: args 0x{:08X} 0x{:08X}, function {}", r3, r4, base[gset + slow::kGsetFunction]);
-  }
   if (weapon != slow::kWeaponSlow) return;
   if (slow::g_poisoning) return;  // the poison's own damage: not a new hit
   const uint32_t function = base[gset + slow::kGsetFunction];
@@ -2671,7 +2666,6 @@ void PdChamShotHit(PPCContext& ctx, uint8_t* base) {
   call.r7.u64 = pl::PropOf(base, shooter);
   sub_8212DDE0(call, base);  // chr_damage_by_laser
   cham::g_shot_hit_player = true;
-  REXLOG_INFO("[cham] through-wall hit on player {}", victim);  // TEMP_CHAM
 }
 
 // The local player's move tick before its input step (0x820F4DB0): movement and stick aim
@@ -2720,12 +2714,6 @@ REXCVAR_DEFINE_INT32(pd_cham_sonar_rounds, 0, "PerfectDark", "Chameleon: the rou
 REXCVAR_DEFINE_DOUBLE(pd_cham_sonar_cooldown, 8.0, "PerfectDark", "Chameleon: seconds between Sonar Pulses");
 REXCVAR_DEFINE_BOOL(pd_cham_stillness, true, "PerfectDark", "Chameleon: a holder standing still is invisible");
 REXCVAR_DEFINE_BOOL(pd_cham_mutual, true, "PerfectDark", "Chameleon: holders see each other despite the cloak");
-// TEMP_CHAM: a once-a-second log of the Chameleon's state on this PC (development).
-REXCVAR_DEFINE_BOOL(pd_cham_debug, false, "PerfectDark", "TEMP_CHAM: log the Chameleon's state every second");
-REXCVAR_DEFINE_BOOL(pd_cham_debug_nocloak, false, "PerfectDark",
-                    "TEMP_CHAM: no cloak for Chameleon holders (to see its third-person model in tests)");
-REXCVAR_DEFINE_BOOL(pd_cham_debug_noxray, false, "PerfectDark",
-                    "TEMP_CHAM: no X-ray view for Chameleon holders (to see its first-person model in tests)");
 
 namespace {
 bool cham_hosting = false;
@@ -2781,66 +2769,8 @@ void PdChamRulesFrame() {
   cham::g_rules = host;
 }
 
-// TEMP_CHAM: what the Chameleon is doing on this PC, once a second.
-void PdChamDebugLog(const uint8_t* base) {
-  namespace cham = pd::cham;
-  namespace pl = pd::player;
-  static uint32_t last = 0;
-  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
-  if (frame >= last && frame - last < 60) return;
-  last = frame;
-  for (int n = 0; n < 8; ++n) {
-    const uint32_t player = pl::Player(base, n);
-    const uint32_t prop = player ? pl::PropOf(base, player) : 0;
-    const uint32_t chr = prop ? pl::LoadU32(base, prop + 4) : 0;
-    if (!chr) continue;
-    REXLOG_INFO("[cham] debug frame {} player {}: weapon 0x{:02X} vision {} xray {:.0f}/{:.0f} devices 0x{:X} "
-                "cloaked {} pause {} fade 0x{:02X} speed {:.2f} dead {} loaded {}", frame, n, base[player + pl::kWeapon],
-                (base[player + cham::kPlayerVisionMode] << 8) | base[player + cham::kPlayerVisionMode + 1],
-                pl::LoadF32(base, player + cham::kPlayerXrayPropDist), pl::LoadF32(base, player + cham::kPlayerXrayBgDist),
-                pl::LoadU32(base, player + cham::kPlayerDevices),
-                (pl::LoadU32(base, chr + cham::kChrHidden) & cham::kChrHiddenCloaked) ? 1 : 0,
-                pl::LoadS16(base, chr + cham::kChrCloakPause), base[chr + cham::kChrCloakFade], cham::g_motion[n].speed,
-                pl::LoadU32(base, player + cham::kPlayerIsDead), int32_t(pl::LoadU32(base, player + cham::kPlayerHandLoaded)));
-  }
-  if (cham::g_sonar_left60 > 0.0f) {
-    std::lock_guard<std::mutex> lock(cham::g_marker_mutex);
-    for (const cham::Marker& m : cham::g_markers) {
-      REXLOG_INFO("[cham] debug sonar marker x {:.2f} y {:.2f} {:.1f} m{}", m.x, m.y, m.metres, m.behind ? " behind" : "");
-    }
-  }
-}
 }  // namespace
 
-// TEMP_CHAM: once a second, from this PC's player's own tick (PdTestPlayerTick): is there a
-// wall between this player's eyes and each other player's chest (the Carom's wall finder,
-// the visible geometry), and how far. Tells a through-wall hit from a plain one.
-void PdChamDebugWalls(PPCContext& ctx, uint8_t* base) {
-  namespace pl = pd::player;
-  if (!REXCVAR_GET(pd_cham_debug)) return;
-  static uint32_t last = 0;
-  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
-  if (frame >= last && frame - last < 60) return;
-  last = frame;
-  const uint32_t me = pl::Player(base, 0);
-  const uint32_t my_prop = me ? pl::PropOf(base, me) : 0;
-  if (!my_prop) return;
-  const RicoScratch s(ctx);
-  const rico::Vec eye = RicoLoadVec(base, my_prop + pl::kPropPos);
-  for (int n = 1; n < 8; ++n) {
-    const uint32_t other = pl::Player(base, n);
-    const uint32_t prop = other ? pl::PropOf(base, other) : 0;
-    if (!prop) continue;
-    const rico::Vec chest = RicoLoadVec(base, prop + pl::kPropPos) + rico::Vec{0.0f, -20.0f, 0.0f};
-    rico::Vec at, normal;
-    int16_t room = -1;
-    const bool wall = RicoFindWallVisible(ctx, base, s, eye, chest, my_prop + pl::kPropRooms, &at, &normal, &room);
-    const rico::Vec d = chest - eye;
-    REXLOG_INFO("[cham] debug walls frame {}: player {} at {:.0f} units, {}", frame, n, rico::Length(d),
-                wall ? "a wall between" : "in plain sight");
-  }
-}
-
 // Once a frame (game thread): the rules, this PC's look settings, the shot's damage, how
 // each player moves (Stillness), the Sonar Pulse's clocks and markers, the HUD's numbers.
 void PdChamFrame(uint8_t* base) {
@@ -2873,7 +2803,6 @@ void PdChamFrame(uint8_t* base) {
   cham::g_hud_sonar = cham::g_sonar_left60 / 60.0f;
   cham::g_hud_cooldown = cham::g_sonar_cooldown60 / 60.0f;
   cham::g_hud_holding = cham::Holds(base, me) && pl::LoadU32(base, me + cham::kPlayerIsDead) == 0;
-  if (REXCVAR_GET(pd_cham_debug)) PdChamDebugLog(base);
 }
 
 // ---- Custom weapons (pd_custom_weapons.h) ----------------------------------------
@@ -3165,7 +3094,6 @@ void PdTestPlayerTick(PPCContext& ctx, uint8_t* base) {
   if (!player || pl::LoadU32(base, 0x82648BF8 + 1188) != player) return;  // not the local player's turn
   PdRicoTick(ctx, base);  // the Ricochet Laser's bounce beams (once a level frame)
   PdSlowPlayerTick(ctx, base);  // Chronos: stolen time, aged clip, rewind, poison
-  PdChamDebugWalls(ctx, base);  // TEMP_CHAM: walls between this player and the others
 
   if (pl::g_track_frames > 0) {
     const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
diff --git a/src/perfect_dark_hooks.cpp b/src/perfect_dark_hooks.cpp
index c90eec0..33e5bf9 100644
--- a/src/perfect_dark_hooks.cpp
+++ b/src/perfect_dark_hooks.cpp
@@ -12,7 +12,6 @@
 #include <cstdint>
 #include <cstring>
 
-#include <rex/cvar.h>
 #include <rex/system/kernel_state.h>
 #include <rex/system/thread_state.h>
 
@@ -874,10 +873,7 @@ bool PdHookChamSkipWalls(PPCRegister& r1) { return HookBase()[r1.u32 + 328] == p
 
 // bgun_tick_gameplay2 (sub_8217CD40) where the X-ray scanner is found off (0x8217CE50; r31 =
 // the player): a Chameleon holder takes the scanner's branch (0x8217CE00), the X-ray view.
-REXCVAR_DECLARE(bool, pd_cham_debug_noxray);  // TEMP_CHAM (main.cpp)
-bool PdHookChamXray(PPCRegister& r31) {
-  return pd::cham::Holds(HookBase(), r31.u32) && !REXCVAR_GET(pd_cham_debug_noxray);
-}
+bool PdHookChamXray(PPCRegister& r31) { return pd::cham::Holds(HookBase(), r31.u32); }
 
 // The gun renderer (sub_821761F8) skips the gun in X-ray mode (0x8217627C; r26 = the
 // player): a Chameleon holder's gun is drawn anyway (0x821762C0).
@@ -912,11 +908,10 @@ void PdHookChamXrayRange(PPCRegister& f1, PPCRegister& r29) {
 
 // bgun_tick_gameplay2 before its RCP120 cloak part (0x8217CF08; r31 = the player): a
 // Chameleon holder's cloak device is turned on, every frame.
-REXCVAR_DECLARE(bool, pd_cham_debug_nocloak);  // TEMP_CHAM (main.cpp)
 void PdHookChamCloak(PPCRegister& r31) {
   namespace cham = pd::cham;
   uint8_t* base = HookBase();
-  if (!cham::Holds(base, r31.u32) || REXCVAR_GET(pd_cham_debug_nocloak)) return;
+  if (!cham::Holds(base, r31.u32)) return;
   const uint32_t at = r31.u32 + cham::kPlayerDevices;
   pd::player::StoreU32(base, at, pd::player::LoadU32(base, at) | cham::kDeviceCloakRcp120);
 }
@@ -945,14 +940,9 @@ void PdHookChamReveal(PPCRegister& r11, PPCRegister& r31) {
 // hand_tick_attack (sub_821FC9D8) at its attack switch (0x821FCB00; r26 = the attack type,
 // r27 = the weapon, r31 = the hand): the Sonar Pulse (special number kSpecialSonar, which
 // the switch ignores) starts here.
-REXCVAR_DECLARE(bool, pd_cham_debug);  // TEMP_CHAM (main.cpp)
 void PdHookChamAttack(PPCRegister& r26, PPCRegister& r27, PPCRegister& r31) {
   namespace cham = pd::cham;
   uint8_t* base = HookBase();
-  // TEMP_CHAM: each Chameleon attack, with the level frame (the fire rate).
-  if (r27.u32 == cham::kWeapon && REXCVAR_GET(pd_cham_debug)) {
-    REXLOG_INFO("[cham] debug attack type {} at frame {}", r26.u32, pd::player::LoadU32(base, pd::player::kLevelFrames));
-  }
   if (r27.u32 == cham::kWeapon) cham::g_shot_hit_player = false;  // a new shot (through walls)
   if (r26.u32 != cham::kSpecialSonar || r27.u32 != cham::kWeapon) return;
   const uint32_t player = pd::player::LoadU32(base, cham::kGVarsCurrentPlayer);
#endif
