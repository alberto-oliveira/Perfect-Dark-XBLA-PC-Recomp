// Debug code of the custom weapons for simulants and the player fixes (branch
// custom-weapons-behaviour). Not built; kept only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Custom weapons behaviour: move the TEMP_BOTS/TEMP_CRASH debug code to the debug bank").
//
// What for:
// - TEMP_BOTS, test tools for simulants (pd_chr.h, pd_player.h, perfect_dark_app.h,
//   main.cpp):
//   - `botgive <bot> <weapon> [function]`: TestBotGive gave simulant n the weapon
//     (botinv_give_single_weapon sub_820CB078), filled the ammo of both functions
//     (botact_get_ammo_type_by_function sub_820CC910 -> aibot ammoheld) and switched to it
//     (botinv_switch_to_weapon sub_820CBC58). pd::chr::g_forced[n] kept it there:
//     PdBotTestFrame each frame, and PdHookBotInvTick, which skipped botinv_tick for a
//     forced simulant:
//
//       [[midasm_hook]]
//       address = 0x820CC318
//       name = "PdHookBotInvTick"
//       registers = ["r3"]
//       return_on_true = true
//
//   - `botfree`: all simulants choose their weapons again. `botfreeze <bot> [0|1]`: the
//     simulant's clock was scaled by 0 around bot_tick (PdSlowBotClock), a still target.
//   - Logs: PdHookBotSwitchLog (botinv_switch_to_weapon's entry 0x820CBC58, registers
//     ["r3", "r4", "r5"]: calls a second per simulant; it showed the game asks ~30 times a
//     second for vanilla weapons too), PdHookBotShotLog (chr_shoot 0x8212EF78 after
//     `stw r10,144(r1)`, registers ["r10", "r28"]: a simulant's custom-weapon shot),
//     Chronos hits by/on simulants, the rewind, each simulant's Chronos state once a
//     second, and each simulant Carom shot's bounces.
//   (The read-only `bots` verb and the bot0..bot7 targets of face/tp near stayed.)
// - TEMP_CRASH, the client crash of 2026-11-30 (docs/research/custom-weapons.md, "Room
//   lists"):
//   - a hardware write watch (DR0 on every thread, a vectored exception handler) on the
//     visible-room count 0x82629910, logging each write that left it above 60 with the
//     native offset and the guest registers: it found portal_find_rooms' stamps;
//   - PdTempRoomCount: the room renderer sub_820D9EA0 as it loads the count
//     (`lwz r5,-26352(r21)`): a count above 60 logged and cut to 60:
//
//       [[midasm_hook]]
//       address = 0x820D9F14
//       name = "PdHookTempRoomCount"
//
//   - the count before/after a player's Carom shot (PdRicoShot split into a body), a
//     simulant's shot (PdBotShot split likewise) and the bounce beams' render;
//   - cvar pd_temp_botshot (on a joined PC: 0 skip simulants' shots, 1 no sparks, 2 all),
//     used to bisect;
//   - RicoSafeRooms' logs of what it dropped.
//   The scratchpad script that ran the stress rounds (N rounds of bots-crash, then the
//   crash / bad write / guard counts from both logs) was not kept.
//
// The scenarios (disarm-p, bots-r1, bots-b1, bots-b3, bots-b4, bots-switch, bots-crash)
// are in tools/debug-bank/custom-weapons-behaviour-scenarios/.
//
// Below: the cleanup's diff of src/ and perfect_dark_config.toml ('-' lines were
// removed, '+' lines replaced them).

#if 0
diff --git a/perfect_dark_config.toml b/perfect_dark_config.toml
index 0b3f922..c6a8f02 100644
--- a/perfect_dark_config.toml
+++ b/perfect_dark_config.toml
@@ -1347,32 +1347,3 @@ registers = ["r3"]
 [[midasm_hook]]
 address = 0x820F29A4
 name = "PdHookTestPlayerTick"
-
-# TEMP_CRASH: the room renderer sub_820D9EA0 just before it loads the visible-room count
-# (`lwz r5,-26352(r21)` at 0x820D9F14): a count above 60 is logged and cut (client crash
-# 2026-11-30, count 0x7002 overflowed the stack).
-[[midasm_hook]]
-address = 0x820D9F14
-name = "PdHookTempRoomCount"
-
-# TEMP_BOTS: simulants in tests (pd_chr.h, `botgive`). botinv_tick's entry (sub_820CC318,
-# r3 = the chr): a simulant made to hold one weapon skips its weapon choice.
-[[midasm_hook]]
-address = 0x820CC318
-name = "PdHookBotInvTick"
-registers = ["r3"]
-return_on_true = true
-
-# TEMP_BOTS: botinv_switch_to_weapon's entry (sub_820CBC58; r3 chr, r4 weapon, r5
-# function): logs a simulant taking a custom weapon.
-[[midasm_hook]]
-address = 0x820CBC58
-name = "PdHookBotSwitchLog"
-registers = ["r3", "r4", "r5"]
-
-# TEMP_BOTS: chr_shoot (sub_8212EEF0) after `stw r10,144(r1)` stored the held weapon's
-# gset (r10; r28 = the chr): logs a simulant's custom-weapon shot.
-[[midasm_hook]]
-address = 0x8212EF78
-name = "PdHookBotShotLog"
-registers = ["r10", "r28"]
diff --git a/src/main.cpp b/src/main.cpp
index beb521b..328e237 100644
--- a/src/main.cpp
+++ b/src/main.cpp
@@ -22,7 +22,6 @@
 #include <rex/system/thread_state.h>
 
 #include <dbghelp.h>
