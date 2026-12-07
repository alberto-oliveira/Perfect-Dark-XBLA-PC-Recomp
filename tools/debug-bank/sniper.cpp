// Debug code of the custom sniper (branch sniper, src/pd_sniper.h, src/main.cpp,
// src/perfect_dark_hooks.cpp, perfect_dark_config.toml). Not built; kept only so the code
// can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Sniper: move the TEMP_SNIPE debug code to the debug bank").
//
// What for (all lines start "[snipe] TEMP" in the log):
// - chr_damage's entry (PdHookCustomPower): weapon, function, hit part, damage (the hit-part
//   research: 8 = head x4, 15 = torso x2, 7 = pelvis);
// - the local player's health (f32 player+228) and view fov (player+6256) when they change;
// - the shot sound's handle on the local (0x821799AC) and remote (0x821203B0) paths, and a
//   test pitch through sub_8224E368(handle, 16, pitch);
// - the zoom buttons' movedata flags (zoomoutfovpersec sp+240, zoominfovpersec sp+244);
// - the victim's hit replay at the shield check (0x821276EC): shield, damage, health amount,
//   marked; and the punch (push before/after, blur chr+728, flinch, flash);
// - obj_damage's glass check (0x82220CF0) and every glass_destroy (0x8220B388);
// - a cloaked sniper holder's cloak alpha (chr_get_cloak_alpha exit, chr+737 fade);
// - the IR lens's three draw spans per row (0x8215A748 / 0x8215A768 / 0x8215A7A4, around
//   sub_82155E80): how the lens multiplies the picture (Thermal's palette);
// - the heat trails' counts once a second (footprints, seen, dots, line tests, hidden);
// - the object and weapon props in the active (g_Vars+1376) and paused (+1400) lists with
//   their children, type, objtype, weapon, flags, gunfunc (obj+95), timer240 (obj+98)
//   (how mines, sentries, bolts and the thrown Dragon were told apart);
// - the heat sources' draws (which reach the object model draw, with or without Thermal).
// Test cvars:
// - pd_sniper_test_scoped: hold the local player in aim mode (player+296), hook
//   PdHookSnipeTestAim at 0x820F34A0 (bmove_process_input after the Horizon Scanner's
//   "always aiming", r27 = g_Vars);
// - pd_sniper_test_zoom: force gunzoomfovs[0] (player+5916);
// - pd_sniper_test_ir: keep the IR scanner (device 0x08) on;
// - pd_sniper_test_pitch: the sniper shot's pitch;
// - pd_sniper_test_func: force the sniper's function (its gunfuncs bit, FuncByte);
// - pd_sniper_test_shield: give the local player a shield (chr+0x180);
// - pd_sniper_test_trails / pd_sniper_test_props: the trail and prop logs above.
// Debug-only toml entries removed: PdHookSnipeTestLensSpan (0x8215A748, 0x8215A768,
// 0x8215A7A4), PdHookSnipeTestAim (0x820F34A0), PdHookSnipeTestGlassDestroy (0x8220B388).
//
// The scenarios that used these (snipe-probe, -r1, -zoom, -glass, -punch, -thermal, -camo,
// -bots, -skin, -trails, -heat, -crouch) are in tools/debug-bank/sniper-scenarios/. The
// Sniper Range map they and snipe-handson use moved to tools/maps/maps/range.py.
//
// Below: the cleanup's diff ('-' lines were removed, '+' lines replaced them).

diff --git a/perfect_dark_config.toml b/perfect_dark_config.toml
index e4e9998..e5bc6ec 100644
--- a/perfect_dark_config.toml
+++ b/perfect_dark_config.toml
@@ -1580,22 +1580,6 @@ address = 0x82176768
 name = "PdHookSnipeHandColour"
 registers = ["r28"]
 
