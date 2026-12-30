// Debug code of the Toxious N5, the gas weapon (branch gas-weapon, src/main.cpp). Not built; kept only so the code
// can be recovered.
//
// Removed in: the cleanup commit that added this file; last in place in e9e0d12. The development scenarios that used it
// are in gas-scenarios/ (gas-handson stays in tools/test-scripts).
//
// What for (set with `cvar` by the test scripts):
// - pd_temp_gas_log: every mine, cloud, poison tick, fire, explosion and shot, on every PC, who is hidden from whom,
//   and how long frames take. The scenarios are read from these lines.
// - pd_temp_gas_at "x,y,z": a mine of this PC's player sticks there ("me1", "me2".. = where the player is).
// - pd_temp_gas_hold: clouds don't thin out on this PC.
// - pd_temp_gas_joints: the gun's joints while it reloads, for the model.
// No hooks or toml entries were only for this code. The "[gas] ... rules" lines are still in the game.

// ---- the weapon's settings, src/main.cpp ----
// TEMP_GAS: for the tests.
REXCVAR_DEFINE_BOOL(pd_temp_gas_log, false, "PerfectDark", "TEMP_GAS: log every mine, cloud, poison and fire");
REXCVAR_DEFINE_STRING(pd_temp_gas_at, "", "PerfectDark", "TEMP_GAS: a mine of this player's sticks at x,y,z (one word)");
REXCVAR_DEFINE_BOOL(pd_temp_gas_joints, false, "PerfectDark", "TEMP_GAS: log the gun's joints while it moves");
REXCVAR_DEFINE_BOOL(pd_temp_gas_hold, false, "PerfectDark", "TEMP_GAS: clouds don't thin out on this PC");

// ---- end of the namespace after them ----
bool GasLog() { return REXCVAR_GET(pd_temp_gas_log); }  // TEMP_GAS

// ---- PdGasPickedUp, at its end ----
  if (GasLog()) REXLOG_INFO("[gas] picked up: pistol rounds {} -> {}", held, ask(sub_821778A8, pd::gas::kPistolAmmo, 0));

// ---- PdGasSees, at its end ----
  if (!REXCVAR_GET(pd_temp_gas_log)) return;  // TEMP_GAS: a line whenever somebody new is hidden, or again after 2 seconds
  static std::map<std::pair<uint32_t, uint32_t>, uint32_t> last;
  const uint32_t frame = pd::player::LoadU32(base, pd::player::kLevelFrames);
  uint32_t& was = last[{viewer, target}];
  if (frame < was || frame - was > 120) {
    REXLOG_INFO("[gas] {} doesn't see {}", PdPhantomNumberOfChr(base, viewer), PdPhantomNumberOfChr(base, target));
    was = frame;
  }

// ---- PdGasAimed, at its end ----
  static uint32_t times = 0;
  if (REXCVAR_GET(pd_temp_gas_log) && times++ % 120 == 0) REXLOG_INFO("[gas] the crosshair doesn't see whom it is on ({} times)", times);  // TEMP_GAS

// ---- PdGasNoteBoom ----
  if (GasLog()) REXLOG_INFO("[gas] explosion of type {} at {:.0f} {:.0f} {:.0f}, radius {:.0f}", type, at.x, at.y, at.z, radius);  // TEMP_GAS

// ---- PdGasShotCreated ----
  if (GasLog()) REXLOG_INFO("[gas] shot of weapon {:02X} from {:.0f} {:.0f} {:.0f} to {:.0f} {:.0f} {:.0f}", int(base[player + pd::custom::kPlayerWeapon]), eye.x, eye.y, eye.z, to.x, to.y, to.z);  // TEMP_GAS

// ---- PdGasHandle, every message ----
  if (GasLog()) {
    static const char* const kNames[] = {"", "thrown", "moves", "stuck", "hot", "lit", "thins", "flare"};
    REXLOG_INFO("[gas] {} {}/{} at {:.1f} {:.1f} {:.1f}, {:.2f} {:.2f} {:.2f}, age {}, by {}", kNames[m.kind], m.owner, m.id, m.at.x, m.at.y, m.at.z,
                m.speed.x, m.speed.y, m.speed.z, m.age60, m.who);
  }

