// Debug bank: the Argos R1 (src/pd_argos.h). Not built; kept only so the code can be recovered.
//
// 1. What the rule tests read and set (removed in the cleanup commit, last in place in ea4350c; at the end of this file). The
//    scenarios that used it are in argos-scenarios/ (argos-handson and argos-near stay in tools/test-scripts).
//    - pd_temp_argos_log: every message, look, bite, poison tick, explosion, and each spider's place, on every PC.
//    - pd_temp_argos_at "x,y,z,function": this PC's player launches a spider there, straight down.
//    - pd_temp_argos_stare: this PC's player looks at every enemy spider. pd_temp_argos_hold: Hunters chased by it never leap.
//    No hooks or toml entries were only for this code.
//
// 2. // ArgosDumpGun: how a weapon's joints move in the first person, seen from its body's joint: what the launcher's model was
// fitted to. Called in PdArgosRender's place (before the gun is drawn, while its matrices are floats), with weapon 28 held and
// pd_temp_argos_log on; scenario argos-hands. Lines "[argosgun]". Last in place in the commit "the launcher's third shape".

REXCVAR_DECLARE(bool, pd_temp_argos_log);  // TEMP_ARGOS
// TEMP_ARGOS: how the Tranquilizer's joints move, seen from its body's joint (33), in the mesh's units.
void ArgosDumpGun(PPCContext& ctx, uint8_t* base) {
  namespace pl = pd::player;
  const uint32_t me = pl::Player(base, 0), hand = me + pd::custom::kPlayerHands, matrices = GuestU32(base, hand + 912);
  if (!REXCVAR_GET(pd_temp_argos_log) || !matrices || base[me + pd::custom::kPlayerWeapon] != 28) return;
  const auto row = [&](int joint, int r) { return RicoLoadVec(base, matrices + joint * 64 + r * 16); };
  const rico::Vec o = row(33, 3);
  const auto in = [&](rico::Vec v) {  // a direction, seen from the body
    return rico::Vec{rico::Dot(v, row(33, 0)) / rico::Dot(row(33, 0), row(33, 0)), rico::Dot(v, row(33, 1)) / rico::Dot(row(33, 1), row(33, 1)), rico::Dot(v, row(33, 2)) / rico::Dot(row(33, 2), row(33, 2))};
  };
  std::string out;
  const auto add = [&](const char* name, rico::Vec v) { out += fmt::format(" {} {:.3f} {:.3f} {:.3f}", name, v.x, v.y, v.z); };
  add("eye", in(o * -1.0f) * 0.1f);  // (the matrices are seen from the eye: it is at 0, and looks along -z)
  add("ahead", in({0.0f, 0.0f, -10.0f}));
  add("up", in({0.0f, 10.0f, 0.0f}));
  for (int j : {5, 20, 35, 36, 37, 38}) {
    add(fmt::format("j{}", j).c_str(), in(row(j, 3) - o) * 0.1f);
    add("x", in(row(j, 0)));
    add("y", in(row(j, 1)));
  }
  for (int part : {0x28, 0x29, 0x2a, 0x35, 0x42}) out += PsgPartShown(ctx, base, me, part) ? " 1" : " 0";
  REXLOG_INFO("[argosgun] {}", out);
}

// ======== 1. The log and the switches of the rule tests, src/main.cpp ========

// ---- before PdRiposteBlast ----
REXCVAR_DECLARE(bool, pd_temp_argos_log);  // TEMP_ARGOS

// ---- the weapon's settings ----
REXCVAR_DEFINE_BOOL(pd_temp_argos_log, false, "PerfectDark", "TEMP_ARGOS: log every message, look, bite and place of the spiders");
REXCVAR_DEFINE_STRING(pd_temp_argos_at, "", "PerfectDark", "TEMP_ARGOS: x,y,z,function: this player launches a spider there, straight down");
REXCVAR_DEFINE_BOOL(pd_temp_argos_stare, false, "PerfectDark", "TEMP_ARGOS: this PC's player looks at every enemy spider, wherever it is");
REXCVAR_DEFINE_BOOL(pd_temp_argos_hold, false, "PerfectDark", "TEMP_ARGOS: Hunters chased by this PC never leap");

