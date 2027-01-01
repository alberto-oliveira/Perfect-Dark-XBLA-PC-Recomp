// Perfect Dark XBLA PC Recomp - the codegen hooks named in perfect_dark_config.toml.
//
// The recompiled code is generated from the player's own default.xex, so the port's
// changes to the game cannot be edits to it: each is a hook that ReXGlue's codegen
// calls at a guest address. The registers a hook lists in the config are passed by
// reference; a hook that returns bool decides the config's return or jump. The
// behaviour itself lives in main.cpp and perfect_dark_app.h; these are the glue.

#include "generated/default/perfect_dark_init.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>

#include <rex/system/kernel_state.h>
#include <rex/system/thread_state.h>

#include "pd_crossbow.h"        // the Detonator Crossbow
#include "pd_custom_weapons.h"
#include "pd_ricochet.h"        // geometry of a shot, struct beam
#include "pd_shredder.h"        // the Shredder
#include "pd_dart.h"            // the Charge Dart Rifle
#include "pd_riposte.h"         // the Riposte
#include "pd_psg.h"             // the PSG
#include "pd_fence.h"           // the Thunder Fence
#include "pd_scorpion.h"        // the Scorpion
#include "pd_pulsar.h"          // the orb launcher
#include "pd_gas.h"             // the gas weapon
#include "pd_hijack.h"          // the Hijack
#include "pd_beetle.h"          // the Beetle
#include "pd_hydra.h"           // the Hydra
#include "pd_argos.h"           // the Argos R1
#include "pd_slow.h"            // the Slow Gun
#include "pd_chameleon.h"       // the Chameleon
#include "pd_sniper.h"          // the sniper's camo (it shares the Chameleon's cloak hooks)
#include "pd_swap.h"            // the Swap Mine
#include "pd_phantom.h"         // the Phantom and its Wraith Hands
#include "pd_file_override.h"   // custom gun models: loose files over packed ones
#include "pd_perfect_heads.h"   // photo faces as Perfect Heads
#include "pd_outfits.h"         // custom outfits (new bodies)
#include "pd_chr.h"             // simulants
#include "pd_waypoints.h"       // rooms with more than 255 bot waypoints
#include "pd_ragdoll.h"         // ragdolls
#include "pd_sim_profiles.h"    // character customization: simulant names
#include "pd_drone.h"            // the Drone
#include "pd_gemini.h"           // Gemini
#include "pd_net_msg.h"         // the custom network message
#include "pd_throws.h"          // throws that arrive twice

// main.cpp
bool PdSkipArcadeLogo();
bool PdN64Poison(const uint8_t* base);
int16_t PdN64PoisonRespawnCap();
bool PdKeepGunFunction(const uint8_t* base);
int32_t PdLegalScreenTicks();
bool PdSmoothGameClock();
uint32_t PdOsCountStep(uint32_t real_step);
void PdNoteGameFrame(uint8_t* base);
uint64_t PdTimerMicroseconds(uint64_t ticks);
void PdGpuWaitBackoff();
bool PdIdleSleep();
void PdNetFrameWaitBackoff();
bool PdMenuSkipScanWanted(uint32_t dialog);
void PdFacePickOnGameThread(uint32_t dialog);
void PdMenuSkipNote(uint32_t item, uint32_t skipped);
bool PdExtraAllCheats();
bool PdExtraAllMultiplayer();
bool PdMixHeads();
bool PdSimsRandomLook();
bool PdSimsRandomBehaviours();
bool PdDefaultAutoAim();
uint32_t PdRoomBrightnessFloor(uint32_t brightness);
uint32_t PdAtmoBrightness(uint8_t* base, uint32_t brightness, int32_t room);  // map atmospheres
bool PdAtmoObjects(uint8_t* base, uint32_t r9, float game_alpha);
bool PdStageLookOn();
void PdAtmoEnv(uint8_t* base, uint32_t& stage, uint32_t& allowoverride);
bool PdAspect43();
float PdDarkRoomObjectVisibility();
void PdViewBobHold(uint8_t* base, uint32_t sp);
int64_t PdMpUpdateRate();
int64_t PdMpUpdateRateMin();
int64_t PdMpFacingDelayMs();
uint32_t PdNetLocalInput(uint32_t input);
void PdNetLookReceive(uint32_t record, uint32_t input);
void PdNetLookSend(uint32_t input, uint32_t frame);
void PdNetLookApply(uint32_t pad);
void PdMpChooseTrack(PPCContext& ctx, uint8_t* base);
void PdSetupCreateProps(PPCContext& ctx, uint8_t* base);
bool PdWeaponByLocation(const uint8_t* base, int32_t location, uint32_t* entry);
void PdPropEnable(PPCContext& ctx, uint8_t* base, uint32_t prop);
void PdRemotePickupTaken(PPCContext& ctx, uint8_t* base, uint32_t prop);
bool PdMakeCrate(uint8_t* base, uint32_t crate_obj, int quantity);
uint32_t PdSoloStageSetup(PPCContext& ctx, uint8_t* base, uint32_t loaded);
void PdSoloStagePads(uint8_t* base, uint32_t loaded);
void PdDrawingBuffers(uint8_t* base);
uint32_t PdStageNameText(const uint8_t* base, uint32_t offset, uint32_t text);
void PdMapGravity(PPCRegister& f13, PPCRegister& r11);
bool PdLandsSoftly(const uint8_t* base, uint32_t player);
void PdSaneHead(uint8_t* base, uint32_t sp);
void PdHeadAnimStart(uint8_t* base, uint32_t model, uint32_t root);
void PdDoorSlide(uint8_t* base, uint32_t door);
uint32_t PdMapSky(PPCContext& ctx, uint8_t* base, uint32_t skybox);
uint32_t PdArenaRowLabel(PPCContext& ctx, uint8_t* base);
bool PdRandomArena(uint32_t* stage);
uint32_t PdScorpGunTexture(uint32_t texture, bool skinned);
uint32_t PdHijackGunTexture(uint32_t texture, bool skinned);

void PdXbowBoltCreated(uint8_t* base, uint32_t obj);
bool PdXbowBoltTick(PPCContext& ctx, uint8_t* base, uint32_t prop, uint32_t obj);

void PdTestPlayerTick(PPCContext& ctx, uint8_t* base);
bool PdDroneMatrices(const uint8_t* base, uint32_t obj);
void PdDroneFiring(uint8_t* base, uint32_t obj);
uint32_t PdDroneDeployCheck(uint32_t weapon);
void PdDroneReplaceBlast(PPCContext& ctx, uint8_t* base, PPCRegister& pos, PPCRegister& rooms, uint32_t prop);
void PdShotCreated(PPCContext& ctx, uint8_t* base);
uint32_t PdRenderBeams(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdDartGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdPhantomGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdPsgGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdFenceGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdScorpGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdPulsarGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdSlowGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
double PdCustomPower(const uint8_t* base, uint32_t gset, double damage);
double PdSnipeDamage(const uint8_t* base, uint32_t gset, uint32_t hitpart, uint32_t* damage_shield, double damage);
double PdSnipeShotSpread(const uint8_t* base, uint32_t player, double spread);
bool PdSnipePierceShield(uint8_t* base, uint32_t sp, uint32_t chr, double damage, double health_amount);
bool PdSnipeZoom(uint8_t* base, uint32_t sp, uint32_t gvars);
void PdSnipeGlass(uint8_t* base, uint32_t obj, uint32_t weapon, uint32_t playernum);
double PdSnipeCamoDamage(const uint8_t* base, uint32_t chr, double damage);
void PdSnipeShotSound(PPCContext& ctx, uint8_t* base, uint32_t gset, uint32_t handle);
void PdSlowHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blur_code, uint32_t r3, uint32_t r4);
void PdSlowHitEntry(uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_t r3, uint32_t r4);
bool PdSwapPress(uint8_t* base, uint32_t player);
uint32_t PdSwapCredit(uint8_t* base, uint32_t shooter);
void PdSwapMineMade(uint8_t* base, uint32_t obj);
void PdPhantomOrbMade(uint8_t* base, uint32_t obj);
void PdPhantomOrbMoved(uint8_t* base, uint32_t obj);
bool PdPhantomThrowVelocity(PPCContext& ctx, uint8_t* base, uint32_t sp, uint32_t gset, pd::player::Vec* velocity);
bool PdPhantomNoDrop(uint32_t weapon);
bool PdPhantomBotInvLocked(const uint8_t* base, uint32_t chr);
uint32_t PdPhantomWalkTypes(uint8_t* base, uint32_t types);
void PdPhantomDeathRecord(uint8_t* base, int32_t attacker, int32_t victim);
double PdPhantomDamage(uint8_t* base, uint32_t chr, uint32_t gset, uint32_t attacker_prop, double damage);
bool PdGeminiStops(const uint8_t* base, int attacker, int victim);
uint32_t PdDartTrigger(uint8_t* base, uint32_t trigger);
void PdGasSees(const uint8_t* base, uint32_t viewer, uint32_t target, uint32_t& seen);
uint32_t PdGasGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdArgosGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
void PdGasAimed(uint8_t* base, uint32_t player);
uint32_t PdRiposteTrigger(uint8_t* base, uint32_t trigger);
uint32_t PdPsgTrigger(uint8_t* base, uint32_t trigger);
int32_t PdPsgBotInterval(const uint8_t* base, int32_t recoil);
bool PdPsgPress(const uint8_t* base, uint32_t player);
bool PdGeminiPress(const uint8_t* base, uint32_t player);
void PdGeminiFunctionButton(uint8_t* base, uint32_t player);
uint32_t PdFenceTrigger(uint8_t* base, uint32_t trigger);
uint32_t PdScorpTrigger(uint8_t* base, uint32_t trigger);
bool PdFencePress(const uint8_t* base, uint32_t player);
void PdFenceNoteShot(uint8_t* base, int n, const pd::player::Vec& from, const pd::player::Vec& to);
void PdFenceWalk(uint8_t* base, uint32_t delta);
uint32_t PdPulsarTrigger(uint8_t* base, uint32_t trigger);
uint32_t PdGasTrigger(uint8_t* base, uint32_t trigger);
uint32_t PdArgosTrigger(uint8_t* base, uint32_t trigger);
void PdArgosNoteBoom(const pd::player::Vec& at, float radius);
uint32_t PdHijackTrigger(uint8_t* base, uint32_t trigger);
uint32_t PdBeetleTrigger(uint8_t* base, uint32_t trigger);
void PdBeetleAim(PPCContext& ctx, uint8_t* base);
bool PdBeetleFull(const uint8_t* base);
bool PdBeetleSeesThrough(const uint8_t* base);
bool PdBeetleViewPicture(const uint8_t* base);
uint32_t PdBeetleCamera(PPCContext& ctx, uint8_t* base, uint32_t at);
void PdBeetleWalk(uint8_t* base, uint32_t move);
void PdBeetleNoteBoom(const pd::player::Vec& at, float radius);
uint32_t PdHijackJam(uint8_t* base, uint32_t trigger);
void PdHijackBotFiring(const uint8_t* base, uint32_t chr, uint32_t& firing);
uint32_t PdHijackGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
void PdGasPickedUp(PPCContext& ctx, uint8_t* base);
void PdGasNoteBoom(const pd::player::Vec& at, float radius, int type);
uint32_t PdHydraTrigger(uint8_t* base, uint32_t trigger);
void PdHydraTouch(const uint8_t* base, uint32_t chr, uint32_t gset, uint32_t attacker_prop);
uint32_t PdHydraGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdDroneGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
bool PdXbowDizzy(const uint8_t* base, uint32_t gset);
void PdPulsarNoteShot(const uint8_t* base, int n, const pd::player::Vec& from, const pd::player::Vec& to);
void PdRiposteNote(const uint8_t* base, uint32_t chr, uint32_t gset, uint32_t attacker_prop, uint32_t shield);
bool PdRiposteHitEntry(const uint8_t* base, int attacker, int victim, double health, bool here);
bool PdRiposteStopsHere(const uint8_t* base, uint32_t chr, uint32_t attacker_prop, uint32_t hitpart, double damage);
double PdRiposteBlast(const uint8_t* base, uint32_t chr, uint32_t attacker_prop, uint32_t at, double damage);
int32_t PdRiposteBotInterval(int32_t recoil);
void PdDartNoPush(uint8_t* base, uint32_t sp, int attacker);
void PdDartWalk(uint8_t* base, uint32_t move);
void PdDartSeenGun(const uint8_t* base, uint32_t chr, uint32_t obj, uint32_t model);
double PdGeminiImmune(const uint8_t* base, uint32_t chr, uint32_t attacker_prop, double damage);
bool PdPhantomBlastImmune(const uint8_t* base, uint32_t chr);
int32_t PdPhantomAlpha(const uint8_t* base, uint32_t chr, int32_t alpha);
bool PdPhantomOnRadar(const uint8_t* base, uint32_t chr);
uint32_t PdPhantomBlastColour(const uint8_t* base, uint32_t exp, uint32_t colour);
uint32_t PdPhantomFireTable(PPCContext& ctx, uint8_t* base, uint32_t exp, uint32_t table);
void PdPhantomWantFire(PPCContext& ctx, uint8_t* base);
bool PdDronePress(uint8_t* base, uint32_t player);
uint32_t PdSlowChargeDrain(uint8_t* base, uint32_t hand, uint32_t loaded, uint32_t level);
void PdSlowMoveClock(uint8_t* base);
void PdSlowGunClock(uint8_t* base);
void PdSlowGunClockDone(uint8_t* base);
void PdSlowBotClock(uint8_t* base, uint32_t prop);
void PdBotShot(PPCContext& ctx, uint8_t* base, uint32_t sp, uint32_t chr);
void PdSlowBotClockDone(uint8_t* base);
void PdSimsMove(PPCContext& ctx, uint8_t* base, bool owner, uint32_t chr, uint32_t aibot);
void PdSimsScoreWeapon(const uint8_t* base, uint32_t chr, uint32_t weapon, uint32_t* score);
bool PdBotPickupNoSlot(const uint8_t* base, uint32_t chr, uint32_t weapon, uint32_t item);
void PdSimsNoteDamage(const uint8_t* base, uint32_t victim, uint32_t attacker_prop);
void PdSimTune(uint8_t* base, uint32_t chr, bool aim);
void PdSimUntune(uint8_t* base, bool aim);
double PdSimRunSpeed(const uint8_t* base, uint32_t chr, double speed);
uint8_t PdTraitSite(const uint8_t* base, uint32_t config, int group);

namespace {
// The calling guest thread's full context and guest memory, for a hook that needs
// more than its registers.
PPCContext& HookContext() {
  return *rex::runtime::ThreadState::Get()->context();
}
uint8_t* HookBase() {
  return rex::system::kernel_state()->memory()->virtual_membase();
}
uint32_t LoadU32(uint8_t* base, uint32_t address) {
  uint32_t value;
  std::memcpy(&value, base + address, 4);
  return __builtin_bswap32(value);
}
void StoreU8(uint8_t* base, uint32_t address, uint8_t value) {
  base[address] = value;
}
}  // namespace

// ---- Custom gun models: loose files over packed ones (pd_file_override.h) ---------

// Entry of the archive's size function (sub_822549A0) and of its load-to-new-buffer
// function (sub_82254BE0): before the game reads any size from the entry table, the
// loose files' sizes are written into it.
void PdHookFileOverrideTable() {
  pd::fileoverride::PatchTable(HookBase());
}

// sub_822549C0's read path (0x82254A64; r31 = file id, r27 = destination; its lock is
// held): true when the loose file was copied, and the guest jumps to the function's
// "unlock, return 1" exit.
bool PdHookFileOverrideServe(PPCRegister& r27, PPCRegister& r31) {
  return pd::fileoverride::Serve(HookBase(), r31.u32, r27.u32);
}

// sub_8224B828 right after `bl sub_82262D60` opened Textures.raw: texture slots from
// tex_XXXX.hdr files get their new size and D3D header.
void PdHookTextureSlots() {
  pd::fileoverride::PatchTextureSlots(HookBase());
}

// Right after the texture manager inflated a texture into GPU memory: streamed
// textures (sub_82263470, r29 = texels) and resident ones at start-up (sub_82262D60,
// r28 = texels); r30 = texture number * 52 in both. Loose texels go over it.
void PdHookTextureOverrideStreamed(PPCRegister& r29, PPCRegister& r30) {
  pd::fileoverride::ServeTexture(HookBase(), r30.u32, r29.u32);
}
void PdHookTextureOverrideResident(PPCRegister& r28, PPCRegister& r30) {
  pd::fileoverride::ServeTexture(HookBase(), r30.u32, r28.u32);
}

// ---- Start-up ---------------------------------------------------------------------

bool PdHookSkipArcadeLogo() {
  return PdSkipArcadeLogo();
}

// After titleTickLegal's `cmpwi cr6,r11,180`.
void PdHookLegalScreenCompare(PPCRegister& r11, PPCCRRegister& cr6, PPCXERRegister& xer) {
  cr6.compare<int32_t>(r11.s32, PdLegalScreenTicks(), xer);
}

// ---- Game clock and CPU use -------------------------------------------------------

// osGetCount after `lwz r11,92(r1)` (r11 = the counter units since the last call).
// True jumps to 0x8224FC44 with r11 = the new total, as the game's own path does.
bool PdHookOsGetCount(PPCRegister& r9, PPCRegister& r10, PPCRegister& r11) {
  uint8_t* base = HookBase();
  PdNoteGameFrame(base);
  if (!PdSmoothGameClock()) return false;
  r9.s64 = -2107310080;  // 0x82650000
  r11.u64 = PdOsCountStep(r11.u32);
  r10.u64 = LoadU32(base, r9.u32 + 8340);
  r11.u64 = r10.u64 + r11.u64;
  return true;
}

void PdHookTimerR3FromR9(PPCRegister& r3, PPCRegister& r9) {
  r3.u64 = PdTimerMicroseconds(r9.u64);
}
void PdHookTimerR7FromR9(PPCRegister& r7, PPCRegister& r9) {
  r7.u64 = PdTimerMicroseconds(r9.u64);
}
void PdHookTimerR3FromR10(PPCRegister& r3, PPCRegister& r10) {
  r3.u64 = PdTimerMicroseconds(r10.u64);
}

void PdHookGpuWaitBackoff() {
  PdGpuWaitBackoff();
}

// Before `bl Sleep(0)`: true skips the call, with Sleep's result 0.
bool PdHookIdleSleep(PPCRegister& r3) {
  if (!PdIdleSleep()) return false;
  r3.u64 = 0;
  return true;
}

// After the frame wait's `cmplw cr6,r9,r6` (sub_8214D6C8): it goes round again while
// the frames counted (r9) are short of the step the game wants (r6). Only the network
// clock's path waits for real time (g_Vars+0x731 set); the local one never turns.
void PdHookNetFrameWait(PPCRegister& r9, PPCRegister& r6) {
  if (r9.u32 < r6.u32 && HookBase()[0x82648BF8 + 0x731]) PdNetFrameWaitBackoff();
}

// ---- Controls ---------------------------------------------------------------------

