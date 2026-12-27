// Debug code of the last new looks: Demolition Bow, Swap Mine, Drone, Longshot (branch last-looks, src/main.cpp).
// Not built; kept only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file; last in place in 79b8443. The development scenarios that
// used it are in last-looks-scenarios/ (looks-handson stays in tools/test-scripts), the scripts that painted over
// the game's guns before these models are in last-looks/.
//
// What for: pd_temp_looks_log (set with `cvar` by the test scripts) logs, for the gun in the hands, every joint
// against its body in the mesh's units, which toggled parts show, and how the bow's bolt is posed. The "[looks]"
// lines without the setting: each bolt's model number, its hit, and its first pose in a character.
// No hooks or toml entries were only for this code.

// ---- the setting, src/main.cpp, by the Drone's settings ----
REXCVAR_DEFINE_BOOL(pd_temp_looks_log, false, "PerfectDark", "TEMP: logs the joints of the remodelled guns");

// ---- declared above PdRenderBeams ----
void PdLooksNoteGun(PPCContext& ctx, uint8_t* base);  // TEMP_LOOKS

// ---- PdRenderBeams, before DronePoseLauncher ----
  PdLooksNoteGun(ctx, base);  // TEMP_LOOKS

// ---- PdXbowBoltCreated ----
  REXLOG_INFO("[looks] bolt {:08X} model {:03X}, detonator {}", obj, xbow::LoadS16(base, obj + 4), detonator);  // TEMP_LOOKS

// ---- PdCustomPower ----
    REXLOG_INFO("[looks] a bolt hits for {:.2f}", damage);  // TEMP_LOOKS

// ---- XbowNoteStuck ----
  if (!p.posed) REXLOG_INFO("[looks] a bolt in a character is posed: tail {:.0f} {:.0f} {:.0f}", at.x, at.y, at.z);  // TEMP_LOOKS

// ---- XbowPoseBolt, its last line ----
  if (REXCVAR_GET(pd_temp_looks_log) && (state != 0 || c.shot)) REXLOG_INFO("[looks] bow s{} shot {} {:.1f} let go {} string {:.1f} up {:.2f} at {:.1f} {:.1f} {:.1f} seated {} slide {:.0f}", state, c.shot, c.shot60, c.let_go, read(xbow::kJointString).at[2], c.up, bolt.at[0], bolt.at[1], bolt.at[2], c.seated, c.slide60);  // TEMP_LOOKS

// ---- the Drone's HUD tick, after g_hud_marked ----
  if (REXCVAR_GET(pd_temp_looks_log)) {  // TEMP_LOOKS
    static float due = 0.0f;
    if ((due -= dt) <= 0.0f) {
      due = 0.5f;
      REXLOG_INFO("[looks] drone marker {}: {:.1f} m at {:.2f} {:.2f}{}", marked, mark.metres, mark.x, mark.y, mark.behind ? " behind" : "");
    }
  }

// ---- above HydraNoteGun ----
// ---- TEMP_LOOKS: how the four remodelled guns move (docs/plans/last-looks.md) ------------------
// While one of them (or the game's gun it is made from) is in the hands: where each joint is and how it is turned,
// against the gun's body (joint 33) in the mesh's units; where the eye is; which of its toggled parts show.
void PdLooksNoteGun(PPCContext& ctx, uint8_t* base) {
  namespace pl = pd::player;
  if (!REXCVAR_GET(pd_temp_looks_log)) return;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!player || player != pl::Player(base, 0)) return;
  const uint32_t weapon = base[player + pd::custom::kPlayerWeapon], frame = pl::LoadU32(base, pl::kLevelFrames);
  if (weapon != 0x51 && weapon != 0x50 && weapon != 0x46 && weapon != 0x42 && weapon != 27 && weapon != 34 && weapon != 25 && weapon != 21) return;
  static uint32_t last_weapon = 0, since = 0;
  if (weapon != last_weapon) since = frame;
  last_weapon = weapon;
  for (uint32_t h = 0; h < 2; ++h) {
    const uint32_t hand = player + pd::custom::kPlayerHands + h * pd::custom::kHandSize;
    const uint32_t def = pl::LoadU32(base, hand + pd::custom::kHandGunModel + 8), matrices = GuestU32(base, hand + 912);
    const int32_t state = int32_t(pl::LoadU32(base, hand + pd::custom::kHandState));
    if (!base[hand + pd::custom::kHandInUse] || !pd::chr::Plausible(def) || !matrices) continue;
    if (state == 0 && frame - since > 150 && frame % 60 != 0) continue;
    const int body = h == 1 ? 34 : 33, joints = pl::LoadS16(base, def + 14);
    if (joints <= body) continue;
    rico::Vec axis[4];
    for (uint32_t r = 0; r < 4; ++r) axis[r] = RicoLoadVec(base, matrices + body * 64 + r * 16);
    const auto in_gun = [&](rico::Vec v, float unit) {
      std::string text;
      for (uint32_t k = 0; k < 3; ++k) text += fmt::format(" {:.2f}", rico::Dot(v, axis[k]) / std::max(rico::Dot(axis[k], axis[k]), 1e-6f) / unit);
      return text;
    };
    std::string text = fmt::format("[looks] w{:02X} h{} f{} s{} eye{}", weapon, h, frame - since, state, in_gun(axis[3] * -1.0f, 10.0f));
    text += fmt::format(" ahead{}", in_gun({0.0f, 0.0f, -1.0f}, 1.0f));
    if (h == 0) {
      text += " shown";
      for (uint32_t part = 0x27; part <= 0x2B; ++part) text += PsgPartShown(ctx, base, player, part) ? fmt::format(" {:02X}", part) : "";
      for (int j = 33; j < std::min(joints, 47); ++j) {
        const uint32_t m = matrices + uint32_t(j) * 64;
        text += fmt::format(" |{}:{}", j, in_gun(RicoLoadVec(base, m + 48) - axis[3], 10.0f));
        for (uint32_t r = 0; r < 3; ++r) text += in_gun(RicoLoadVec(base, m + r * 16), 1.0f);
      }
    }
    REXLOG_INFO("{}", text);
  }
}
