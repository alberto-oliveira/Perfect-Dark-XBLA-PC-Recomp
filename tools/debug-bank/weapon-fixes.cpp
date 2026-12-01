// Debug code of the weapon fixes after the friends' playtest (branch weapon-fixes). Not
// built; kept only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Weapon fixes: move the TEMP_FIX/TEMP_CHAM_DMG/TEMP_TUNE debug code to the debug bank").
//
// What for:
// - TEMP_FIX (main.cpp): "Carom shot ended on a player: no bounce"; the Carom Stream's
//   first segment against pd_rico_stream_range (every 20th Stream shot); Chronos hits
//   sent (tier, victim, haste) and taken (tier, slowed or not, time, stacks); the
//   Chronos shield before/after chr_set_shield; PdFixChronosLog: once a second while
//   slowed or hasted (time, stacks, haste, clock and aim factors, the global slow-motion
//   flag g_Vars+1684, dead, shield), each change of Chronos's rounds (fire rate, charge
//   drain) and each death/respawn. Scenarios fix-carom, fix-chronos, fix-chronos-death.
// - TEMP_CHAM_DMG (main.cpp, perfect_dark_hooks.cpp): why "a Chameleon holder dies to one
//   shot" (not reproduced). PdTempChamDamageEntry logged chr_damage's entry for a player's
//   chr from the power hook PdHookCustomPower (0x82128200), which then took
//   registers = ["r3", "r6", "r7", "r8", "r9", "f1"] (r3 chr, r7 attacker prop, r8
//   hitpart, r9 damageshield; now only r6 and f1). PdTempChamDamageFrame logged this PC's
//   own health/shield/weapon on change and a custom weapon's rounds per shot. The hit
//   send (0x8212A598) and hit entry (0x821274A0) hooks logged the message's arguments
//   (attacker, victim, f1, f2 = the health loss, r5-r9). Scenarios cham-dmg, cham-dmg2,
//   cham-dmg3.
// - TEMP_TUNE (main.cpp): each Carom shot's function; the timings and clips written by
//   pd_weapon_tuning.h whenever the host settings change. Scenario tuning.
//
// The scenarios are in tools/debug-bank/weapon-fixes-scenarios/.
//
// Below: the cleanup's diff of src/main.cpp, src/perfect_dark_hooks.cpp and
// perfect_dark_config.toml ('-' lines were removed, '+' lines replaced them).

#if 0
diff --git a/perfect_dark_config.toml b/perfect_dark_config.toml
index 83aaf17..f0e37d1 100644
--- a/perfect_dark_config.toml
+++ b/perfect_dark_config.toml
@@ -1019,11 +1019,11 @@ name = "PdHookRicoStreamRange"
 registers = ["f27"]
 
 # chr_damage sub_82128200's entry (r3 chr, f1 damage, r6 gset): a custom weapon's hit is
-# scaled by its power (pd_weapon_tuning.h). Also the TEMP_CHAM_DMG log.
+# scaled by its power (pd_weapon_tuning.h).
 [[midasm_hook]]
 address = 0x82128200
 name = "PdHookCustomPower"
-registers = ["r3", "r6", "r7", "r8", "r9", "f1"]
+registers = ["r6", "f1"]
 
 # ---- The Slow Gun (src/pd_slow.h) -------------------------------------------------------
 # chr_damage sub_82128200 just before it sends a player hit (`bl sub_822ABD68`; r10 =
