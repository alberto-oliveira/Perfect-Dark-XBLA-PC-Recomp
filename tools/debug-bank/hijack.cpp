// Debug code of the CI Rogue ("Hijack" in the code; branch hijack, src/main.cpp). Not built; kept only so the code
// can be recovered.
//
// Removed in: the cleanup commit that added this file; last in place in 8a96551. The development scenarios that used it
// are in hijack-scenarios/ (hijack-base, without its joint log, and hijack-handson stay in tools/test-scripts).
// Put back and removed again on branch rogue-spiders (from f13c60d and 1a28204, with argos.cpp's), for the scenarios
// hijack-spiders, -teams, -ends, -leave, -race, -guns and -rest: the state now has spiders, beams and teams, and the look takes
// `spider` and `mine@Zqclient` (only that player's).
//
// What for (set with `cvar` by the test scripts):
// - pd_temp_hijack_log: every message, turned device, glitch, mark and on-screen text; the gun's state; once a second
//   every device, gun and fighter as this PC sees them; what finding the marks costs. The scenarios are read from these.
// - pd_temp_hijack_look: this PC's player looks at the nearest device or fighter of a kind.
// - pd_temp_hijack_wide: the gun finds what is anywhere in front of it.
// - pd_temp_hijack_catch "21,1": this PC's player holds that already.
// - pd_temp_hijack_tough: this PC's player gets their health back at once.
// - pd_temp_hijack_walls: how far the walls are, to choose places for a scenario.
// - pd_temp_hijack_joints: the gun's joints while it reloads, for the model.
// No hooks or toml entries were only for this code. The "[hijack] ... rules" lines are still in the game.

// ---- the settings, after pd_hijack_pickup_cells ----
REXCVAR_DEFINE_BOOL(pd_temp_hijack_log, false, "PerfectDark", "TEMP_HIJACK: log what it does, and the gun's ammo and state");
REXCVAR_DEFINE_BOOL(pd_temp_hijack_wide, false, "PerfectDark", "TEMP_HIJACK: it finds what is anywhere in front of it");
REXCVAR_DEFINE_STRING(pd_temp_hijack_catch, "", "PerfectDark", "TEMP_HIJACK: this PC's player has caught weapon,rounds (one word, the weapon in hex)");
REXCVAR_DEFINE_STRING(pd_temp_hijack_look, "off", "PerfectDark", "TEMP_HIJACK: this PC's player looks at the nearest gun (hovering), mine, sentry, orb, node or gas (off: at nothing)");
REXCVAR_DEFINE_BOOL(pd_temp_hijack_walls, false, "PerfectDark", "TEMP_HIJACK: log how far the walls are wherever this PC's player goes");
REXCVAR_DEFINE_BOOL(pd_temp_hijack_tough, false, "PerfectDark", "TEMP_HIJACK: this PC's player gets their health back at once");
REXCVAR_DEFINE_BOOL(pd_temp_hijack_joints, false, "PerfectDark", "TEMP_HIJACK: log the gun's joints while it moves");

// ---- HijackLog ----
bool HijackLog() { return REXCVAR_GET(pd_temp_hijack_log); }  // TEMP_HIJACK

