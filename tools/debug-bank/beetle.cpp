// Debug code of the Hunter ("Beetle" in the code; branch beetle, src/main.cpp). Not built; kept only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file; last in place in 0f59564. The development scenarios that used it are in
// beetle-scenarios/ (beetle-handson and beetle-aim, which need none of it, stay in tools/test-scripts).
//
// What for (set with `cvar` by the test scripts):
// - pd_temp_beetle_log: every message, hit, change of the supply and of the view; five times a second every beetle as this PC
//   sees it. Most scenarios are read from these lines.
// - pd_temp_beetle_look: this PC's player looks at beetle@name, foe@name or x,y,z; through the beetle too.
// - pd_temp_beetle_tough: this PC's player gets their health back at once.
// - pd_temp_beetle_ways: that many ways home between random places are worked out and logged (beetle-ways).
// - pd_temp_beetle_head: where the camera is behind the beetle's head in Beetle Eyes, to place it by eye (beetle-eyes-look).
// No hooks or toml entries were only for this code. The "[beetle] ... rules" lines are still in the game.
//
// The first 2nd function, Snapback (it came home as a laser), is in commit a7ff3ff: src/pd_beetle.h and src/main.cpp.

// ---- the settings, after pd_beetle_most ----
REXCVAR_DEFINE_BOOL(pd_temp_beetle_log, false, "PerfectDark", "TEMP_BEETLE: log every message and where every beetle is");
REXCVAR_DEFINE_INT32(pd_temp_beetle_ways, 0, "PerfectDark", "TEMP_BEETLE: work out this many ways between random places, one a frame");
REXCVAR_DEFINE_STRING(pd_temp_beetle_look, "off", "PerfectDark", "TEMP_BEETLE: this PC's player looks at beetle@name, foe@name or x,y,z (off: at nothing)");
REXCVAR_DEFINE_STRING(pd_temp_beetle_head, "", "PerfectDark", "TEMP_BEETLE: where the camera is behind the beetle's head, and the head's size: up,ahead,size");
REXCVAR_DEFINE_BOOL(pd_temp_beetle_tough, false, "PerfectDark", "TEMP_BEETLE: this PC's player gets their health back at once");

// ---- after BeetleWay ----
// TEMP_BEETLE: ways between random places, for a look at how they turn out.
void BeetleProbeWays(PPCContext& ctx, uint8_t* base) {
  static int left = 0, asked = 0, found = 0;
  static double worst = 0.0, sum = 0.0;
  static std::mt19937 rng(7);
  const int want = REXCVAR_GET(pd_temp_beetle_ways);
  if (want != asked) asked = left = want, found = 0, worst = sum = 0.0;
  if (left <= 0) return;
  const rico::Vec here = PulsarVec(pd::player::LoadVec(base, pd::player::PropOf(base, pd::player::Player(base, 0)) + pd::player::kPropPos));
  if (beetle_net.graph.nodes.empty()) BeetleWay(ctx, base, here, here + rico::Vec{3000.0f, 0.0f, 3000.0f});  // reads the net
  if (beetle_net.graph.nodes.empty()) return;
  const auto place = [&] {
    for (int tries = 0; tries < 50; ++tries) {
      const int i = int(rng() % beetle_net.graph.nodes.size());
      if (beetle_net.graph.nodes[size_t(i)].usable) return BeetleStop(ctx, base, i) + rico::Vec{float(rng() % 60) - 30.0f, float(rng() % 60) - 20.0f, float(rng() % 60) - 30.0f};
    }
    return here;
  };
  const rico::Vec from = place(), to = place();
  const auto start = std::chrono::steady_clock::now();
  const pd::cityblock::Way way = BeetleWay(ctx, base, from, to);
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
  worst = std::max(worst, ms);
  sum += ms;
  found += way.walkable;
  int through = 0;
  std::string points;
  for (size_t i = 0; i < way.points.size(); ++i) {
    points += fmt::format(" ({:.0f} {:.0f} {:.0f})", way.points[i].x, way.points[i].y, way.points[i].z);
    if (i && !(PdSwapLineClear(ctx, base, PulsarGuest(way.points[i - 1]), PulsarGuest(way.points[i]), 0x20))) ++through;
  }
  REXLOG_INFO("[beetle] way {}: {} walkable {} slanted {} through {} ms {:.2f} length {:.0f} straight {:.0f}:{}", asked - left, way.points.size(), way.walkable, way.slanted, through, ms,
              pd::cityblock::Length(way.points), rico::Length(to - from), points);
  if (--left == 0) REXLOG_INFO("[beetle] ways: {} of {} walkable, {:.2f} ms on average, {:.2f} at worst; net of {} points", found, asked, sum / double(asked), worst, beetle_net.graph.nodes.size());
}