// The three Auto-Aim hooks do nothing when pd_default_auto_aim is on: the game's
// own values (Auto-Aim on) stand.
// After `ori r9,r11,2`: the Auto-Aim bit stays off.
void PdHookAutoAimOffR9(PPCRegister& r9, PPCRegister& r11) {
  if (PdDefaultAutoAim()) return;
  r9.u64 = r11.u64 & ~uint64_t(2);
}
// After `li r4,1` (default control settings): Auto-Aim off.
void PdHookAutoAimOffR4(PPCRegister& r4) {
  if (PdDefaultAutoAim()) return;
  r4.s64 = 0;
}
// After `ori r11,r11,9130` (a new profile's controls; 9130 includes Auto-Aim, 2): the
// bit is kept only if the stored flags at r29 already had it, as `| 9128` would.
void PdHookAutoAimOffProfile(PPCRegister& r11, PPCRegister& r29) {
  if (PdDefaultAutoAim()) return;
  const uint32_t stored = LoadU32(HookBase(), r29.u32);
  r11.u64 = (r11.u64 & ~uint64_t(2)) | (stored & 2);
}

// After the storage-device call: X does not open the selector.
void PdHookNoStorageSelector(PPCRegister& r3) {
  r3.u64 = 0;
}
// Replaces `beq cr6,0x82282a70` with an unconditional jump (the config's jump_address).
void PdHookNoStorageLegend() {}

// ---- Menus ------------------------------------------------------------------------

// The dialog tick's start: report which of the dialog's rows the game would skip
// (greyed out or hidden - sub_821C1F38, the test its own focus move uses), so the
// mouse never puts the highlight on one. Rows are the dialog's item array, 20 bytes each.
// Also where a photo face pick (P) is made: g_MpPlayerNum is the dialog's player here.
void PdHookMenuSkipScan(PPCRegister& r3) {
  const uint32_t dialog = r3.u32;
  PdFacePickOnGameThread(dialog);
  if (!dialog || !PdMenuSkipScanWanted(dialog)) return;
  uint8_t* base = HookBase();
  const uint32_t def = LoadU32(base, dialog + 0);
  const uint32_t items = def ? LoadU32(base, def + 8) : 0;
  for (uint32_t i = 0; items && i < 40; ++i) {
    const uint32_t item = items + i * 20;
    const uint32_t type = base[item];
    if (type == 0 || type == 29) break;
    PPCContext ctx = HookContext();
    ctx.r3.u64 = item;
    ctx.r4.u64 = dialog;
    sub_821C1F38(ctx, base);
    PdMenuSkipNote(item, ctx.r3.u32 != 0);
  }
}

// mpIsFeatureUnlocked / cheatIsUnlocked: true returns 1 at once while the extra is on.
bool PdHookAllMultiplayer(PPCRegister& r3) {
  if (!PdExtraAllMultiplayer()) return false;
  r3.u64 = 1;
  return true;
}
// 8 simulants online: at every match start, each PC runs the N64's
// challenge_perform_sanity_checks (sub_8219C850). Its last part reads the save's
// "8 simulants" unlock byte (g_MpFeaturesUnlocked[0x40], 0x826382E0) directly, not
// through the hooked check above, and when it is clear does chrslots &= 0x00FF:
// simulants 5-8 are removed, even after the host's lobby showed them. Always skipped
// (on every PC, so a friend whose save lacks the unlock keeps all 8 too); the game's
// own 12-character cap (8227F9FC) still applies.
bool PdHookKeepEightSims() {
  return true;
}
// Head and body mixing (pd_characters.h): the XBLA's "same character group" check
// sub_821D6CC0(mpheadnum, mpbodynum) answers 1, "they go together", for every pair.
bool PdHookMixHeads(PPCRegister& r3) {
  // A photo face (pd_perfect_heads.h) goes with any body; the game's check would read
  // past its head tables.
  if (r3.u32 >= pd::perfect_heads::kGameHeads) {
    r3.u64 = 1;
    return true;
  }
  if (!PdMixHeads()) return false;
  r3.u64 = 1;
  return true;
}
// Simulant names (pd_sim_profiles.h): the end of mp_generate_bot_names; the custom
// names go over the ones the game has just made.
void PdHookSimNames() {
  pd::sim_profiles::ApplyNames(HookBase());
}
// A simulant's tuning (main.cpp PdSimTune): its difficulty row scaled around the calls
// to bot_update_zero_angle (aim) and bot_tick_unpaused (shot delay), put back after.
void PdHookSimTuneAim(PPCRegister& r3) {
  PdSimTune(HookBase(), r3.u32, true);
}
void PdHookSimTuneReaction(PPCRegister& r3) {
  PdSimTune(HookBase(), r3.u32, false);
}
void PdHookSimUntuneAim() {
  PdSimUntune(HookBase(), true);
}
void PdHookSimUntuneReaction() {
  PdSimUntune(HookBase(), false);
}
// bot_calculate_max_speed's result (f1) for the chr in r31, scaled by its Run Speed.
void PdHookSimRunSpeed(PPCRegister& f1, PPCRegister& r31) {
  f1.f64 = PdSimRunSpeed(HookBase(), r31.u32, f1.f64);
}

// Traits (main.cpp PdTraitSite): each hook stands in for one "lbz rD,111(rA)", the
// load of a simulant's personality from its config (rA), and puts in rD what that
// check should see instead; the toml then jumps over the load. The "Same" versions
// are for the sites where rD and rA are one register.
bool PdHookTraitTargeting(PPCRegister& rd, PPCRegister& ra) {
  rd.u64 = PdTraitSite(HookBase(), ra.u32, pd::sim_profiles::kTargeting);
  return true;
}
bool PdHookTraitTargetingSame(PPCRegister& r) {
  r.u64 = PdTraitSite(HookBase(), r.u32, pd::sim_profiles::kTargeting);
  return true;
}
bool PdHookTraitSpeed(PPCRegister& rd, PPCRegister& ra) {
  rd.u64 = PdTraitSite(HookBase(), ra.u32, pd::sim_profiles::kSpeedTrait);
  return true;
}
bool PdHookTraitWeapons(PPCRegister& rd, PPCRegister& ra) {
  rd.u64 = PdTraitSite(HookBase(), ra.u32, pd::sim_profiles::kWeaponsTrait);
  return true;
}
bool PdHookTraitNerve(PPCRegister& rd, PPCRegister& ra) {
  rd.u64 = PdTraitSite(HookBase(), ra.u32, pd::sim_profiles::kNerve);
  return true;
}
bool PdHookTraitTurtleShieldSame(PPCRegister& r) {
  r.u64 = PdTraitSite(HookBase(), r.u32, -1);
  return true;
}

// ---- Character customization: photo faces as Perfect Heads (pd_perfect_heads.h) ----

// mp_get_phead_modeldef (sub_821D0B10, r3 = the slot), at its entry: a slot nobody has
// filled yet gets its face now, loaded with the model loader spawn uses
// (sub_82196A58, r3 = the N64 file), its rwdata size computed (sub_821957D0) as the
// game's own head path does before adding a head to its body: the Perfect Head path
// expects that done.
void PdHookPheadGet(PPCRegister& r3) {
  namespace ph = pd::perfect_heads;
  uint8_t* base = HookBase();
  if (r3.u32 >= uint32_t(ph::kSlots)) r3.u64 = ph::kSlots - 1;  // never past the table
  const int slot = int(r3.u32);
  const uint32_t at = ph::kSlotTable + uint32_t(slot) * 4;
  if (ph::LoadU32(base, at)) return;
  const uint32_t file = ph::FileOf(base, slot);
  PPCContext c = HookContext();
  c.r3.u64 = file;
  sub_82196A58(c, base);
  const uint32_t def = c.r3.u32;
  if (def) {
    c = HookContext();
    c.r3.u64 = def;
    sub_821957D0(c, base);
    ph::StoreU32(base, at, def);
  }
  REXLOG_INFO("[faces] Perfect Head slot {} (\"{}\"): file 0x{:X} -> modeldef 0x{:08X}", slot,
              ph::FaceOf(slot).name, file, def);
}

// Player spawn, just after it asked for the slot (r29 = the slot): the head number it
// keeps (its stack +80, later the chr's +6, used to look the head up in
// g_HeadsAndBodies) becomes the face's donor instead of the slot number, so the rest
// of the spawn treats the face as that head with its own model.
void PdHookPlayerPerfectHead(PPCRegister& r1, PPCRegister& r29) {
  namespace ph = pd::perfect_heads;
  ph::StoreU32(HookBase(), r1.u32 + 80, ph::FaceOf(int(r29.u32)).donor);
}

// Simulant spawn (sub_820CA048) turns its head number (config +15) into a head with
// g_MpHeads (sub_821CD978) and has no Perfect Head case (the N64's bots had none).
// Just after that lookup (r3 = the head, r25 = the simulant's slot x 116), a face
// becomes -1 - its slot, which chr model setup (sub_82144DB8) takes to mean "Perfect
// Head slot", as player spawn does for players. A number past the slots: the default
// donor head.
void PdHookSimPerfectHead(PPCRegister& r3, PPCRegister& r25) {
  namespace ph = pd::perfect_heads;
  const uint8_t head = HookBase()[pd::characters::kBotConfigs + r25.u32 + pd::characters::kConfigHead];
  if (head < ph::kGameHeads) return;
  const int slot = ph::SlotOfHead(head);
  r3.s64 = slot >= 0 ? -1 - int64_t(slot) : int64_t(ph::kDefaultDonor);
}

// ... and a little later the spawn keeps that head number in the chr (chr +6, a
// signed byte: "stb r30,6(r29)" at 0x820CA16C), where other simulant code looks it up
// in g_HeadsAndBodies: -1 reads outside it (a crash once the simulant met a player).
// Just after that store (r29 = the chr): the face's voice head (its donor, unless the
// donor's "male" bit is not the face's sex: the pain grunts go by that bit).
void PdHookSimPerfectHeadChr(PPCRegister& r29, PPCRegister& r25) {
  namespace ph = pd::perfect_heads;
  uint8_t* base = HookBase();
  const uint8_t head = base[pd::characters::kBotConfigs + r25.u32 + pd::characters::kConfigHead];
  if (head < ph::kGameHeads) return;
  base[r29.u32 + 6] = ph::VoiceHead(base, ph::SlotOfHead(head));
}

// The player's chr keeps a head number too (chr +6), written twice: by player spawn
// (0x820F6F30, from the head PdHookPlayerPerfectHead made the donor's) and, once per
// stage, at the end of player init (sub_821016C0, 0x821021B8), straight from
// player_choose_body_and_head, which answers a face with its slot (head - 74): the
// pain grunts then went by g_HeadsAndBodies[slot] (slot 4 is Joanna's head). Just
// after each store: a face's voice head, as for simulants.
static void PdPlayerFaceVoice(uint32_t chr) {
  namespace ph = pd::perfect_heads;
  uint8_t* base = HookBase();
  const int slot = ph::CurrentPlayerFace(base);
  if (slot < 0 || chr == 0) return;
  base[chr + 6] = ph::VoiceHead(base, slot);
}
void PdHookPlayerSpawnFaceVoice(PPCRegister& r29) { PdPlayerFaceVoice(r29.u32); }
void PdHookPlayerInitFaceVoice(PPCRegister& r4) { PdPlayerFaceVoice(r4.u32); }

// Leaving Player Setup reloads the player's config from the gamer profile
// (sub_821CF4C8). At 0x821CF58C, r10 = the head just read: one past the game's heads
// sends it into the cut camera code, which sets it to 0 when no camera file is named.
// A face's head jumps over that (to 0x821CF68C) and stays.
bool PdHookProfileFaceHead(PPCRegister& r10) {
  const uint32_t head = r10.u32 & 0xFF;
  return head >= pd::perfect_heads::kGameHeads &&
         head < pd::perfect_heads::kGameHeads + uint32_t(pd::perfect_heads::Count());
}

// The head carousel's count (sub_821CD950 returns 73 or 74), at its blr: the faces
// come after the game's 74 heads.
void PdHookHeadCount(PPCRegister& r3) {
  const int faces = pd::perfect_heads::Count();
  if (faces > 0) r3.u64 = pd::perfect_heads::kGameHeads + uint32_t(faces);
}

// The head carousel (sub_821D6D38), op 11 (an entry gets the focus), for a head past
// the game's (0x821D6E7C, r29 = the head): the game's code reads the cut camera
// data here. Instead, as for a game head: the menu's preview file (+7064 of this
// player's menu, g_Menus 0x826384B0 = r31) is the face's head file, the Perfect Head
// bit (+8509 bit 7) cleared; r30 = the menu's offset, as the code after expects
// (0x821D6EE4).
bool PdHookFacePreview(PPCRegister& r29, PPCRegister& r30, PPCRegister& r31) {
  namespace ph = pd::perfect_heads;
  uint8_t* base = HookBase();
  const uint32_t menu = ph::LoadU32(base, pd::characters::kMpPlayerNum) * pd::characters::kMenuSize;
  const int slot = ph::SlotOfHead(r29.u32);
  ph::StoreU32(base, r31.u32 + menu + 7064, ph::FileOf(base, slot >= 0 ? slot : 0));
  base[r31.u32 + menu + 8509] &= 0x7F;
  r30.u64 = menu;
  return true;
}

// The head carousel, op 21 ("can this entry be chosen?", r31 = the entry's number):
// a face always can (the game's check reads past its head tables).
bool PdHookFaceAllowed(PPCRegister& r31) {
  return pd::perfect_heads::LoadU32(HookBase(), r31.u32) >= pd::perfect_heads::kGameHeads;
}

// The menus' 3D character (sub_821C2C18), for a head past the game's (0x821C2EC8,
// r30 = the head): the game's code reads the cut camera data. Instead it goes on as
// for the face's donor head (r29, then 0x821C2EEC), and the file that head is drawn
// from (r27, just looked up at 0x821C2F4C) becomes the face's own.
thread_local int t_menu_face = -1;  // the face being drawn, between the two hooks
thread_local uint8_t t_menu_donor = 0;
bool PdHookMenuFaceHead(PPCRegister& r29, PPCRegister& r30) {
  namespace ph = pd::perfect_heads;
  const int slot = ph::SlotOfHead(r30.u32);
  t_menu_face = slot;
  t_menu_donor = ph::FaceOf(slot).donor;
  r29.u64 = t_menu_donor;
  return true;
}
void PdHookMenuFaceFile(PPCRegister& r27, PPCRegister& r29) {
  if (t_menu_face < 0) return;
  if (r29.u32 == t_menu_donor) r27.u64 = pd::perfect_heads::FileOf(HookBase(), t_menu_face);
  t_menu_face = -1;
}

// ---- Character customization: custom outfits (pd_outfits.h) --------------------------

// The MP body getters, at their entries (r3 = an MP body number): body id
// (sub_821CD9E0), unlock feature (sub_821CDAA8) and default head (sub_821CDAD8). An outfit's number becomes its donor's, so the game treats an outfit
// as its donor everywhere (the getters would read past g_MpBodies otherwise).
void PdHookOutfitBody(PPCRegister& r3) {
  namespace of = pd::outfits;
  if (of::SlotOfBody(r3.u32) >= 0) r3.u64 = of::GameBody(r3.u32);
}

// The body name getter (sub_821CDA78, r3 = an MP body number), at its entry: it reads
// the body's name text id from g_MpBodies and ends with `b langGet` (0x821CDAA0, r3 =
// the text id). An outfit jumps there with its own borrowed text id (the name from
// outfits.toml, filled in by perfect_dark_app.h). True = jump to 0x821CDAA0.
bool PdHookOutfitName(PPCRegister& r3) {
  namespace of = pd::outfits;
  const int slot = of::SlotOfBody(r3.u32);
  if (slot < 0) return false;
  if (slot >= of::Count()) {  // not listed: the first donor's name, as its model
    r3.u64 = of::GameBody(r3.u32);
    return false;
  }
  r3.u64 = of::kNameTexts[slot];
  return true;
}

// The first-person hands: the gun load (sub_8217B268, 0x8217B2F8, r28) and its size
// check (sub_82172188, 0x821721D8, r30) have just read the hand file of the current
// player's body from g_HeadsAndBodies (+16; for an outfit, its donor's). An outfit with
// its own hands (file 0x2F0 + 2i in the override) takes those instead. Only the
// donor's own file is swapped (the gun load picks other hands in some modes).
void PdOutfitHands(PPCRegister& reg, const char* where) {
  namespace of = pd::outfits;
  uint8_t* base = HookBase();
  const int slot = of::CurrentPlayerOutfit(base);
  if (slot < 0) return;
  const uint32_t own = of::HandFileOf(slot);
  if (!own || reg.u32 != of::LoadU16(base, of::DonorEntry(base, slot) + 16)) return;
  static uint32_t logged[2] = {};
  const int i = where[0] == 'l' ? 0 : 1;
  if (logged[i] != reg.u32 + (own << 16)) {
    logged[i] = reg.u32 + (own << 16);
    REXLOG_INFO("[outfits] {}: outfit {} hands 0x{:X} instead of 0x{:X}", where, slot, own, reg.u32);
  }
  reg.u64 = own;
}
void PdHookOutfitHandsLoad(PPCRegister& r28) { PdOutfitHands(r28, "load"); }
void PdHookOutfitHandsSize(PPCRegister& r30) { PdOutfitHands(r30, "size"); }

// The body count (sub_821CD9C0, 61 or 62, at its blr): with outfits, the carousel runs
// up to the last outfit (64 + outfits - 1); the numbers in between (61-63) are not
// offered (PdHookOutfitAllowed).
void PdHookBodyCount(PPCRegister& r3) {
  const int outfits = pd::outfits::Count();
  if (outfits > 0) r3.u64 = pd::outfits::kFirst + uint32_t(outfits);
}

// The body carousel (sub_821D59D0), op 21 "can this entry be chosen?" (0x821D5B3C;
// r31 points at the entry's number): an outfit can; 62 and 63 cannot (they are not
// bodies of the carousel), nor 61 while the game's own count leaves it out (its flag
// at 0x82642070 clear). Everything else is the game's check. True = return r3 now
// (0x821D5B6C).
bool PdHookOutfitAllowed(PPCRegister& r3, PPCRegister& r31) {
  namespace of = pd::outfits;
  uint8_t* base = HookBase();
  const uint32_t n = LoadU32(base, r31.u32);
  const int slot = of::SlotOfBody(n);
  if (slot >= 0) {
    r3.u64 = slot < of::Count() ? 1 : 0;
    return true;
  }
  if (n == 62 || n == 63 || (n == 61 && base[0x82642070] == 0)) {
    r3.u64 = 0;
    return true;
  }
  return false;
}

// Player spawn (player_choose_body_and_head, 0x820F6744) and simulant spawn
// (0x820CA08C) read the config's body into r3 just before the body id getter: an
// outfit is noted, and chr model setup (next hook) takes its model. Only the game
// thread spawns; the note is cleared once used.
thread_local int t_spawn_outfit = -1;
void PdHookSpawnOutfit(PPCRegister& r3) {
  const int slot = pd::outfits::SlotOfBody(r3.u32 & 0xFF);
  t_spawn_outfit = slot >= 0 && slot < pd::outfits::Count() ? slot : -1;
}