// ---- PdArgosHandle, after the check for a second copy ----
  if (REXCVAR_GET(pd_temp_argos_log)) {  // TEMP_ARGOS
    static const char* const kNames[] = {"", "fired", "moves", "stuck", "looks", "looks away", "wakes", "runs", "stops", "crouches", "leaps", "BURST", "hit", "breaks", "folds"};
    REXLOG_INFO("[argos] {} {}/{} f{} at {:.0f} {:.0f} {:.0f}, speed {:.2f} {:.2f} {:.2f}, who '{}' (from {})", kNames[m.kind], m.owner, m.id, m.function, m.at.x, m.at.y,
                m.at.z, m.speed.x, m.speed.y, m.speed.z, m.who, m.from);
  }

// ---- before PdArgosTick ----
namespace {
// TEMP_ARGOS: the gun's state whenever it changes, a spider where a test wants one, and each spider's place now and then.
void ArgosTest(PPCContext& ctx, uint8_t* base) {
  namespace ar = pd::argos;
  namespace pl = pd::player;
  static std::string last_at, last_gun;
  const std::string at = REXCVAR_GET(pd_temp_argos_at);
  if (at != std::exchange(last_at, at)) {
    ar::Message m;
    int function = 0;
    if (std::sscanf(at.c_str(), "%f,%f,%f,%d", &m.at.x, &m.at.y, &m.at.z, &function) >= 3) {
      m.kind = ar::kFired;
      m.owner = PdGeminiName(base, 0);
      m.function = uint8_t(function & 1);
      m.speed = {0.0f, -100.0f, 0.0f};
      PdArgosSend(ctx, base, m);
    }
  }
  if (!REXCVAR_GET(pd_temp_argos_log)) return;
  const uint32_t player = pl::Player(base, 0), hand = player + pd::custom::kPlayerHands;
  if (player && base[player + pd::custom::kPlayerWeapon] == ar::kWeapon) {
    const std::string gun = fmt::format("function {}, state {}, clip {} + {}", base[hand + pd::psg::kHandFunction] & 1, pl::LoadU32(base, hand + pd::psg::kHandState),
                                        int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo)), pl::LoadU32(base, player + pd::psg::kPlayerAmmoHeld + ar::kAmmoType * 4));
    if (gun != last_gun) REXLOG_INFO("[argos] gun: {}", last_gun = gun);
  }
  static float last_health = -1.0f;
  const float health = pl::LoadF32(base, player + pd::gemini::kPlayerHealth) * pd::gemini::kFullHealth;
  if (health != std::exchange(last_health, health)) REXLOG_INFO("[argos] health {:.2f}", health);
  static float next60 = 0.0f;
  if ((next60 -= pd::phantom::g_dt60) > 0.0f) return;
  next60 = 12.0f;
  for (const ar::Spider& s : ar::g_spiders) {
    const TestGround g = TestFindGround(ctx, base, {s.at.x, s.at.y + 30.0f, s.at.z}, -1, 0);
    REXLOG_INFO("[argos] at: {}/{} f{} state {} {:.0f} {:.0f} {:.0f}, {:.1f} above the floor, stuck {:.0f}, lookers {}, frame {:.2f}", s.owner, s.id, s.function, int(s.state),
                s.at.x, s.at.y, s.at.z, g.room >= 0 ? s.at.y - g.ground : -999.0f, s.stuck60, s.lookers.size(), pd::phantom::g_dt60);
  }
}
}  // namespace

