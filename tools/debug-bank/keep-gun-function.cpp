// Debug code of the remembered gun functions (branch keep-gun-function, setting
// pd_keep_gun_function). Not built; kept only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Keep gun function: move the TEMP_GUNFUNC debug code to the debug bank").
//
// What for (TEMP_GUNFUNC log lines, always on while they existed):
// - "[gunfunc] kept at <respawn|death|weapon removal> for player N: 6 bytes": which
//   clear of the gunfuncs bits (player config +199) was skipped, for which player
//   (g_Vars currentplayernum, +1196, the index the clearing loops use) and the bits
//   kept. It showed the respawn clear runs on every PC for every player, at the match
//   start too. To tell the sites apart, each address had its own hook name:
//   PdHookKeepGunFuncRespawn 0x820FDAF4, PdHookKeepGunFuncDeath 0x82172BFC,
//   PdHookKeepGunFuncRemove 0x82107064 (after the cleanup: one PdHookKeepGunFunc).
// - "[gunfunc] sync: sent weapon W, copy holds H" (PdHookGunFuncSyncWeapon,
//   0x82180B68): each frame a remote player's gun sync arrived while this PC's copy of
//   the player still held another weapon (~15 frames after a respawn's switch).
//
// The scenario that read them, gunfunc, is still in tools/test-scripts/.
//
// Below: the cleanup's diff of src/perfect_dark_hooks.cpp and perfect_dark_config.toml
// ('-' lines were removed, '+' lines replaced them).
/*
diff --git a/perfect_dark_config.toml b/perfect_dark_config.toml
index d4d0f8f..813b15e 100644
--- a/perfect_dark_config.toml
+++ b/perfect_dark_config.toml
@@ -380,21 +380,21 @@ jump_address_on_true = 0x82109610
 # loop (loc_820FDAF8); r11 and ctr, which only the loop uses, are reloaded after it.
 [[midasm_hook]]
 address = 0x820FDAF4
-name = "PdHookKeepGunFuncRespawn"
+name = "PdHookKeepGunFunc"
 jump_address_on_true = 0x820FDB00
 
 # sub_82172B00, the gun reset run on death: past its 6-byte zeroing loop
 # (loc_82172C00) to the function's own exit.
 [[midasm_hook]]
 address = 0x82172BFC
-name = "PdHookKeepGunFuncDeath"
+name = "PdHookKeepGunFunc"
 jump_address_on_true = 0x82172C08
 
 # inv_remove_item (sub_82106FE8): past the store that clears the held weapon's bit
 # (`stbx r8,r10,r9`) to where both of its paths meet (r11 is still the player).
 [[midasm_hook]]
 address = 0x82107064
-name = "PdHookKeepGunFuncRemove"
+name = "PdHookKeepGunFunc"
 jump_address_on_true = 0x8210707C
 
 # The gun sync of a remote player (sub_821807A0) applies the received "2nd function"
diff --git a/src/perfect_dark_hooks.cpp b/src/perfect_dark_hooks.cpp
index ee227e6..8f6c08f 100644
--- a/src/perfect_dark_hooks.cpp
+++ b/src/perfect_dark_hooks.cpp
@@ -446,31 +446,15 @@ bool PdHookKeepPoisonOnRespawn(PPCRegister& r11) {
 // Remembered gun functions (pd_keep_gun_function, main.cpp). Each player config
 // (0x82641950, 216 bytes each) holds gunfuncs at +199: 6 bytes, one bit per weapon,
 // bit (weapon - 1), set = the 2nd function. Three places clear them that the N64
-// did not have; each hook is placed just before the clearing store(s) and, when
-// it returns true, the config's jump goes past them.
-//   PdHookKeepGunFuncRespawn: bondstartnewlife (sub_820FDA68), the respawn, before
-//     its 6-byte zeroing loop.
-//   PdHookKeepGunFuncDeath: sub_82172B00, the gun reset that the death (sub_820FD1F0,
-//     "KILL DA MENU!") and the dead player's tick (sub_820FF678) call, before its
-//     6-byte zeroing loop.
-//   PdHookKeepGunFuncRemove: inv_remove_item (sub_82106FE8), before the store that
-//     clears the HELD weapon's bit whenever any weapon leaves the inventory.
+// did not have; the hook is placed just before each one's clearing store(s) and,
+// when it returns true, the config's jump goes past them:
+//   - bondstartnewlife (sub_820FDA68), the respawn: its 6-byte zeroing loop;
+//   - sub_82172B00, the gun reset that the death (sub_820FD1F0, "KILL DA MENU!")
+//     and the dead player's tick (sub_820FF678) call: its 6-byte zeroing loop;
+//   - inv_remove_item (sub_82106FE8): the store that clears the HELD weapon's bit
+//     whenever any weapon leaves the inventory.
 // The clear at the start of a match (lv_init's sub_821810C8) is left alone.
-static bool KeepGunFunc(const char* site) {
-  uint8_t* base = HookBase();
-  if (!PdKeepGunFunction(base)) return false;
-  // TEMP_GUNFUNC: which clear was skipped, for whom, and the bits it kept. The
-  // clearing loops index the configs by g_Vars currentplayernum (+1196).
-  const uint32_t num = LoadU32(base, 0x82648BF8 + 1196);
-  const uint8_t* bits = base + 0x82641950 + (num & 7) * 216 + 199;
-  REXLOG_INFO("[gunfunc] kept at {} for player {}: {:02X} {:02X} {:02X} {:02X} {:02X} {:02X}",
-              site, num, bits[0], bits[1], bits[2], bits[3], bits[4], bits[5]);
-  return true;
-}
-
-bool PdHookKeepGunFuncRespawn() { return KeepGunFunc("respawn"); }
-bool PdHookKeepGunFuncDeath() { return KeepGunFunc("death"); }
-bool PdHookKeepGunFuncRemove() { return KeepGunFunc("weapon removal"); }
+bool PdHookKeepGunFunc() { return PdKeepGunFunction(HookBase()); }
 
 // The gun sync of a remote player (sub_821807A0), right after it reads the weapon
 // this PC's copy of the player holds into r9. The sender packed its held weapon
@@ -484,9 +468,6 @@ void PdHookGunFuncSyncWeapon(PPCRegister& r1, PPCRegister& r9) {
   uint8_t* base = HookBase();
   if (!PdKeepGunFunction(base)) return;
   const uint8_t sent = base[r1.u32 + 84 + 3];  // the word's low byte (big-endian)
-  if (sent == uint8_t(r9.u32)) return;
-  // TEMP_GUNFUNC: how often the copy lags.
-  REXLOG_INFO("[gunfunc] sync: sent weapon {}, copy holds {}", sent, uint8_t(r9.u32));
   r9.u64 = sent;
 }
 
*/
