// The in-game checks for the next weapons (docs/research/next-weapons.md, section 8), 2026-12-28. Not built; kept only
// so the code can be recovered. Removed in: the cleanup commit that added this file; last in place in e9e0d12.
//
// What for: a cloud that hides (pd_temp_cloud), a gun that fires by itself (pd_temp_misfire), simulants that can't fire
// (pd_temp_botjam) and Laptop sentries that change sides (pd_temp_hijack). The helpers are in pd_weapon_probes.h
// beside this file, the scenario in ../weapon-probes-scenarios/.
// Hooks: 0x821184E8 (PdHookSees; stays, the Toxious N5's gas uses it) and 0x820C88A8 (removed, below).

// ---- src/main.cpp, includes ----
#include "pd_weapon_probes.h"   // TEMP_PROBE: checks for the next weapons

// ---- src/main.cpp, before PdTestPlayerTick ----
// ---- TEMP_PROBE: checks for the next weapons (pd_weapon_probes.h) ------------------------------
REXCVAR_DEFINE_STRING(pd_temp_cloud, "", "PerfectDark", "TEMP_PROBE: a cloud that hides, x,y,z,radius");
REXCVAR_DEFINE_BOOL(pd_temp_misfire, false, "PerfectDark", "TEMP_PROBE: this player's gun fires by itself");
REXCVAR_DEFINE_BOOL(pd_temp_botjam, false, "PerfectDark", "TEMP_PROBE: simulants can't fire");
REXCVAR_DEFINE_STRING(pd_temp_hijack, "", "PerfectDark", "TEMP_PROBE: who gets every thrown Laptop sentry");

// chr_has_los_to_chr with its answer ready (0x821184E8; r31 = who looks, r29 = at whom, r27 = seen):
// asked for each name tag, and by the simulants.
void PdProbeSees(const uint8_t* base, uint32_t viewer, uint32_t target, uint32_t& seen) {
  namespace pl = pd::player;
  pd::probes::Cloud cloud;
  if (!seen || !pd::probes::ParseCloud(REXCVAR_GET(pd_temp_cloud), &cloud)) return;
  const uint32_t from = pd::chr::PropOfChr(base, viewer), to = pd::chr::PropOfChr(base, target);
  if (!from || !to) return;
  if (!pd::probes::Hides(cloud, pl::LoadVec(base, from + pl::kPropPos), pl::LoadVec(base, to + pl::kPropPos))) return;
  seen = 0;
  static uint32_t player_hidden = 0, sim_hidden = 0;
  uint32_t& count = pd::chr::IsBot(base, viewer) ? sim_hidden : player_hidden;
  if (count++ % 120 == 0) {
    REXLOG_INFO("[probe] cloud: {} doesn't see {} (players {}, simulants {} times)", PdPhantomNumberOfChr(base, viewer),
                PdPhantomNumberOfChr(base, target), player_hidden, sim_hidden);
  }
}

// The trigger as the input step hands it to the gun: pressed a tenth of each half second.
uint32_t PdProbeTrigger(const uint8_t* base, uint32_t trigger) {
  if (!REXCVAR_GET(pd_temp_misfire)) return trigger;
  return pd::player::LoadU32(base, pd::player::kLevelFrames) % 30 < 6 ? 1 : 0;
}

// bot_tick_unpaused's call to chr_set_hand_firing (0x820C88A8; r3 = the simulant, r5 = firing).
// Counted, so that a run shows the same simulant firing without the jam: PdProbeTick logs the two.
static uint32_t g_probe_bot_wanted = 0, g_probe_bot_fired = 0;
void PdProbeBotFiring(const uint8_t* base, uint32_t chr, uint32_t& firing) {
  if (!firing) return;
  ++g_probe_bot_wanted;
  if (REXCVAR_GET(pd_temp_botjam)) firing = 0;
  else ++g_probe_bot_fired;
}

// Once a frame: the hijack, and once a second a line about every sentry.
void PdProbeTick(uint8_t* base) {
  namespace pl = pd::player;
  namespace pb = pd::probes;
  namespace dr = pd::drone;
  const std::string thief = REXCVAR_GET(pd_temp_hijack);
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame % 60 == 0) {
    const uint32_t me = pl::Player(base, 0);
    REXLOG_INFO("[probe] own health {:.2f} dead {}", pl::LoadF32(base, me + pd::gemini::kPlayerHealth),
                pl::LoadU32(base, me + kPlayerIsDead));
  }
  if (frame % 60 == 0 && pd::chr::Bot(base, 0)) {
    REXLOG_INFO("[probe] simulants, last second: wanted to fire {} times, fired {}", std::exchange(g_probe_bot_wanted, 0),
                std::exchange(g_probe_bot_fired, 0));
  }
  uint32_t prop = pl::LoadU32(base, dr::kPropList);
  for (int i = 0; prop && i < 4000; ++i, prop = pl::LoadU32(base, prop + dr::kPropNext)) {
    const uint32_t obj = base[prop] == dr::kPropTypeObj ? pl::LoadU32(base, prop + 4) : 0;
    if (!obj || base[obj + dr::kObjType] != dr::kObjTypeAutogun || dr::IsDrone(base, obj)) continue;
    if (!(pl::LoadU32(base, obj + dr::kObjFlags) & dr::kFlagThrownLaptop)) continue;
    if (!thief.empty()) {
      const int n = PdGeminiNumber(base, thief);
      const uint32_t chr = PdGeminiChr(base, thief);
      if (n >= 0 && n < 8 && chr && dr::OwnerSlot(base, obj) != n) {
        pb::GiveSentry(base, obj, n, chr);
        REXLOG_INFO("[probe] hijack: sentry {:08X} is now {}'s (number {} here)", obj, thief, n);
      }
    }
    if (frame % 60 == 0) {
      REXLOG_INFO("[probe] sentry {:08X}: owner {} copy {} ammo {} target {:08X} firing {}", obj, dr::OwnerSlot(base, obj),
                  base[obj + pb::kObjCopy] >> 7, base[obj + pb::kGunAmmo], pl::LoadU32(base, obj + pb::kGunTarget), base[obj + 94]);
    }
  }
}

// ---- PdTestPlayerTick ----
  PdProbeTick(base);              // TEMP_PROBE

// ---- src/perfect_dark_hooks.cpp, declarations ----
uint32_t PdProbeTrigger(const uint8_t* base, uint32_t trigger);  // TEMP_PROBE, and the next two

// ---- the same ----
void PdProbeSees(const uint8_t* base, uint32_t viewer, uint32_t target, uint32_t& seen);

// ---- the same ----
void PdProbeBotFiring(const uint8_t* base, uint32_t chr, uint32_t& firing);

// ---- the trigger hook ----
// PdDartTrigger(HookBase(), PdProbeTrigger(HookBase(), r3.u32))

// ---- PdHookSees ----
  PdProbeSees(HookBase(), r31.u32, r29.u32, seen);

// ---- its own hook ----
void PdHookProbeBotFiring(PPCRegister& r3, PPCRegister& r5) {
  uint32_t firing = r5.u32;
  PdProbeBotFiring(HookBase(), r3.u32, firing);
  r5.u64 = firing;
}

// ---- perfect_dark_config.toml ----
// # bot_tick_unpaused, `bl chr_set_hand_firing`: r3 = the simulant, r4 = the hand, r5 = firing.
// [[midasm_hook]]
// address = 0x820C88A8
// name = "PdHookProbeBotFiring"
// registers = ["r3", "r5"]