// ---- GasPoison, after the damage ----
      if (GasLog()) REXLOG_INFO("[gas] {} breathes {}/{}: {:.2f}", who, m.owner, m.id, gas::g_rules.poison * 0.5f);

// ---- GasFlames, after the damage ----
      if (GasLog()) REXLOG_INFO("[gas] {} is in the flames of {}/{}: {:.2f}", who, m.owner, m.id, damage);

// ---- GasBurns, after the damage ----
      if (GasLog()) REXLOG_INFO("[gas] {} burns in {}/{}: {:.2f}", who, m.owner, m.id, damage);

// ---- a function before GasNoteFlying ----
// TEMP_GAS: how long frames take, every 2 seconds while there is gas.
void GasLogFrames() {
  using Clock = std::chrono::steady_clock;
  static Clock::time_point last = Clock::now();
  static float total = 0.0f, slowest = 0.0f;
  static int frames = 0;
  const Clock::time_point now = Clock::now();
  const float ms = std::chrono::duration<float, std::milli>(now - std::exchange(last, now)).count();
  total += ms, slowest = std::max(slowest, ms), ++frames;
  if (total < 2000.0f) return;
  size_t clouds = 0;
  for (const pd::gas::Mine& m : pd::gas::g_mines) clouds += pd::gas::Grown(m) > 0.0f;
  REXLOG_INFO("[gas] frames: {:.1f} ms on average, {:.1f} the slowest, {} clouds", total / float(frames), slowest, clouds);
  total = slowest = 0.0f, frames = 0;
}

// ---- a function before PdGasOnPacket ----
// TEMP_GAS: pd_temp_gas_at "x,y,z": a mine of this PC's player sticks there ("me1", "me2".. = where this PC's player is).
void GasTestMine(PPCContext& ctx, uint8_t* base) {
  static std::string last;
  const std::string text = REXCVAR_GET(pd_temp_gas_at);
  if (text == std::exchange(last, text) || text.empty()) return;
  pd::gas::Message m;
  if (text.rfind("me", 0) == 0) {
    bool there = false;
    m.at = GasBody(base, 0, &there);
    if (!there) return;
  } else if (std::sscanf(text.c_str(), "%f,%f,%f", &m.at.x, &m.at.y, &m.at.z) != 3) {
    return;
  }
  m.kind = pd::gas::kThrown;
  m.owner = PdGeminiName(base, 0);
  PdGasSend(ctx, base, m);
  m.id = uint16_t(pd::gas::g_next_message - 1);
  m.kind = pd::gas::kStuck;
  m.speed = {0.0f, 1.0f, 0.0f};
  PdGasSend(ctx, base, m);
}

// ---- PdGasTick ----
  if (GasLog()) GasLogFrames();  // TEMP_GAS

// ---- PdGasTick ----
  GasTestMine(ctx, base);  // TEMP_GAS

// ---- PdGasTick, while a mine ages ----
    if (REXCVAR_GET(pd_temp_gas_hold)) m.stuck60 = std::min(m.stuck60, gas::EndsAt60());  // TEMP_GAS

// ---- PdGasTick, a mine opens ----
      if (GasLog()) {
        float farthest = 0.0f, smallest = 1.0e6f;
        for (const gas::Puff& p : m.puffs) farthest = std::max(farthest, rico::Length(p.way.back() - m.at)), smallest = std::min(smallest, p.size);
        REXLOG_INFO("[gas] {}/{} opens: {} puffs, the farthest {:.0f} away, the smallest {:.0f}", m.owner, m.id, m.puffs.size(), farthest, smallest);
      }

