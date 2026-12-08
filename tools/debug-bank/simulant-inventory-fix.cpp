// Debug code of the simulant inventory fix (branch simulant-inventory-fix: the NULL guard
// PdHookBotPickupNoSlot at 0x820CB1F0, main.cpp PdBotPickupNoSlot). Not built; kept only
// so the code can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Simulant inventory fix: move the TEMP_INVFULL debug code to the debug bank").
//
// What for (TEMP_INVFULL test switches, off by default):
// - pd_temp_bot_maxitems (int, 0 = the game's 10): each simulant's inventory slots. Hook
//   PdHookTempBotMaxItems at 0x820CA5B4, before bot setup's `bl botinv_init`
//   (sub_820CC868; r4 = the slots, `li r4,10` at 0x820CA5AC), toml registers ["r4"].
//   With 1, a simulant's 2nd different weapon meets a full inventory within seconds.
// - pd_temp_inv_guard_off (bool): the guard does nothing, so the host crashes as in the
//   2026-12-07 friends session (write to guest 0x00000006, guest lr 820CB1F0).
//
// The scenario that used them, invfull, is in simulant-inventory-fix-scenarios/ beside
// this file: with -ExtraArgs pd_temp_bot_maxitems=1 it ran 4 minutes with 34 guarded
// pickups; adding pd_temp_inv_guard_off brought the crash back 5 s into the match.
// invfull-handson (no switches) is still in tools/test-scripts/.
//
// Below: the cleanup's diff of src/main.cpp, src/perfect_dark_hooks.cpp and
// perfect_dark_config.toml ('-' lines were removed, '+' lines replaced them).
/*
diff --git a/perfect_dark_config.toml b/perfect_dark_config.toml
index 4f39aac..8663872 100644
--- a/perfect_dark_config.toml
+++ b/perfect_dark_config.toml
@@ -977,13 +977,6 @@ name = "PdHookBotPickupNoSlot"
 registers = ["r3", "r29", "r30"]
 jump_address_on_true = 0x820CB1F8
 
-# TEMP_INVFULL: a simulant's inventory size (pd_temp_bot_maxitems), before bot setup's
-# `bl botinv_init` (sub_820CC868) at 0x820CA5B4, r4 = the number of slots (10).
-[[midasm_hook]]
-address = 0x820CA5B4
-name = "PdHookTempBotMaxItems"
-registers = ["r4"]
-
 # ---- Waypoints: rooms with more than 255 (pd_waypoints.h) ---------------------------
 
 # A room's waypoint count is a u8 (struct room +9) and wraps past 255 (Spires' atria
diff --git a/src/main.cpp b/src/main.cpp
index 671cad6..4029258 100644
--- a/src/main.cpp
+++ b/src/main.cpp
@@ -3683,22 +3683,8 @@ void PdSimsMove(PPCContext& ctx, uint8_t* base, bool owner, uint32_t chr, uint32
 // slots never fill 10; our 16 can. With the guard the store is skipped: the simulant just
 // doesn't keep that weapon. Called from botinv_give_prop (PdHookBotPickupNoSlot);
 // returns true to skip the store.
-
-// TEMP_INVFULL: a smaller inventory (fills sooner) and the guard switched off, to show the
-// crash and the fix in a scripted match.
-REXCVAR_DEFINE_INT32(pd_temp_bot_maxitems, 0, "PerfectDark",
-                     "TEMP_INVFULL: each simulant's inventory slots (0 = the game's 10)");
-REXCVAR_DEFINE_BOOL(pd_temp_inv_guard_off, false, "PerfectDark",
-                    "TEMP_INVFULL: no guard for a simulant's full inventory (the host crashes)");
-
-int32_t PdTempBotMaxItems(int32_t game_value) {  // TEMP_INVFULL
-  const int32_t wanted = REXCVAR_GET(pd_temp_bot_maxitems);
-  return wanted > 0 ? wanted : game_value;
-}
-
 bool PdBotPickupNoSlot(const uint8_t* base, uint32_t chr, uint32_t weapon, uint32_t item) {
-  if (item != 0) return false;                         // the weapon got a slot: as the game
-  if (REXCVAR_GET(pd_temp_inv_guard_off)) return false;  // TEMP_INVFULL
+  if (item != 0) return false;  // the weapon got a slot: as the game
   REXLOG_INFO("[sims] inventory full: simulant {} could not keep weapon 0x{:02X}",
               pd::chr::BotNumber(base, chr), weapon);
   return true;
diff --git a/src/perfect_dark_hooks.cpp b/src/perfect_dark_hooks.cpp
index 840c579..808c83e 100644
--- a/src/perfect_dark_hooks.cpp
+++ b/src/perfect_dark_hooks.cpp
@@ -98,7 +98,6 @@ void PdSlowBotClockDone(uint8_t* base);
 void PdSimsMove(PPCContext& ctx, uint8_t* base, bool owner, uint32_t chr, uint32_t aibot);
 void PdSimsScoreWeapon(const uint8_t* base, uint32_t chr, uint32_t weapon, uint32_t* score);
 bool PdBotPickupNoSlot(const uint8_t* base, uint32_t chr, uint32_t weapon, uint32_t item);
-int32_t PdTempBotMaxItems(int32_t game_value);  // TEMP_INVFULL
 void PdSimsNoteDamage(const uint8_t* base, uint32_t victim, uint32_t attacker_prop);
 
 namespace {
@@ -1210,9 +1209,6 @@ bool PdHookBotPickupNoSlot(PPCRegister& r3, PPCRegister& r29, PPCRegister& r30)
   return PdBotPickupNoSlot(HookBase(), r29.u32, r30.u32, r3.u32);
 }
 
-// TEMP_INVFULL: before bot setup's `bl botinv_init` (0x820CA5B4, r4 = the slots, 10).
-void PdHookTempBotMaxItems(PPCRegister& r4) { r4.u64 = uint32_t(PdTempBotMaxItems(r4.s32)); }
-
 // ---- Rooms with more than 255 bot waypoints (pd_waypoints.h) ----
 // setup_load_waypoints (sub_821F06A0): before it resets the rooms' counts
 // (0x821F07F4), at each `numwaypoints++` (0x821F08C8, r30 = the room), and at its
*/