-#include <tlhelp32.h>  // TEMP_CRASH: the room-count write watch
 
 #include <algorithm>
 #include <atomic>
@@ -1595,26 +1594,17 @@ bool RicoValidRoom(const uint8_t* base, int32_t room) { return room >= 0 && room
 // for the game's room and portal functions: they index per-room arrays by these
 // numbers without checking, and a bad number wrote far past them (the client crash of
 // 2026-11-30: the visible-room count and the prop list were overwritten while
-// simulants fired the Carom LX Stream). TEMP_CRASH: logs what it drops.
-uint32_t RicoSafeRooms(const uint8_t* base, uint8_t* wbase, const RicoScratch& s, uint32_t list, const char* where) {
+// simulants fired the Carom LX Stream: a simulant's list on a joined PC could be longer
+// than portal_find_rooms copies, so the copy had no -1 at its end).
+uint32_t RicoSafeRooms(uint8_t* base, const RicoScratch& s, uint32_t list) {
   namespace pl = pd::player;
   int kept = 0;
-  for (int i = 0; i < 16; ++i) {
+  for (int i = 0; i < 16 && kept < RicoScratch::kMaxSafeRooms; ++i) {
     const int16_t r = pl::LoadS16(base, list + uint32_t(i) * 2);
     if (r == -1) break;
-    if (!RicoValidRoom(base, r)) {
-      static int logged = 0;
-      if (logged++ < 30) REXLOG_WARN("[TEMP_CRASH] invalid room {} dropped ({}; {} rooms)", r, where, RicoRoomCount(base));
-      continue;
-    }
-    if (kept < RicoScratch::kMaxSafeRooms) {
-      pl::StoreS16(wbase, s.safe_rooms + uint32_t(kept++) * 2, r);
-    } else {
-      static int logged = 0;
-      if (logged++ < 30) REXLOG_WARN("[TEMP_CRASH] room list longer than {} ({}): room {} left out", kept, where, r);
-    }
+    if (RicoValidRoom(base, r)) pl::StoreS16(base, s.safe_rooms + uint32_t(kept++) * 2, r);
   }
-  pl::StoreS16(wbase, s.safe_rooms + uint32_t(kept) * 2, -1);
+  pl::StoreS16(base, s.safe_rooms + uint32_t(kept) * 2, -1);
   return s.safe_rooms;
 }
 
@@ -1646,7 +1636,7 @@ bool RicoFindWall(PPCContext& ctx, uint8_t* base, const RicoScratch& s, rico::Ve
                   uint32_t rooms, rico::Vec* at, rico::Vec* normal) {
   RicoStoreVec(base, s.from, from);
   RicoStoreVec(base, s.to, to);
-  rooms = RicoSafeRooms(base, base, s, rooms, "collision test");
+  rooms = RicoSafeRooms(base, s, rooms);
   if (pd::player::LoadS16(base, rooms) < 0) return false;
   PPCContext call = ctx;
   call.r1.u64 = s.Stack();
@@ -1731,7 +1721,7 @@ bool RicoFindWallVisible(PPCContext& ctx, uint8_t* base, const RicoScratch& s, r
   RicoStoreVec(base, s.seg_from, from);
   RicoStoreVec(base, s.seg_to, to);
   pl::StoreS16(base, s.crossed, -1);
-  fromrooms = RicoSafeRooms(base, base, s, fromrooms, "portal walk");
+  fromrooms = RicoSafeRooms(base, s, fromrooms);
   if (pl::LoadS16(base, fromrooms) < 0) return false;
   PPCContext call = ctx;
   call.r1.u64 = s.Stack();
@@ -1932,8 +1922,6 @@ void RicoDamage(PPCContext& ctx, uint8_t* base, uint32_t shooter_prop, uint32_t
   }
 }
 
-bool g_temp_no_sparks = false;  // TEMP_CRASH: no bounce sparks (pd_temp_botshot 1)
-
 // Puts the bounce segments of a shot fired from `pos` into beams from the pool.
 // A pulse's streaks are timed one after the other; the Stream's beams are whole
 // and get their sparks at once.
@@ -1971,7 +1959,7 @@ void RicoDrawBounces(PPCContext& ctx, uint8_t* base, uint32_t shooter_prop, bool
     info.wall_end = seg.wall_end;
     info.normal = seg.normal;
     if (stream) {
-      if (seg.wall_end && !g_temp_no_sparks) RicoSparks(ctx, base, seg.to, info.dir, seg.normal);
+      if (seg.wall_end) RicoSparks(ctx, base, seg.to, info.dir, seg.normal);
     } else {
       const float cross = RicoCrossFrames(base, beam);
       const float speed = pl::LoadF32(base, beam + rico::kBeamSpeed);
@@ -1990,14 +1978,7 @@ void RicoDrawBounces(PPCContext& ctx, uint8_t* base, uint32_t shooter_prop, bool
 void PdRicoTick(PPCContext& ctx, uint8_t* base);
 void PdSlowShotHit(PPCContext& ctx, uint8_t* base);
 void PdChamShotHit(PPCContext& ctx, uint8_t* base);
-void PdRicoShotBody(PPCContext& ctx, uint8_t* base);
 void PdRicoShot(PPCContext& ctx, uint8_t* base) {
-  const uint32_t before = pd::player::LoadU32(base, 0x82629910);  // TEMP_CRASH
-  PdRicoShotBody(ctx, base);
-  const uint32_t after = pd::player::LoadU32(base, 0x82629910);
-  if (after != before) REXLOG_WARN("[TEMP_CRASH] room count {} -> {} across a player's shot", before, after);
-}
-void PdRicoShotBody(PPCContext& ctx, uint8_t* base) {
   PdSlowShotHit(ctx, base);  // the Slow Gun: who its shot hit (the tint)
   PdChamShotHit(ctx, base);  // the Chameleon: a hit through walls the game's test missed
   namespace pl = pd::player;
@@ -2096,26 +2077,6 @@ void PdRicoTick(PPCContext& ctx, uint8_t* base) {
 // it. Returns the display list.
 uint32_t PdRicoRenderBeams(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
   namespace pl = pd::player;
-  // TEMP_CRASH: the visible-room count (0x82629910) before and after, and the display
-  // list's growth (client crash 2026-11-30: the count was 0x7002).
-  const uint32_t temp_count_before = pl::LoadU32(base, 0x82629910), temp_gdl_start = gdl;
-  int temp_drawn = 0;
-  struct TempCrashLog {
-    uint8_t* base; const uint32_t& before; const uint32_t& start; uint32_t& gdl; int& drawn;
-    ~TempCrashLog() {
-      const uint32_t after = pd::player::LoadU32(base, 0x82629910);
-      static uint32_t frames = 0, most = 0;
-      most = std::max(most, gdl - start);
-      if (after != before || after > 60) {
-        REXLOG_WARN("[TEMP_CRASH] room count {} -> {} across the bounce beams ({} drawn, gdl {:08X} +{})", before, after,
-                    drawn, start, gdl - start);
-      }
-      if (++frames % 120 == 0 && most > 0) {
-        REXLOG_INFO("[TEMP_CRASH] bounce beams: gdl {:08X}, most bytes in a frame {}, beams now {}", start, most, drawn);
-        most = 0;
-      }
-    }
-  } temp_log{base, temp_count_before, temp_gdl_start, gdl, temp_drawn};
   if (!rico::g_pool) {
     rico::g_pool = rex::system::kernel_state()->memory()->SystemHeapAlloc((rico::kPoolBeams + 1) * rico::kBeamSize);
     if (!rico::g_pool) return gdl;
@@ -2142,24 +2103,10 @@ uint32_t PdRicoRenderBeams(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
     call.r6.u64 = 0;
     sub_82182A30(call, base);
     gdl = call.r3.u32;
-    ++temp_drawn;  // TEMP_CRASH
   }
   return gdl;
 }
 
-// TEMP_CRASH: sub_820D9EA0 (the room renderer) as it loads the visible-room count
-// (0x820D9F14): a count above the game's 60 is logged and cut to 60 (it overflowed the
-// stack in the client crash of 2026-11-30).
-void PdTempRoomCount(uint8_t* base) {
-  const uint32_t count = pd::player::LoadU32(base, 0x82629910);
-  if (count <= 60) return;
-  REXLOG_WARN("[TEMP_CRASH] visible-room count {} (0x{:X}) at the room renderer: cut to 60; next words {:08X} {:08X}, "
-              "before {:08X} {:08X}", count, count, pd::player::LoadU32(base, 0x82629914),
-              pd::player::LoadU32(base, 0x82629918), pd::player::LoadU32(base, 0x82629908),
-              pd::player::LoadU32(base, 0x8262990C));
-  pd::player::StoreU32(base, 0x82629910, 60);
-}
-
 // A fire path just made a bolt (`obj`, 0 if it could not): it is a Detonator bolt
 // when the Detonator Crossbow fired it (its crossbow check saw that weapon).
 void PdXbowBoltCreated(uint8_t* base, uint32_t obj) {
@@ -2409,8 +2356,6 @@ void PdSlowHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blu
     b.haste60 += float(slow::StolenTime60(slow::g_rules, tier));
     if (tier >= slow::kTierFull && slow::g_rules.shield > 0.0f) b.shield_due = true;
     b.st = {};
-    REXLOG_INFO("[TEMP_BOTS] chronos hit by bot {}: tier {}, victim {}, its haste now {:.1f} s", attacker_bot, tier, r4,
-                b.haste60 / 60.0f);
   } else if (r3 == 0) {
     // Stolen time: this PC's player (the shooter) gets a haste for the hit (pd_slow.h), and
     // a shield for a fully charged one.
@@ -2429,8 +2374,6 @@ void PdSlowHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blu
     const bool started = slow::StartOn(b.st, tier, int32_t(r3));
     b.st.attacker_prop = ch::PropOfChr(base, attacker);
     if (started) slow::MarkBotSlowed(victim_bot, tier);
-    REXLOG_INFO("[TEMP_BOTS] chronos hit on bot {}: tier {}, {} ({:.1f} s, x{})", victim_bot, tier,
-                started ? "slowed" : "no change", b.st.left60 / 60.0f, b.st.stacks);
   }
 }
 
@@ -2925,28 +2868,7 @@ void PdSlowMoveClock(uint8_t* base) {
 //     the host deals the bounces' hits;
 //   - a cloaked Chameleon holder is shown for a moment (chr_uncloak_temporarily
 //     sub_82108B90; its length is the Chameleon's reveal, PdHookChamReveal).
-void PdBotShotBody(PPCContext& ctx, uint8_t* base, uint32_t sp, uint32_t chr);
-// TEMP_CRASH: on a joined PC, 0 = skip simulants' shots here altogether, 1 = no bounce
-// sparks for them, 2 = as normal (bisecting the client crash of 2026-11-30).
-REXCVAR_DEFINE_INT32(pd_temp_botshot, 2, "PerfectDark", "TEMP: simulant shot handling on a joined PC (0 none, 1 no sparks, 2 all)");
 void PdBotShot(PPCContext& ctx, uint8_t* base, uint32_t sp, uint32_t chr) {
-  const int temp_mode = rex::kernel::xam::netplay::IsJoinedSession() ? REXCVAR_GET(pd_temp_botshot) : 2;
-  if (temp_mode == 0) return;
-  g_temp_no_sparks = temp_mode == 1;
-  struct Reset { ~Reset() { g_temp_no_sparks = false; } } reset;
-  // TEMP_CRASH: the visible-room count across a simulant's shot (our bounces call the
-  // game's room and portal functions).
-  const uint32_t before = pd::player::LoadU32(base, 0x82629910);
-  PdBotShotBody(ctx, base, sp, chr);
-  const uint32_t after = pd::player::LoadU32(base, 0x82629910);
-  if (after != before) {
-    REXLOG_WARN("[TEMP_CRASH] room count {} -> {} across a simulant shot (weapon {} function {}, from {:.0f} {:.0f} {:.0f} "
-                "to {:.0f} {:.0f} {:.0f})", before, after, base[sp + 144], base[sp + 147],
-                pd::player::LoadF32(base, sp + 152), pd::player::LoadF32(base, sp + 156), pd::player::LoadF32(base, sp + 160),
-                pd::player::LoadF32(base, sp + 200), pd::player::LoadF32(base, sp + 204), pd::player::LoadF32(base, sp + 208));
-  }
-}
-void PdBotShotBody(PPCContext& ctx, uint8_t* base, uint32_t sp, uint32_t chr) {
   namespace pl = pd::player;
   namespace netplay = rex::kernel::xam::netplay;
   if (!pd::chr::IsBot(base, chr)) return;
@@ -2973,10 +2895,6 @@ void PdBotShotBody(PPCContext& ctx, uint8_t* base, uint32_t sp, uint32_t chr) {
   const std::vector<rico::Segment> path =
       RicoBounces(ctx, base, shooter_prop, from, dir, to, stream, rico::g_bounces, stream);
   RicoDrawBounces(ctx, base, shooter_prop, host, from, path, stream, function);
-  if (!path.empty()) {  // TEMP_BOTS
-    REXLOG_INFO("[TEMP_BOTS] bot {} Carom {}: {} bounce(s), ends on chr {:08X}", pd::chr::BotNumber(base, chr),
-                stream ? "Stream" : "pulse", path.size(), path.back().victim);
-  }
   if (stream && host && !path.empty() && path.back().victim) {
     const rico::Segment& seg = path.back();
     const rico::Vec d = seg.to - seg.from;
@@ -3075,7 +2993,6 @@ void PdSlowBotsTick(PPCContext& ctx, uint8_t* base) {
         call.r7.u64 = 1;
         sub_8211E9D8(call, base);  // chr_move_to_pos
         b.history.count = 0;
-        REXLOG_INFO("[TEMP_BOTS] chronos rewind: bot {} back to {:.0f} {:.0f} {:.0f}", n, p.x, p.y, p.z);
       }
     }
     // The poison's ticks.
@@ -3096,17 +3013,6 @@ void PdSlowBotsTick(PPCContext& ctx, uint8_t* base) {
       }
     }
   }
-  // TEMP_BOTS: each simulant's Chronos state once a second.
-  if (frame % 60 == 0) {
-    for (int n = 0; n < 8; ++n) {
-      const slow::BotState& b = slow::g_bots[n];
-      if (!b.chr || (b.st.left60 <= 0.0f && b.haste60 <= 0.0f)) continue;
-      REXLOG_INFO("[TEMP_BOTS] chronos bot {}: slow {:.1f} s x{}, haste {:.1f} s, clock x{:.2f}, blur {}, damage {:.2f}, "
-                  "shield {:.2f}", n, b.st.left60 / 60.0f, b.st.stacks, b.haste60 / 60.0f,
-                  slow::ClockFactorOn(b.st, b.haste60, slow::g_rules.move), pl::LoadS16(base, b.chr + kChrBlur),
-                  slow::LoadF32(base, b.chr + ch::kChrDamage), slow::LoadF32(base, b.chr + slow::kChrShield));
-    }
-  }
 }
 
 // Around bot_tick (sub_820C9150, called from the props tick sub_821FAC50 at 0x821FB0C4
@@ -3120,11 +3026,6 @@ void PdSlowBotClock(uint8_t* base, uint32_t prop) {
   const int n = pd::chr::BotNumber(base, chr);
   if (n < 0 || n >= 8 || pd::chr::IsDown(base, chr)) return;  // not while dead (the respawn)
   slow::BotState& b = slow::g_bots[n];
-  if (pd::chr::g_forced[n].frozen) {  // TEMP_BOTS: `botfreeze`, a target standing still
-    slow::ScaleClock(base, 0.0f, &b.clock);
-    slow::g_bot_clock_scaled = n;
-    return;
-  }
   if (b.chr != chr || (b.st.left60 <= 0.0f && b.haste60 <= 0.0f)) return;
   slow::ScaleClock(base, slow::ClockFactorOn(b.st, b.haste60, slow::g_rules.move), &b.clock);
   slow::g_bot_clock_scaled = n;
@@ -3603,39 +3504,6 @@ bool TestTeleport(PPCContext& ctx, uint8_t* base, uint32_t player, pd::player::V
   return true;
 }
 
-// TEMP_BOTS: each frame (the local player's tick, on the host where simulants live),
-// keeps every forced simulant on its weapon: both functions' ammo full (aibot ammoheld,
-// by ammo type: botact_get_ammo_type_by_function sub_820CC910(weapon, function)), and
-// switched back if it changed weapon or function.
-void PdBotTestFrame(PPCContext& ctx, uint8_t* base) {
-  namespace ch = pd::chr;
-  namespace pl = pd::player;
-  for (int n = 0; n < 8; ++n) {
-    const ch::Forced forced = ch::g_forced[n];
-    if (!forced.weapon) continue;
-    const uint32_t chr = ch::Bot(base, n);
-    const uint32_t aibot = ch::AibotOf(base, chr);
-    if (!aibot) continue;
-    const uint32_t ammoheld = pl::LoadU32(base, aibot + ch::kAibotAmmoHeld);
-    PPCContext call = ctx;
-    call.r1.u64 = ctx.r1.u32 - 0x400;
-    for (int function = 0; function < 2 && ammoheld; ++function) {
-      call.r3.u64 = uint32_t(forced.weapon);
-      call.r4.u64 = uint32_t(function);
-      sub_820CC910(call, base);
-      const int32_t type = call.r3.s32;
-      if (type > 0 && type < 33) pl::StoreU32(base, ammoheld + uint32_t(type) * 4, 999);
-    }
-    const bool secondary = (base[aibot + ch::kAibotFlags] & ch::kAibotSecondary) != 0;
-    if (int32_t(pl::LoadU32(base, aibot + ch::kAibotWeapon)) != forced.weapon || secondary != (forced.function != 0)) {
-      call.r3.u64 = chr;
-      call.r4.u64 = uint32_t(forced.weapon);
-      call.r5.u64 = uint32_t(forced.function);
-      sub_820CBC58(call, base);  // botinv_switch_to_weapon(chr, weapon, function)
-    }
-  }
-}
-
 // face/tp near: the prop of a player number, or of simulant n for kBotTarget + n.
 uint32_t TestTargetProp(const uint8_t* base, int number) {
   namespace pl = pd::player;
@@ -3643,28 +3511,6 @@ uint32_t TestTargetProp(const uint8_t* base, int number) {
   return pl::PropOf(base, pl::Player(base, number));
 }
 
-// TEMP_BOTS: `botgive <bot> <weapon> [function]`. Gives simulant `n` the weapon
-// (botinv_give_single_weapon sub_820CB078), fills the ammo of both its functions, and
-// switches to it (botinv_switch_to_weapon sub_820CBC58); g_forced keeps it there
-// (PdBotTestFrame, PdHookBotInvTick).
-void TestBotGive(PPCContext& ctx, uint8_t* base, int n, int weapon, int function) {
-  namespace ch = pd::chr;
-  const uint32_t chr = ch::Bot(base, n);
-  if (!chr || n >= 8) {
-    REXLOG_WARN("[test] botgive {}: no such simulant", n);
-    return;
-  }
-  PPCContext call = ctx;
-  call.r1.u64 = ctx.r1.u32 - 0x400;
-  call.r3.u64 = chr;
-  call.r4.u64 = uint32_t(weapon);
-  sub_820CB078(call, base);  // botinv_give_single_weapon(chr, weapon)
-  const uint32_t given = call.r3.u32;
-  ch::g_forced[n] = {weapon, function};
-  PdBotTestFrame(ctx, base);  // ammo + the switch at once
-  REXLOG_INFO("[test] botgive {} {} {}: given {} - {}", n, weapon, function, given, ch::DescribeBot(base, n));
-}
-
 }  // namespace
 
 void PdTestPlayerTick(PPCContext& ctx, uint8_t* base) {
@@ -3674,7 +3520,6 @@ void PdTestPlayerTick(PPCContext& ctx, uint8_t* base) {
   PdRicoTick(ctx, base);  // the Ricochet Laser's bounce beams (once a level frame)
   PdSlowPlayerTick(ctx, base);  // Chronos: stolen time, aged clip, rewind, poison
   PdSlowBotsTick(ctx, base);    // Chronos on simulants (host)
-  PdBotTestFrame(ctx, base);    // TEMP_BOTS: forced simulant weapons
 
   if (pl::g_track_frames > 0) {
     const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
@@ -3804,17 +3649,6 @@ void PdTestPlayerTick(PPCContext& ctx, uint8_t* base) {
     case pl::Action::kBots:
       for (int n = 0; pd::chr::Bot(base, n); ++n) REXLOG_INFO("[test] bots {}: {}", r.tag, pd::chr::DescribeBot(base, n));
       break;
-    case pl::Action::kBotGive:
-      TestBotGive(ctx, base, r.number, r.weapon, r.function);
-      break;
-    case pl::Action::kBotFree:
-      for (auto& forced : pd::chr::g_forced) forced = {};
-      REXLOG_INFO("[test] botfree: simulants choose their weapons again");
-      break;
-    case pl::Action::kBotFreeze:
-      if (r.number >= 0 && r.number < 8) pd::chr::g_forced[r.number].frozen = r.function != 0;
-      REXLOG_INFO("[test] botfreeze {} {}", r.number, r.function);
-      break;
     case pl::Action::kNone:
       break;
   }
@@ -3822,89 +3656,8 @@ void PdTestPlayerTick(PPCContext& ctx, uint8_t* base) {
 }
 // ---- end of the test tools ---------------------------------------------------------------
 
-// TEMP_CRASH: a hardware write watch on the visible-room count (guest 0x82629910, the
-// client crash of 2026-11-30: it held 0x7002). DR0 = its host address (4 bytes, writes
-// only) on every thread of the process, armed again every few seconds for new threads;
-// a vectored handler logs each write that leaves it above 60 (the game's maximum), with
-// the native offset of the writing instruction and the thread's guest registers.
-namespace {
-uintptr_t g_temp_watch_host = 0;
-std::atomic<uint64_t> g_temp_watch_hits{0};  // every write the watch saw (proof it works)
-
-LONG WINAPI TempRoomWatchHandler(EXCEPTION_POINTERS* info) {
-  if (info->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
-  CONTEXT* c = info->ContextRecord;
-  if ((c->Dr6 & 1) == 0 || !g_temp_watch_host) return EXCEPTION_CONTINUE_SEARCH;
-  c->Dr6 = 0;
-  ++g_temp_watch_hits;
-  uint32_t value;
-  std::memcpy(&value, reinterpret_cast<void*>(g_temp_watch_host), 4);
-  value = __builtin_bswap32(value);
-  if (value > 60) {
-    static std::atomic<int> logged{0};
-    if (logged++ < 20) {
-      HMODULE module = nullptr;
-      GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
-                         reinterpret_cast<LPCWSTR>(c->Rip), &module);
-      std::string guest;
-      if (rex::runtime::ThreadState* ts = rex::runtime::ThreadState::Get(); ts && ts->context()) {
-        const PPCContext& g = *ts->context();
-        guest = fmt::format("guest lr {:08X} r1 {:08X} r3 {:08X} r4 {:08X} r5 {:08X} r30 {:08X} r31 {:08X}",
-                            uint32_t(g.lr), g.r1.u32, g.r3.u32, g.r4.u32, g.r5.u32, g.r30.u32, g.r31.u32);
-      }
-      REXLOG_WARN("[TEMP_CRASH] room count written: {} (0x{:X}) by +0x{:X} on thread {}; {}", value, value,
-                  module ? c->Rip - uintptr_t(module) : c->Rip, GetCurrentThreadId(), guest);
-    }
-  }
-  return EXCEPTION_CONTINUE_EXECUTION;
-}
-
-void TempArmRoomWatch(uint8_t* base) {
-  static bool handler = false;
-  static uint32_t frames = 0;
-  if (++frames % 300 != 1) return;  // every 5 seconds or so
-  if (!handler) {
-    AddVectoredExceptionHandler(1, TempRoomWatchHandler);
-    handler = true;
-  }
-  g_temp_watch_host = reinterpret_cast<uintptr_t>(base + 0x82629910);
-  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
-  if (snap == INVALID_HANDLE_VALUE) return;
-  THREADENTRY32 te{};
-  te.dwSize = sizeof(te);
-  int armed = 0;
-  for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
-    if (te.th32OwnerProcessID != GetCurrentProcessId()) continue;
-    const bool self = te.th32ThreadID == GetCurrentThreadId();
-    HANDLE th = self ? GetCurrentThread()
-                     : OpenThread(THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
-    if (!th) continue;
-    if (!self) SuspendThread(th);
-    CONTEXT ctx{};
-    ctx.ContextFlags = CONTEXT_DEBUG_REGISTERS;
-    if (GetThreadContext(th, &ctx)) {
-      ctx.Dr0 = g_temp_watch_host;
-      ctx.Dr7 = (ctx.Dr7 & ~0xF0003ull) | 1ull | (1ull << 16) | (3ull << 18);  // L0, write, 4 bytes
-      if (SetThreadContext(th, &ctx)) ++armed;
-    }
-    if (!self) {
-      ResumeThread(th);
-      CloseHandle(th);
-    }
-  }
-  CloseHandle(snap);
-  static int last_armed = -1;
-  if (armed != last_armed || frames % 3600 == 1) {
-    REXLOG_INFO("[TEMP_CRASH] room-count watch armed on {} threads, {} writes seen so far", armed,
-                g_temp_watch_hits.load());
-  }
-  last_armed = armed;
-}
-}  // namespace
-
 
 void PdNoteGameFrame(uint8_t* base) {
-  TempArmRoomWatch(base);  // TEMP_CRASH
   PdCustomInstall(base);
   PdXbowNetFrame();
   PdRicoFrame();
diff --git a/src/pd_chr.h b/src/pd_chr.h
index 0b0a804..816f344 100644
--- a/src/pd_chr.h
+++ b/src/pd_chr.h
@@ -134,21 +134,4 @@ inline std::string DescribeBot(const uint8_t* base, int n) {
   return text;
 }
 
-// ---- Test tools: a simulant made to hold one weapon (TEMP_BOTS) ----------------------
-//
-// `botgive <bot> <weapon> [function]` gives a simulant a weapon and makes it hold it:
-// its weapon choice (botinv_tick) is skipped while g_forced[n] is set
-// (PdHookBotInvTick), so it keeps firing that weapon at whoever it attacks.
-struct Forced {
-  int weapon = 0;  // 0 = not forced
-  int function = 0;
-  bool frozen = false;  // `botfreeze`: its clock stopped (PdSlowBotClock), so it stands still
-};
-inline Forced g_forced[8];
-
-inline bool IsForced(const uint8_t* base, uint32_t chr) {
-  const int n = BotNumber(base, chr);
-  return n >= 0 && n < 8 && g_forced[n].weapon != 0;
-}
-
 }  // namespace pd::chr
diff --git a/src/pd_player.h b/src/pd_player.h
index 20c3617..067e858 100644
--- a/src/pd_player.h
+++ b/src/pd_player.h
@@ -176,17 +176,14 @@ inline int PlayerByName(const uint8_t* base, const std::string& name) {
 
 // ---- Requests from the test pipe ----------------------------------------------------
 
-// kBots/kBotGive/kBotFree: simulants (pd_chr.h). face/tp near also take a simulant,
-// written bot0..bot7: its number is then kBotTarget + n.
-enum class Action { kNone, kGive, kEquip, kLook, kFace, kTeleport, kTeleportNear, kPos, kBots, kBotGive, kBotFree,
-                    kBotFreeze };
+// kBots: log every simulant (pd_chr.h). face/tp near also take a simulant, written
+// bot0..bot7: its number is then kBotTarget + n.
+enum class Action { kNone, kGive, kEquip, kLook, kFace, kTeleport, kTeleportNear, kPos, kBots };
 constexpr int kBotTarget = 100;
 
 struct Request {
   Action action = Action::kNone;
-  int number = 0;     // the weapon (give/equip) or the other player (face/tp near); botgive: the bot
-  int weapon = 0;     // botgive: the weapon
-  int function = 0;   // botgive: 0 primary, 1 secondary
+  int number = 0;     // the weapon (give/equip) or the other player (face/tp near)
   std::string who;    // face/tp near: the other player's gamertag, if not given by number
   float a = 0, b = 0, c = 0, d = 0;  // look: theta verta; tp: x y z theta; tp near: distance
   std::string tag;    // pos: a label for the log line
diff --git a/src/perfect_dark_app.h b/src/perfect_dark_app.h
index 82ed5d2..abc0f9b 100644
--- a/src/perfect_dark_app.h
+++ b/src/perfect_dark_app.h
@@ -6171,20 +6171,9 @@ class PerfectDarkApp : public rex::ReXApp {
     } else if (c.verb == "pos") {  // pos [tag]: log every player's position
       request.action = pd::player::Action::kPos;
       request.tag = arg(0);
-    } else if (c.verb == "bots") {  // bots [tag]: log every simulant (TEMP_BOTS)
+    } else if (c.verb == "bots") {  // bots [tag]: log every simulant (weapon, clip, damage, cloak)
       request.action = pd::player::Action::kBots;
       request.tag = arg(0);
-    } else if (c.verb == "botgive") {  // botgive <bot> <weapon> [function 0|1]: the bot holds it (TEMP_BOTS)
-      request.action = pd::player::Action::kBotGive;
-      request.number = std::atoi(arg(0).c_str());
-      request.weapon = int(std::strtol(arg(1).c_str(), nullptr, 0));
-      request.function = std::atoi(arg(2).c_str());
-    } else if (c.verb == "botfree") {  // botfree: simulants choose their weapons again (TEMP_BOTS)
-      request.action = pd::player::Action::kBotFree;
-    } else if (c.verb == "botfreeze") {  // botfreeze <bot> [0|1]: the bot stands still (TEMP_BOTS)
-      request.action = pd::player::Action::kBotFreeze;
-      request.number = std::atoi(arg(0).c_str());
-      request.function = arg(1).empty() ? 1 : std::atoi(arg(1).c_str());
     } else {
       return TestStep::kNotMine;
     }
diff --git a/src/perfect_dark_hooks.cpp b/src/perfect_dark_hooks.cpp
index 56b7005..02505c6 100644
--- a/src/perfect_dark_hooks.cpp
+++ b/src/perfect_dark_hooks.cpp
@@ -77,7 +77,6 @@ void PdSlowGunClock(uint8_t* base);
 void PdSlowGunClockDone(uint8_t* base);
 void PdSlowBotClock(uint8_t* base, uint32_t prop);
 void PdBotShot(PPCContext& ctx, uint8_t* base, uint32_t sp, uint32_t chr);
-void PdTempRoomCount(uint8_t* base);  // TEMP_CRASH
 void PdSlowBotClockDone(uint8_t* base);
 
 namespace {
@@ -1008,48 +1007,6 @@ void PdHookSlowBotClockDone() { PdSlowBotClockDone(HookBase()); }
 // (main.cpp PdBotShot).
 void PdHookBotShot(PPCRegister& r1, PPCRegister& r28) { PdBotShot(HookContext(), HookBase(), r1.u32, r28.u32); }
 
-// TEMP_CRASH: the room renderer sub_820D9EA0 before it loads the visible-room count.
-void PdHookTempRoomCount() { PdTempRoomCount(HookBase()); }
-
-// TEMP_BOTS: botinv_tick's entry (sub_820CC318, r3 = the chr): a simulant a test made
-// hold one weapon (`botgive`, pd_chr.h) skips its weapon choice (return_on_true).
-bool PdHookBotInvTick(PPCRegister& r3) { return pd::chr::IsForced(HookBase(), r3.u32); }
-
-// TEMP_BOTS: botinv_switch_to_weapon's entry (sub_820CBC58; r3 chr, r4 weapon, r5
-// function): logs a simulant taking a custom weapon.
-void PdHookBotSwitchLog(PPCRegister& r3, PPCRegister& r4, PPCRegister& r5) {
-  // Every call counted, a line a second per simulant: how often the game asks for a switch
-  // (vanilla weapons and custom ones alike), and to what.
-  const uint8_t* base = HookBase();
-  const int bot = pd::chr::BotNumber(base, r3.u32);
-  if (bot < 0 || bot >= 8) return;
-  static uint32_t window[8] = {}, calls[8] = {};
-  const uint32_t frame = pd::player::LoadU32(base, pd::player::kLevelFrames);
-  ++calls[bot];
-  if (frame - window[bot] < 60 && frame >= window[bot]) return;
-  REXLOG_INFO("[TEMP_BOTS] bot {}: {} switch calls in the last second, now to weapon {} function {} (holds {})", bot,
-              calls[bot], int(r4.s32), int(r5.s32),
-              int(pd::player::LoadU32(base, pd::chr::AibotOf(base, r3.u32) + pd::chr::kAibotWeapon)));
-  window[bot] = frame;
-  calls[bot] = 0;
-}
-
-// TEMP_BOTS: chr_shoot (sub_8212EEF0) once it has the held weapon's gset (r10 = the gset
-// word: weapon, ..., function in the low byte; r28 = the chr): logs a simulant's shot
-// with a custom weapon (at most once a second per bot).
-void PdHookBotShotLog(PPCRegister& r10, PPCRegister& r28) {
-  const uint8_t* base = HookBase();
-  const uint32_t weapon = r10.u32 >> 24;
-  const int bot = pd::chr::BotNumber(base, r28.u32);
-  if (bot < 0 || bot >= 8 || !pd::custom::IsCustom(weapon)) return;
-  static uint32_t last[8] = {};
-  const uint32_t frame = pd::player::LoadU32(base, pd::player::kLevelFrames);
-  if (frame - last[bot] < 60 && frame >= last[bot]) return;
-  last[bot] = frame;
-  REXLOG_INFO("[TEMP_BOTS] bot {} shoots weapon {} function {} - {}", bot, weapon, r10.u32 & 0xFF,
-              pd::chr::DescribeBot(base, bot));
-}
-
 // ---- Custom weapons (pd_custom_weapons.h) ------------------------------------------
 // A few generic hooks, each placed at several addresses (perfect_dark_config.toml,
 // "Custom weapons"). Each passes one register: the weapon number being checked.
#endif