// ---- PdArgosTick, at its end ----
  if (REXCVAR_GET(pd_temp_argos_log)) {  // TEMP_ARGOS: the game's records of explosions
    const uint32_t all = pl::LoadU32(base, 0x8262BFAC), row = ar::kBlastTable + ar::kBlastRow * ar::kBlastRowSize;
    for (uint32_t i = 0; all && i < 6; ++i) {
      const uint32_t e = all + i * 1152, prop = pl::LoadU32(base, e);
      if (!prop || pl::LoadS16(base, e + 976) > 3) continue;
      REXLOG_INFO("[argos] explosion {}: type {} age {} by {} boxes {} flags {:02X} rooms {} {} at {:.0f} {:.0f} {:.0f}; first box {:.0f} {:.0f} {:.0f} to {:.0f} {:.0f} {:.0f} room {} {}; row 5: reach {} damage {}", i,
                  base[e + 980], pl::LoadS16(base, e + 976), int8_t(base[e + 982]), base[e + 983], base[prop + 81], pl::LoadS16(base, prop + 58), pl::LoadS16(base, prop + 60),
                  pl::LoadF32(base, prop + 8), pl::LoadF32(base, prop + 12), pl::LoadF32(base, prop + 16), pl::LoadF32(base, e + 1008), pl::LoadF32(base, e + 1012),
                  pl::LoadF32(base, e + 1016), pl::LoadF32(base, e + 1020), pl::LoadF32(base, e + 1024), pl::LoadF32(base, e + 1028), pl::LoadS16(base, e + 1032),
                  pl::LoadS16(base, e + 1034), pl::LoadF32(base, row + ar::kRowDamageRadius), pl::LoadF32(base, row + ar::kRowDamage));
    }
  }
  ArgosTest(ctx, base);  // TEMP_ARGOS

// ---- ArgosHunt, first in the condition for the leap ----
//   if (!REXCVAR_GET(pd_temp_argos_hold) && distance < float(ar::g_rules.pounce) && ...

// ---- PdRiposteBlast ----
  if (REXCVAR_GET(pd_temp_argos_log)) REXLOG_INFO("[argos] blast: fighter {} by {}, {:.3f}", victim, attacker, damage);  // TEMP_ARGOS

// ---- ArgosLooks ----
    if (n == 0 && REXCVAR_GET(pd_temp_argos_stare)) looks = PdPhantomAlive(base, 0) && ArgosEnemy(ctx, base, s.owner, who);  // TEMP_ARGOS

// ---- ArgosLight ----
  if (s.light < 0.0f && REXCVAR_GET(pd_temp_argos_log)) REXLOG_INFO("[argos] light: room {} at {}, metal {:.2f}", room, lit, want);  // TEMP_ARGOS

// ---- PdArgosHandle ----
        if (REXCVAR_GET(pd_temp_argos_log)) REXLOG_INFO("[argos] the explosion: {}", made);  // TEMP_ARGOS

// ---- PdArgosHandle ----
        if (REXCVAR_GET(pd_temp_argos_log)) REXLOG_INFO("[argos] {} is poisoned by {}", who, owner);  // TEMP_ARGOS

// ---- ArgosBurn ----
  if (REXCVAR_GET(pd_temp_argos_log)) REXLOG_INFO("[argos] {}/{} burns {} for {:.2f} after {:.2f} s{}", s.owner, s.id, s.target, damage, s.burn60 / 60.0f, stopped ? ": a barrier stops it" : "");  // TEMP_ARGOS

// ---- ArgosHunt ----
    if (REXCVAR_GET(pd_temp_argos_log) && swerve <= 0.0f && s.swerve60 > 0.0f) REXLOG_INFO("[argos] {}/{} swerves, the crosshair {:.1f} degrees away", s.owner, s.id, off);  // TEMP_ARGOS

// ---- PdArgosTick ----
      if (REXCVAR_GET(pd_temp_argos_log)) REXLOG_INFO("[argos] poison hurts {}, {} more", who, p.ticks);  // TEMP_ARGOS