// ---- a function before GasPoseGun ----
// TEMP_GAS: the gun's two ammos and its state whenever one changes; and (pd_temp_gas_joints) its joints while
// it does something (a reload, a change of function), in the axes of joint 33: place / x axis / z axis.
void GasLogGun(PPCContext& ctx, uint8_t* base, uint32_t player) {
  namespace pl = pd::player;
  const uint32_t hand = player + pd::custom::kPlayerHands, model = hand + pd::custom::kHandGunModel;
  const uint32_t state = pl::LoadU32(base, hand + pd::custom::kHandState);
  static std::string last;
  const std::string now = fmt::format("function {}, state {}, mines {} + {}, rounds {} + {}", base[hand + 3] & 1, state,
                                      int32_t(pl::LoadU32(base, hand + pd::gas::kHandMines)), pl::LoadU32(base, player + pd::psg::kPlayerAmmoHeld + pd::gas::kAmmoType * 4),
                                      int32_t(pl::LoadU32(base, hand + pd::gas::kHandRounds)), pl::LoadU32(base, player + pd::psg::kPlayerAmmoHeld + pd::gas::kPistolAmmo * 4));
  const bool changed = now != last;
  if (changed) REXLOG_INFO("[gas] gun: {}", last = now);
  if (!changed && (!REXCVAR_GET(pd_temp_gas_joints) || state == 0)) return;
  const uint32_t def = pl::LoadU32(base, model + 8), matrices = GuestU32(base, hand + 912);
  if (!pd::chr::Plausible(def) || !matrices) return;
  const int count = pl::LoadS16(base, def + 14);
  constexpr uint32_t kBody = 33;
  if (count <= int(kBody)) return;
  rico::Vec axes[4];
  for (uint32_t r = 0; r < 4; ++r) axes[r] = RicoLoadVec(base, matrices + kBody * 64 + r * 16);
  const auto in_body = [&](rico::Vec v) {
    return rico::Vec{rico::Dot(v, axes[0]) / rico::Dot(axes[0], axes[0]), rico::Dot(v, axes[1]) / rico::Dot(axes[1], axes[1]), rico::Dot(v, axes[2]) / rico::Dot(axes[2], axes[2])};
  };
  if (changed) {  // the eye in the gun's own coordinates, for the model's pictures
    const rico::Vec eye = in_body(axes[3] * -1.0f) * 0.1f, ahead = in_body({0.0f, 0.0f, -1.0f}), up = in_body({0.0f, 1.0f, 0.0f});
    REXLOG_INFO("[gas] eye {:.1f} {:.1f} {:.1f} ahead {:.4f} {:.4f} {:.4f} up {:.4f} {:.4f} {:.4f}", eye.x, eye.y - 3.1f, eye.z + 29.2f, ahead.x, ahead.y, ahead.z, up.x, up.y, up.z);
  }
  if (!REXCVAR_GET(pd_temp_gas_joints) || state == 0) return;
  std::string text;
  for (int j = 0; j < count; ++j) {
    const auto row = [&](uint32_t r) { return RicoLoadVec(base, matrices + uint32_t(j) * 64 + r * 16); };
    const rico::Vec at = in_body(row(3) - axes[3]), x = in_body(row(0)), z = in_body(row(2));
    text += fmt::format(" {}:{:.0f},{:.0f},{:.0f}/{:.2f},{:.2f},{:.2f}/{:.2f},{:.2f},{:.2f}", j, at.x, at.y, at.z, x.x, x.y, x.z, z.x, z.y, z.z);
  }
  std::string parts;
  for (uint32_t part = 0x28; part <= 0x2D; ++part) parts += PsgPartShown(ctx, base, player, part) ? '1' : '0';
  REXLOG_INFO("[gas] joints state {} parts {}{}", state, parts, text);
}

// ---- PdGasRender ----
    if (static bool said = false; GasLog() && !std::exchange(said, true)) REXLOG_INFO("[gas] drawn for another player too: left out");  // TEMP_GAS

// ---- PdGasRender ----
  if (held && GasLog()) GasLogGun(ctx, base, player);  // TEMP_GAS