// ---- before HijackHeld: the gun ----
namespace {
// TEMP_HIJACK: the gun's ammo and state whenever one changes; and (pd_temp_hijack_joints) its joints while it does
// something (a reload), in the axes of joint 33: place / x axis / z axis.
void HijackLogGun(PPCContext& ctx, uint8_t* base, uint32_t player) {
  namespace pl = pd::player;
  const uint32_t hand = player + pd::custom::kPlayerHands, model = hand + pd::custom::kHandGunModel;
  const uint32_t state = pl::LoadU32(base, hand + pd::custom::kHandState);
  static std::string last;
  static uint32_t since = 0;
  const std::string now = fmt::format("function {}, state {}, cells {} + {}", base[hand + 3] & 1, state,
                                      int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo)),
                                      pl::LoadU32(base, player + pd::psg::kPlayerAmmoHeld + pd::hijack::kAmmoType * 4));
  const bool changed = now != last;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (changed) {
    last = now;
    since = frame;
    REXLOG_INFO("[hijack] gun: {}", now);
  }
  if (!REXCVAR_GET(pd_temp_hijack_joints) || (!changed && state == 0)) return;
  const uint32_t def = pl::LoadU32(base, model + 8), matrices = GuestU32(base, hand + 912);
  if (!pd::chr::Plausible(def) || !matrices) return;
  const int count = pl::LoadS16(base, def + 14);
  constexpr uint32_t kBody = 33;
  if (count <= int(kBody)) return;
  rico::Vec axes[4];
  for (uint32_t r = 0; r < 4; ++r) axes[r] = RicoLoadVec(base, matrices + kBody * 64 + r * 16);
  const float size2 = std::max(1.0e-6f, rico::Dot(axes[0], axes[0]));
  std::string text;
  const auto turned = [&](rico::Vec v) { return rico::Vec{rico::Dot(v, axes[0]) / size2, rico::Dot(v, axes[1]) / size2, rico::Dot(v, axes[2]) / size2}; };
  for (int j = int(kBody); j < count; ++j) {
    const rico::Vec at = turned(RicoLoadVec(base, matrices + j * 64 + 48) - axes[3]);
    text += fmt::format(" | {}: {:.0f} {:.0f} {:.0f}", j, at.x, at.y, at.z);
  }
  std::string parts;
  for (uint32_t part = 0x27; part <= 0x2C; ++part) parts += PsgPartShown(ctx, base, player, part) ? fmt::format(" {:02X}", part) : "";
  REXLOG_INFO("[hijack] joints at {} (body {:.1f} {:.1f} {:.1f}; parts shown{}){}", frame - since, axes[3].x, axes[3].y, axes[3].z, parts, text);
}
}  // namespace

// ---- HijackHudTick, before g_hud is set ----
  if (HijackLog() && hud.text != hj::g_hud.text) REXLOG_INFO("[hijack] HUD: \"{}\"", hud.text);  // TEMP_HIJACK

// ---- HijackAim: the switch that finds everything in front (its `+ wide` is in both ranges) ----
  const float wide = REXCVAR_GET(pd_temp_hijack_wide) ? 1.0e6f : 0.0f;  // TEMP_HIJACK

// ---- HijackMarksTick, at its end ----
  std::string text;
  for (const hj::Mark& m : marks) text += fmt::format(" | {}{}", m.can ? "" : "not ", m.name);
  static std::string last;
  if (HijackLog() && text != std::exchange(last, text)) REXLOG_INFO("[hijack] marks:{}", text);  // TEMP_HIJACK

// ---- HijackTurn, before `if (!done)` ----
  if (HijackLog()) REXLOG_INFO("[hijack] {} turns {}'s device {} (id {:08X}) at {:.0f} {:.0f} {:.0f}: {}", m.owner, t.owner, int(t.device), t.id, at.x, at.y, at.z, done ? "done" : "not here");

// ---- HijackMakeGun, at its end ----
  if (HijackLog()) REXLOG_INFO("[hijack] {}'s hovering gun {}: weapon {:02X}, model {:03X}, object {:08X}, room {}", g.owner, g.id, g.weapon, model, obj, pl::LoadS16(base, block + 96));

// ---- HijackPoseGun, its object is gone ----
    if (HijackLog()) REXLOG_INFO("[hijack] {}'s hovering gun {}: its object {:08X} was taken away", g.owner, g.id, g.obj);

