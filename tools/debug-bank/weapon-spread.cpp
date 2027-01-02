// Debug code of the custom weapons' shot spread (branch weapon-spread, src/main.cpp). Not built; kept only so the code can be
// recovered.
//
// Never committed in place: removed in the commit that added this file. The scenario that reads it is `spread`, in
// weapon-spread-scenarios/ (spread-handson stays in tools/test-scripts).
//
// What for: logs how far each shot of this PC's player goes from the sight, with the spread of its function. No cvar, no toml
// hooks.

// ---- before PdShotCreated ----
namespace {
rico::Vec PdPlayerAim(PPCContext& ctx, uint8_t* base, uint32_t me, bool spread = false);
}  // namespace
// TEMP_SPREAD: how far a shot of this PC's player goes from the sight, in the log (scenario "spread").
void PdSpreadLog(PPCContext& ctx, uint8_t* base, uint32_t me, rico::Vec way) {
  namespace pl = pd::player;
  const rico::Vec aim = PdPlayerAim(ctx, base, me), off = pd::shredder::Unit(way) - aim;
  const uint32_t weapon = base[me + rico::kPlayerWeapon], function = base[me + pd::custom::kPlayerHands + pd::psg::kHandFunction] & 1;
  const uint32_t def = pl::LoadU32(base, pd::custom::kWeapons + weapon * 4), func = def ? pl::LoadU32(base, def + 0x14 + function * 4) : 0;
  REXLOG_INFO("[spread] weapon {:02X} function {} spread {:.2f}: {:.4f} degrees off, frame {}", weapon, function,
              func ? pl::LoadF32(base, func + 0x20) : -1.0f, rico::Length(off) * 57.29578f, pl::LoadU32(base, pl::kLevelFrames));
}

// ---- in PdShotCreated, after:  PdGasShotCreated(ctx, base, player); ----
  if (player && player == pl::Player(base, 0)) PdSpreadLog(ctx, base, player, RicoLoadVec(base, ctx.r1.u32 + 112));  // TEMP_SPREAD

// ---- in PdHijackTick ("This PC's player fires"), before HijackFireTurn, and in PlasmaOrder, before PlasmaLaunch ----
  PdSpreadLog(ctx, base, me, way);  // TEMP_SPREAD