// ---- BeetleHandle, after the message is known to be new ----
  if (REXCVAR_GET(pd_temp_beetle_log)) {  // TEMP_BEETLE
    REXLOG_INFO("[beetle] kind {} {}#{} value {} who '{}' at ({:.0f} {:.0f} {:.0f}) from {}, ({:.0f} {:.0f} {:.0f})", int(m.kind), m.owner, m.id, m.value, m.who, m.at.x, m.at.y, m.at.z, m.from, m.speed.x, m.speed.y, m.speed.z);
  }

// ---- before PdBeetleTick ----
namespace {
// TEMP_BEETLE: pd_temp_beetle_look and pd_temp_beetle_tough.
void BeetleTest(uint8_t* base) {
  namespace pl = pd::player;
  if (!PdPhantomAlive(base, 0)) return;
  const uint32_t player = pl::Player(base, 0);
  if (REXCVAR_GET(pd_temp_beetle_tough)) pl::StoreF32(base, player + pd::gemini::kPlayerHealth, 1.0f);
  const std::string what = REXCVAR_GET(pd_temp_beetle_look);
  if (what == "off") return;
  const rico::Vec eye = RicoLoadVec(base, player + rico::kPlayerCamera);
  rico::Vec at;
  pl::Vec chest;
  if (what.rfind("beetle@", 0) == 0) {
    const pd::beetle::Beetle* b = pd::beetle::Find(what.substr(7));
    if (!b) return;
    at = b->at;
  } else if (what.rfind("foe@", 0) == 0) {
    if (!PdGeminiChest(base, what.substr(4), &chest)) return;
    at = PulsarVec(chest);
  } else if (std::sscanf(what.c_str(), "%f,%f,%f", &at.x, &at.y, &at.z) != 3) {
    return;
  }
  float theta, verta;
  pl::AnglesTowards({eye.x, eye.y, eye.z}, PulsarGuest(at), &theta, &verta);
  TestSetLook(base, player, theta, verta);
}
}  // namespace

// ---- PdBeetleTick, before "What every PC does with every beetle" ----
  BeetleProbeWays(ctx, base);  // TEMP_BEETLE
  BeetleTest(base);            // TEMP_BEETLE

// ---- PdBeetleTick, before "Its buzz" ----
  if (REXCVAR_GET(pd_temp_beetle_log)) {  // TEMP_BEETLE
    static float log60 = 0.0f;
    if ((log60 += dt60) >= 12.0f) {
      log60 = 0.0f;
      for (const auto& [owner, b] : be::g_beetles) {
        REXLOG_INFO("[beetle] {}#{} state {} at ({:.0f} {:.0f} {:.0f}) speed {:.0f} hits {} target '{}' touches {} trail {} of {:.0f}", owner, b.id, int(b.state), b.at.x, b.at.y, b.at.z,
                    rico::Length(b.speed), b.hits, b.target, b.touches, b.trail.corners.size(), b.trail.Length(b.at));
      }
    }
  }

// ---- single lines, by the function they were in ----
// BeetleHandle:
    if (REXCVAR_GET(pd_temp_beetle_log)) REXLOG_INFO("[beetle] {}#{} hurts {}: {:.2f}{}", m.owner, m.id, m.who, damage, stopped ? ", stopped by the barrier" : "");  // TEMP_BEETLE
// BeetleSupply:
  if (REXCVAR_GET(pd_temp_beetle_log) && s.count != was) REXLOG_INFO("[beetle] supply {} -> {} (owns {})", was, s.count, owns);  // TEMP_BEETLE
// BeetleSupply:
  if (REXCVAR_GET(pd_temp_beetle_log)) REXLOG_INFO("[beetle] none left: the gun is gone, weapon {} in hand", held);  // TEMP_BEETLE
// BeetleLookThrough:
  if (REXCVAR_GET(pd_temp_beetle_log)) REXLOG_INFO("[beetle] the view goes into {}#{} at ({:.0f} {:.0f} {:.0f})", b.owner, b.id, b.at.x, b.at.y, b.at.z);  // TEMP_BEETLE
// BeetleLookAway:
  if (REXCVAR_GET(pd_temp_beetle_log)) REXLOG_INFO("[beetle] the view is back");  // TEMP_BEETLE
// BeetleBots:
        if (REXCVAR_GET(pd_temp_beetle_log)) REXLOG_INFO("[beetle] {} has none left: its gun is gone", me);  // TEMP_BEETLE
// BeetleHeadPlace:
  std::sscanf(REXCVAR_GET(pd_temp_beetle_head).c_str(), "%f,%f,%f", &seen.y, &seen.z, &size);  // TEMP_BEETLE