// chr model setup (sub_82144DB8, N64 body_instantiate_model_to_addr(bodynum, headnum,
// bodymodeldef, ...)), at its entry: for a spawn that wears an outfit, r5 (the body
// modeldef; 0 = the donor's from g_HeadsAndBodies) becomes the outfit's own model,
// loaded the first time in this stage with the model loader spawn uses (sub_82196A58,
// r3 = the N64 file). The function sizes the model's rwdata itself.
void PdHookOutfitModel(PPCRegister& r3, PPCRegister& r5) {
  namespace of = pd::outfits;
  const int slot = t_spawn_outfit;
  if (slot < 0) return;
  t_spawn_outfit = -1;
  uint8_t* base = HookBase();
  uint32_t& def = of::g_modeldefs[size_t(slot)];
  if (!def) {
    const uint32_t file = of::FileOf(base, slot);
    PPCContext c = HookContext();
    c.r3.u64 = file;
    sub_82196A58(c, base);
    def = c.r3.u32;
    REXLOG_INFO("[outfits] outfit {} (\"{}\"): file 0x{:X} -> modeldef 0x{:08X}", slot, of::OutfitOf(slot).name,
                file, def);
  }
  if (def) {
    REXLOG_INFO("[outfits] body {} spawns as outfit {} (modeldef 0x{:08X} instead of 0x{:08X})", r3.u32, slot, def,
                r5.u32);
    r5.u64 = def;
  }
}

// Forgets the outfits' models: they lived in the previous stage's model memory, so they
// are loaded again when next needed.
static void ForgetOutfitModels(const char* why) {
  auto& defs = pd::outfits::g_modeldefs;
  int loaded = 0;
  for (uint32_t d : defs) loaded += d != 0;
  if (loaded) REXLOG_INFO("[outfits] {}: {} outfit models dropped", why, loaded);
  defs.fill(0);
}

// The Perfect Head reset (sub_821D0AE8, at its entry): the stage's model memory is
// being reset.
void PdHookOutfitReset() { ForgetOutfitModels("Perfect Head reset"); }

// lv_init (sub_8218A528, at its entry), once per stage load, before the stage's
// characters spawn. The Perfect Head reset alone isn't enough: leaving a match for the
// menus spawns the menu stage's characters before that reset runs, and a model cached
// in the match was then used from freed memory (a client crash on leaving a Villa
// match, 2026-12-19).
void PdHookOutfitStageLoad() { ForgetOutfitModels("stage load"); }

// The menus' 3D character (sub_821C2C18), at 0x821C2F08: r26 = the body's N64 file,
// just read from g_HeadsAndBodies for the body the getter gave (an outfit's donor);
// r31 = the menu model, whose byte +12 is the MP body number. An outfit: its own file.
void PdHookMenuOutfitFile(PPCRegister& r26, PPCRegister& r31) {
  namespace of = pd::outfits;
  uint8_t* base = HookBase();
  const int slot = of::SlotOfBody(base[r31.u32 + 12]);
  if (slot < 0 || slot >= of::Count()) return;
  r26.u64 = of::FileOf(base, slot);
}

// A new simulant (the end of mp_create_bot_from_profile sub_821CE8E0, r29 = its slot
// x 116): with pd_sims_random_look on, a random body and head instead of the game's.
// With pd_sims_random_behaviours on, random behaviour switches and traits too.
void PdHookSimCreated(PPCRegister& r29) {
  const int n = int(r29.u32 / pd::characters::kBotConfigSize);
  if (PdSimsRandomLook()) pd::characters::RandomizeLook(HookBase(), n, PdMixHeads(), PdExtraAllMultiplayer());
  if (PdSimsRandomBehaviours()) {
    pd::sim_profiles::RandomizeSwitches(n);
    pd::sim_profiles::RandomizeTraits(
        n, HookBase()[pd::characters::BotConfig(n) + pd::characters::kBotConfigType]);
  }
}
bool PdHookAllCheats(PPCRegister& r3) {
  if (!PdExtraAllCheats()) return false;
  r3.u64 = 1;
  return true;
}

// ---- Graphics ---------------------------------------------------------------------

// optionsGetScreenRatio: with Aspect Ratio 4:3 it answers 0 (normal), so views get the
// 4:3 field of view; otherwise the game's own answer (16:9).
bool PdHookScreenRatio(PPCRegister& r3) {
  if (!PdAspect43()) return false;
  r3.u64 = 0;
  return true;
}

// r29 = the room (lights_set_for_room's second argument).
void PdHookRoomBrightness(PPCRegister& r3, PPCRegister& r29) {
  r3.u64 = PdAtmoBrightness(HookBase(), r3.u32, int16_t(r29.u32));
}

// env_choose_and_apply (sub_820DCE20), before `mr r31,r3`: r3 = the stage, r4 =
// allowoverride (the table's stage + 900 entries first). A map atmosphere's fog.
void PdHookAtmoEnv(PPCRegister& r3, PPCRegister& r4) {
  uint32_t stage = r3.u32, over = r4.u32;
  PdAtmoEnv(HookBase(), stage, over);
  r3.u64 = stage;
  r4.u64 = over;
}

// env_get_obj_shade_mode (sub_820DD370), at its start: how much an object or a character is
// blended toward the fog colour. A Stage Look turns the fog on for the walls' far haze, but
// this blend is far stronger (a crate 8 m away goes solid) and lightens the dark shade of a
// dark room. True = the function's own "no fog" exit, as with the fog off.
bool PdHookObjectFog() { return PdStageLookOn(); }

// After `stfs f9,6092(r9)` (FogCol.a): the stored alpha goes through the dark-room
// remap. f12/f11/f10 still hold r, g, b; f9 itself is left as it was.
void PdHookShadeAlpha(PPCRegister& r9, PPCRegister& f9, PPCRegister& f10, PPCRegister& f11,
                      PPCRegister& f12) {
  constexpr float kShadeStart = 0.75f;
  const float r = float(f12.f64), g = float(f11.f64), b = float(f10.f64);
  float a = float(f9.f64);
  if (r <= 0.004f && g <= 0.004f && b <= 0.004f) {
    const float remapped = (a - kShadeStart) / (1.0f - kShadeStart);
    const float darkest = 1.0f - PdDarkRoomObjectVisibility();
    a = remapped < 0.0f ? 0.0f : (remapped > darkest ? darkest : remapped);
  }
  if (PdAtmoObjects(HookBase(), r9.u32, a)) return;  // a map atmosphere's shade colour
  uint32_t bits;
  std::memcpy(&bits, &a, 4);
  bits = __builtin_bswap32(bits);
  std::memcpy(HookBase() + r9.u32 + 6092, &bits, 4);
}

// Before the head update hands on its eye offset (r1+80), look (r1+112) and up (r1+96).
void PdHookViewBobHold(PPCRegister& r1) {
  PdSaneHead(HookBase(), r1.u32);  // pd_game_fixes.h: the sinking view
  PdViewBobHold(HookBase(), r1.u32);
}

// ---- Multiplayer ------------------------------------------------------------------

// The lobby's LIVE name check: no check wanted, none in flight, every name fine; the
// function returns without sending the request (config: return).
void PdHookNameVerification(PPCRegister& r3) {
  uint8_t* base = HookBase();
  StoreU8(base, r3.u32 + 172, 0);
  StoreU8(base, r3.u32 + 173, 0);
  StoreU8(base, r3.u32 + 174, 1);
}

void PdHookUpdateRateMinR4(PPCRegister& r4) {
  r4.s64 = PdMpUpdateRateMin();
}
void PdHookUpdateRateR5(PPCRegister& r5) {
  r5.s64 = PdMpUpdateRate();
}
void PdHookUpdateRateMinR8(PPCRegister& r8) {
  r8.s64 = PdMpUpdateRateMin();
}
void PdHookUpdateRateR7(PPCRegister& r7) {
  r7.s64 = PdMpUpdateRate();
}

// After `addi r6,r10,-200`.
void PdHookFacingDelay(PPCRegister& r6, PPCRegister& r10) {
  r6.s64 = r10.s64 - PdMpFacingDelayMs();
}

void PdHookNetLocalInput(PPCRegister& r4) {
  r4.u64 = PdNetLocalInput(r4.u32);
}
void PdHookNetLookReceive(PPCRegister& r3, PPCRegister& r4) {
  PdNetLookReceive(r3.u32, r4.u32);
}
void PdHookNetLookSend(PPCRegister& r4, PPCRegister& r5) {
  PdNetLookSend(r4.u32, r5.u32);
}
void PdHookNetLookApply(PPCRegister& r4) {
  PdNetLookApply(r4.u32 & 0xFF);
}

// In place of the tail call to mpChooseTrack (config: return).
void PdHookChooseTrack() {
  PdMpChooseTrack(HookContext(), HookBase());
}

// setupCreateProps' start, before the stage's props are made: decide this stage's
// weapon slots (pd_mp_weapons, or the host's) and note its weapon pickups.
void PdHookSetupCreateProps() {
  PdSetupCreateProps(HookContext(), HookBase());
}

// mpGetMpWeaponByLocation's start (r3 = a weapon spawn location, 0-15). With extra
// weapon slots, true returns at once with r3 = the weapon table entry it gets.
bool PdHookWeaponByLocation(PPCRegister& r3) {
  uint32_t entry = 0;
  if (!PdWeaponByLocation(HookBase(), r3.s32, &entry)) return false;
  r3.u64 = entry;
  return true;
}

// propEnable's start (r3 = the prop being put on show): a respawning weapon
// pickup may become a different weapon first (pd_mp_weapon_shuffle).
void PdHookPropEnable(PPCRegister& r3) {
  PdPropEnable(HookContext(), HookBase(), r3.u32);
}

// The network messages about a pickup someone else took, once its time to come back is set.
void PdHookRemotePickupTaken(PPCRegister& prop) { PdRemotePickupTaken(HookContext(), HookBase(), prop.u32); }

// setupCreateProps' ammo-crate case at `cmpwi r10,0` (r10 = the weapon's first ammo
// quantity, r31 = the crate's setup object): 0 skips the crate. A nonzero r10 makes
// it (r10 is reloaded right after, so nothing else sees the change).
void PdHookMakeCrate(PPCRegister& r10, PPCRegister& r31) {
  r10.u64 = PdMakeCrate(HookBase(), r31.u32, r10.s32) ? 1 : 0;
}

// The rounds picking up weapon number `weapon` gives, from the host's settings; `rounds`,
// the game's own answer, for a weapon that has none. The weapon's crates give the same.
uint32_t PdCustomPickupRounds(uint8_t weapon, uint32_t rounds) {
  switch (weapon) {
    case pd::slow::kWeaponSlow: return uint32_t(pd::slow::g_rules.clip);  // Chronos: one clip
    case pd::phantom::kWeapon: return uint32_t(pd::phantom::g_rules.pickup_orbs);  // rockets, which give more
    case pd::drone::kWeapon: return 1;
    case pd::gemini::kWeapon: return uint32_t(pd::gemini::g_rules.pickup_cells * pd::gemini::kClip);
    case pd::dart::kWeapon: return uint32_t(pd::dart::g_rules.pickup_cells);
    case pd::fence::kWeapon: return uint32_t(pd::fence::g_rules.pickup_nodes);
    case pd::scorpion::kWeapon: return uint32_t(pd::scorpion::g_rules.pickup_packs);
    case pd::pulsar::kWeapon: return uint32_t(pd::pulsar::g_rules.pickup_orbs);
    case pd::hydra::kWeapon: return uint32_t(pd::hydra::g_rules.pickup_cells);
    case pd::gas::kWeapon: return uint32_t(pd::gas::g_rules.pickup_mines);
    case pd::argos::kWeapon: return uint32_t(pd::argos::g_rules.pickup);
    case pd::hijack::kWeapon: return uint32_t(pd::hijack::g_rules.pickup_cells);
    case pd::beetle::kWeapon: return 0;  // it has no ammo: its count is ours
    case pd::psg::kWeapon: return uint32_t(pd::psg::g_rules.pickup_cells);
    case pd::swap::kWeapon: return uint32_t(pd::swap::g_rules.pickup_mines);
    default: return rounds;
  }
}

// ---- Custom ammo in crates (pd_weapons.h kCrateAsPickup) ----
// The game goes through a crate's 19 slots with a counter that is also the slot's ammo
// type. These hooks stand where it uses that type; `slot` is the guest address of the
// slot's quantity. For a borrowed slot they put in the type of the ammo really in it.

// The type passed to a function (is there room for more of it? how much is carried?).
void PdHookCrateAmmoType(PPCRegister& type, PPCRegister& slot) {
  if (const pd::weapons::Crate* crate = pd::weapons::OwnAmmoCrate(slot.u32)) type.u64 = crate->own_type;
}

// The type and the rounds about to be given to whoever takes the crate.
void PdHookCrateAmmoGive(PPCRegister& type, PPCRegister& slot, PPCRegister& rounds) {
  const pd::weapons::Crate* crate = pd::weapons::OwnAmmoCrate(slot.u32);
  if (!crate) return;
  type.u64 = crate->own_type;
  rounds.u64 = PdCustomPickupRounds(crate->own_weapon, 1);
  REXLOG_INFO("[weapons] a crate of weapon 0x{:X} taken: {} rounds of ammo type 0x{:X}", crate->own_weapon, rounds.u32,
              crate->own_type);
}

// A simulant's search for pickups (bot_find_pickup) keeps the best prop for each ammo type
// in two lists, at r29 = type * 4, which is also its loop counter (r28 = type - 1). So the
// real type goes in just before the lists are used, and the counter is put back after.
void PdHookCrateSearchType(PPCRegister& r29, PPCRegister& r27) {
  if (const pd::weapons::Crate* crate = pd::weapons::OwnAmmoCrate(r27.u32)) r29.u64 = uint32_t(crate->own_type) * 4;
}
void PdHookCrateSearchNext(PPCRegister& r28, PPCRegister& r29) { r29.u64 = (r28.u32 + 1) * 4; }

// ---- Solo stages as arenas (pd_stages.h) ------------------------------------------

// setup_load_files, after `bl file_load_to_new` loaded the stage's setup file (r3 =
// the buffer, about to be kept as the stage's setup). A solo stage's multiplayer
// setup is an empty stub: r3 becomes the setup the mod builds for it.
void PdHookSoloStageSetup(PPCRegister& r3) {
  r3.u64 = PdSoloStageSetup(HookContext(), HookBase(), r3.u32);
}

// The same function right after the pads file's load (r3 = the buffer).
void PdHookSoloStagePads(PPCRegister& r3) { PdSoloStagePads(HookBase(), r3.u32); }

// gfx_reset, before it allocates the frame's drawing buffers.
void PdHookDrawingBuffers(PPCRegister&) { PdDrawingBuffers(HookBase()); }

// The arena name lists, before `bl 0x8226c9f0` (text lookup, r4 = text id) with the
// entry's offset in r10 / r8: a stage not in the arena table gets a real name.
void PdHookStageNameTextR10(PPCRegister& r4, PPCRegister& r10) {
  r4.u64 = PdStageNameText(HookBase(), r10.u32, r4.u32);
}
void PdHookStageNameTextR8(PPCRegister& r4, PPCRegister& r8) {
  r4.u64 = PdStageNameText(HookBase(), r8.u32, r4.u32);
}

// The Arena row label (sub_821DA2C0) where it found no g_MpArenas entry for the
// stage (it would return an empty string): a solo stage's name instead.
bool PdHookArenaRowLabel(PPCRegister& r3) {
  const uint32_t label = PdArenaRowLabel(HookContext(), HookBase());
  if (!label) return false;
  r3.u64 = label;
  return true;
}

// The Random arena's pick (sub_821D51A0), at its start: with pd_solo_in_random
// the mod picks, solo stages included, and returns the stage in r3.
bool PdHookRandomArena(PPCRegister& r3) {
  uint32_t stage = 0;
  if (!PdRandomArena(&stage)) return false;
  r3.u64 = stage;
  return true;
}

// Before `bl 0x821d0b28` (set handicap: slot r3, value r4) in the join path, which
// runs again every time the Combat Simulator screen opens: keep the slot's current
// handicap instead of resetting it to 128.
void PdHookHandicapResetJoin(PPCRegister& r3, PPCRegister& r4) {
  const uint32_t slot = r3.u32;
  if (slot >= 4) return;  // the Handicaps dialog has 4 sliders
  r4.u64 = HookBase()[0x82641950 + slot * 216 + 0xCD];
}

// At bondstartnewlife's `sth r30,856(r11)` (r11 = the respawning player's chr;
// it zeroes the poison counter, then the blur). With pd_n64_poison, true jumps past
// both stores, the poison counter is capped (PdN64PoisonRespawnCap) and the
// blur's death count is cleared, so the kept blur fades at its normal speed.
bool PdHookKeepPoisonOnRespawn(PPCRegister& r11) {
  uint8_t* base = HookBase();
  if (!PdN64Poison(base)) return false;
  uint8_t* chr = base + r11.u32;
  const int16_t poison = int16_t((chr[856] << 8) | chr[857]);  // s16, big-endian
  const int16_t cap = PdN64PoisonRespawnCap();
  if (poison > cap) {
    chr[856] = uint8_t(uint16_t(cap) >> 8);
    chr[857] = uint8_t(cap);
  }
  chr[767] = 0;  // blurnumtimesdied: the blur fades (deaths + 1) times faster
  return true;
}

// Remembered gun functions (pd_keep_gun_function, main.cpp). Each player config
// (0x82641950, 216 bytes each) holds gunfuncs at +199: 6 bytes, one bit per weapon,
// bit (weapon - 1), set = the 2nd function. Three places clear them that the N64
// did not have; the hook is placed just before each one's clearing store(s) and,
// when it returns true, the config's jump goes past them:
//   - bondstartnewlife (sub_820FDA68), the respawn: its 6-byte zeroing loop;
//   - sub_82172B00, the gun reset that the death (sub_820FD1F0, "KILL DA MENU!")
//     and the dead player's tick (sub_820FF678) call: its 6-byte zeroing loop;
//   - inv_remove_item (sub_82106FE8): the store that clears the HELD weapon's bit
//     whenever any weapon leaves the inventory.
// The clear at the start of a match (lv_init's sub_821810C8) is left alone.
bool PdHookKeepGunFunc() { return PdKeepGunFunction(HookBase()); }

// The gun sync of a remote player (sub_821807A0), right after it reads the weapon
// this PC's copy of the player holds into r9. The sender packed its held weapon
// with the 2nd-function flag (0x80) into the word at 84(r1); the receiver has
// masked the flag off already. The game sets or clears the flag's bit for r9's
// weapon, so r9 becomes the SENT weapon: after a respawn or a switch, this PC's
// copy still holds the old weapon for a few frames, and the new weapon's choice
// would otherwise land on the old one's bit (seen in the gunfunc test: the host's
// Falcon 2 choice set Unarmed's bit on the client).
void PdHookGunFuncSyncWeapon(PPCRegister& r1, PPCRegister& r9) {
  uint8_t* base = HookBase();
  if (!PdKeepGunFunction(base)) return;
  const uint8_t sent = base[r1.u32 + 84 + 3];  // the word's low byte (big-endian)
  r9.u64 = sent;
}