// ---- HijackHandle, at its start ----
  if (HijackLog() && m.kind != hj::kFire && m.kind != hj::kBeam) {
    static const char* const kNames[] = {"", "shot", "ask", "taken", "jam", "beam", "launch", "rest", "fire", "hurt", "end"};
    REXLOG_INFO("[hijack] message {} of {}: device {} of {} (id {:08X}, weapon {:02X}), snatch {}, id {:08X}, rounds {}, {:.1f}; {:.0f} {:.0f} {:.0f} / {:.1f} {:.1f} {:.1f}",
                kNames[m.kind], m.owner, int(m.target.device), m.target.owner, m.target.id, m.target.weapon, m.snatch, m.id, m.rounds, m.amount, m.a.x, m.a.y, m.a.z, m.b.x, m.b.y, m.b.z);
  }

// ---- HijackHandle, a launch ----
    if (HijackLog()) REXLOG_INFO("[hijack] launched: object {:08X}", obj);

// ---- HijackHandle, a launched thing rests ----
    if (HijackLog()) {
      const rico::Vec was = HijackPlace(base, prop);
      REXLOG_INFO("[hijack] {:08X} rests; here it was {:.0f} units away", m.id, rico::Length(was - m.a));
    }

// ---- HijackPullTick, nobody answered ----
    if (HijackLog()) REXLOG_INFO("[hijack] no answer about {}'s device {}", p.on.owner, int(p.on.device));

// ---- HijackFaultsTick, round hj::Tick ----
    const uint32_t count = fault.count;

// ---- HijackFaultsTick, after hj::Tick ----
    if (HijackLog() && fault.count != count) REXLOG_INFO("[hijack] glitch {} of {}'s {:02X}: {}", fault.count, key.first, key.second, fault.fires ? "it fires" : "it jams");  // TEMP_HIJACK

// ---- before HijackBeamEnd: the state, the walls, a catch, a look ----
// TEMP_HIJACK: the rounds in the gun of a fighter that this PC runs.
std::string HijackLogClip(const uint8_t* base, int n) {
  namespace pl = pd::player;
  if (n == 0) return fmt::format(" ({} rounds, health {:.1f})", int32_t(pl::LoadU32(base, pl::Player(base, 0) + pd::custom::kPlayerHands + pd::psg::kHandLoadedAmmo)), pl::LoadF32(base, pl::Player(base, 0) + pd::gemini::kPlayerHealth) * 8.0f);
  if (n < 8 || !PdGeminiRuns(base, PdGeminiName(base, n))) return "";
  const uint32_t aibot = pd::chr::AibotOf(base, PdGeminiChr(base, PdGeminiName(base, n)));
  return aibot ? fmt::format(" ({} rounds)", int32_t(pl::LoadU32(base, aibot + pd::chr::kAibotLoadedAmmo))) : "";
}
// TEMP_HIJACK: once a second, every device here: whose, what, its fuse, whether it is a copy, where.
void HijackLogState(const uint8_t* base) {
  namespace hj = pd::hijack;
  namespace pl = pd::player;
  static float wait60 = 0.0f;
  if ((wait60 -= pd::phantom::g_dt60) > 0.0f) return;
  wait60 = 60.0f;
  std::string text;
  HijackForEachObject(base, [&](uint32_t prop, uint32_t obj, hj::Device what) {
    const rico::Vec at = HijackPlace(base, prop);
    const bool mine = what == hj::Device::kMine;
    text += fmt::format(" | {} {:02X} {:08X} of {}{}{} {} {:.0f} {:.0f} {:.0f}", mine ? "mine" : "sentry", mine ? base[obj + hj::kObjWeaponNum] : HijackSentryWeapon(base, obj),
                        pl::LoadU32(base, prop + hj::kPropSyncId), HijackOwnerOf(base, obj), (base[obj + hj::kObjCopy] & 0x80) ? " copy" : "",
                        (pl::LoadU32(base, obj + hj::kObjHidden) & hj::kHiddenFlying) ? " flying" : "",
                        mine ? fmt::format("fuse {}", pl::LoadS16(base, obj + hj::kObjTimer240)) : fmt::format("rounds {} teams {:02X}", base[obj + hj::kGunAmmo], base[obj + hj::kGunTeams]), at.x, at.y, at.z);
  });
  for (const hj::Gun& g : hj::g_guns) {
    const rico::Vec at = hj::GunAt(g);
    text += fmt::format(" | gun {:02X} of {}, rounds {}, health {:.1f}, at {}, object {:08X}, {:.0f} {:.0f} {:.0f}", g.weapon, g.owner, g.rounds, g.health, g.target, g.obj, at.x, at.y, at.z);
  }
  for (const pd::argos::Spider& p : pd::argos::g_spiders) text += fmt::format(" | spider f{} {}/{} state {} lookers {} at {:.0f} {:.0f} {:.0f}{}", p.function, p.owner, p.id, int(p.state), p.lookers.size(), p.at.x, p.at.y, p.at.z, p.turned ? " TURNED" : "");
  for (const auto& [who, b] : hj::g_beams) text += fmt::format(" | beam of {} on {}", who, b.on.owner);
  for (const auto& [who, c] : hj::g_catches) text += fmt::format(" | {} holds {:02X} ({} rounds)", who, c.weapon, c.rounds);
  for (int n = 0; n < 16; ++n) {
    if (PdPhantomAlive(base, n)) text += fmt::format(" | {} t{:02X} has {:02X}{}{}", PdGeminiName(base, n), base[PdGeminiChr(base, PdGeminiName(base, n)) + hj::kChrTeam], HijackHeld(base, n), HijackLogClip(base, n), hj::FaultOf(PdGeminiName(base, n), HijackHeld(base, n)) ? " FAULTY" : "");
  }
  REXLOG_INFO("[hijack] state{}", text);
}