diff --git a/src/main.cpp b/src/main.cpp
index 4be3abd..266c537 100644
--- a/src/main.cpp
+++ b/src/main.cpp
@@ -1940,7 +1940,6 @@ void PdRicoShot(PPCContext& ctx, uint8_t* base) {
   const uint8_t function = base[hand + 3];  // the hand's gset: +3 = the function (1 = the Stream)
   const bool stream = function == 1;
   if (int8_t(base[player + rico::kPlayerWeapon]) != int8_t(rico::kWeaponRicochet)) return;
-  if (player == pl::Player(base, 0)) REXLOG_INFO("[TEMP_TUNE] Carom shot (function {})", function);  // TEMP_TUNE
   if (ctx.r3.u32 != 0) return;  // it hit a prop: no bounce
   const rico::Vec pos = RicoLoadVec(base, ctx.r1.u32 + 144);
   rico::Vec dir = RicoLoadVec(base, ctx.r1.u32 + 112);
@@ -1953,18 +1952,7 @@ void PdRicoShot(PPCContext& ctx, uint8_t* base) {
   // behind the victim and hit it again (x1.5: 2.5 times a pulse's damage; test
   // cham-dmg3). The body capsule test (as Chronos's tint) along the game's segment, a
   // little past where it ended, finds the player it ended on (not the shooter).
-  if (SlowFirstPlayer(base, pos, hitpos + dir * 20.0f, player) >= 0) {
-    REXLOG_INFO("[TEMP_FIX] Carom shot ended on a player: no bounce");  // TEMP_FIX
-    return;
-  }
-  // TEMP_FIX: the Stream's reach (the game's own segment), every 20th Stream shot.
-  if (stream) {
-    static int temp_fix_stream_shots = 0;
-    if (temp_fix_stream_shots++ % 20 == 0) {
-      REXLOG_INFO("[TEMP_FIX] Carom Stream: first segment {:.0f} units (range {:.0f})", rico::Length(hitpos - pos),
-                  rico::g_stream_range);
-    }
-  }
+  if (SlowFirstPlayer(base, pos, hitpos + dir * 20.0f, player) >= 0) return;
   const std::vector<rico::Segment> path =
       RicoBounces(ctx, base, pl::PropOf(base, player), pos, dir, hitpos, stream, rico::g_bounces, stream);
   RicoDrawBounces(ctx, base, player, pos, path, stream, function);
@@ -2309,8 +2297,6 @@ void PdSlowHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blu
   // shield for a fully charged one.
   slow::g_haste60 += float(slow::StolenTime60(slow::g_rules, *blur_code));
   if (*blur_code >= slow::kTierFull && slow::g_rules.shield > 0.0f) slow::g_shield_due = true;
-  REXLOG_INFO("[TEMP_FIX] chronos hit sent: tier {}, victim {}, haste now {:.1f} s", *blur_code, r4,
-              slow::g_haste60 / 60.0f);
   // The cure: a slowed shooter is freed of everything.
   slow::Cure();
 }
@@ -2327,9 +2313,7 @@ void PdSlowHitEntry(uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_t r3, u
   *disarm = 0;
   base[sp + 87] = 0;
   if (r4 != 0) return;  // the victim is not this PC's player (players[0])
-  const bool started = slow::Start(blur_code, int32_t(r3));  // false (ignored) at the most stacks
-  REXLOG_INFO("[TEMP_FIX] chronos hit taken: tier {}, {} ({:.1f} s, x{})", blur_code, started ? "slowed" : "no change",
-              slow::g_state.left60 / 60.0f, slow::g_state.stacks);
+  slow::Start(blur_code, int32_t(r3));  // ignored at the most stacks
 }
 
 // bgun_tick_mauler_charge where a charge step takes a round (0x821760A4): `hand` is the
@@ -2478,43 +2462,6 @@ void PdSlowRulesFrame() {
 
 void PdSlowTick(uint8_t* base);
 
-// TEMP_FIX (weapon fixes, step 2): Chronos's state on this PC, for the fix-chronos scenario:
-// a line each second while slowed or hasted (the clock factor, the GLOBAL slow motion flag
-// g_Vars+1684 that a combat boost turned on, death, the shield), each change of the right
-// hand's rounds while it holds Chronos (fire rate, charge drain), and each death/respawn.
-void PdFixChronosLog(uint8_t* base) {
-  namespace slow = pd::slow;
-  static int frames = 0, last_loaded = -1, last_dead = -1;
-  const uint32_t player = GuestU32(base, pd::player::kPlayers);
-  if (!player || GuestU32(base, kGVarsMpRunning) == 0) return;
-  const uint32_t prop = GuestU32(base, player + pd::player::kProp);
-  const uint32_t chr = prop ? GuestU32(base, prop + 4) : 0;
-  const int dead = GuestU32(base, player + kPlayerIsDead) != 0 ? 1 : 0;
-  if (dead != last_dead) {
-    if (last_dead >= 0) REXLOG_INFO("[TEMP_FIX] chronos: dead {} -> {} (slow {:.1f} s left)", last_dead, dead,
-                                    slow::g_state.left60 / 60.0f);
-    last_dead = dead;
-  }
-  const uint32_t hand = player + pd::custom::kPlayerHands;
-  if (base[player + pd::player::kWeapon] == slow::kWeaponSlow) {
-    const int loaded = int(int32_t(GuestU32(base, hand + slow::kHandLoadedAmmo)));
-    if (loaded != last_loaded) {
-      REXLOG_INFO("[TEMP_FIX] chronos rounds {} -> {} (charge {:.2f})", last_loaded, loaded,
-                  slow::LoadF32(base, hand + slow::kHandCharge));
-      last_loaded = loaded;
-    }
-  } else {
-    last_loaded = -1;
-  }
-  if (++frames % 60 != 0) return;
-  if (!slow::Active() && slow::g_haste60 <= 0.0f && GuestU32(base, pd::player::kGVars + 1684) == 0) return;
-  REXLOG_INFO("[TEMP_FIX] chronos state: slow {:.1f} s x{}, haste {:.1f} s, clock x{:.2f}, aim x{:.2f}, speedpill {}, "
-              "dead {}, shield {:.2f}",
-              slow::g_state.left60 / 60.0f, slow::g_state.stacks, slow::g_haste60 / 60.0f,
-              slow::ClockFactor(slow::g_rules.move), slow::g_aim_factor.load(),
-              GuestU32(base, pd::player::kGVars + 1684), dead, chr ? slow::LoadF32(base, chr + slow::kChrShield) : 0.0f);
-}
-
 void PdSlowFrame(uint8_t* base) {
   namespace slow = pd::slow;
   PdSlowRulesFrame();
@@ -2523,7 +2470,6 @@ void PdSlowFrame(uint8_t* base) {
               uint32_t(slow::ReserveCapacity(slow::g_rules.max_ammo, slow::g_rules.clip)));
   slow::g_player_tint = pd::custom::ParseTint(REXCVAR_GET(pd_slow_player_tint));
   PdSlowTick(base);
-  PdFixChronosLog(base);  // TEMP_FIX
   const uint32_t charge = pd::custom::ParseTint(REXCVAR_GET(pd_slow_charge_tint));
   if (charge != pd::custom::kNoTint) slow::g_charge_colour = (charge << 8) | 0x7F;  // the Mauler's own alpha
   const uint32_t beam = pd::custom::ParseTint(REXCVAR_GET(pd_slow_beam_tint));
@@ -2675,7 +2621,6 @@ void PdSlowPlayerTick(PPCContext& ctx, uint8_t* base) {
       call.r3.u64 = chr;
       call.f1.f64 = std::min(now + slow::g_rules.shield, slow::kFullShield);
       sub_821169C0(call, base);  // chr_set_shield
-      REXLOG_INFO("[TEMP_FIX] Chronos shield: {:.2f} -> {:.2f}", now, slow::LoadF32(base, chr + slow::kChrShield));
     }
   }
   if (!slow::Active() || !alive) return;
@@ -2940,49 +2885,6 @@ void PdChamRulesFrame() {
 
 }  // namespace
 
-// TEMP_CHAM_DMG (weapon fixes, step 3): why a Chameleon holder dies to one shot. On every
-// PC, chr_damage's entry (0x82128200: r3 chr, f1 damage, r6 gset, r7 attacker prop, r8
-// hitpart, r9 damageshield) for a player's chr; and each frame, this PC's own player's
-// health (player+228), shield (chr+0x180) and weapon when they change.
-void PdTempChamDamageEntry(uint8_t* base, uint32_t chr, double damage, uint32_t gset, uint32_t attacker,
-                           uint32_t hitpart, uint32_t damageshield) {
-  namespace pl = pd::player;
-  if (chr < 0x40000000u) return;  // not a heap address
-  const int victim = pd::cham::PlayerNumberOfChr(base, chr);
-  if (victim < 0) return;
-  const uint32_t player = pl::Player(base, victim);
-  REXLOG_INFO("[TEMP_CHAM_DMG] chr_damage: victim {} (holds {}), damage {:.3f}, weapon {} func {}, attacker prop {:08X}, "
-              "hitpart {}, damageshield {}, victim shield {:.2f}, health {:.3f}",
-              victim, int(base[player + pl::kWeapon]), damage, gset ? int(base[gset]) : -1,
-              gset ? int(base[gset + 3]) : -1, attacker, int32_t(hitpart), damageshield,
-              pl::LoadF32(base, chr + 0x180), pl::LoadF32(base, player + 228));
-}
-void PdTempChamDamageFrame(uint8_t* base) {
-  namespace pl = pd::player;
-  static float last_health = -1.0f, last_shield = -1.0f;
-  static int last_weapon = -1;
-  const uint32_t me = pl::Player(base, 0);
-  const uint32_t prop = me ? pl::PropOf(base, me) : 0;
-  const uint32_t chr = prop ? pl::LoadU32(base, prop + 4) : 0;
-  if (!chr) return;
-  const float health = pl::LoadF32(base, me + 228), shield = pl::LoadF32(base, chr + 0x180);
-  const int weapon = base[me + pl::kWeapon];
-  static int last_loaded = -1;  // a custom weapon's rounds: one log line per shot (fire rate, clip)
-  const int loaded =
-      pd::custom::IsCustom(uint32_t(weapon)) ? int(int32_t(pl::LoadU32(base, me + pd::cham::kPlayerHandLoaded))) : -1;
-  if (loaded != last_loaded) {
-    if (loaded >= 0) REXLOG_INFO("[TEMP_CHAM_DMG] weapon {} rounds {} -> {}", weapon, last_loaded, loaded);
-    last_loaded = loaded;
-  }
-  if (health != last_health || shield != last_shield || weapon != last_weapon) {
-    REXLOG_INFO("[TEMP_CHAM_DMG] me: health {:.3f}, shield {:.2f}, weapon {}, dead {}", health, shield, weapon,
-                pl::LoadU32(base, me + 224));
-    last_health = health;
-    last_shield = shield;
-    last_weapon = weapon;
-  }
-}
-
 // Once a frame (game thread): the rules, this PC's look settings, the shot's damage, how
 // each player moves (Stillness), the Sonar Pulse's clocks and markers, the HUD's numbers.
 void PdChamFrame(uint8_t* base) {
@@ -2995,7 +2897,6 @@ void PdChamFrame(uint8_t* base) {
   cham::g_farsight_colours = REXCVAR_GET(pd_cham_xray_colours) == "farsight";
   cham::g_mutual_alpha = std::clamp(REXCVAR_GET(pd_cham_mutual_alpha), 0, 255);
   if (cham::g_primary) pl::StoreF32(base, cham::g_primary + cham::kFuncDamage, cham::g_rules.damage);
-  PdTempChamDamageFrame(base);  // TEMP_CHAM_DMG
   const uint32_t me = pl::Player(base, 0);
   if (pl::LoadU32(base, cham::kGVarsMpRunning) == 0 || !me) {
     cham::g_sonar_left60 = cham::g_sonar_cooldown60 = 0.0f;
@@ -3068,17 +2969,6 @@ void PdTuningFrame(uint8_t* base) {
   set(pd::slow::kWeaponSlow, pd::slow::g_rules.power, pd::slow::g_rules.fire_rate, pd::slow::g_rules.clip);
   set(pd::cham::kWeapon, pd::cham::g_rules.power, pd::cham::g_rules.fire_rate, pd::cham::g_rules.clip);
   if (pd::custom::g_installed) tuning::Apply(base);
-  // TEMP_TUNE: the timings and clips written, whenever the settings change.
-  static tuning::Settings logged[pd::custom::kCount];
-  for (int i = 0; i < pd::custom::kCount; ++i) {
-    const tuning::Settings& now = tuning::g_settings[i];
-    if (now.power == logged[i].power && now.fire_rate == logged[i].fire_rate && now.clip == logged[i].clip) continue;
-    logged[i] = now;
-    const tuning::Shot& shot = tuning::g_weapons[i].shots[0];
-    const tuning::Timings t = tuning::TimingsFor(shot, now.fire_rate);
-    REXLOG_INFO("[TEMP_TUNE] {}: power {}%, fire rate {}% -> recoil {}+{}, recovery {}, unk27 {}; clip {}",
-                pd::custom::kList[i].name, now.power, now.fire_rate, t.unk24, t.unk25, t.recovery, t.unk27, now.clip);
-  }
 }
 
 // chr_damage's entry (0x82128200: r3 chr, f1 damage, r6 gset): a custom weapon's hit does
diff --git a/src/perfect_dark_hooks.cpp b/src/perfect_dark_hooks.cpp
index e145b73..6da0629 100644
--- a/src/perfect_dark_hooks.cpp
+++ b/src/perfect_dark_hooks.cpp
@@ -67,8 +67,6 @@ void PdTestPlayerTick(PPCContext& ctx, uint8_t* base);
 void PdRicoShot(PPCContext& ctx, uint8_t* base);
 uint32_t PdRicoRenderBeams(PPCContext& ctx, uint8_t* base, uint32_t gdl);
 double PdRicoStreamRange(const uint8_t* base, double range);
-void PdTempChamDamageEntry(uint8_t* base, uint32_t chr, double damage, uint32_t gset, uint32_t attacker,
-                           uint32_t hitpart, uint32_t damageshield);  // TEMP_CHAM_DMG
 double PdCustomPower(const uint8_t* base, uint32_t gset, double damage);
 void PdSlowHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blur_code, uint32_t r3, uint32_t r4);
 void PdSlowHitEntry(uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_t r3, uint32_t r4);
@@ -802,15 +800,11 @@ void PdHookRicoShot() { PdRicoShot(HookContext(), HookBase()); }
 // display list): the bounce beams are drawn into it.
 void PdHookRicoRenderBeams(PPCRegister& r3) { r3.u64 = PdRicoRenderBeams(HookContext(), HookBase(), r3.u32); }
 
-// chr_damage's entry (sub_82128200; r3 chr, f1 damage, r6 gset, r7 attacker prop, r8
-// hitpart, r9 damageshield): a custom weapon's hit is scaled by its power (main.cpp
-// PdCustomPower). The registers come as arguments: HookContext() is the OUTER hook's
-// context when our own code calls chr_damage (a Carom bounce, the poison).
-void PdHookCustomPower(PPCRegister& r3, PPCRegister& r6, PPCRegister& r7, PPCRegister& r8, PPCRegister& r9,
-                       PPCRegister& f1) {
-  f1.f64 = PdCustomPower(HookBase(), r6.u32, f1.f64);
-  PdTempChamDamageEntry(HookBase(), r3.u32, f1.f64, r6.u32, r7.u32, r8.u32, r9.u32);  // TEMP_CHAM_DMG
-}
+// chr_damage's entry (sub_82128200; r3 chr, f1 damage, r6 gset): a custom weapon's hit is
+// scaled by its power (main.cpp PdCustomPower). The registers come as arguments:
+// HookContext() is the OUTER hook's context when our own code calls chr_damage (a Carom
+// bounce, the poison).
+void PdHookCustomPower(PPCRegister& r6, PPCRegister& f1) { f1.f64 = PdCustomPower(HookBase(), r6.u32, f1.f64); }
 
 // shot_calculate_hits (sub_821FBAA8) on a Laser Stream's path, just after it loaded the
 // Stream's range into f27: a Carom LX's Stream reaches further (main.cpp).
@@ -821,11 +815,6 @@ void PdHookRicoStreamRange(PPCRegister& f27) { f27.f64 = PdRicoStreamRange(HookB
 // chr_damage just before it sends a player hit (`bl sub_822ABD68` at 0x8212A598; r9 =
 // the disarm flag, r10 = the blur code, r22 = the gset): a Slow Gun hit sends its mark.
 void PdHookSlowHitSend(PPCRegister& r3, PPCRegister& r4, PPCRegister& r9, PPCRegister& r10, PPCRegister& r22) {
-  {  // TEMP_CHAM_DMG: the hit message's arguments on the shooter's PC
-    const PPCContext& c = HookContext();
-    REXLOG_INFO("[TEMP_CHAM_DMG] hit send: attacker {} victim {} f1 {:.3f} f2 {:.3f} r7 {:08X} r8 {:08X} weapon {}",
-                r3.u32, r4.u32, c.f1.f64, c.f2.f64, c.r7.u32, c.r8.u32, int(HookBase()[r22.u32]));
-  }
   uint32_t disarm = r9.u32, blur_code = r10.u32;
   PdSlowHitSend(HookBase(), r22.u32, &disarm, &blur_code, r3.u32, r4.u32);
   r9.u64 = disarm;
@@ -835,12 +824,6 @@ void PdHookSlowHitSend(PPCRegister& r3, PPCRegister& r4, PPCRegister& r9, PPCReg
 // The start of the player-hit function sub_821274A0 (r10 = the disarm flag, the blur
 // code at 87(r1)): a Slow Gun hit's mark is noted and cleared.
 void PdHookSlowHitEntry(PPCRegister& r1, PPCRegister& r3, PPCRegister& r4, PPCRegister& r10) {
-  {  // TEMP_CHAM_DMG: the replayed hit's arguments on the victim's PC
-    const PPCContext& c = HookContext();
-    REXLOG_INFO("[TEMP_CHAM_DMG] hit replay: attacker {} victim {} f1 {:.3f} f2 {:.3f} r5 {:08X} r6 {:08X} r7 {:08X} "
-                "r8 {:08X} r9 {:08X}", r3.u32, r4.u32, c.f1.f64, c.f2.f64, c.r5.u32, c.r6.u32, c.r7.u32, c.r8.u32,
-                c.r9.u32);
-  }
   uint32_t disarm = r10.u32;
   PdSlowHitEntry(HookBase(), r1.u32, &disarm, r3.u32, r4.u32);
   r10.u64 = disarm;
#endif