// The player index whose chr this is (g_Vars.players[i]->prop == chr->prop), or -1.
static int PoisonVictimPlayer(uint8_t* base, uint32_t chr) {
  const uint32_t prop = LoadU32(base, chr + 28);
  for (int i = 0; i < 8; ++i) {
    const uint32_t player = LoadU32(base, 0x82648BF8 + 100 + uint32_t(i) * 4);
    if (player && LoadU32(base, player + 188) == prop) return i;
  }
  return -1;
}

// chr_tick_poisoned's MP damage call (`bl 0x8212dd90`, 1.3 every 720 of the
// counter; r31 = the poisoned chr). Every PC ticks every chr's poison, but only the
// victim's own PC knows when that player is dead and holds the counter then; on the
// other PCs a remote player's health always reads full, so their counters run on
// through the death and their ticks kill at other moments. With pd_n64_poison, true
// skips the damage unless the victim is a player on this PC (config +109 = its pad,
// -1 for a remote player).
bool PdHookPoisonTickLocalOnly(PPCRegister& r31) {
  uint8_t* base = HookBase();
  const int player = PoisonVictimPlayer(base, r31.u32);
  bool remote = false;
  if (player >= 0) {
    const uint32_t cfg = LoadU32(base, 0x82648BF8 + 132 + uint32_t(player) * 128 + 112);
    remote = cfg < 8 && int8_t(base[0x82641950 + cfg * 216 + 109]) < 0;
  }
  return remote && PdN64Poison(base);
}

// ---- Detonator crossbow (pd_crossbow.h) -------------------------------------------

// Right after each fire path's weapon_create_projectile_from_weapon_num call for
// a crossbow (r3 = the new bolt, 0 if none could be made): the bolt is tagged a
// Detonator bolt when the Detonator Crossbow fired it.
void PdHookXbowBoltMadeLocal(PPCRegister& r3) { PdXbowBoltCreated(HookBase(), r3.u32); }
void PdHookXbowBoltMadeReplay(PPCRegister& r3) { PdXbowBoltCreated(HookBase(), r3.u32); }
void PdHookXbowBoltMadeSim(PPCRegister& r3) { PdXbowBoltCreated(HookBase(), r3.u32); }

// weapon_tick at the bolt branch's `cmplwi cr6,r11,86` (r11 = the weapon number,
// r27 = the prop, r31 = the object). Every weapon not handled by an earlier branch
// passes here, so it first checks for a bolt. True = the bolt exploded: the config
// jumps to the end of the weapon branches (0x82215678), where the mine branch goes
// after its explosion.
bool PdHookXbowBoltTick(PPCRegister& r11, PPCRegister& r27, PPCRegister& r31) {
  if (r11.u32 != 86) return false;
  return PdXbowBoltTick(HookContext(), HookBase(), r27.u32, r31.u32);
}

// ---- Custom weapons: the left hand (pd_custom_weapons.h, stage 4a) ------------------

// The weapon switch (sub_8217C4A8) right after it set both hands' weapon to the new
// one (0x8217C7FC, before inv_calculate_current_index; r26 = the player). For a
// custom weapon with a left-hand item: dual-wielding on, the left hand in use,
// holding that item (the remote mine for the Detonator, whose left hand the game
// then treats as its detonator).
void PdHookCustomLeftHandEquip(PPCRegister& r26) {
  namespace custom = pd::custom;
  uint8_t* base = HookBase();
  const uint32_t player = r26.u32;
  const custom::Weapon* w = custom::Find(uint8_t(base[player + custom::kPlayerWeapon]));
  if (!w || !w->left_weapon) return;
  base[player + custom::kPlayerDualWield] |= 0x80;
  base[player + custom::kHandLeft + custom::kHandInUse] = 1;
  base[player + custom::kHandLeft + custom::kHandWeapon] = w->left_weapon;
}

// The gun loader (sub_8217B268) right after it made both hands' model instances
// from the player's gun model (0x8217B6D0; r31 = the player). For a custom weapon
// with a left-hand model, the left hand's instance and command list are made
// again from that model (model_init sub_82195A70, bgun_create_model_cmd_list
// sub_82172D58), the list in memory of our own.
void PdHookCustomLeftHandModels(PPCRegister& r31) {
  namespace custom = pd::custom;
  uint8_t* base = HookBase();
  const uint32_t player = r31.u32;
  const int i = custom::IndexOf(custom::LoadU32(base, player + custom::kPlayerGunMemNew));
  if (i < 0 || !custom::g_left_model[i] || !custom::g_left_cmds[i]) return;
  const uint32_t hand = player + custom::kHandLeft;
  const uint32_t model = hand + custom::kHandGunModel;
  PPCContext call = HookContext();
  call.r3.u64 = model;
  call.r4.u64 = custom::g_left_model[i];
  call.r5.u64 = hand + custom::kHandGunModelSave;
  call.r6.u64 = 0;
  sub_82195A70(call, base);  // model_init
  call = HookContext();
  call.r3.u64 = model;
  call.r4.u64 = custom::LoadU32(base, custom::g_left_model[i]);  // the model's root node
  call.r5.u64 = custom::g_left_cmds[i];
  sub_82172D58(call, base);  // bgun_create_model_cmd_list, into our kLeftCmdsSize bytes
  custom::StoreU32(base, hand + custom::kHandGunModelCmds, custom::g_left_cmds[i]);
}

// bgun_get_weapon_num (sub_821722D0; r3 = the hand number) right after it read the
// player's weapon (0x821722FC, r11): the game asks it, not the hand's own weapon,
// for almost everything a hand does (its weapon info and definition, animations,
// functions, part visibility, the detonator test). For the left hand of a custom
// weapon with a left-hand item the answer is that item, so the left hand behaves
// as the remote mine's detonator hand (test 4a.3: without this it played the
// crossbow's animations on the mine model and fired).
// The compiler also INLINED this function in about a dozen places (test 4a.3b: the
// hand tick's copy left the detonator frozen in the middle of the screen); each
// copy gets the same hook at its `extsb`, passing whatever register still tells
// the hand: its number (left = 1) or its offset from the player (left = 1956).
namespace {
void LeftHandItem(PPCRegister& weapon) {
  const pd::custom::Weapon* w = pd::custom::Find(uint8_t(weapon.u32));
  if (w && w->left_weapon) weapon.u64 = w->left_weapon;
}
}  // namespace
void PdHookCustomLeftHandWeapon(PPCRegister& hand, PPCRegister& weapon) {
  if (hand.u32 == 1 || hand.u32 == pd::custom::kHandSize) LeftHandItem(weapon);
}
// The same, where the hand is only known by its address next to the player's.
void PdHookCustomLeftHandWeaponAddr(PPCRegister& hand_address, PPCRegister& player, PPCRegister& weapon) {
  if (hand_address.u32 - player.u32 == pd::custom::kHandSize) LeftHandItem(weapon);
}

// bgun_tick_gameplay (sub_821807A0) where it decides which hands fire: "both hands
// take turns unless the weapon is the remote mine" (0x82180C68, r10) and "the
// remote mine fires only the right hand" (0x82180D58, r11), each comparing the
// player's weapon with 34. A custom weapon with a left-hand item reads as that item.
void PdHookCustomAsLeftWeapon(PPCRegister& weapon) {
  const pd::custom::Weapon* w = pd::custom::Find(uint8_t(weapon.u32));
  if (w && w->left_weapon) weapon.u64 = w->left_weapon;
}

// The remote mine's detonate shortcut (stage 5): the input function sub_820F2988
// detonates when Use and Reload are held together (N64 A+B, recomp E+R), only if
// the current weapon is the remote mine (`cmpwi r10,34` at 0x820F3DE8, r10 = the
// weapon). If so it cancels the right hand's pending reload and calls the
// detonator. A custom weapon whose secondary function is the mine's Detonate reads
// as 34 there, so the Detonator Crossbow detonates with E+R, in either function.
void PdHookCustomDetonateShortcut(PPCRegister& r10) {
  const pd::custom::Weapon* w = pd::custom::Find(uint8_t(r10.u32));
  if (w && (w->secondary == pd::custom::kFuncMineDetonate || w->number == pd::psg::kWeapon || w->number == pd::fence::kWeapon || w->number == pd::gemini::kWeapon)) r10.u64 = 34;  // (PdPsgPress, PdFencePress, PdGeminiPress)
}

// bgun_tick_hand (sub_82174EC8; r14 = the hand number) right after it read the
// player's gun model for this hand (`lwz r22,5560(r25)` at 0x821753E4; r25 = the
// player): the left hand of a custom weapon with a left-hand model uses that
// model, when its instance is made from it.
void PdHookCustomLeftHandTick(PPCRegister& r14, PPCRegister& r22, PPCRegister& r25) {
  namespace custom = pd::custom;
  uint8_t* base = HookBase();
  if (r14.u32 != 1) return;  // the left hand
  const uint32_t player = r25.u32;
  const int i = custom::IndexOf(uint8_t(base[player + custom::kPlayerWeapon]));
  if (i < 0 || !custom::g_left_model[i]) return;
  const uint32_t model = player + custom::kHandLeft + custom::kHandGunModel;
  if (custom::LoadU32(base, model + custom::kModelDefinition) != custom::g_left_model[i]) return;
  r22.u64 = custom::g_left_model[i];
  // While the right hand reloads, the left-hand item is hidden: the crossbow's
  // reload animation brings in a left arm of its own (test 4a.3e: two left hands).
  // The hand stays ticked, only not drawn this frame.
  const uint32_t right = player + custom::kPlayerHands;
  if (int32_t(custom::LoadU32(base, right + custom::kHandState)) == custom::kHandStateReload) {
    base[player + custom::kHandLeft + custom::kHandVisible] = 0;
  }
}

// bgun_tick_hand (sub_82174EC8) at 0x821759E8, where a gun that is not animating
// (r30 = N64's a0) has its joints worked out ONCE into a cache, the right hand's
// matrix block (hands[RIGHT].unk0dd8, flag unk0dd4 at player+3580), which BOTH
// hands then reuse. Fine when both hands hold the same model; with a left-hand
// model of our own it mixed the two (test 4a.3h: the idle crossbow drawn with the
// mine model's joints, its body turned). The left hand of a custom weapon with a
// left-hand model skips the cache: true jumps to the per-frame path (0x82175AB0).
// So does the PSG: its skeleton, the Reaper's, only stands right in its last animation's pose (the
// game has the same rule for the Reaper by number), and its rings turn every frame.
bool PdHookCustomLeftHandNoCache(PPCRegister& r14, PPCRegister& r25) {
  namespace custom = pd::custom;
  uint8_t* base = HookBase();
  const uint8_t held = base[r25.u32 + custom::kPlayerWeapon];
  if (held == pd::psg::kWeapon || held == pd::fence::kWeapon || held == pd::scorpion::kWeapon || held == pd::pulsar::kWeapon || held == pd::hijack::kWeapon || held == pd::beetle::kWeapon) return true;
  if (r14.u32 != 1) return false;  // the left hand
  const int i = custom::IndexOf(uint8_t(base[r25.u32 + custom::kPlayerWeapon]));
  return i >= 0 && custom::g_left_model[i];
}

// ---- Custom weapon tints (pd_custom_weapons.h, stage 3) ----------------------------

// The first-person gun renderer (sub_821761F8) at 0x821767D8, where every path has
// stored the gun's render colour at 148(r1) (the room's light on the gun,
// gunshadecol at player+5692, blended towards red for a charging Mauler); r29 =
// the hand (its weapon number in its first byte). For a custom weapon the colour
// is blended towards its tint, as the Mauler's charge does. r28 keeps the colour
// from before the Mauler's blend: the game draws the hands (arms) with it, so it
// is left alone (test 3.2b: tinting it tinted the arms too).
void PdHookCustomGunColour(PPCRegister& r1, PPCRegister& r29) {
  uint8_t* base = HookBase();
  const uint32_t weapon = base[r29.u32];
  const uint32_t tint = pd::custom::TintOf(weapon);
  if (tint == pd::custom::kNoTint) return;
  const uint32_t at = r1.u32 + 148;
  pd::custom::StoreU32(base, at, pd::custom::TintRgba(pd::custom::LoadU32(base, at), tint));
}

// The gun loader (sub_82170488) right after it loaded the first-person gun file
// into the player's gun memory (file_load_to_addr returned at 0x82170524; r30 =
// the file, still as on disc; r31 = the player, +5544 the weapon being
// equipped). For a custom weapon with a muzzle flash colour, the flash's vertex
// colour in this copy becomes that colour, before the game prepares the model
// for drawing (pd_custom_weapons.h, "Muzzle flash colour"). The copy is this
// equip's own: a later equip of the real Mauler loads the file again.
void PdHookCustomGunFileLoaded(PPCRegister& r30, PPCRegister& r31) {
  namespace custom = pd::custom;
  uint8_t* base = HookBase();
  const uint32_t rgba = custom::FlashColourOf(base[r31.u32 + custom::kPlayerWeapon]);
  if (!rgba) return;
  const uint32_t entry = custom::FindFlashColour(base, r30.u32);
  if (entry) custom::StoreU32(base, entry, rgba);
}

// A gun in a player's hand is not drawn by obj_render: chr_render_attached_object
// (sub_8210A070; r31 = the attached prop) draws it with the player's render data
// (model_render sub_82194778 at 0x8210A0AC; r3 = the render data, whose colour is
// fogcolour at +0x38). For a custom weapon that colour is tinted just for this
// model_render call and put back right after it (0x8210A0B0, r30 = the render
// data), so the player's body keeps its own colour.
namespace {
uint32_t held_colour_saved = 0;
bool held_colour_changed = false;

// The overlay for weapon object `obj` (a pickup, a gun in a hand, or a projectile
// such as a bolt), shared by the two object hooks below. A custom weapon gets its
// tint; a Detonator bolt (weapon 86, tagged when fired: pd_crossbow.h) gets the
// bolt colour, pulsing with the level frame counter. Returns false for anything else.
bool ObjectOverlay(uint8_t* base, uint32_t obj, uint32_t& tint, uint32_t& strength) {
  const uint32_t weapon = base[obj + 92];
  if (weapon == pd::swap::kWeapon) {
    // A Swap Mine (pd_swap.h), thrown or a pickup: cyan, pulsing; this PC's player's oldest
    // mine (the next teleport) pulses brighter.
    namespace swap = pd::swap;
    const uint32_t frame = pd::custom::LoadU32(base, pd::crossbow::kLevelFrames);
    const swap::Mine* next = swap::OldestMine(base, 0);
    const uint32_t peak = next && next->obj == obj ? swap::kNextMineTintStrength : swap::kMineTintStrength;
    const float phase = float(frame % swap::kMinePulseFrames) / float(swap::kMinePulseFrames);
    const float wave = 0.5f - 0.5f * std::cos(phase * 6.2831853f);  // 0 -> 1 -> 0
    tint = swap::kMineTint;
    strength = uint32_t(float(peak) * (0.35f + 0.65f * wave));
    return true;
  }
  tint = pd::custom::TintOf(weapon);
  if (tint != pd::custom::kNoTint) {
    strength = pd::custom::g_tint_strength;
    return true;
  }
  return false;
}
}
void PdHookCustomHeldGunBefore(PPCRegister& r3, PPCRegister& r31) {
  uint8_t* base = HookBase();
  const uint32_t prop = r31.u32;
  if (!prop || base[prop] != 4) return;  // prop type 4 = a weapon
  const uint32_t obj = pd::custom::LoadU32(base, prop + 4);
  if (!obj) return;
  const uint32_t at = r3.u32 + 0x38;
  uint32_t rgba;
  if (pd::sniper::ShowsHeat(base, prop, true)) {
    // A Detonator bolt stuck in a player, under Thermal: solid heat orange, as the body.
    rgba = pd::sniper::HeatRgba();
  } else {
    uint32_t tint, strength;
    if (!ObjectOverlay(base, obj, tint, strength)) return;
    rgba = pd::custom::TintRgba(pd::custom::LoadU32(base, at), tint, strength);
  }
  held_colour_saved = pd::custom::LoadU32(base, at);
  held_colour_changed = true;
  pd::custom::StoreU32(base, at, rgba);
}
void PdHookCustomHeldGunAfter(PPCRegister& r30) {
  if (!held_colour_changed) return;
  held_colour_changed = false;
  pd::custom::StoreU32(HookBase(), r30.u32 + 0x38, held_colour_saved);
}

// scenario_highlight_prop (sub_821E1900; r3 = the prop, r4 = its colour, s32[4] RGBA),
// which obj_render calls in multiplayer before drawing an object: a weapon object
// (a pickup, or a gun in a player's hand) of a custom weapon gets its colour
// blended towards its tint, before the scenario may highlight it. Projectiles are
// weapon objects too: a Detonator bolt, flying or lodged, gets the bolt colour.
void PdHookCustomObjectColour(PPCRegister& r3, PPCRegister& r4) {
  uint8_t* base = HookBase();
  const uint32_t prop = r3.u32;
  if (!prop) return;
  uint32_t tint, strength;
  if (base[prop] == 6) {  // prop type 6 = a player: the chr renderer calls this too
    // A player this PC sees slowed by the Slow Gun (pd_slow.h, "Who is slowed").
    if (pd::slow::g_player_tint == pd::custom::kNoTint) return;
    const int player = pd::crossbow::PlayerOfProp(base, prop);
    if (player < 0 || pd::slow::g_marked60[player] <= 0.0f) return;
    tint = pd::slow::g_player_tint;
    strength = pd::slow::g_player_tint_strength;
  } else if (base[prop] == 3) {  // prop type 3 = a chr: a simulant this PC sees slowed
    if (pd::slow::g_player_tint == pd::custom::kNoTint) return;
    const int bot = pd::chr::BotNumber(base, pd::custom::LoadU32(base, prop + 4));
    if (bot < 0 || bot >= 8 || pd::slow::g_bot_marked60[bot] <= 0.0f) return;
    tint = pd::slow::g_player_tint;
    strength = pd::slow::g_player_tint_strength;
  } else {
    if (base[prop] != 4) return;  // prop type 4 = a weapon
    const uint32_t obj = pd::custom::LoadU32(base, prop + 4);
    if (!obj) return;
    if (!ObjectOverlay(base, obj, tint, strength)) return;
  }
  // The colour is four s32 channels, 0-255 each (RGBA): blended as one RGBA word.
  uint32_t rgba = 0;
  for (uint32_t i = 0; i < 4; ++i) {
    const int32_t value = int32_t(pd::custom::LoadU32(base, r4.u32 + i * 4));
    rgba |= uint32_t(std::clamp(value, 0, 255)) << (24 - i * 8);
  }
  rgba = pd::custom::TintRgba(rgba, tint, strength);
  for (uint32_t i = 0; i < 4; ++i) pd::custom::StoreU32(base, r4.u32 + i * 4, (rgba >> (24 - i * 8)) & 0xFF);
}