// TEMP_HIJACK: pd_temp_hijack_walls: from the eye, every 45 degrees of `tp`'s and `look`'s theta, whenever the player has moved.
void HijackLogWalls(PPCContext& ctx, uint8_t* base) {
  static rico::Vec last{};
  if (!PdPhantomAlive(base, 0)) return;
  const rico::Vec eye = RicoLoadVec(base, pd::player::Player(base, 0) + rico::kPlayerCamera);
  if (rico::Length(eye - last) < 60.0f) return;
  last = eye;
  std::string text;
  for (int a = 0; a < 360; a += 45) {
    const float r = float(a) * 0.0174533f;
    rico::Vec at, normal;
    const rico::Vec end = eye + rico::Vec{-std::sin(r), 0.0f, std::cos(r)} * 5000.0f;
    text += fmt::format(" {}:{:.0f}", a, PulsarWall(ctx, base, eye, end, &at, &normal) ? rico::Length(at - eye) : 5000.0f);
  }
  REXLOG_INFO("[hijack] walls from {:.0f} {:.0f} {:.0f}:{}", eye.x, eye.y, eye.z, text);
}

// TEMP_HIJACK: pd_temp_hijack_catch "21,1": this PC's player holds that, as if snatched out of a hand.
void HijackTestCatch(const uint8_t* base) {
  namespace hj = pd::hijack;
  static std::string last;
  const std::string text = REXCVAR_GET(pd_temp_hijack_catch);
  if (text == std::exchange(last, text) || text.empty()) return;
  unsigned weapon = 0;
  int rounds = 0;
  if (std::sscanf(text.c_str(), "%x,%d", &weapon, &rounds) != 2) return;
  const bool sentry = weapon == hj::kDrone || weapon > 0xFF;  // 10e = a Laptop that stood somewhere
  const hj::Device what = hj::IsMine(uint8_t(weapon)) ? hj::Device::kMine : sentry ? hj::Device::kSentry : hj::Device::kGun;
  hj::g_catches[PdGeminiName(base, 0)] = {what, uint8_t(weapon), 0, rounds};
}

