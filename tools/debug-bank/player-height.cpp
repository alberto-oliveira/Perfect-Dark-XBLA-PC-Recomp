// Debug code of the runaway player height (branch player-height-fix, src/main.cpp). Not built; kept only so the code can
// be recovered. Removed in the commit that added this file.
//
// What for (lines start "[TEMP_HEAD]" in the log): each start of a head animation in the middle between two keyframes,
// with the height the game worked out for the one before, and each frame in which a player's head is at a senseless height.
// pd_temp_head_fix = false: without the fix (one minute on Complex gave heights of -1105 to 5079, normal is 98 to 109).
//
// Hooks: 0x82196220 PdHookAnimStart (stays; it also passed r31, the animation) and 0x820F068C PdSaneHead (stays), which
// began with: if (player) PdTempHead(base, player, pl::LoadF32(base, sp + 84));

REXCVAR_DEFINE_BOOL(pd_temp_head_fix, true, "PerfectDark", "TEMP_HEAD: the fix of the head animation's start");

// An animation just started between two keyframes, and the game worked out the model's height at the one before
// (pd_game_fixes.h, SaneHeadStart). Every body goes through here: only the players' heads are looked after.
void PdHeadAnimStart(uint8_t* base, uint32_t model, uint32_t root, uint32_t anim) {
  namespace pl = pd::player;
  for (int n = 0; n < 8; ++n) {
    const uint32_t player = pl::Player(base, n);
    if (!player || model != player + pd::fixes::kHeadModel) continue;
    const float was = pl::LoadF32(base, root + pd::fixes::kRootBefore);
    const bool changed = REXCVAR_GET(pd_temp_head_fix) && pd::fixes::SaneHeadStart(base, root);
    if (changed || !(std::abs(was / pl::LoadF32(base, root + 40) - 1.0f) <= 0.15f))
      REXLOG_INFO("[TEMP_HEAD] start: player {} anim {:X} frame {:.4f} between {} {:.6f}, height now {:.2f}, next {:.2f}, before {:.2f} -> {:.2f}", n,
                  pl::LoadU32(base, anim) >> 16, pl::LoadF32(base, anim + 12), pl::LoadU32(base, anim + 20) >> 16, pl::LoadF32(base, anim + 16),
                  pl::LoadF32(base, root + 12), pl::LoadF32(base, root + 40), was, pl::LoadF32(base, root + pd::fixes::kRootBefore));
    return;
  }
}

// TEMP_HEAD: any player's head that is at a senseless height this frame.
void PdTempHead(const uint8_t* base, uint32_t player, float height) {
  namespace pl = pd::player;
  const float stand = pl::LoadF32(base, player + pd::fixes::kStandHeight);
  const uint32_t anim = pl::LoadU32(base, player + pd::fixes::kHeadModel + 32);
  if (int32_t(pl::LoadU32(base, player + pd::fixes::kHeadAnim)) < 0 || !anim || (height > stand * 0.8f && height < stand * 1.1f)) return;
  int n = 0;
  while (n < 7 && pl::Player(base, n) != player) ++n;
  REXLOG_INFO("[TEMP_HEAD] SENSELESS: player {} height {:.2f} of {:.2f}, anim {:X}/{:X} frame {:.4f} between {} and {} {:.6f}, merge {:.3f}, quarter ticks {}", n, height, stand,
              pl::LoadU32(base, anim) >> 16, pl::LoadU32(base, anim) & 0xFFFF, pl::LoadF32(base, anim + 12), pl::LoadU32(base, anim + 20) >> 16,
              pl::LoadU32(base, anim + 20) & 0xFFFF, pl::LoadF32(base, anim + 16), pl::LoadF32(base, anim + 84), pl::LoadU32(base, 0x82648BF8 + 52));
}