// ---- The game's beams (tracers) -------------------------------------------------------

// beam_create_for_hand (sub_821823A8) at 0x82182440, just before it fills the hand's beam:
// r25 = the weapon number the beams get, r28 = the player. The beams of a custom weapon that
// has tracers of its own are noted (PdHookBeamCreate) and get the number of a weapon whose
// tracer's texture suits them.
static uint32_t g_hand_beam_player = 0;  // whose shot is making its beams
void PdHookHandBeams(PPCRegister& r25, PPCRegister& r28, PPCRegister& r30) {
  namespace slow = pd::slow;
  uint8_t* base = HookBase();
  g_hand_beam_player = r28.u32;
  // A Chameleon shot: its beams are noted and drawn as Laser beams (pd_chameleon.h, "Tracers").
  pd::cham::g_filling = r25.u32 == pd::cham::kWeapon;
  if (pd::cham::g_filling) r25.u64 = pd::cham::kBeamTextureWeapon;
  // Exorcise (the Phantom's only shot that makes a tracer): cyan Laser beams (pd_phantom.h,
  // "Exorcise's tracer").
  pd::phantom::g_tracer_filling = r25.u32 == pd::phantom::kWeapon;
  if (pd::phantom::g_tracer_filling) r25.u64 = pd::phantom::kTracerTextureWeapon;
  // A Slow Gun shot (r30 = the hand number): its beams are noted with the shot's charge
  // and drawn with the blue texture (pd_slow.h, "Tracers").
  slow::g_filling = r25.u32 == slow::kWeaponSlow;
  if (slow::g_filling) {
    const uint32_t hand = r28.u32 + pd::custom::kPlayerHands + r30.u32 * pd::custom::kHandSize;
    slow::g_fill_charge = slow::LoadF32(base, hand + slow::kHandCharge);
    r25.u64 = slow::kBeamTextureWeapon;
  }
}

// beam_create_for_hand's exit (loc_82182618): its beams are filled.
void PdHookHandBeamsDone() {
  g_hand_beam_player = 0;
  pd::slow::g_filling = false;
  pd::cham::g_filling = false;
  pd::phantom::g_tracer_filling = false;
}

// beam_create (sub_82182130) after its stack frame (r3 = the beam being filled):
// noted as a custom weapon's, or no longer one. A Gemini shot's beam (r4 =
// the weapon, r5/r6 = its two ends) becomes a shot of our own to draw (pd_gemini.h NoteShot).
void PdHookBeamCreate(PPCRegister& r3, PPCRegister& r4, PPCRegister& r5, PPCRegister& r6) {
  if (r4.u32 == pd::gemini::kWeapon) {
    pd::gemini::NoteShot(pd::player::LoadVec(HookBase(), r5.u32), pd::player::LoadVec(HookBase(), r6.u32));
  }
  if (g_hand_beam_player && g_hand_beam_player == pd::player::Player(HookBase(), 0)) {  // a Thunder Fence's node or an orb may be in its way
    PdPulsarNoteShot(HookBase(), 0, pd::player::LoadVec(HookBase(), r5.u32), pd::player::LoadVec(HookBase(), r6.u32));
    PdFenceNoteShot(HookBase(), 0, pd::player::LoadVec(HookBase(), r5.u32), pd::player::LoadVec(HookBase(), r6.u32));
  }
  pd::slow::NoteBeam(r3.u32);
  pd::cham::NoteBeam(r3.u32);
  pd::phantom::NoteTracer(r3.u32);
}

// beam_render (sub_82182A30) where its colour branches join (0x82182C90):
// r25 = the address of the beam's colour (RGBA) in the display list, r29 = the
// beam, f29 = its width. The custom weapons' beams get their own colour and width.
void PdHookBeamColour(PPCRegister& r25, PPCRegister& r29, PPCRegister& f29) {
  namespace rico = pd::ricochet;
  uint8_t* base = HookBase();
  // A Slow Gun tracer gets its colour, opaque, wider the more it was charged.
  if (const float width = pd::slow::BeamWidth(r29.u32)) {
    base[r25.u32] = uint8_t(pd::slow::g_beam_colour >> 16);
    base[r25.u32 + 1] = uint8_t(pd::slow::g_beam_colour >> 8);
    base[r25.u32 + 2] = uint8_t(pd::slow::g_beam_colour);
    base[r25.u32 + 3] = 0xFF;
    f29.f64 = f29.f64 * width;
    return;
  }
  // A drone's blast (pd_drone.h, "How its fire looks"): orange-red, opaque, wider.
  if (pd::drone::IsBeam(r29.u32)) {
    namespace dr = pd::drone;
    base[r25.u32] = uint8_t(dr::kBeamColour >> 16);
    base[r25.u32 + 1] = uint8_t(dr::kBeamColour >> 8);
    base[r25.u32 + 2] = uint8_t(dr::kBeamColour);
    base[r25.u32 + 3] = 0xFF;
    const int i = int((r29.u32 - dr::g_beam_pool) / dr::kBeamSize);
    f29.f64 = f29.f64 * double(dr::kPulseWidth) / 100.0;
    return;
  }
  // The game's own tracer of a Gemini, a Shredder, a Charge Dart Rifle or a (simulant's) PSG shot: not
  // seen, the twin sparks (the bolt, the beams, the orb) stand for it.
  if (base[r29.u32 + rico::kBeamWeapon] == pd::gemini::kWeapon ||
      base[r29.u32 + rico::kBeamWeapon] == pd::shredder::kWeapon ||
      base[r29.u32 + rico::kBeamWeapon] == pd::dart::kWeapon ||
      base[r29.u32 + rico::kBeamWeapon] == pd::psg::kWeapon ||
      base[r29.u32 + rico::kBeamWeapon] == pd::fence::kWeapon ||
      base[r29.u32 + rico::kBeamWeapon] == pd::scorpion::kWeapon ||
      base[r29.u32 + rico::kBeamWeapon] == pd::pulsar::kWeapon ||
      base[r29.u32 + rico::kBeamWeapon] == pd::hydra::kWeapon ||
      base[r29.u32 + rico::kBeamWeapon] == pd::hijack::kWeapon ||
      base[r29.u32 + rico::kBeamWeapon] == pd::beetle::kWeapon) {
    base[r25.u32 + 3] = 0;
    f29.f64 = f29.f64 * 0.01;
    return;
  }
  // The Riposte's tracers: a Pulse Shot's is teal; under a lance (pd_riposte.h) there is none.
  if (base[r29.u32 + rico::kBeamWeapon] == pd::riposte::kWeapon) {
    base[r25.u32] = uint8_t(pd::riposte::g_look.empty >> 16);
    base[r25.u32 + 1] = uint8_t(pd::riposte::g_look.empty >> 8);
    base[r25.u32 + 2] = uint8_t(pd::riposte::g_look.empty);
    return;
  }
  // Exorcise's tracer: the Phantom's cyan, opaque, pd_phantom_exorcise_width.
  if (pd::phantom::IsTracer(r29.u32)) {
    base[r25.u32] = uint8_t(pd::phantom::kTracerColour >> 16);
    base[r25.u32 + 1] = uint8_t(pd::phantom::kTracerColour >> 8);
    base[r25.u32 + 2] = uint8_t(pd::phantom::kTracerColour);
    base[r25.u32 + 3] = 0xFF;
    f29.f64 = f29.f64 * double(pd::phantom::g_tracer_width) / 100.0;
    return;
  }
  // A Chameleon tracer: its colour, opaque, and its width.
  if (pd::cham::IsBeam(r29.u32)) {
    base[r25.u32] = uint8_t(pd::cham::g_beam_colour >> 16);
    base[r25.u32 + 1] = uint8_t(pd::cham::g_beam_colour >> 8);
    base[r25.u32 + 2] = uint8_t(pd::cham::g_beam_colour);
    base[r25.u32 + 3] = 0xFF;
    f29.f64 = f29.f64 * double(pd::cham::g_beam_width) / 100.0;
    return;
  }
}

// shot_create (sub_821FC8C0) right after its shot_calculate_hits: what the custom weapons'
// shots do besides the game's own hit (main.cpp, PdShotCreated).
void PdHookShotCreated() { PdShotCreated(HookContext(), HookBase()); }

// The gun's "can it fire?" check (sub_82178B28) just before it compares the shells in the clip
// (r9) with the least a shot needs (r11, 1): r10 = the weapon, r28 = the function. Fewer and
// it reloads. The Shredder's Ricochet needs pd_shred_shells.
void PdHookShredShells(PPCRegister& r10, PPCRegister& r11, PPCRegister& r28) {
  if (r10.u32 == pd::shredder::kWeapon && r28.u32 == pd::shredder::kRicochet) r11.u64 = uint32_t(pd::shredder::g_rules.shells);
  if (r10.u32 == pd::dart::kWeapon && r28.u32 == pd::dart::kCharge) r11.u64 = uint32_t(pd::dart::g_rules.cells[0]);
  if (r10.u32 == pd::beetle::kWeapon) r11.u64 = 0;  // with the last beetle outside, the gun stays in the hand
}

// Checks for the Shotgun (19) about its model and its pump: the Shredder answers as it does.
void PdHookShredAsShotgun(PPCRegister& weapon) {
  if (weapon.u32 == pd::shredder::kWeapon) weapon.u64 = 19;
}

// The player's render (sub_820FC6E0) after the crossbow bolt trails (r3 = the
// display list): the custom weapons' bolts and beams are drawn into it.
void PdHookRenderBeams(PPCRegister& r3) { r3.u64 = PdRenderBeams(HookContext(), HookBase(), r3.u32); }
// ... and just after the gun renderer: the Charge Dart Rifle's sparks and glow, the light on the
// Phantom's ribs and Chronos's charge, over the gun.
void PdHookRenderOnGun(PPCRegister& r3) {
  r3.u64 = PdDartGunRender(HookContext(), HookBase(), r3.u32);
  r3.u64 = PdPhantomGunRender(HookContext(), HookBase(), r3.u32);
  r3.u64 = PdSlowGunRender(HookContext(), HookBase(), r3.u32);
  r3.u64 = PdPsgGunRender(HookContext(), HookBase(), r3.u32);
  r3.u64 = PdFenceGunRender(HookContext(), HookBase(), r3.u32);
  r3.u64 = PdScorpGunRender(HookContext(), HookBase(), r3.u32);
  r3.u64 = PdPulsarGunRender(HookContext(), HookBase(), r3.u32);
  r3.u64 = PdHydraGunRender(HookContext(), HookBase(), r3.u32);
  r3.u64 = PdDroneGunRender(HookContext(), HookBase(), r3.u32);
  r3.u64 = PdGasGunRender(HookContext(), HookBase(), r3.u32);
  r3.u64 = PdArgosGunRender(HookContext(), HookBase(), r3.u32);
  r3.u64 = PdHijackGunRender(HookContext(), HookBase(), r3.u32);
}

// chr_damage's entry (sub_82128200; r3 chr, f1 damage, r6 gset, r7 the attacker's prop):
// a custom weapon's hit is scaled by its power (main.cpp PdCustomPower), and a hit on a
// simulant notes who made it (PdSimsNoteDamage, for retaliation). The registers come as
// arguments: HookContext() is the OUTER hook's context when our own code calls chr_damage
// (a Shredder's bolt, the poison).
// A sniper shot first gets the damage for the part it hit (r8 = the hit part; r9 = "the
// shield takes it first", cleared for a killing head shot: main.cpp PdSnipeDamage).
// True: the function returns at once, as a Riposte's barrier stopped the hit (pd_riposte.h).
bool PdHookCustomPower(PPCRegister& r3, PPCRegister& r5, PPCRegister& r6, PPCRegister& r7, PPCRegister& r8, PPCRegister& r9,
                       PPCRegister& f1) {
  uint32_t damage_shield = r9.u32;
  f1.f64 = PdSnipeDamage(HookBase(), r6.u32, r8.u32, &damage_shield, f1.f64);
  r9.u64 = damage_shield;
  f1.f64 = PdSnipeCamoDamage(HookBase(), r3.u32, f1.f64);  // a sniper in camo takes more
  f1.f64 = PdCustomPower(HookBase(), r6.u32, f1.f64);
  PdSimsNoteDamage(HookBase(), r3.u32, r7.u32);
  f1.f64 = PdPhantomDamage(HookBase(), r3.u32, r6.u32, r7.u32, f1.f64);  // Exorcise; a ghost's punch
  f1.f64 = PdGeminiImmune(HookBase(), r3.u32, r7.u32, f1.f64);  // fighters a Gemini bond makes immune
  PdHydraTouch(HookBase(), r3.u32, r6.u32, r7.u32);  // whom a Hydra's shot reached, barrier or not
  PdRiposteNote(HookBase(), r3.u32, r6.u32, r7.u32, r9.u32);  // what a Riposte's barrier lets through
  if (PdRiposteStopsHere(HookBase(), r3.u32, r7.u32, r8.u32, f1.f64)) return true;
  pd::ragdoll::NoteDamage(HookBase(), r3.u32, r5.u32, r8.u32, f1.f64);  // the push, if it kills
  return false;
}

// chr_damage where it has decided whether the hit makes dizzy (0x8212852C; r20 = whether, the shot's gset
// at 716(r1)): not a Demolition Bow's bolt (pd_crossbow.h).
void PdHookXbowDizzy(PPCRegister& r1, PPCRegister& r20) {
  if (r20.u32 != 0 && !PdXbowDizzy(HookBase(), pd::custom::LoadU32(HookBase(), r1.u32 + 716))) r20.u64 = 0;
}

// ---- The Slow Gun (pd_slow.h) ---------------------------------------------------------

// chr_damage just before it sends a player hit (`bl sub_822ABD68` at 0x8212A598; r9 =
// the disarm flag, r10 = the blur code, r22 = the gset): a Slow Gun hit sends its mark.
void PdHookSlowHitSend(PPCRegister& r3, PPCRegister& r4, PPCRegister& r9, PPCRegister& r10, PPCRegister& r22) {
  uint32_t attacker = r3.u32;
  r3.u64 = attacker;
  uint32_t disarm = r9.u32, blur_code = r10.u32;
  if (!PdXbowDizzy(HookBase(), r22.u32)) blur_code = 0;  // a Demolition Bow's bolt
  PdSlowHitSend(HookBase(), r22.u32, &disarm, &blur_code, r3.u32, r4.u32);
  r9.u64 = disarm;
  r10.u64 = blur_code;
}

// The start of the player-hit function sub_821274A0 (r10 = the disarm flag, the blur
// code at 87(r1)): a Slow Gun hit's mark is noted and cleared.
// f1/f2 = the damage to the shield / the health: none between fighters a Gemini bond makes
// immune (the shooter's PC stops it too, but the message can't say 0: it arrives as 1/32).
// True: the function returns at once, as a Riposte's barrier stopped the hit (pd_riposte.h).
bool PdHookSlowHitEntry(PPCRegister& r1, PPCRegister& r3, PPCRegister& r4, PPCRegister& r10, PPCRegister& f1,
                        PPCRegister& f2) {
  if (PdGeminiStops(HookBase(), int(r3.u32), int(r4.u32))) f1.f64 = f2.f64 = 0.0;
  if (PdRiposteHitEntry(HookBase(), int(r3.u32), int(r4.u32), f2.f64, false)) return true;
  pd::ragdoll::NoteHitMessage(HookBase(), int(r3.u32), int(r4.u32), f2.f64);
  uint32_t disarm = r10.u32;
  PdSlowHitEntry(HookBase(), r1.u32, &disarm, r3.u32, r4.u32);
  r10.u64 = disarm;
  return false;
}

// bgun_tick_mauler_charge (sub_82175F98) where a charge step takes a round (`addi
// r10,r10,-1` at 0x821760A4; r10 = the rounds loaded, r11 = the hand's loadedammo[0] =
// hand+544, r8 = the new whole charge): a Slow Gun step takes its share of the clip
// (pd_slow.h, ChargeDrain); the game's own -1 is part of it.
void PdHookSlowChargeDrain(PPCRegister& r8, PPCRegister& r10, PPCRegister& r11) {
  r10.u64 = PdSlowChargeDrain(HookBase(), r11.u32 - pd::slow::kHandLoadedAmmo, r10.u32, r8.u32);
}

// The game's checks for the Mauler (its charge, the charge's sound, colour and reset; see
// perfect_dark_config.toml): the Slow Gun (a Magnum underneath) answers as a Mauler, so
// its secondary charges as the Mauler's does; other custom weapons as PdHookCustomAsBase.
void PdHookCustomAsBase(PPCRegister& weapon);  // below, "Custom weapons"
void PdHookSlowAsMauler(PPCRegister& weapon) {
  if (weapon.u32 == pd::slow::kWeaponSlow) {
    weapon.u64 = pd::slow::kWeaponMauler;
    return;
  }
  PdHookCustomAsBase(weapon);
}

// weapon_get_pickup_ammo_qty (sub_8220CB10) at its exit (0x8220CD60; r3 = the rounds, r31 =
// the weapon object, its weapon number at +92, 0 on the error path). The game's table of
// pickup amounts knows only its own ammo types, so the custom weapons with an ammo type of
// their own set the amount here (PdCustomPickupRounds). ONE hook for all of them: the codegen
// keeps a single hook per address (a second toml entry at the same address silently replaces
// the first).
void PdHookPickupAmount(PPCRegister& r3, PPCRegister& r31) {
  if (r31.u32 != 0) r3.u64 = PdCustomPickupRounds(HookBase()[r31.u32 + 92], r3.u32);
}

// The player's pickup of a weapon (sub_8221CAD8) where the game gives the SuperDragon its second ammo
// (0x8221D020; r25 = the weapon object): the gas weapon has a second one too.
void PdHookGasPickup(PPCRegister& r25) {
  if (HookBase()[r25.u32 + 92] == pd::gas::kWeapon) PdGasPickedUp(HookContext(), HookBase());
  if (HookBase()[r25.u32 + 92] == pd::beetle::kWeapon) ++pd::beetle::g_supply.picked;  // more beetles (PdBeetleTick)
}
// obj_test_for_pickup (sub_8221D290) as it learns what ammo a weapon on the floor takes (0x8221D498; r28 = the weapon). The
// Beetle takes none, and the game would always pick it up: a player who has the most already leaves it there (0x8221DAFC).
bool PdHookBeetlePickupTest(PPCRegister& r28) {
  return HookBase()[r28.u32 + 92] == pd::beetle::kWeapon && PdBeetleFull(HookBase());
}
// The player's tick (sub_821807A0) at a carried weapon whose number (r31) is a grenade's, a mine's or a gadget's: with no
// ammo for it, the game takes it away. 0x3D-0x3F are on that list, and the custom weapons with those numbers have rules of
// their own.
bool PdHookCustomGunStays(PPCRegister& r31) { return pd::custom::IsCustom(r31.u32); }
// The player's input step (sub_820F2988) once it knows whether the player aims (0x820F34A0): while a beetle is out, the
// button is ours.
void PdHookBeetleAim() { PdBeetleAim(HookContext(), HookBase()); }
// The player's tick (sub_820FF678) as it puts the camera at the player's eyes (0x821005E0: r3 = the place, a copy on the stack;
// r6, r7 = the place and the rooms from which the camera's own rooms are found): while they look through their beetle, it goes there.
void PdHookBeetleCamera(PPCRegister& r3, PPCRegister& r6, PPCRegister& r7) {
  const uint32_t from = PdBeetleCamera(HookContext(), HookBase(), r3.u32);
  if (!from) return;
  r6.u64 = from;
  r7.u64 = from + 16;
}
// The gun renderer (sub_821761F8) at its start: no gun in the beetle's view (true = nothing is drawn).
bool PdHookBeetleHidesGun() { return PdBeetleSeesThrough(HookBase()); }
// Is a player's own body needed (sub_820FD4A8 at 0x820FD6C4; r11 = the camera's mode, r30 = the player)? Yes for the CamSpy's
// view (2), and so for the beetle's.
void PdHookBeetleOwnBody(PPCRegister& r11, PPCRegister& r30) {
  if (pd::beetle::g_view.on && r30.u32 == pd::player::Player(HookBase(), 0)) r11.u64 = 2;
}

