// Debug bank: the small glitches' debug code (src/pd_game_fixes.h). NOT BUILT: kept so the code can
// be recovered. Removed in the cleanup of branch small-glitches (2026-12-27), before its first commit:
// it was never in the repo anywhere else.
//
// What it was for:
//   - TEMP_ViewDip: a flight recorder for "my view sinks for a second or two while running". When the
//     local player's view is far lower than standing height, it logs what the height is made of (landing
//     dip, crouch, head animation, floor, camera), from 30 frames before to 90 after. It showed the head
//     animation giving heights of -1.25, -1.05 and 0.57 of the standing one (normal: 0.88 to 1.00).
//   - TEMP_Head: a line, with the animation struct's bytes, each time SaneHeadHeight leaves out a
//     height. Why the animation goes wrong is not known; this is the place to start from.
//   - TEMP_Landing: what PdLandsSoftly decided on each landing.
// Hooks (all still in perfect_dark_config.toml): PdHookViewBobHold 0x820F068C, PdHookLandingDip
// 0x82103BC0. TEMP_ViewDip has none: it was called from PdTestPlayerTick, right after the check that
// it is the local player's turn. It needs #include <deque>.
// Scenario: tools/debug-bank/small-glitches-scenarios/felicity-door (shots of the door closed, opening
// and open; written but NEVER RUN: the user checked the door by hand with glitches-handson).

// ==== main.cpp: before PdTestPlayerTick ====
// TEMP_ViewDip: when this PC's player's view is far lower than standing height, logs what the
// height is made of (the walk tick sub_821032A0, N64 bwalk_update_vertical), from half a second
// before to a second and a half after.
void TEMP_ViewDip(const uint8_t* base) {
  namespace pl = pd::player;
  static std::deque<std::string> before;
  static int after = 0, quiet = 0, episode = 0;
  const uint32_t player = pl::Player(base, 0), prop = player ? pl::PropOf(base, player) : 0;
  if (!prop || GuestU32(base, player + kPlayerIsDead) != 0 || GuestU32(base, kGVarsMpRunning) == 0) {
    before.clear();
    after = 0;
    return;
  }
  const auto f = [&](uint32_t at) { return pl::LoadF32(base, player + at); };
  const pl::Vec pos = pl::LoadVec(base, prop + pl::kPropPos);
  const float feet = f(116), floor = f(120), camera = f(pl::kCamPos + 4);
  const uint32_t chr = PdGeminiChr(base, PdGeminiName(base, 0));
  std::string line = fmt::format(
      "frame {} dt {}/{:.2f} pos {:.1f} {:.1f} {:.1f} room {} cam-y {:.1f} | feet {:.1f} floor {:.1f} fall {:.2f} | dip {:.1f} "
      "(sum {:.1f} time {} fall {:.1f}) | crouch pos {}/{} offset {:.1f} real {} | head {:.2f}/{:.2f} height {:.1f} of {:.1f} | "
      "anim {} speed {:.2f} {:.2f} weapon {} blur {}",
      pl::LoadU32(base, pl::kLevelFrames), pl::LoadU32(base, 0x82648BF8 + 52), pl::LoadF32(base, 0x82648BF8 + 76), pos.x, pos.y,
      pos.z, pl::LoadS16(base, prop + pl::kPropRooms), camera, feet, floor, f(128), f(140), f(136), int(pl::LoadU32(base, player + 144)),
      f(148), int(pl::LoadU32(base, player + 172)), int(pl::LoadU32(base, player + 176)), f(180),
      int(pl::LoadU32(base, player + 6624)), f(972), f(1052), f(6628), f(6636), int(pl::LoadU32(base, player + 48)), f(376), f(380),
      int(base[player + pd::custom::kPlayerWeapon]), chr ? int(pl::LoadS16(base, chr + 728)) : -1);
  const float standing = f(6636);
  // Low above the feet, the feet well under the floor (more than a stair's step), or the camera not where the player is.
  const bool low = pos.y - feet < standing * 0.8f || feet < floor - 60.0f || std::fabs(camera - pos.y) > 30.0f;
  if (quiet > 0) --quiet;
  if (low && after == 0 && quiet == 0) {
    REXLOG_INFO("[fixes] TEMP_ViewDip: episode {} starts", ++episode);
    for (const std::string& b : before) REXLOG_INFO("[fixes] TEMP_ViewDip {}: {}", episode, b);
    after = 90;
  }
  if (after > 0) {
    REXLOG_INFO("[fixes] TEMP_ViewDip {}{}: {}", episode, low ? " LOW" : "", line);
    if (--after == 0) quiet = 60;
  }
  before.push_back(std::move(line));
  if (before.size() > 30) before.pop_front();
}

// ==== main.cpp: PdLandsSoftly, instead of its last line ====
  const bool softly = pd::fixes::LandsSoftly();
  const float speed = -pd::player::LoadF32(base, player + pd::fixes::kFallSpeed);
  if (speed > 5.0f) REXLOG_INFO("[fixes] TEMP_Landing: speed {:.1f}, {}", speed, softly ? "no dip (stairs or a ramp)" : "dip");
  return softly;

// ==== main.cpp: PdSaneHead, at its end (after `if (sane == height) return;` and the store) ====
  const pl::Vec at = pl::LoadVec(base, sp + 80), up = pl::LoadVec(base, sp + 96), look = pl::LoadVec(base, sp + 112);
  std::string anim;  // struct anim, for what goes wrong in it
  const uint32_t a = pl::LoadU32(base, player + 1156);
  for (uint32_t i = 0; a && i < 0x90; i += 4) anim += fmt::format("{:08X} ", pl::LoadU32(base, a + i));
  REXLOG_INFO("[fixes] TEMP_Head: frame {} height {:.1f} -> {:.1f}, x {:.2f} z {:.2f}, up {:.2f} {:.2f} {:.2f}, look {:.2f} {:.2f} {:.2f}, "
              "head anim {}, anim {}", pl::LoadU32(base, pl::kLevelFrames), height, sane, at.x, at.z, up.x, up.y, up.z, look.x,
              look.y, look.z, int(pl::LoadU32(base, player + pd::fixes::kHeadAnim)), anim);