// TEMP_HIJACK: pd_temp_hijack_look.
void HijackTestLook(uint8_t* base) {
  namespace hj = pd::hijack;
  namespace pl = pd::player;
  std::string what = REXCVAR_GET(pd_temp_hijack_look), only_of;  // "mine@Zqclient": only that fighter's
  if (const size_t at = what.find('@'); at != std::string::npos) only_of = what.substr(at + 1), what.resize(at);
  if (what == "off" || !PdPhantomAlive(base, 0)) return;
  const uint32_t player = pl::Player(base, 0);
  const rico::Vec eye = RicoLoadVec(base, player + rico::kPlayerCamera);
  const std::string me = PdGeminiName(base, 0);  // (only what others own)
  float best = 1.0e9f;
  rico::Vec at;
  const auto offer = [&](const char* name, rico::Vec here, const std::string& owner) {
    if (what == name && owner != me && (only_of.empty() || only_of == owner) && rico::Length(here - eye) < best) best = rico::Length(here - eye), at = here;
  };
  HijackForEachObject(base, [&](uint32_t prop, uint32_t obj, hj::Device device) {
    offer(device == hj::Device::kMine ? "mine" : "sentry", HijackPlace(base, prop) + HijackRow(base, obj, 1) * (device == hj::Device::kMine ? 8.0f : 25.0f), HijackOwnerOf(base, obj));
  });
  for (int n = 1; n < 16; ++n) {
    pl::Vec chest;
    if (PdPhantomAlive(base, n) && PdGeminiChest(base, PdGeminiName(base, n), &chest)) offer(n >= 8 ? "sim" : "foe", {chest.x, chest.y, chest.z}, PdGeminiName(base, n));
  }
  for (const hj::Gun& g : hj::g_guns) offer("gun", hj::GunAt(g), g.owner);
  for (const pd::pulsar::Orb& o : pd::pulsar::g_orbs) offer("orb", o.at, o.owner);
  for (const pd::fence::Node& n : pd::fence::g_nodes) offer("node", PulsarVec(n.at), n.owner);
  for (const pd::gas::Mine& m : pd::gas::g_mines) offer("gas", m.at, m.owner);
  for (const pd::argos::Spider& p : pd::argos::g_spiders) offer("spider", pd::argos::Middle(p), p.owner);
  if (best > 1.0e8f) return;
  float theta, verta;
  pl::AnglesTowards({eye.x, eye.y, eye.z}, {at.x, at.y, at.z}, &theta, &verta);
  TestSetLook(base, player, theta, verta);
}

// ---- PdHijackRender ----
  if (held && HijackLog()) HijackLogGun(ctx, base, player);  // TEMP_HIJACK

// ---- PdHijackTick, round HijackMarksTick ----
  const auto cost_start = std::chrono::steady_clock::now();  // TEMP_HIJACK: what the marks cost, once a second

// ---- PdHijackTick, after HijackMarksTick ----
  if (HijackLog()) {  // TEMP_HIJACK
    static float total = 0.0f, most = 0.0f;
    static int frames = 0;
    const float us = std::chrono::duration<float, std::micro>(std::chrono::steady_clock::now() - cost_start).count();
    total += us, most = std::max(most, us);
    if (++frames == 60) {
      REXLOG_INFO("[hijack] marks cost: {:.0f} us a frame, {:.0f} at most, {} marks", total / 60.0f, most, hj::g_marks.size());
      total = most = 0.0f, frames = 0;
    }
  }

// ---- PdHijackTick, near its end ----
  if (HijackLog()) HijackLogState(base);  // TEMP_HIJACK
  if (REXCVAR_GET(pd_temp_hijack_walls)) HijackLogWalls(ctx, base);  // TEMP_HIJACK
  HijackTestCatch(base);  // TEMP_HIJACK
  HijackTestLook(base);   // TEMP_HIJACK
  if (REXCVAR_GET(pd_temp_hijack_tough) && PdPhantomAlive(base, 0)) pl::StoreF32(base, pl::Player(base, 0) + pd::gemini::kPlayerHealth, 1.0f);  // TEMP_HIJACK