// The gun renderer (sub_821761F8) just before it blends a charging Mauler's colour
// (`bl colour_blend` at 0x821767D0; r3 = the colour it blends towards, r29 = the hand):
// a Slow Gun blends towards its own colour.
void PdHookSlowChargeColour(PPCRegister& r3, PPCRegister& r29) {
  if (HookBase()[r29.u32] != pd::slow::kWeaponSlow) return;
  r3.u64 = pd::slow::g_charge_colour;
}

// The player's move tick before its input step (`bl 0x820f2988` at 0x820F4DB0): a
// slowed local player's clock runs slower (movement, stick aim).
void PdHookSlowMoveClock() { PdSlowMoveClock(HookBase()); }

// The player's per-frame function sub_820FC6E0 around its gun tick (`bl
// bgun_tick_gameplay2` at 0x820FC798, and 0x820FC79C after it): a slowed local player's
// gun runs slower; the clock is put back after.
void PdHookSlowGunClock() { PdSlowGunClock(HookBase()); }
void PdHookSlowGunClockDone() { PdSlowGunClockDone(HookBase()); }

// ---- The Chameleon (pd_chameleon.h) -------------------------------------------------
// Each hook's site and what it does there are in pd_chameleon.h's header comment and in
// perfect_dark_config.toml, "Chameleon".

// shot_calculate_hits (sub_821FBAA8) at its Farsight check (0x821FBD6C; the shot's gset at
// 328(r1), its weapon first): a Chameleon shot jumps past the wall tests (0x821FBF34).
bool PdHookChamSkipWalls(PPCRegister& r1) { return HookBase()[r1.u32 + 328] == pd::cham::kWeapon; }

// bgun_tick_gameplay2 (sub_8217CD40) where the X-ray scanner is found off (0x8217CE50; r31 =
// the player): a Chameleon holder takes the scanner's branch (0x8217CE00), the X-ray view.
// The Phantom's ghost with pd_phantom_ghost_view = xray takes it too (pd_phantom.h, "The ghost's view").
bool PdPhantomGhostSees(const uint8_t* base, uint32_t player, pd::phantom::GhostView view) {
  return pd::phantom::g_ghost_view == view && pd::phantom::g_ghost.on && pd::cham::IsLocalPlayer(base, player);
}
bool PdHookChamXray(PPCRegister& r31) {
  return pd::cham::Holds(HookBase(), r31.u32) || PdPhantomGhostSees(HookBase(), r31.u32, pd::phantom::GhostView::kXray);
}

// The gun renderer (sub_821761F8) skips the gun in X-ray mode (0x8217627C; r26 = the
// player): a Chameleon holder's gun is drawn anyway (0x821762C0).
bool PdHookChamShowGun(PPCRegister& r26) {
  return pd::cham::Holds(HookBase(), r26.u32) || PdPhantomGhostSees(HookBase(), r26.u32, pd::phantom::GhostView::kXray);
}

// ... after the view is set (0x8217CECC): the Farsight's X-ray colours, if chosen.
void PdHookChamXrayColours(PPCRegister& r31) {
  namespace cham = pd::cham;
  uint8_t* base = HookBase();
  const uint32_t player = r31.u32;
  if (PdPhantomGhostSees(base, player, pd::phantom::GhostView::kXray) && base[player + cham::kPlayerVisionMode + 1] == 1) {
    std::memcpy(base + player + cham::kPlayerEcol, pd::phantom::kXrayEcol, 3);  // the ghost's cyan X-ray
    std::memcpy(base + player + cham::kPlayerEpcol, pd::phantom::kXrayEpcol, 3);
    return;
  }
  if (!cham::g_farsight_colours || !cham::Holds(base, player)) return;
  if (base[player + cham::kPlayerVisionMode + 1] != 1) return;  // u16 visionmode: X-ray = 1
  static const uint8_t kEcol[3] = {16, 24, 8}, kEpcol[3] = {0, 1, 2};  // the Farsight's (bondgun.c ~8016)
  std::memcpy(base + player + cham::kPlayerEcol, kEcol, 3);
  std::memcpy(base + player + cham::kPlayerEpcol, kEpcol, 3);
}

// The level renderer (sub_820D9270) as it stores the X-ray walls' range (`stfs f1,40(r29)`
// at 0x820D9400; the props' range is already at +36; r29 = the player): a Chameleon
// holder's props range becomes pd_cham_xray_distance, the walls' as far again past it as the
// stage's were. f1 is used again for the rooms' box after.
void PdHookChamXrayRange(PPCRegister& f1, PPCRegister& r29) {
  namespace cham = pd::cham;
  uint8_t* base = HookBase();
  // The Phantom's ghost in its X-ray view: pd_phantom_xray_range instead.
  const bool ghost = PdPhantomGhostSees(base, r29.u32, pd::phantom::GhostView::kXray);
  if (!ghost && !cham::Holds(base, r29.u32)) return;
  const uint32_t at = r29.u32 + cham::kPlayerXrayPropDist;
  const float stage = pd::player::LoadF32(base, at);
  const float range = float(ghost ? pd::phantom::g_xray_range : cham::g_rules.xray_range);
  f1.f64 = f1.f64 - stage + range;
  pd::player::StoreF32(base, at, range);
}

// bgun_tick_gameplay2 before its RCP120 cloak part (0x8217CF08; r31 = the player): a
// Chameleon holder's cloak device is turned on, every frame.
// The sniper's camo (pd_sniper.h "Camo") turns it on the same way while its holder is scoped
// with the first function.
void PdHookChamCloak(PPCRegister& r31) {
  namespace cham = pd::cham;
  namespace sniper = pd::sniper;
  uint8_t* base = HookBase();
  // The gun tick runs for every player on this PC; only this PC's own player (number 0)
  // can want the camo (the others' cloaks come from their own PCs).
  const bool local = cham::IsLocalPlayer(base, r31.u32);
  const bool camo = sniper::WantsCamo(base, r31.u32, local ? 0 : -1);
  if (local && camo != sniper::g_local_camo) {
    REXLOG_INFO("[sniper] camo {}", camo ? "on" : "off");
    sniper::g_local_camo = camo;
  }
  sniper::g_camo = camo;  // for the RCP120 check just after, in the same tick
  // The Phantom's ghost (whoever holds the Wraith Hands) is cloaked too, all the time
  // (pd_phantom_cloak 0 = not at all).
  const bool ghost = base[r31.u32 + pd::phantom::kPlayerWeapon] == pd::phantom::kHands && pd::phantom::g_rules.cloak > 0;
  if (!cham::Holds(base, r31.u32) && !camo && !ghost) return;
  const uint32_t at = r31.u32 + cham::kPlayerDevices;
  pd::player::StoreU32(base, at, pd::player::LoadU32(base, at) | cham::kDeviceCloakRcp120);
}

// ... its "is it the RCP120" check (`cmplwi r11,13` at 0x8217CF2C; r11 = the weapon): a
// Chameleon jumps past the cloak's ammo cost and the "not the RCP120: cloak off" (to
// 0x8217D0D4). Any other weapon gets there as before (so a weapon change ends the cloak).
// A sniper in camo jumps too; without the camo the game turns its device off.
bool PdHookChamKeepCloak(PPCRegister& r11) {
  if (r11.u32 == pd::phantom::kHands && pd::phantom::g_rules.cloak > 0) return true;  // the ghost
  return r11.u32 == pd::cham::kWeapon || (r11.u32 == pd::sniper::kWeapon && pd::sniper::g_camo);
}

// The chr tick's cloak (sub_82108BD0, `cmplwi r9,13` at 0x8210904C; r9 = the player's
// weapon, not used after): a Chameleon answers as the RCP120, so its device cloaks it.
// The sniper too (its device is only on in camo).
void PdHookChamAsRcp(PPCRegister& r9) {
  if (r9.u32 == pd::cham::kWeapon || r9.u32 == pd::sniper::kWeapon) r9.u64 = pd::cham::kRcp120;
  if (r9.u32 == pd::phantom::kHands && pd::phantom::g_rules.cloak > 0) r9.u64 = pd::cham::kRcp120;  // the ghost
}

// chr_uncloak_temporarily (sub_82108B90) as it sets the reveal (`sth r11,730(r31)` at
// 0x82108BB4; r11 = 120 frames, r31 = the chr): a Chameleon holder's lasts pd_cham_reveal_ms.
void PdHookChamReveal(PPCRegister& r11, PPCRegister& r31) {
  namespace cham = pd::cham;
  uint8_t* base = HookBase();
  const int n = cham::PlayerNumberOfChr(base, r31.u32);
  // The Phantom's ghost never shows: its punches don't uncloak it.
  if (n >= 0 && base[pd::player::Player(base, n) + pd::phantom::kPlayerWeapon] == pd::phantom::kHands) {
    r11.u64 = 0;
    return;
  }
  const bool holds = n >= 0 ? cham::Holds(base, pd::player::Player(base, n)) : cham::BotHolds(base, r31.u32);
  if (!holds) return;
  r11.u64 = uint32_t(std::max(1, cham::g_rules.reveal_ms * 60 / 1000));
}

// hand_tick_attack (sub_821FC9D8) at its attack switch (0x821FCB00; r26 = the attack type,
// r27 = the weapon, r31 = the hand): the Sonar Pulse (special number kSpecialSonar, which
// the switch ignores) starts here.
void PdHookChamAttack(PPCRegister& r26, PPCRegister& r27, PPCRegister& r31) {
  namespace cham = pd::cham;
  uint8_t* base = HookBase();
  if (r27.u32 == cham::kWeapon) cham::g_shot_hit_player = false;  // a new shot (through walls)
  if (r26.u32 != cham::kSpecialSonar || r27.u32 != cham::kWeapon) return;
  const uint32_t player = pd::player::LoadU32(base, cham::kGVarsCurrentPlayer);
  const bool started = cham::Fire(base, player);
  REXLOG_INFO("[cham] sonar pulse {} (hand {})", started ? "started" : "refused (cooldown or ammo)", r31.u32);
}

// The radar (sub_821F5D10) where it skips a cloaked player (0x821F5FBC; r9 = the cloak
// bit): during this PC's Sonar Pulse every player shows on the radar, cloaked or not.
// r11 = the chr: the Phantom's ghost always shows (main.cpp PdPhantomOnRadar).
void PdHookChamRadar(PPCRegister& r9, PPCRegister& r11) {
  if (pd::cham::g_sonar_left60 > 0.0f || PdPhantomOnRadar(HookBase(), r11.u32)) r9.u64 = 0;
}

// chr_get_cloak_alpha (sub_821092E8; r3 = the chr at its start, the alpha at its end,
// 0x82109394): Stillness and Mutual sight (pd::cham::CloakAlpha).
namespace {
uint32_t cham_alpha_chr = 0;
}
void PdHookChamCloakAlphaEntry(PPCRegister& r3) { cham_alpha_chr = r3.u32; }
void PdHookChamCloakAlpha(PPCRegister& r3) {
  uint8_t* base = HookBase();
  int32_t alpha = pd::cham::CloakAlpha(base, cham_alpha_chr, int32_t(r3.u32));
  alpha = pd::sniper::CamoAlpha(base, pd::sniper::g_rules, cham_alpha_chr, alpha);  // the sniper's camo
  alpha = PdPhantomAlpha(base, cham_alpha_chr, alpha);  // the ghost is always partly see-through
  r3.u64 = uint32_t(alpha);
}

// ---- The sniper (pd_sniper.h) ----------------------------------------------------------

// A shot's spread as the shot is built: online sub_8217C1E0 at 0x8217C358 (f30, r28 = the
// player), offline bgun_calculate_player_shot_spread at 0x8217C064 (f31, r30 = the player).
// A sniper fired from the hip gets the hip spread.
void PdHookSnipeSpreadNet(PPCRegister& r28, PPCRegister& f30) {
  f30.f64 = PdSnipeShotSpread(HookBase(), r28.u32, f30.f64);
}
void PdHookSnipeSpreadLocal(PPCRegister& r30, PPCRegister& f31) {
  f31.f64 = PdSnipeShotSpread(HookBase(), r30.u32, f31.f64);
}

// The input step before its zoom calls (0x820F4238; r1 = its stack, r27 = g_Vars): the
// sniper's zoom goes in steps; true = jump past the game's continuous zoom (0x820F4260).
bool PdHookSnipeZoom(PPCRegister& r1, PPCRegister& r27) { return PdSnipeZoom(HookBase(), r1.u32, r27.u32); }

// The player-hit function (the victim's PC replaying a hit) at its shield check
// (0x821276EC; r28 = the chr, f29 = the hit's shield damage, f30 = the health it takes): a
// sniper's killing head shot jumps past the shield (0x82127730).
bool PdHookSnipePierceShield(PPCRegister& r1, PPCRegister& r25, PPCRegister& r28, PPCRegister& f29, PPCRegister& f30) {
  PdDartNoPush(HookBase(), r1.u32, r25.s32);
  return PdSnipePierceShield(HookBase(), r1.u32, r28.u32, f29.f64, f30.f64);
}

// obj_damage's glass check (0x82220CF0; r31 = the object, r30 = the weapon, r27 = the
// player): a sniper shot breaks every pane it goes through.
void PdHookSnipeGlass(PPCRegister& r31, PPCRegister& r30, PPCRegister& r27) {
  PdSnipeGlass(HookBase(), r31.u32, r30.u32, r27.u32);
}

// chr_render on its IR path (0x8211352C, the branch after the IR colour; r1 = its stack with
// the chr's tint r, g, b, a as u32s at 96..108): while this PC's player has the sniper's
// Thermal on, the IR scanner's red becomes a solid orange, the heat trails' (pd_sniper.h).
void PdHookSnipeIrColour(PPCRegister& r1) {
  if (!pd::sniper::g_thermal) return;  // the IR scanner itself stays red
  uint8_t* base = HookBase();
  pd::player::StoreU32(base, r1.u32 + 96, pd::sniper::kHeatRgb[0]);
  pd::player::StoreU32(base, r1.u32 + 100, pd::sniper::kHeatRgb[1]);
  pd::player::StoreU32(base, r1.u32 + 104, pd::sniper::kHeatRgb[2]);
  pd::player::StoreU32(base, r1.u32 + 108, 255);  // a solid tint (the game's is 128, half)
}

// chr_tick right after model_set_matrices_with_anim (0x82112DE4): the character's joint
// matrices are filled; a ragdoll overwrites them here (pd_ragdoll.h).
void PdHookRagdollPose(PPCRegister& r1, PPCRegister& r22, PPCRegister& r29) {
  pd::ragdoll::OnPose(HookBase(), r1.u32, r22.u32, r29.u32);
}

// chr_tick's start (0x82111FF4), for every character every frame: the ragdolls' frame work,
// once per level frame (pd_ragdoll.h).
void PdHookRagdollFrame() {
  pd::ragdoll::TickOnce(HookContext(), HookBase());
}

// A dead character's shadow (0x82113AFC), its blood (0x82164230) and the test whether it is on screen
// (0x8220F668): at its ragdoll's place (pd_ragdoll.h).
void PdHookRagdollShadow(PPCRegister& r27, PPCRegister& f1, PPCRegister& f2, PPCRegister& f3) {
  pd::ragdoll::OnShadow(r27.u32, &f1.f64, &f2.f64, &f3.f64);
}
void PdHookRagdollBlood(PPCRegister& r21, PPCRegister& r26, PPCRegister& r31) {
  pd::ragdoll::OnBlood(HookBase(), r26.u32, r31.u32, r21.u32);
}
void PdHookRagdollOnScreen(PPCRegister& r1, PPCRegister& r3, PPCRegister& r4) {
  static const uint32_t scratch = rex::system::kernel_state()->memory()->SystemHeapAlloc(16);
  r4.u64 = pd::ragdoll::OnScreenTest(HookContext(), HookBase(), r1.u32, r3.u32, r4.u32, scratch);
}

// The first-person hands' render (sub_821761F8 at 0x82176768; r28 = their tint, RGBA): under
// the IR scanner it is 0xFF000080, red at half strength; under Thermal the heat orange.
void PdHookSnipeHandColour(PPCRegister& r28) {
  if (pd::sniper::g_thermal && r28.u32 == 0xFF000080u) {
    r28.u64 = (pd::sniper::kHeatRgb[0] << 24) | (pd::sniper::kHeatRgb[1] << 16) | (pd::sniper::kHeatRgb[2] << 8) | 0x80u;
  }
}

// An object's model draw sub_82219A70 around its model_render call (0x82219E0C; r25 = the
// prop, r27 = the render data, its colour at +0x38 as RGBA): a heat source seen through
// Thermal gets the bodies' solid heat orange over its whole model, as chr_render's IR path
// gives a body (pd_sniper.h "Heat sources"). The function then draws the prop's children
// (a mine stuck to a crate) with the same render data, so the colour is put back right
// after the draw (0x82219E10).
namespace {
uint32_t heat_colour_saved = 0;
bool heat_colour_changed = false;
}
void PdHookSnipeObjectHeatBefore(PPCRegister& r25, PPCRegister& r27) {
  uint8_t* base = HookBase();
  if (!r25.u32 || !pd::sniper::ShowsHeat(base, r25.u32, false)) return;
  heat_colour_saved = pd::player::LoadU32(base, r27.u32 + 0x38);
  heat_colour_changed = true;
  pd::player::StoreU32(base, r27.u32 + 0x38, pd::sniper::HeatRgba());
}
void PdHookSnipeObjectHeatAfter(PPCRegister& r27) {
  if (!heat_colour_changed) return;
  heat_colour_changed = false;
  pd::player::StoreU32(HookBase(), r27.u32 + 0x38, heat_colour_saved);
}