-# TEMP_SNIPE: the lens's three draws per row (sub_82155E80).
-[[midasm_hook]]
-address = 0x8215A748
-name = "PdHookSnipeTestLensSpan"
-registers = ["r4", "r5", "r7", "r9", "r10", "r31"]
-
-[[midasm_hook]]
-address = 0x8215A768
-name = "PdHookSnipeTestLensSpan"
-registers = ["r4", "r5", "r7", "r9", "r10", "r31"]
-
-[[midasm_hook]]
-address = 0x8215A7A4
-name = "PdHookSnipeTestLensSpan"
-registers = ["r4", "r5", "r7", "r9", "r10", "r31"]
-
 # An object's model draw, sub_82219A70(prop, render data, xlu pass), which obj_render calls
 # after the vision modes' own colour changes and which calls itself for the prop's children
 # (a mine stuck to a crate) with the same render data: around its model_render call
@@ -1644,16 +1628,3 @@ address = 0x82220CF0
 name = "PdHookSnipeGlass"
 registers = ["r31", "r30", "r27"]
 
-# ---- TEMP_SNIPE: sniper probe P1 (src/main.cpp) ------------------------------------------
-# bmove_process_input sub_820F2988 after the Horizon Scanner's "always aiming"
-# (loc_820F34A0; r27 = g_Vars): a test switch holds the local player in aim mode.
-[[midasm_hook]]
-address = 0x820F34A0
-name = "PdHookSnipeTestAim"
-registers = ["r27"]
-
-# glass_destroy sub_8220B388's entry (r3 = the pane): a log of every pane that breaks.
-[[midasm_hook]]
-address = 0x8220B388
-name = "PdHookSnipeTestGlassDestroy"
-registers = ["r3"]
diff --git a/src/main.cpp b/src/main.cpp
index 9ee05a1..dbd24cc 100644
--- a/src/main.cpp
+++ b/src/main.cpp
@@ -5430,8 +5430,6 @@ uint32_t PdMapSky(PPCContext& ctx, uint8_t* base, uint32_t skybox) {
 // player: new footprints; with Thermal on, the line tests from the camera to the footprints
 // on the screen (every kTrailLosFrames frames, at most kMaxTests a pass), then the dots for
 // the UI thread.
-REXCVAR_DEFINE_BOOL(pd_sniper_test_trails, false, "PerfectDark", "TEMP_SNIPE: log the heat trails' counts");
-REXCVAR_DEFINE_BOOL(pd_sniper_test_props, false, "PerfectDark", "TEMP_SNIPE: log the object and weapon props");
 void PdSnipeTrailTick(PPCContext& ctx, uint8_t* base) {
   namespace sniper = pd::sniper;
   namespace pl = pd::player;
@@ -5444,8 +5442,7 @@ void PdSnipeTrailTick(PPCContext& ctx, uint8_t* base) {
   const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
   sniper::RecordTrails(base, r, frame, pl::PropOf(base, me));
   const bool thermal = sniper::g_thermal;
-  sniper::g_test_heat = REXCVAR_GET(pd_sniper_test_props);  // TEMP_SNIPE
-  int tested = 0, hidden = 0;
+  int tested = 0;
   static uint32_t last_los = 0;
   if (thermal && r.trail_los && (frame < last_los || frame - last_los >= sniper::kTrailLosFrames)) {
     last_los = frame;
@@ -5477,47 +5474,10 @@ void PdSnipeTrailTick(PPCContext& ctx, uint8_t* base) {
       call.r6.u64 = kSwapCdWalls;  // walls and doors (not glass, crates or players)
       sub_820E4E88(call, base);    // cd_test_los_oobok_findclosest_autoflags: 0 = it hit something
       *visible = call.r3.s32 != 0;
-      if (!*visible) ++hidden;
     };
     sniper::ForEachFootprint([&](sniper::Footprint& p) { test(p.pos, &p.visible); });
   }
-  const size_t dots = sniper::BuildTrailDots(base, r, frame, me, thermal);
-  // TEMP_SNIPE: the object and weapon props (not glass or crates) with their fields, every 0.5 s.
-  if (REXCVAR_GET(pd_sniper_test_props) && frame % 30 == 0) {
-    for (const uint32_t head : {pl::kGVars + 1376, pl::kGVars + 1400})  // active, paused
-    for (uint32_t prop = pl::LoadU32(base, head), n = 0; prop && n < 4000;
-         ++n, prop = pl::LoadU32(base, prop + 32)) {
-      const uint8_t type = base[prop];
-      const uint32_t obj = pl::LoadU32(base, prop + 4);
-      for (uint32_t c = pl::LoadU32(base, prop + 28), k = 0; c && k < 50; ++k, c = pl::LoadU32(base, c + 32)) {
-        const uint32_t cobj = pl::LoadU32(base, c + 4);
-        REXLOG_INFO("[snipe] TEMP child {:08X} of {:08X}: type {} objtype {} weapon {}", c, prop, base[c],
-                    cobj ? base[cobj + 3] : 0, cobj ? base[cobj + 92] : 0);
-      }
-      if ((type != 1 && type != 4) || !obj || base[obj + 3] == 47 || base[obj + 3] == 20) continue;  // not glass, crates
-      const pl::Vec p = pl::LoadVec(base, prop + pl::kPropPos);
-      REXLOG_INFO("[snipe] TEMP prop {:08X} (list +{}): type {} objtype {} weapon {} flags {:08X} flags2 {:08X} flags3 {:08X} "
-                  "hidden {:08X} gunfunc {} timer {} heat {} pos ({:.0f}, {:.0f}, {:.0f})",
-                  prop, head - pl::kGVars, type, base[obj + 3], base[obj + 92], pl::LoadU32(base, obj + 8), pl::LoadU32(base, obj + 12),
-                  pl::LoadU32(base, obj + 16), pl::LoadU32(base, obj + 64), base[obj + 95], pl::LoadS16(base, obj + 98),
-                  sniper::IsHeatSource(base, prop), p.x, p.y, p.z);
-    }
-  }
-  // TEMP_SNIPE: the trails' counts once a second.
-  static int tested_s = 0, hidden_s = 0;
-  tested_s += tested;
-  hidden_s += hidden;
-  if (REXCVAR_GET(pd_sniper_test_trails) && frame % 60 == 0) {
-    size_t prints = 0, visible = 0;
-    sniper::ForEachFootprint([&](const sniper::Footprint& p) {
-      ++prints;
-      if (p.visible) ++visible;
-    });
-    REXLOG_INFO("[snipe] TEMP trails: thermal {} fov {:.1f}; {} footprints ({} last seen), {} dots drawn; last "
-                "second {} line tests, {} hidden",
-                thermal, sniper::ViewFovY(base, me), prints, visible, dots, tested_s, hidden_s);
-    tested_s = hidden_s = 0;
-  }
+  sniper::BuildTrailDots(base, r, frame, me, thermal);
 }
 
 void PdTestPlayerTick(PPCContext& ctx, uint8_t* base) {
@@ -5798,10 +5758,6 @@ bool PdSnipeZoom(uint8_t* base, uint32_t sp, uint32_t gvars) {
   if (!sniper::Holds(base, player)) return false;
   const bool zoom_out = pl::LoadF32(base, sp + 240) > 0.0f;  // movedata zoomoutfovpersec
   const bool zoom_in = pl::LoadF32(base, sp + 244) > 0.0f;   // movedata zoominfovpersec
-  // TEMP_SNIPE: which buttons zoom.
-  if (zoom_in || zoom_out) {
-    REXLOG_INFO("[snipe] TEMP zoom buttons: in {} out {} (pad word {:08X})", zoom_in, zoom_out, pl::LoadU32(base, sp + 84));
-  }
   if (sniper::StepZoom(zoom_in, zoom_out)) {
     REXLOG_INFO("[sniper] zoom level {} ({}x)", sniper::g_zoom.level + 1, sniper::g_rules.zoom[sniper::g_zoom.level]);
     pl::StoreF32(base, player + sniper::kPlayerZoomFov, sniper::ZoomFov(sniper::g_rules, sniper::g_zoom.level));
@@ -5841,21 +5797,11 @@ bool PdSnipeHitEntry(const uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_
 bool PdSnipePierceShield(uint8_t* base, uint32_t sp, uint32_t chr, double damage, double health_amount) {
   namespace sniper = pd::sniper;
   namespace pl = pd::player;
-  // TEMP_SNIPE: what the hit brings.
-  REXLOG_INFO("[snipe] TEMP hit replay: chr {:08X} shield {:.3f} damage {:.3f} health amount {:.3f} marked {}", chr,
-              pl::LoadF32(base, chr + 0x180), damage, health_amount, sniper::g_marked.on);
   if (sniper::g_marked.on) {
     const uint32_t player = pl::Player(base, 0);
-    // TEMP_SNIPE: the push before and after, and the blur.
-    const float px = pl::LoadF32(base, player + sniper::kPlayerPushX), pz = pl::LoadF32(base, player + sniper::kPlayerPushZ);
     const sniper::Flinch f =
         sniper::Punch(base, sniper::g_rules, player, chr, sp, pl::LoadU32(base, pl::kLevelFrames));
     PerfectDarkApp::AddLookTurn(f.theta, f.verta);
-    REXLOG_INFO("[snipe] TEMP punch: hit push ({:.2f}, {:.2f}) x{:.3f}; player push ({:.2f}, {:.2f}) -> ({:.2f}, {:.2f}); "
-                "blur {}; flinch ({:.1f}, {:.1f}); flash {} ms",
-                pl::LoadF32(base, sp + 88), pl::LoadF32(base, sp + 96), pl::LoadF32(base, sniper::kPushScale), px, pz,
-                pl::LoadF32(base, player + sniper::kPlayerPushX), pl::LoadF32(base, player + sniper::kPlayerPushZ),
-                pl::LoadS16(base, chr + sniper::kChrBlur), f.theta, f.verta, sniper::g_flash_ms.load());
   }
   const bool pierce = sniper::PierceShield(health_amount);
   if (pierce) REXLOG_INFO("[sniper] head shot: past the shield");
@@ -5878,18 +5824,10 @@ void PdSnipeGlass(uint8_t* base, uint32_t obj, uint32_t weapon, uint32_t playern
   const int16_t damage = pl::LoadS16(base, obj + 76);
   const int16_t most = pl::LoadS16(base, obj + 78);
   const uint32_t player = playernum < 8 ? pl::Player(base, int(playernum)) : 0;
-  // TEMP_SNIPE: what reaches the glass check.
-  REXLOG_INFO("[snipe] TEMP glass hit: obj {:08X} type {} damage {}/{} weapon {:X} player {} (holds sniper {})", obj,
-              base[obj + 3], damage, most, weapon, int32_t(playernum), pd::sniper::Holds(base, player));
   if (!pd::sniper::BreaksGlass(weapon, pd::sniper::Holds(base, player))) return;
   if (damage < most) pl::StoreS16(base, obj + 76, most);
 }
 
-// TEMP_SNIPE: every pane that breaks.
-void PdSnipeTestGlassDestroy(const uint8_t* base, uint32_t obj) {
-  REXLOG_INFO("[snipe] TEMP glass_destroy obj {:08X} type {}", obj, base[obj + 3]);
-}
-
 // chr_damage's entry, before the power setting: a sniper shot's damage for the part it hit
 // (pd_sniper.h Damage); a killing head shot also clears `*damage_shield` (r9).
 double PdSnipeDamage(const uint8_t* base, uint32_t gset, uint32_t hitpart, uint32_t* damage_shield, double damage) {
@@ -5919,113 +5857,6 @@ void PdSnipeShotSound(PPCContext& ctx, uint8_t* base, uint32_t gset, uint32_t ha
   sub_8224E368(call, base);
 }
 
-// ---- TEMP_SNIPE: sniper probe P1 (docs/research/custom-weapons.md "Sniper") -----------
-// Test switches for the custom sniper's research, all off by default:
-//   pd_sniper_test_scoped: the local player is held in aim mode (player+296), as a
-//     script cannot hold the aim button while doing anything else;
-//   pd_sniper_test_zoom: the sniper's zoom fov (player+5916, gunzoomfovs[0]) is set to
-//     this every frame (0 = off);
-//   pd_sniper_test_ir: the IR scanner device (0x08 in player+196) is kept on;
-//   pd_sniper_test_pitch: the sniper's shot sound is played at this pitch (0 = off);
-//   pd_sniper_test_func: the sniper's function choice (its gunfuncs bit, pd_sniper.h
-//     "Thermal") is set to this every frame (-1 = off), as a script cannot be sure of
-//     the function-change input.
-REXCVAR_DEFINE_BOOL(pd_sniper_test_scoped, false, "PerfectDark", "TEMP_SNIPE: hold the local player in aim mode");
-REXCVAR_DEFINE_DOUBLE(pd_sniper_test_zoom, 0.0, "PerfectDark", "TEMP_SNIPE: force the sniper's zoom fov (0 = off)");
-REXCVAR_DEFINE_BOOL(pd_sniper_test_ir, false, "PerfectDark", "TEMP_SNIPE: keep the IR scanner on");
-REXCVAR_DEFINE_DOUBLE(pd_sniper_test_pitch, 0.0, "PerfectDark", "TEMP_SNIPE: the sniper shot's pitch (0 = off)");
-REXCVAR_DEFINE_INT32(pd_sniper_test_func, -1, "PerfectDark", "TEMP_SNIPE: force the sniper's function (-1 = off)");
-REXCVAR_DEFINE_DOUBLE(pd_sniper_test_shield, 0.0, "PerfectDark",
-                      "TEMP_SNIPE: give the local player this shield (chr+0x180) each time the value changes");
-
-namespace snipe_probe {
-constexpr uint32_t kAimMode = 296;       // player: insightaimmode
-constexpr uint32_t kDevices = 196;       // player: devicesactive
-constexpr uint32_t kHealth = 228;        // player: f32 bondhealth
-constexpr uint32_t kZoomFovs = 5916;     // player: f32 gunzoomfovs[3] (0 = the sniper)
-constexpr uint32_t kZoomInFovY = 6256;   // player: f32 zoominfovy (the view's fov)
-constexpr uint32_t kChrShield = 0x180;  // chr: f32 cshield
-float last_health = -1.0f;
-float last_fov = -1.0f;
-double shield_given = 0.0;
-}  // namespace snipe_probe
-
-// The input step, after the Horizon Scanner's "always aiming" (0x820F34A0; r27 = g_Vars):
-// the local player is held in aim mode.
-void PdSnipeTestAim(uint8_t* base, uint32_t gvars) {
-  namespace pl = pd::player;
-  if (!REXCVAR_GET(pd_sniper_test_scoped)) return;
-  const uint32_t player = pl::LoadU32(base, gvars + 1188);  // the current player
-  if (player && player == pl::Player(base, 0)) pl::StoreU32(base, player + snipe_probe::kAimMode, 1);
-}
-
-// chr_damage's entry: what hit whom (weapon, function, hit part, damage).
-void PdSnipeLogDamage(const uint8_t* base, uint32_t chr, uint32_t gset, uint32_t hitpart, double damage) {
-  if (!gset) return;
-  REXLOG_INFO("[snipe] TEMP chr_damage: chr {:08X} weapon {} func {} hitpart {} damage {:.3f}", chr, base[gset],
-              base[gset + 3], int32_t(hitpart), damage);
-}
-
-// The shot sound just played (r3 = its handle, `gset` = the gun's gset), at the local
-// shot's sound (0x821799AC) or a remote player's (0x821203B0): logged, and pitched.
-void PdSnipeProbeSound(PPCContext& ctx, uint8_t* base, uint32_t gset, uint32_t handle, bool remote) {
-  if (!gset || base[gset] != 21) return;
-  const double pitch = REXCVAR_GET(pd_sniper_test_pitch);
-  REXLOG_INFO("[snipe] TEMP shot sound: {} handle {:08X} pitch {:.2f}", remote ? "remote" : "local", handle, pitch);
-  if (!handle || pitch <= 0.0) return;
-  // The game pitches the Mauler's charged shot the same way: sub_8224E368(handle, 16, pitch).
-  const float f = float(pitch);
-  uint32_t bits;
-  std::memcpy(&bits, &f, 4);
-  PPCContext call = ctx;
-  call.r3.u64 = handle;
-  call.r4.u64 = 16;
-  call.r5.u64 = bits;
-  sub_8224E368(call, base);
-}
-
-// Once a frame: the test switches, and a log of the local player's health and view fov.
-void PdSnipeProbeFrame(uint8_t* base) {
-  namespace pl = pd::player;
-  const uint32_t me = pl::Player(base, 0);
-  if (!me || pl::LoadU32(base, pd::cham::kGVarsMpRunning) == 0) {
-    snipe_probe::last_health = snipe_probe::last_fov = -1.0f;
-    return;
-  }
-  const double zoom = REXCVAR_GET(pd_sniper_test_zoom);
-  if (zoom > 0.0) pl::StoreF32(base, me + snipe_probe::kZoomFovs, float(zoom));
-  const int32_t func = REXCVAR_GET(pd_sniper_test_func);
-  if (func == 0 || func == 1) {
-    uint8_t bit;
-    const uint32_t at = pd::sniper::FuncByte(0, &bit);
-    base[at] = func ? uint8_t(base[at] | bit) : uint8_t(base[at] & ~bit);
-  }
-  if (REXCVAR_GET(pd_sniper_test_ir)) {
-    pl::StoreU32(base, me + snipe_probe::kDevices, pl::LoadU32(base, me + snipe_probe::kDevices) | 0x08);
-  }
-  const double shield = REXCVAR_GET(pd_sniper_test_shield);
-  if (shield != snipe_probe::shield_given) {
-    snipe_probe::shield_given = shield;
-    const uint32_t chr = pl::LoadU32(base, pl::PropOf(base, me) + 4);  // prop->chr
-    if (chr) pl::StoreF32(base, chr + snipe_probe::kChrShield, float(shield));
-    REXLOG_INFO("[snipe] TEMP shield set to {:.2f}", shield);
-  }
-  const float health = pl::LoadF32(base, me + snipe_probe::kHealth);
-  if (health != snipe_probe::last_health) {
-    const uint32_t chr = pl::LoadU32(base, pl::PropOf(base, me) + 4);
-    REXLOG_INFO("[snipe] TEMP health {:.3f} -> {:.3f} (shield {:.2f})", snipe_probe::last_health, health,
-                chr ? pl::LoadF32(base, chr + snipe_probe::kChrShield) : -1.0f);
-    snipe_probe::last_health = health;
-  }
-  const float fov = pl::LoadF32(base, me + snipe_probe::kZoomInFovY);
-  if (std::fabs(fov - snipe_probe::last_fov) > 0.05f) {
-    REXLOG_INFO("[snipe] TEMP view fov {:.2f} (aim {}, gunzoomfovs[0] {:.2f}, devices {:08X})", fov,
-                pl::LoadU32(base, me + snipe_probe::kAimMode), pl::LoadF32(base, me + snipe_probe::kZoomFovs),
-                pl::LoadU32(base, me + snipe_probe::kDevices));
-    snipe_probe::last_fov = fov;
-  }
-}
-// ---- end of TEMP_SNIPE ---------------------------------------------------------------------
 
 
 void PdNoteGameFrame(uint8_t* base) {
@@ -6036,7 +5867,6 @@ void PdNoteGameFrame(uint8_t* base) {
   PdChamFrame(base);
   PdSwapFrame(base);
   PdSnipeFrame(base);
-  PdSnipeProbeFrame(base);  // TEMP_SNIPE
   PdTuningFrame(base);
   PdFileOverrideNetFrame();
   PdCustomMapsNetFrame();
diff --git a/src/pd_sniper.h b/src/pd_sniper.h
index 758e7c1..1e2e9f0 100644
--- a/src/pd_sniper.h
+++ b/src/pd_sniper.h
@@ -807,15 +807,7 @@ inline bool IsHeatSource(const uint8_t* base, uint32_t prop, bool attached = fal
 
 // For the object colour hooks: true when this PC's player looks through Thermal and the
 // rules let `prop` glow; its colour is then kHeatRgb at full strength.
-inline bool g_test_heat = false;  // TEMP_SNIPE: log the heat sources' draws (pd_sniper_test_props)
 inline bool ShowsHeat(const uint8_t* base, uint32_t prop, bool attached) {
-  if (g_test_heat && IsHeatSource(base, prop, attached)) {  // TEMP_SNIPE: now and then
-    static uint32_t n = 0;
-    if (++n % 61 == 1) {  // 61: not a multiple of the draws in a frame, so every source shows up
-      REXLOG_INFO("[snipe] TEMP heat draw: prop {:08X} weapon {} attached {} thermal {} rule {}", prop,
-                  base[pl::LoadU32(base, prop + 4) + kObjWeaponNum], attached, g_thermal, g_rules.heat_sources);
-    }
-  }
   return g_thermal && g_rules.heat_sources && IsHeatSource(base, prop, attached);
 }
 
diff --git a/src/perfect_dark_hooks.cpp b/src/perfect_dark_hooks.cpp
index 7049c86..3ab8991 100644
--- a/src/perfect_dark_hooks.cpp
+++ b/src/perfect_dark_hooks.cpp
@@ -74,16 +74,12 @@ void PdRicoShot(PPCContext& ctx, uint8_t* base);
 uint32_t PdRicoRenderBeams(PPCContext& ctx, uint8_t* base, uint32_t gdl);
 double PdRicoStreamRange(const uint8_t* base, double range);
 double PdCustomPower(const uint8_t* base, uint32_t gset, double damage);
-void PdSnipeTestAim(uint8_t* base, uint32_t gvars);  // TEMP_SNIPE
-void PdSnipeLogDamage(const uint8_t* base, uint32_t chr, uint32_t gset, uint32_t hitpart, double damage);  // TEMP_SNIPE
-void PdSnipeProbeSound(PPCContext& ctx, uint8_t* base, uint32_t gset, uint32_t handle, bool remote);  // TEMP_SNIPE
 double PdSnipeDamage(const uint8_t* base, uint32_t gset, uint32_t hitpart, uint32_t* damage_shield, double damage);
 double PdSnipeShotSpread(const uint8_t* base, uint32_t player, double spread);
 bool PdSnipePierceShield(uint8_t* base, uint32_t sp, uint32_t chr, double damage, double health_amount);
 bool PdSnipeZoom(uint8_t* base, uint32_t sp, uint32_t gvars);
 void PdSnipeGlass(uint8_t* base, uint32_t obj, uint32_t weapon, uint32_t playernum);
 double PdSnipeCamoDamage(const uint8_t* base, uint32_t chr, double damage);
-void PdSnipeTestGlassDestroy(const uint8_t* base, uint32_t obj);
 void PdSnipeShotSound(PPCContext& ctx, uint8_t* base, uint32_t gset, uint32_t handle);
 void PdSlowHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blur_code, uint32_t r3, uint32_t r4);
 void PdSlowHitEntry(uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_t r3, uint32_t r4);
@@ -862,7 +858,6 @@ void PdHookRicoRenderBeams(PPCRegister& r3) { r3.u64 = PdRicoRenderBeams(HookCon
 // shield takes it first", cleared for a killing head shot: main.cpp PdSnipeDamage).
 void PdHookCustomPower(PPCRegister& r3, PPCRegister& r6, PPCRegister& r7, PPCRegister& r8, PPCRegister& r9,
                        PPCRegister& f1) {
-  PdSnipeLogDamage(HookBase(), r3.u32, r6.u32, r8.u32, f1.f64);  // TEMP_SNIPE
   uint32_t damage_shield = r9.u32;
   f1.f64 = PdSnipeDamage(HookBase(), r6.u32, r8.u32, &damage_shield, f1.f64);
   r9.u64 = damage_shield;
@@ -1060,12 +1055,6 @@ void PdHookChamCloakAlpha(PPCRegister& r3) {
   uint8_t* base = HookBase();
   int32_t alpha = pd::cham::CloakAlpha(base, cham_alpha_chr, int32_t(r3.u32));
   alpha = pd::sniper::CamoAlpha(base, pd::sniper::g_rules, cham_alpha_chr, alpha);  // the sniper's camo
-  // TEMP_SNIPE: now and then, a cloaked sniper holder's alpha.
-  static uint32_t calls = 0;
-  if (pd::sniper::Cloaked(base, cham_alpha_chr) && (++calls % 240) == 0) {
-    REXLOG_INFO("[snipe] TEMP camo alpha: chr {:08X} game {} -> {} (fade {:02X})", cham_alpha_chr, int32_t(r3.u32), alpha,
-                base[cham_alpha_chr + pd::sniper::kChrCloakFade]);
-  }
   r3.u64 = uint32_t(alpha);
 }
 
@@ -1118,19 +1107,6 @@ void PdHookSnipeHandColour(PPCRegister& r28) {
   }
 }
 
-// The IR lens draw sub_8215A388 at its two colour calls (0x8215A6CC and 0x8215A778, r4 =
-// the RGBA colour it multiplies the rows of the picture by): under Thermal the lens lets
-// green and blue through (pd_sniper.h LensColour): a heat palette with orange bodies.
-// TEMP_SNIPE: the lens's draw calls (sub_82155E80): their spans, a few rows a second.
-void PdHookSnipeTestLensSpan(PPCRegister& r4, PPCRegister& r5, PPCRegister& r7, PPCRegister& r9,
-                             PPCRegister& r10, PPCRegister& r31) {
-  if (!pd::sniper::g_thermal) return;
-  static int n = 0;
-  if (++n % 4000 > 6) return;
-  REXLOG_INFO("[snipe] TEMP lens span: r4 {} r5 {} r7 {} r9 {} r10 {} (row {})", r4.s32, r5.s32, r7.s32, r9.s32, r10.s32,
-              r31.s32);
-}
-
 // An object's model draw sub_82219A70 around its model_render call (0x82219E0C; r25 = the
 // prop, r27 = the render data, its colour at +0x38 as RGBA): a heat source seen through
 // Thermal gets the bodies' solid heat orange over its whole model, as chr_render's IR path
@@ -1154,6 +1130,9 @@ void PdHookSnipeObjectHeatAfter(PPCRegister& r27) {
   pd::player::StoreU32(HookBase(), r27.u32 + 0x38, heat_colour_saved);
 }
 
+// The IR lens draw sub_8215A388 at its two colour calls (0x8215A6CC and 0x8215A778, r4 =
+// the RGBA colour it multiplies the rows of the picture by): under Thermal the lens lets
+// green and blue through (pd_sniper.h LensColour): a heat palette with orange bodies.
 void PdHookSnipeLensColour(PPCRegister& r4) {
   if (pd::sniper::g_thermal) r4.u64 = pd::sniper::LensColour(r4.u32);
 }
@@ -1165,23 +1144,12 @@ void PdHookSnipeBotInterval(PPCRegister& r3, PPCRegister& r30) {
   r3.u64 = uint32_t(pd::sniper::BotShotInterval(HookBase(), int32_t(r3.u32)));
 }
 
-// TEMP_SNIPE: glass_destroy's entry (r3 = the pane).
-void PdHookSnipeTestGlassDestroy(PPCRegister& r3) { PdSnipeTestGlassDestroy(HookBase(), r3.u32); }
-
-// ---- TEMP_SNIPE: sniper probe P1 (main.cpp) ---------------------------------------------
-
-// The input step after the Horizon Scanner's "always aiming" (0x820F34A0; r27 = g_Vars).
-void PdHookSnipeTestAim(PPCRegister& r27) { PdSnipeTestAim(HookBase(), r27.u32); }
-
-
 // Just after a shot's sound started (r3 = its handle, r31 = the gset): the local player's
 // shot (sub_82179620, 0x821799AC) and another player's (sub_82120120, 0x821203B0).
 void PdHookSnipeShotSound(PPCRegister& r3, PPCRegister& r31) {
-  PdSnipeProbeSound(HookContext(), HookBase(), r31.u32, r3.u32, false);  // TEMP_SNIPE
   PdSnipeShotSound(HookContext(), HookBase(), r31.u32, r3.u32);
 }
 void PdHookSnipeRemoteShotSound(PPCRegister& r3, PPCRegister& r31) {
-  PdSnipeProbeSound(HookContext(), HookBase(), r31.u32, r3.u32, true);  // TEMP_SNIPE
   PdSnipeShotSound(HookContext(), HookBase(), r31.u32, r3.u32);
 }
 