// The IR lens draw sub_8215A388 at its two colour calls (0x8215A6CC and 0x8215A778, r4 =
// the RGBA colour it multiplies the rows of the picture by): under Thermal the lens lets
// green and blue through (pd_sniper.h LensColour): a heat palette with orange bodies.
void PdHookSnipeLensColour(PPCRegister& r4) {
  if (pd::sniper::g_thermal) r4.u64 = pd::sniper::LensColour(r4.u32);
}

// botact_get_shoot_interval60 (0x820CD5A8; r3 = the frames between a simulant's shots so
// far, r30 = the weapon): the sniper's adds its recovery, as a player waits.
void PdHookSnipeBotInterval(PPCRegister& r3, PPCRegister& r30) {
  if (r30.u32 == pd::shredder::kWeapon) {  // the Shredder's adds its pump
    r3.u64 = uint32_t(pd::shredder::BotShotInterval(int32_t(r3.u32)));
    return;
  }
  if (r30.u32 == pd::dart::kWeapon) {  // the Charge Dart Rifle's, its charge
    r3.u64 = uint32_t(pd::dart::BotShotInterval(int32_t(r3.u32)));
    return;
  }
  if (r30.u32 == pd::riposte::kWeapon) {  // the Riposte's: none from behind its barrier
    r3.u64 = uint32_t(PdRiposteBotInterval(int32_t(r3.u32)));
    return;
  }
  if (r30.u32 == pd::psg::kWeapon) {  // the PSG's: none while its orb is out
    r3.u64 = uint32_t(PdPsgBotInterval(HookBase(), int32_t(r3.u32)));
    return;
  }
  if (r30.u32 == pd::scorpion::kWeapon) {  // the Scorpion's: a player's wait, and a second more to aim
    r3.u64 = r3.u32 + uint32_t(pd::scorpion::g_rules.wait * 60.0f) + 60;
    return;
  }
  if (r30.u32 == pd::fence::kWeapon) {  // the Thunder Fence's: a node every second and a half
    r3.u64 = r3.u32 + 60;
    return;
  }
  if (r30.u32 == pd::pulsar::kWeapon) {  // the orb launcher's: a little slower than a player's
    r3.u64 = r3.u32 + uint32_t(pd::pulsar::g_rules.wait * 90.0f);
    return;
  }
  if (r30.u32 == pd::hydra::kWeapon) {  // the Hydra's: its charge
    r3.u64 = uint32_t(pd::hydra::BotInterval(pd::dart::g_bot_now, int(r3.u32)));
    return;
  }
  if (r30.u32 == pd::argos::kWeapon) {  // the Argos': a spider every three seconds or so
    r3.u64 = r3.u32 + uint32_t(pd::argos::g_rules.wait * 60.0f) + 120;
    return;
  }
  if (r30.u32 == pd::gas::kWeapon) {  // the gas weapon's: time for a cloud to grow before the next one
    r3.u64 = r3.u32 + uint32_t(pd::gas::g_rules.wait * 60.0f) + 90;
    return;
  }
  if (r30.u32 == pd::hijack::kWeapon) {  // the Hijack's: a player's wait, and a second more
    r3.u64 = r3.u32 + uint32_t(pd::hijack::g_rules.wait * 60.0f) + 60;
    return;
  }
  if (r30.u32 == pd::beetle::kWeapon) {  // the Beetle's: now and then (PdBeetleBotShot)
    r3.u64 = r3.u32 + 60;
    return;
  }
  if (r30.u32 != pd::sniper::kWeapon) return;
  r3.u64 = uint32_t(pd::sniper::BotShotInterval(HookBase(), int32_t(r3.u32)));
}

// Just after a shot's sound started (r3 = its handle, r31 = the gset): the local player's
// shot (sub_82179620, 0x821799AC) and another player's (sub_82120120, 0x821203B0).
void PdHookSnipeShotSound(PPCRegister& r3, PPCRegister& r31) {
  PdSnipeShotSound(HookContext(), HookBase(), r31.u32, r3.u32);
}
void PdHookSnipeRemoteShotSound(PPCRegister& r3, PPCRegister& r31) {
  PdSnipeShotSound(HookContext(), HookBase(), r31.u32, r3.u32);
}

// ---- The custom network message (pd_net_msg.h) ---------------------------------------
// The Lift call message's write (sub_822B04C8), read (sub_822B0418) and handle
// (sub_822B0368), at their entries: r3 = the message, r4 = the bit stream.
bool PdHookNetMsgWrite(PPCRegister& r3, PPCRegister& r4) {
  bool ok = false;
  if (!pd::netmsg::OnWrite(HookContext(), HookBase(), r3.u32, r4.u32, &ok)) return false;
  r3.u64 = ok ? 1 : 0;
  return true;
}
bool PdHookNetMsgRead(PPCRegister& r3, PPCRegister& r4) {
  pd::netmsg::OnRead(HookContext(), HookBase(), r3.u32, r4.u32);
  r3.u64 = 1;
  return true;  // the game's read is always replaced (OnRead repeats it for a real lift call)
}
bool PdHookNetMsgHandle(PPCRegister& r3) {
  if (!pd::netmsg::OnHandle(HookBase(), r3.u32)) return false;
  r3.u64 = 1;
  return true;
}

// ---- The Drone (pd_drone.h) ------------------------------------------------------------
// obj_init_matrices sub_82219560 at its autogun check (`cmplwi cr6,r11,13` at 0x822195DC;
// r11 = the object type, r31 = the object): a drone wears the CamSpy's model, which has
// none of the parts autogun_init_matrices reads, so it is shown type 0 and takes the
// generic path (model_set_matrices). r11 is only compared after this.
void PdHookDroneMatrices(PPCRegister& r11, PPCRegister& r31) {
  if (PdDroneMatrices(HookBase(), r31.u32)) r11.u64 = 0;
}

// autogun_tick before the owner sends its sentry's firing (0x82207B08, r31 = the object):
// a drone never fires the sentry's own bullets (main.cpp PdDroneFiring).
void PdHookDroneFiring(PPCRegister& r31) { PdDroneFiring(HookBase(), r31.u32); }

// explosion_create_complex (sub_8214A048) after its prologue (0x8214A0A0): r31 = the source
// prop or 0, r30 = the position (used when there is no prop), r29 = the type, r26 = the
// type's entry. Every explosion is noted; the owner's PC checks its drone against it.
void PdHookDroneExplosion(PPCRegister& r26, PPCRegister& r29, PPCRegister& r30, PPCRegister& r31) {
  namespace pl = pd::player;
  uint8_t* base = HookBase();
  const pl::Vec at = pl::LoadVec(base, r31.u32 ? r31.u32 + pl::kPropPos : r30.u32);
  pd::drone::g_booms.push_back({at, pl::LoadF32(base, r26.u32 + pd::drone::kExplosionRadius),
                                pl::LoadF32(base, r26.u32 + pd::drone::kExplosionDamage), int(r29.s32)});
  PdGasNoteBoom(at, pl::LoadF32(base, r26.u32 + pd::drone::kExplosionRadius), int(r29.s32));  // it may light gas
  PdArgosNoteBoom(at, pl::LoadF32(base, r26.u32 + pd::drone::kExplosionRadius));  // or destroy a spider,
  PdBeetleNoteBoom(at, pl::LoadF32(base, r26.u32 + pd::drone::kExplosionRadius));  // or a beetle
}

// The thrown-projectile maker sub_821709E8 (this PC's throws, other PCs' replayed throws) at
// its Laptop check (`cmplwi cr6,r11,14` at 0x82170B28; r11 = the weapon): the Drone makes a
// sentry too (laptop_deploy builds it with the model its throw names: the CamSpy's).
void PdHookDroneDeployCheck(PPCRegister& r11) { r11.u64 = PdDroneDeployCheck(r11.u32); }

// laptop_deploy's explosion of the old sentry (the call at 0x8221E678; r4 pos, r5 rooms,
// r11 the old prop): a drone's goes where this PC last drew it (main.cpp PdDroneReplaceBlast).
void PdHookDroneReplaceBlast(PPCRegister& r4, PPCRegister& r5, PPCRegister& r11) {
  PdDroneReplaceBlast(HookContext(), HookBase(), r4, r5, r11.u32);
}


// A prop to keep in step with the other PCs whose object (r8) is gone: true = skip it.
bool PdHookSyncNoObject(PPCRegister& r8) {
  if (r8.u32) return false;
  REXLOG_INFO("[fixes] a prop to sync has no object: skipped");
  return true;
}

// A throw of another PC about to be made here: true = it was made already (pd_throws.h).
bool PdHookThrowRepeated(PPCRegister& r6, PPCRegister& r7, PPCRegister& r9) {
  return pd::throws::Repeated(int(r6.s32), r7.u32, r9.s32);
}

// The same for a shot that makes a projectile (r3 = where it starts, followed by its two directions;
// r6 = the shooter, r7 = the weapon, r8 = the function).
bool PdHookShotRepeated(PPCRegister& r3, PPCRegister& r6, PPCRegister& r7, PPCRegister& r8) {
  return pd::throws::RepeatedShot(int(r6.s32), r7.u32, r8.u32 & 0xFF, HookBase() + r3.u32);
}

// ---- Test tools (pd_player.h) ------------------------------------------------------

// The player input step sub_820F2988, after its stack frame is made: the test
// pipe's requests for the local player run here, on the game thread.
void PdHookTestPlayerTick() {
  PdTestPlayerTick(HookContext(), HookBase());
}

// Around bot_tick (sub_820C9150) in the props tick (r31 = the simulant's prop): a
// simulant slowed or hasted by Chronos runs on a scaled clock (main.cpp PdSlowBotClock).
void PdHookSlowBotClock(PPCRegister& r31) { PdSlowBotClock(HookBase(), r31.u32); }
void PdHookSlowBotClockDone() { PdSlowBotClockDone(HookBase()); }

// bot_tick (sub_820C9150) just before bot_apply_movement (0x820C9A2C; r30 != 0 on the
// owner path, r31 = the chr, r28 = the aibot): a simulant's sidestep (main.cpp PdSimsMove).
void PdHookSimsMove(PPCRegister& r28, PPCRegister& r30, PPCRegister& r31) {
  PdSimsMove(HookContext(), HookBase(), r30.u32 != 0, r31.u32, r28.u32);
}

// botinv_give_prop (sub_820CB188) after a weapon pickup, before 0x820CB1F0 (r3 = the
// inventory item, NULL when the inventory was full; r29 = the chr, r30 = the weapon):
// true skips the store into the item (main.cpp PdBotPickupNoSlot).
bool PdHookBotPickupNoSlot(PPCRegister& r3, PPCRegister& r29, PPCRegister& r30) {
  return PdBotPickupNoSlot(HookBase(), r29.u32, r30.u32, r3.u32);
}

// ---- Rooms with more than 255 bot waypoints (pd_waypoints.h) ----
// setup_load_waypoints (sub_821F06A0): before it resets the rooms' counts
// (0x821F07F4), at each `numwaypoints++` (0x821F08C8, r30 = the room), and at its
// end (0x821F08DC).
void PdHookWaypointsClear() { pd::waypoints::Clear(); }
void PdHookWaypointsCount(PPCRegister& r30) { pd::waypoints::Count(r30.s32); }
void PdHookWaypointsFinish() { pd::waypoints::Finish(); }

// The reads of a room's `numwaypoints` (struct room +9, rooms are 140 bytes), just
// after the `lbz`: our count goes in the register instead.
// waypoint_find_closest_to_pos sub_821EF0F8: 0x821EF1F0 (r10 = room, r11 = count)
// and its loop bound 0x821EF47C (r10 = room, r7 = count).
void PdHookWaypointsLookupFirst(PPCRegister& r10, PPCRegister& r11) {
  r11.u64 = pd::waypoints::RoomCount(r10.s32, r11.u32);
}
void PdHookWaypointsLookupLoop(PPCRegister& r7, PPCRegister& r10) {
  r7.u64 = pd::waypoints::RoomCount(r10.s32, r7.u32);
}
// botroom's defend pads sub_820CDAB0: 0x820CDBE0 (r10 = room * 140, r26 = count).
void PdHookWaypointsBotRoom(PPCRegister& r10, PPCRegister& r26) {
  r26.u64 = pd::waypoints::RoomCount(r10.s32 / 140, r26.u32);
}

// botinv_score_weapon sub_820CB318 storing its "use" score at its two exits (r5 at
// 0x820CBBA4, r31 at 0x820CBBB8; r25 = the weapon, r26 = the chr): weapons by range.
void PdHookSimsScoreWeapon(PPCRegister& r5, PPCRegister& r25, PPCRegister& r26) {
  uint32_t score = r5.u32;
  PdSimsScoreWeapon(HookBase(), r26.u32, r25.u32, &score);
  r5.u64 = score;
}
void PdHookSimsScoreWeaponEarly(PPCRegister& r25, PPCRegister& r26, PPCRegister& r31) {
  uint32_t score = r31.u32;
  PdSimsScoreWeapon(HookBase(), r26.u32, r25.u32, &score);
  r31.u64 = score;
}

// chr_shoot (sub_8212EEF0) just before chr_create_fireslot (0x82130288; r1 = chr_shoot's
// frame, r28 = the chr): a simulant's Shredder starts its bolt, a Chameleon holder is shown
// (main.cpp PdBotShot).
void PdHookBotShot(PPCRegister& r1, PPCRegister& r28) { PdBotShot(HookContext(), HookBase(), r1.u32, r28.u32); }

// ---- Custom weapons (pd_custom_weapons.h) ------------------------------------------
// A few generic hooks, each placed at several addresses (perfect_dark_config.toml,
// "Custom weapons"). Each passes one register: the weapon number being checked.

// A check that rejects weapon numbers above 0x2C (or 0x41, or 35), where passing
// means jumping to the code that follows for an accepted weapon: true for a
// custom weapon (jump_address_on_true = that code). No register is changed.
bool PdHookCustomPass(PPCRegister& weapon) {
  return pd::custom::IsCustom(weapon.u32);
}

// A check that asks "which weapon is this?" (is it a gun, the crossbow...), where
// the register is not used afterwards for anything else: a custom weapon's number
// becomes its base weapon's.
void PdHookCustomAsBase(PPCRegister& weapon) {
  if (!pd::custom::IsCustom(weapon.u32)) return;
  weapon.u64 = pd::custom::AsBase(weapon.u32);
}

// bgun_create_fx's tracer switch (r26 from 0x82174E38): as PdHookCustomAsBase, but the Phantom
// answers as the Falcon, so Exorcise (a copy of the Falcon's shot) gets a tracer (pd_phantom.h,
// "Exorcise's tracer"); its base, the Rocket Launcher, has none.
void PdHookBeamAsBase(PPCRegister& weapon) {
  if (weapon.u32 == pd::phantom::kWeapon) {
    weapon.u64 = pd::phantom::kTracerAsWeapon;
    return;
  }
  PdHookCustomAsBase(weapon);
}

// ---- Simulants with custom weapons ---------------------------------------------------

// A weapon check on the simulants' fire path (bot_tick_unpaused, chr_shoot,
// botact_shoot_farsight; perfect_dark_config.toml "Simulants"), on a register that is
// not used afterwards: a custom weapon is taken for the weapon whose simulant behaviour
// it has (pd::custom::BotAs: the Chronos for the Mauler...).
void PdHookBotAs(PPCRegister& weapon) {
  if (!pd::custom::IsCustom(weapon.u32)) return;
  weapon.u64 = pd::custom::BotAs(weapon.u32);
}

// chr_shoot's choice of a projectile (0x8212F658, r11 = the simulant's weapon), as the players' fire
// paths: remembered for the bolt made next, then as PdHookBotAs.
void PdHookBotProjectile(PPCRegister& r11) {
  pd::crossbow::g_firing_weapon = r11.u32;
  PdHookBotAs(r11);
}

// The simulants' reads of the match's weapon slots (botinv_score_all_weapons,
// mp_get_weapon_slot_by_weapon_num, mp_has_shield) take g_MpWeapons[slot] straight from
// the game's table: a custom weapon's slot index (47 and up) would read past it. The
// weapon number the code just loaded is replaced by the right one
// (pd::weapons::WeaponNumber); `slot` = which of the 6 slots.
void PdHookBotSlotWeapon(PPCRegister& number, PPCRegister& slot) {
  const uint8_t* base = HookBase();
  const uint8_t index = base[pd::weapons::kGameSlots + slot.u32];
  if (index < pd::weapons::kWeaponTableCount) return;  // the game's own read is right
  number.u64 = pd::weapons::WeaponNumber(base, index);
}

// "Which model is this weapon drawn with?" (the third-person model, sub_821F4C68,
// which returns a model number in r3): a custom weapon with a model of its own
// answers with it at once (true: the function returns); any other custom weapon's
// number becomes its look weapon's (the Ricochet Laser is drawn as a Mauler), or
// its base weapon's, and the game's table answers.
bool PdHookCustomAsLook(PPCRegister& weapon) {
  if (!pd::custom::IsCustom(weapon.u32)) return false;
  if (const uint32_t model = pd::custom::OwnModelNumber(weapon.u32)) {
    weapon.u64 = model;
    return true;
  }
  weapon.u64 = pd::custom::AsLook(weapon.u32);
  return false;
}

// The primary/secondary bit of the current weapon, at `srawi rD,rS,3` where rS =
// weapon number - 1 (the bit's position in the player config's gunfuncs): a
// custom weapon gets the position of its spare bit.
void PdHookCustomFuncBit(PPCRegister& weapon_minus_1) {
  const int i = pd::custom::IndexOf(weapon_minus_1.u32 + 1);
  if (i < 0) return;
  weapon_minus_1.u64 = uint32_t(pd::custom::FuncBitWeapon(i) - 1);
}

// weapon_get_pickup_text (sub_8220CD78) right after it loads the pickup-name table
// into r8: the copy with the custom weapons' rows.
void PdHookCustomPickupNames(PPCRegister& r8) {
  if (pd::custom::g_pickup_names) r8.u64 = pd::custom::g_pickup_names;
}

// The remote shot replay's crossbow check (sub_82171430 at 0x821715E0, r11 = the
// shot's weapon number): remembered for the bolt made next, then as
// PdHookCustomAsBase.
void PdHookCustomFireReplay(PPCRegister& r11) {
  pd::crossbow::g_firing_weapon = r11.u32;  // the bolt made next is this weapon's
  PdHookCustomAsBase(r11);
}

// The local fire path's crossbow check (sub_8217F5A0 at 0x8217F9B8, r11 = the
// firing weapon's number): remembered for the bolt made next, then as
// PdHookCustomAsBase.
void PdHookCustomFireLocal(PPCRegister& r11) {
  pd::crossbow::g_firing_weapon = r11.u32;
  PdHookCustomAsBase(r11);
}

// ---- The Swap Mine (pd_swap.h) ------------------------------------------------------

// The Detonate press sub_8220D220 at `or r11,r7,r11` (r7 = the player's mine bit, r31 =
// the player): a Swap Mine holder's press is a teleport (main.cpp PdSwapPress), not a
// detonation.
// A Drone holder's press is Change Mode (main.cpp PdDronePress), not a detonation either.
void PdHookSwapPress(PPCRegister& r7, PPCRegister& r31) {
  if (r31.u32 == 0) pd::crossbow::g_pressed = true;  // told to the other PCs if there are bolts (PdXbowTellTick)
  if (PdGeminiPress(HookBase(), r31.u32) || PdFencePress(HookBase(), r31.u32) || PdPsgPress(HookBase(), r31.u32) || PdDronePress(HookBase(), r31.u32) || PdSwapPress(HookBase(), r31.u32)) r7.u64 = 0;
}

// player_die_by_shooter at `mr r28,r3` (r3 = the shooter): the swap credit.
void PdHookSwapCredit(PPCRegister& r3) { r3.u64 = PdSwapCredit(HookBase(), r3.u32); }

// The thrown-projectile maker sub_821709E8 at its end (0x82170CE8, r30 = the object it made,
// 0 = none; every PC, for every throw): a Swap Mine joins the list (main.cpp PdSwapMineMade).
// The death drop's loop over the weapons (sub_82221C10 at 0x82221C94; r31 = the weapon): the
// Wraith Hands are skipped (main.cpp PdPhantomNoDrop): true jumps to the loop's next weapon.
bool PdHookPhantomNoDrop(PPCRegister& r31) { return PdPhantomNoDrop(r31.u32); }

// ---- The Phantom (pd_phantom.h) ------------------------------------------------------------

// bwalk_try_delta_nopush's entry (sub_82102520; r7 = the collision types to test a move of the
// current player against): this PC's ghost walks through doors, windows and objects
// (PdPhantomWalkTypes).
// First the move itself (r3 = its x, y, z): an enemy's Thunder Fence takes the part that goes into it.
void PdHookPhantomWalkTypes(PPCRegister& r3, PPCRegister& r7) {
  PdFenceWalk(HookBase(), r3.u32);
  r7.u64 = PdPhantomWalkTypes(HookBase(), r7.u32);
}

// mpstats_record_death's entry (sub_82181D88: r3 = the attacker's chr index, r4 = the victim's).
void PdHookPhantomDeath(PPCRegister& r3, PPCRegister& r4) {
  PdPhantomDeathRecord(HookBase(), int32_t(r3.u32), int32_t(r4.u32));
}

// botinv_tick's entry (sub_820CC318, r3 = the chr): a simulant ghost skips its weapon choice
// (main.cpp PdPhantomBotInvLocked): true returns at once.
bool PdHookPhantomBotInvTick(PPCRegister& r3) { return PdPhantomBotInvLocked(HookBase(), r3.u32); }

// chr_damage_by_explosion's entry (sub_8212DF58, r3 = the chr): the ghost takes no harm from
// explosions (main.cpp PdPhantomBlastImmune): true returns at once.
// A Riposte's barrier stops a part of a blast from the front (r6 = who set it off, r7 = where).
bool PdHookPhantomBlast(PPCRegister& r3, PPCRegister& r6, PPCRegister& r7, PPCRegister& f1) {
  if (PdPhantomBlastImmune(HookBase(), r3.u32)) return true;
  const double left = PdRiposteBlast(HookBase(), r3.u32, r6.u32, r7.u32, f1.f64);
  if (left < 0.0) return true;  // dealt with by a message
  f1.f64 = left;
  return false;
}

// The input tick (sub_820F2988) just before it calls bgun_tick_gameplay (0x820F418C): while the
// current player holds the Wraith Hands, their function bit (the player config's gunfuncs, at
// the Hands' spare bit: pd_custom_weapons.h FuncBitWeapon) is cleared, so a press of the
// function button never reaches the gun (no switch, so the knife's flip never plays).
// bgun_create_thrown_projectile (sub_8217EEA8) just before it makes the projectile (0x8217F328;
// r1 = its stack, r27 = the gset): a Phantom orb's velocity becomes a straight line along the
// aim at the rules' orb speed (main.cpp PdPhantomThrowVelocity). The velocity is on the stack
// (112(r1), for the projectile) and in f30/f31/f29 (x/y/z, kept for the network message the
// function sends at its end, sub_822ABC28): both are set.
void PdHookPhantomThrow(PPCRegister& r1, PPCRegister& r27, PPCRegister& f29, PPCRegister& f30, PPCRegister& f31) {
  pd::player::Vec v;
  if (!PdPhantomThrowVelocity(HookContext(), HookBase(), r1.u32, r27.u32, &v)) return;
  f30.f64 = v.x;
  f31.f64 = v.y;
  f29.f64 = v.z;
}

// The level render (sub_8218AB68) at its Slayer-view check (`cmplwi r10,2` on visionmode,
// 0x8218BA40; r11 = the current player): this PC's ghost gets the Slayer's interlace picture
// (true jumps into that branch, 0x8218BA48), in cyan (PdHookPhantomViewColour).
bool PdHookPhantomSlayerView(PPCRegister& r11) {
  pd::phantom::g_view_drawing = PdPhantomGhostSees(HookBase(), r11.u32, pd::phantom::GhostView::kSlayer);
  pd::beetle::g_view_drawing = !pd::phantom::g_view_drawing && PdBeetleViewPicture(HookBase());  // the same, in violet
  return pd::phantom::g_view_drawing || pd::beetle::g_view_drawing;
}

// The Slayer interlace (sub_82156898) as it sets a band's colour (gDPSetEnvColor at
// 0x82156A60, r4 = RGBA): the ghost's bands are cyan and pale cyan instead of yellow.
void PdHookPhantomViewColour(PPCRegister& r4) {
  if (pd::beetle::g_view_drawing) r4.u64 = r4.u32 == pd::phantom::kSlayerBandA ? pd::beetle::kBandA : pd::beetle::kBandB;
  if (!pd::phantom::g_view_drawing) return;
  r4.u64 = r4.u32 == pd::phantom::kSlayerBandA ? pd::phantom::kViewBandA : pd::phantom::kViewBandB;
}

// ---- The Charge Dart Rifle (pd_dart.h) ---------------------------------------------------------
// The player's input step (sub_820F2988) as it hands the trigger to the gun (`bl
// bgun_tick_gameplay` at 0x820F4190; r3 = is it pressed): the charge, the coil and the stun.
// Then the Riposte's barrier (pd_riposte.h) and the PSG's orb (pd_psg.h), which hold the trigger back too.
void PdHookDartTrigger(PPCRegister& r3) {
  const uint32_t trigger = PdPsgTrigger(HookBase(), PdRiposteTrigger(HookBase(), PdDartTrigger(HookBase(), PdHijackJam(HookBase(), r3.u32))));
  r3.u64 = PdHydraTrigger(HookBase(), PdPulsarTrigger(HookBase(), PdScorpTrigger(HookBase(), PdFenceTrigger(HookBase(), trigger))));
  r3.u64 = PdBeetleTrigger(HookBase(), PdHijackTrigger(HookBase(), PdArgosTrigger(HookBase(), PdGasTrigger(HookBase(), r3.u32))));
}
// bot_tick_unpaused's call to chr_set_hand_firing (0x820C88A8; r3 = the simulant, r5 = firing): a gun jammed by the Hijack.
void PdHookHijackBotFiring(PPCRegister& r3, PPCRegister& r5) {
  uint32_t firing = r5.u32;
  PdHijackBotFiring(HookBase(), r3.u32, firing);
  r5.u64 = firing;
}
// The same step as it walks (`bl bwalk_apply_move_data` at 0x820F4498; r3 = the input).
// So is that of one who looks through their beetle.
void PdHookDartWalk(PPCRegister& r3) {
  PdDartWalk(HookBase(), r3.u32);
  PdBeetleWalk(HookBase(), r3.u32);
}
// chr_tick_child, once a held gun is posed (0x821088A0): the muzzle others see.
void PdHookDartSeenGun(PPCRegister& r27, PPCRegister& r31, PPCRegister& r28) { PdDartSeenGun(HookBase(), r27.u32, r31.u32, r28.u32); }

void PdHookPhantomKeepFunction() {
  namespace pl = pd::player;
  uint8_t* base = HookBase();
  const uint32_t player = pl::LoadU32(base, pd::phantom::kGVarsCurrentPlayer);
  if (player) PdGeminiFunctionButton(base, player);  // Gemini's function button is Sever
  if (!player || int8_t(base[player + pd::phantom::kPlayerWeapon]) != int8_t(pd::phantom::kHands)) return;
  const int i = pd::custom::IndexOf(pd::phantom::kHands);
  const uint32_t stats = pl::LoadU32(base, pd::phantom::kGVarsCurrentPlayer + 4);  // currentplayerstats
  if (i < 0 || !stats) return;
  const int w = pd::custom::FuncBitWeapon(i) - 1;                 // the bit's position
  const uint32_t mpindex = pl::LoadU32(base, stats + 112);       // the player's config
  const uint32_t at = pl::kConfigs + mpindex * pl::kConfigSize + 199 + uint32_t(w >> 3);
  const uint8_t bit = uint8_t(1u << (w & 7));
  // The bit is cleared every frame, so finding it set means the button was just pressed: the
  // phase step (main.cpp PdPhantomStep, in this player's tick). Only this PC's own player.
  if ((base[at] & bit) && player == pl::Player(base, 0)) pd::phantom::g_step_pressed = true;
  base[at] &= uint8_t(~bit);
}

// explosion_render (sub_8214A1A8) as it stores its colour word (`stw r11,0(r30)` at
// 0x8214A48C; r11 = the colour, r23 = the explosion): a ghost's blast is pale cyan.
void PdHookPhantomBlastColour(PPCRegister& r11, PPCRegister& r23) {
  r11.u64 = PdPhantomBlastColour(HookBase(), r23.u32, r11.u32);
}

// The object tick sub_82227B30 right after an object's projectile tick (0x822284B4, r26 = the
// object): a Phantom orb that hit something is hidden and stopped at once (main.cpp).
void PdHookPhantomOrbMoved(PPCRegister& r26) { PdPhantomOrbMoved(HookBase(), r26.u32); }

// explosion_render (sub_8214A1A8) just after each load of the fire table's pointer
// (`lwz r11,-26204(r26)` at 0x8214A500 and 0x8214A51C; r23 = the explosion): the Phantom's
// explosions take the cyan fire's table (main.cpp PdPhantomFireTable).
void PdHookPhantomFireTable(PPCRegister& r11, PPCRegister& r23) {
  r11.u64 = PdPhantomFireTable(HookContext(), HookBase(), r23.u32, r11.u32);
}

// The stage's texture setup sub_8224B310, just after its loop over the fire's 50 frames
// (0x8224B4F0): the Phantom's cyan frames are loaded (main.cpp PdPhantomWantFire).
void PdHookPhantomFireWanted() { PdPhantomWantFire(HookContext(), HookBase()); }

void PdHookSwapMineMade(PPCRegister& r30) {
  PdSwapMineMade(HookBase(), r30.u32);
  PdPhantomOrbMade(HookBase(), r30.u32);  // a Phantom orb (main.cpp, "The Phantom")
}

// sub_8220C778 (the ammo pickup message's name) just before its lookup call (0x8220C830;
// r8 = the ammo-name table): the copy with the Swap Mine's row (pd_swap.h BuildAmmoNames).
void PdHookSwapAmmoNames(PPCRegister& r8) {
  if (pd::swap::g_ammo_names) r8.u64 = pd::swap::g_ammo_names;
}

// The local throw sub_8217EEA8, after its prologue: this PC's player is throwing now.
void PdHookSwapLocalThrow() { pd::swap::g_local_throw_frame = pd::player::LoadU32(HookBase(), pd::player::kLevelFrames) + 1; }


// bot_check_pickups' collectable check (0x820C353C, the weapon number just loaded into r11,
// r10 = the object): simulants skip thrown mines by weapon number; a placed Swap Mine
// (flagged uncollectable when thrown: main.cpp PdSwapMineMade) is made to look like a
// remote mine there, so its thrower doesn't walk over it and take it back. Swap Mine
// pickups are not flagged and stay collectable.
void PdHookSwapBotCollect(PPCRegister& r10, PPCRegister& r11) {
  namespace swap = pd::swap;
  const uint8_t* base = HookBase();
  // A Phantom orb too (flagged uncollectable when thrown: main.cpp PdPhantomOrbMade): its
  // simulant thrower took each one straight back (the Cuckoo's cuckoo-bots, b82488c).
  if (r11.u32 != swap::kWeapon && r11.u32 != pd::phantom::kWeapon) return;
  if (pd::player::LoadU32(base, r10.u32 + swap::kObjFlags) & swap::kObjFlagUncollectable) r11.u64 = 34;  // remote mine
}

// ---- Custom map mechanics (pd_map_mechanics.h) ------------------------------------------
// The walk tick's fall step, gravity just loaded into f13 (0x821039C0): gravity zones.
void PdHookMapGravity(PPCRegister& f13, PPCRegister& r11) { PdMapGravity(f13, r11); }

// Ammo was picked up (sub_8220C8B0, r31 = its type), and the game is about to look whether its weapon comes with it, as
// a mine's does. Not for the types that our weapons took over from solo-only ones: picking up a Hijack gave an ECM Mine.
bool PdHookAmmoWithoutWeapon(PPCRegister& r31) {
  if (pd::player::LoadU32(HookBase(), pd::phantom::kGVarsMpRunning) == 0) return false;  // solo has the real ones
  return r31.u32 == pd::hijack::kAmmoType || r31.u32 == pd::fence::kAmmoType;
}

// ---- Fixes of the game's own glitches (pd_game_fixes.h) -----------------------------------
// The walk tick, a player landing (0x82103BC0, r11 = the player): true = no landing dip.
bool PdHookLandingDip(PPCRegister& r11) { return PdLandsSoftly(HookBase(), r11.u32); }

// An animation starts between two keyframes (0x82196220, r29 = the model, r30 = its root).
void PdHookAnimStart(PPCRegister& r29, PPCRegister& r30) { PdHeadAnimStart(HookBase(), r29.u32, r30.u32); }

// door_init, the door's start and slide just stored (0x8221F880, r31 = the door).
void PdHookDoorSlide(PPCRegister& r31) { PdDoorSlide(HookBase(), r31.u32); }

// lv_init's sky setup storing the stage's skybox (0x8223AFC8): custom maps borrow one.
void PdHookMapSky(PPCRegister& r3) { r3.u64 = PdMapSky(HookContext(), HookBase(), r3.u32); }

// ---- The drawing of a remastered mesh (sub_82269470) --------------------------------------
// The mesh (r27 = its header; +20 = how many joints move it, 0 = a stiff piece), then each of its
// parts' textures, just before it is bound (r5 = the number).
static bool g_mesh_skinned = false;
void PdHookMeshBegins(PPCRegister& r27) { g_mesh_skinned = r27.u32 && pd::custom::LoadU32(HookBase(), r27.u32 + 20) != 0; }
void PdHookMeshTexture(PPCRegister& r5) { r5.u64 = PdHijackGunTexture(PdScorpGunTexture(r5.u32, g_mesh_skinned), g_mesh_skinned); }

// What the player aims at, once the game has found it (pd_gas.h).
void PdHookAimedAt(PPCRegister& r11) { PdGasAimed(HookBase(), r11.u32); }

// Whether one fighter sees another (chr_has_los_to_chr): the Toxious N5's gas hides them (pd_gas.h).
void PdHookSees(PPCRegister& r27, PPCRegister& r29, PPCRegister& r31) {
  uint32_t seen = r27.u32;
  PdGasSees(HookBase(), r31.u32, r29.u32, seen);
  r27.u64 = seen;
}

// TEMP_TOWER: bg_add_to_queue's queue (g_BgQueue, r9 = 0x82648BF8: s16 count, head,
// tail, then 250 items) is full: the new head (r11) met the tail. The game steps the
// head back one; when the head had just wrapped to 0 that makes it -1, and the next
// item is written before the array (the Tower's portal crashes?). Logs at most once a
// second.
void PdHookBgQueueFull(PPCRegister& r9, PPCRegister& r11) {
  static uint64_t last_ms = 0;
  const uint64_t now = uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                                    std::chrono::steady_clock::now().time_since_epoch()).count());
  if (now - last_ms < 1000) return;
  last_ms = now;
  uint8_t* base = HookBase();
  const int16_t count = pd::player::LoadS16(base, r9.u32 + 0);
  const int16_t tail = pd::player::LoadS16(base, r9.u32 + 4);
  REXLOG_WARN("[tower] bg queue full: head {} tail {} count {}{}", r11.s32, tail, count,
              r11.s32 == 0 ? " (head steps back to -1!)" : "");
}

// TEMP_TOWER: the number of BG portals (g_BgPortals, pointer at 0x82629328, 8 bytes
// each, ending with a vertices offset of 0), counted once per table.
static int TowerPortalCount(uint8_t* base) {
  static uint32_t table_seen = 0;
  static int count = 0;
  const uint32_t table = pd::player::LoadU32(base, 0x82629328);
  if (table != table_seen) {
    table_seen = table;
    count = 0;
    while (count < 4000 && pd::player::LoadS16(base, table + uint32_t(count) * 8) != 0) ++count;
  }
  return count;
}
static bool TowerLogAllowed() {
  static int logged = 0;
  return ++logged <= 40;
}
void PdHookPortalBboxEntry(PPCRegister& r3, PPCRegister& r4) {
  uint8_t* base = HookBase();
  const int n = TowerPortalCount(base);
  if (n > 0 && (r3.s32 < 0 || r3.s32 >= n) && TowerLogAllowed())
    REXLOG_WARN("[tower] portal screen box of portal {} (only {}), box 0x{:08X}", r3.s32, n, r4.u32);
}
void PdHookPortalBboxTraversal(PPCRegister& r27, PPCRegister& r31) {
  uint8_t* base = HookBase();
  const int n = TowerPortalCount(base);
  if (n > 0 && (r27.s32 < 0 || r27.s32 >= n) && TowerLogAllowed()) {
    std::string item;
    for (uint32_t k = 0; k < 24; k += 2) item += " " + std::to_string(pd::player::LoadS16(base, r31.u32 + k));
    REXLOG_WARN("[tower] traversal: portal {} (only {}), queue item 0x{:08X}:{}", r27.s32, n, r31.u32, item);
  }
}
// TEMP_TOWER: the portal translucency setters get a portal past the table.
void PdHookPortalXluFrac(PPCRegister& r3) {
  uint8_t* base = HookBase();
  const int n = TowerPortalCount(base);
  if (n > 0 && r3.s32 >= n && TowerLogAllowed())
    REXLOG_WARN("[tower] portal_set_xlu_frac({}) (only {}): writes 0x{:08X}", r3.s32, n,
                pd::player::LoadU32(base, 0x82629E94) + uint32_t(r3.s32) * 2);
}
void PdHookPortalXluFrac2(PPCRegister& r3) {
  uint8_t* base = HookBase();
  const int n = TowerPortalCount(base);
  if (n > 0 && r3.s32 >= n && TowerLogAllowed())
    REXLOG_WARN("[tower] portal_set_xlu_frac2({}) (only {}): writes 0x{:08X}", r3.s32, n,
                pd::player::LoadU32(base, 0x82629E94) + uint32_t(r3.s32) * 2);
}
