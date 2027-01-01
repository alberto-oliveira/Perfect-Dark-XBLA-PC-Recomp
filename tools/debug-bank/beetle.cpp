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

// ========================================================================================================================
// The autopilot tests (branch hunter-tests, 2026-12-31). Removed before its pull request.
//   pd_temp_beetle_fuzz N      flies N beetles about at random, many a frame, and notes those that get out of the level
//                              ("sky": only far up in the open sky). Scenario: beetle-scenarios/beetle-fuzz. It showed
//                              that visible walls are missing in rooms that are not loaded (RicoNeedsRoom).
//   pd_temp_beetle_numbers N   the message numbers go up in steps of N (16), so that they start over within minutes;
//                              below 0: with the old handling too, which never forgot a number.
// ========================================================================================================================

// ---- The settings ----
REXCVAR_DEFINE_INT32(pd_temp_beetle_numbers, 0, "PerfectDark", "TEMP_BEETLE: count the messages in steps of this, so that their numbers start over soon (below 0: and never forget a number, as before the fix)");
REXCVAR_DEFINE_INT32(pd_temp_beetle_fuzz, 0, "PerfectDark", "TEMP_BEETLE: fly this many beetles about at random and note those that get out of the level");

// ---- BeetleSend, after m.number is set: the numbers start over soon ----
  if (const int step = std::abs(REXCVAR_GET(pd_temp_beetle_numbers)); step > 1) be::g_next_message = uint16_t(be::g_next_message + step - 1);  // TEMP_BEETLE

// ---- Before BeetleFly ----
float temp_beetle_push = 0.0f;  // TEMP_BEETLE

// ---- BeetleFly, after `clear` is worked out ----
    temp_beetle_push = rico::Length(clear - b.at);  // TEMP_BEETLE

// ---- BeetleFuzz, before BeetleTravel ----
// TEMP_BEETLE: flies beetles about at random, many a frame, from places one can walk to, and notes those that get out of the
// level: far below its lowest floor, or far beside or above everything. pd_temp_beetle_fuzz: how many flights.
void BeetleFuzz(PPCContext& ctx, uint8_t* base) {
  namespace be = pd::beetle;
  static int asked = 0, left = 0, out = 0;
  static double spent = 0.0, worst = 0.0;
  static uint64_t steps = 0;
  static std::mt19937 rng;
  static be::Beetle b;
  static float life = 0.0f, turn = 0.0f;
  static rico::Vec wanted, low, high, start;
  static std::deque<std::string> track;
  const int want = REXCVAR_GET(pd_temp_beetle_fuzz);
  if (want != asked) {
    asked = left = want, out = 0, spent = worst = 0.0, steps = 0, life = 0.0f;
    rng.seed(uint32_t(want));
    const rico::Vec here = PulsarVec(pd::player::LoadVec(base, pd::player::PropOf(base, pd::player::Player(base, 0)) + pd::player::kPropPos));
    BeetleWay(ctx, base, here, here + rico::Vec{3000.0f, 0.0f, 3000.0f});  // reads the net
    low = {1e9f, 1e9f, 1e9f}, high = {-1e9f, -1e9f, -1e9f};
    for (const auto& node : beetle_net.graph.nodes) {
      low = {std::min(low.x, node.at.x), std::min(low.y, node.at.y), std::min(low.z, node.at.z)};
      high = {std::max(high.x, node.at.x), std::max(high.y, node.at.y), std::max(high.z, node.at.z)};
    }
  }
  if (left <= 0 || beetle_net.graph.nodes.empty()) return;
  const auto random = [&](float a, float c) { return std::uniform_real_distribution<float>(a, c)(rng); };
  const auto began = std::chrono::steady_clock::now();
  const auto ms = [&] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count(); };
  while (left > 0 && ms() < 12.0) {
    if (life <= 0.0f) {
      int i = 0;
      do i = int(rng() % beetle_net.graph.nodes.size()); while (!beetle_net.graph.nodes[size_t(i)].usable);
      b = be::Beetle{};
      b.owner = "fuzz";
      start = b.at = BeetleStop(ctx, base, i) + rico::Vec{0.0f, 40.0f, 0.0f};
      b.trail.Go(b.at);
      life = random(300.0f, 900.0f), turn = 0.0f;
      track.clear();
    }
    if (turn <= 0.0f) {
      const float yaw = random(0.0f, 6.2832f), pitch = random(-1.2f, 1.2f);
      wanted = {std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)};
      turn = random(15.0f, 120.0f);
    }
    const rico::Vec was = b.at;
    const double before = ms();
    const RicoLoadsRooms loads(4);
    BeetleFly(ctx, base, b, be::kAhead, wanted, 1.0f);
    const double took = ms() - before;
    static int loaded = 0;
    static double load_worst = 0.0, load_sum = 0.0;
    if (steps == 0) loaded = 0, load_worst = load_sum = 0.0;
    if (rico_loads_left < 4) loaded += 4 - rico_loads_left, load_worst = std::max(load_worst, took), load_sum += took;
    if (steps % 20000 == 19999) REXLOG_INFO("[beetle] fuzz loads: {} rooms, {:.2f} ms on average, {:.2f} at worst", loaded, load_sum / std::max(1, loaded), load_worst);
    spent += took, worst = std::max(worst, took), ++steps;
    life -= 1.0f, turn -= 1.0f;
    float floor = 0.0f;
    const bool grounded = ArgosFloor(ctx, base, b.at, &floor);
    const RicoScratch s(ctx);
    RicoRoomsAt(ctx, base, s, b.at);
    std::string rooms;
    for (uint32_t list : {s.inrooms, s.aboverooms}) {
      for (int k = 0; k < 6; ++k) {
        const int16_t r = pd::player::LoadS16(base, list + uint32_t(k) * 2);
        if (r < 0) break;
        rooms += fmt::format("{} ", r);
      }
      rooms += "/";
    }
    track.push_back(fmt::format("({:.0f} {:.0f} {:.0f}) floor {:.0f}{} rooms {}{}{}", b.at.x, b.at.y, b.at.z, floor, grounded ? "" : "?", rooms, b.touches ? " touches" : "",
                                PdSwapLineClear(ctx, base, PulsarGuest(was), PulsarGuest(b.at), 0x20) && PdSwapLineClear(ctx, base, PulsarGuest(b.at), PulsarGuest(was), 0x20) ? "" : " WALL"));
    if (track.size() > 70) track.pop_front();
    // The first step through a wall, tested both ways, against what one sees (V) and what one runs into (C).
    static std::string breach;
    static int crossed = 0;
    static bool lost = false;
    if (life > 0.0f && track.size() <= 1) breach.clear(), crossed = 0, lost = false;
    {
      const auto test = [&](rico::Vec x, rico::Vec y) {
        rico::Vec at, normal;
        const RicoScratch t(ctx);
        int16_t room;
        const bool visible = RicoFindWallVisible(ctx, base, t, x, y, RicoRoomsAt(ctx, base, t, x), &at, &normal, &room) && rico::Length(at - x) <= rico::Length(y - x);
        return fmt::format("{}{}", visible ? "V" : "-", RicoFindWall(ctx, base, t, x, y, RicoRoomsAt(ctx, base, t, x), &at, &normal, rico::kCdTypeWalls) ? "C" : "-");
      };
      const std::string there = test(was, b.at), back = test(b.at, was);
      const bool nowhere = !grounded && !lost;
      lost = lost || !grounded;
      if ((there != "--" || back != "--" || nowhere) && crossed++ < 4) {
        breach += fmt::format(" | ({:.0f} {:.0f} {:.0f})->({:.0f} {:.0f} {:.0f}) {} {} pushed {:.0f}{}{} rooms {}{}", was.x, was.y, was.z, b.at.x, b.at.y, b.at.z, there, back, temp_beetle_push,
                              b.touches ? " touches" : "", b.round > 0.0f ? " round" : "", rooms, grounded ? "" : " no floor");
      }
    }
    static int bare = 0;
    if (steps <= 1) bare = 0;
    bare += !grounded;
    if (steps % 20000 == 19999) REXLOG_INFO("[beetle] fuzz loads: {} steps of {} with no floor below", bare, steps);
    static std::vector<rico::Vec> path;
    if (track.size() <= 1) path.clear();
    path.push_back(b.at);
    static bool told = false;
    if (track.size() <= 1) told = false;
    if (!grounded && !told) {  // from where it was 1 to 160 steps ago to here: what do long and short lines meet?
      told = true;
      for (size_t k : {1, 5, 10, 20, 40, 80, 160}) {
        if (path.size() <= k) break;
        const rico::Vec from = path[path.size() - 1 - k];
        const float far_off = rico::Length(b.at - from);
        if (far_off < 1.0f) continue;
        const rico::Vec dir = (b.at - from) * (1.0f / far_off);
        const auto seen = [&](rico::Vec x, rico::Vec y) {
          rico::Vec at, normal;
          const RicoScratch t(ctx);
          int16_t room;
          const bool hit = RicoFindWallVisible(ctx, base, t, x, y, RicoRoomsAt(ctx, base, t, x), &at, &normal, &room);
          return hit ? fmt::format("{:.0f}", rico::Length(at - x)) : std::string("-");
        };
        breach += fmt::format(" | {} back ({:.0f} {:.0f} {:.0f}) {:.0f}: {} {} {}", k, from.x, from.y, from.z, far_off, seen(from, from + dir * (far_off + 30.0f)), seen(from, from + dir * 5000.0f), seen(b.at, from));
      }
    }
    const bool gone = b.at.y < low.y - 350.0f || b.at.x < low.x - 2500.0f || b.at.x > high.x + 2500.0f || b.at.z < low.z - 2500.0f || b.at.z > high.z + 2500.0f || b.at.y > high.y + 2500.0f;
    if (gone) {
      ++out;
      REXLOG_INFO("[beetle] fuzz {}: {} ({:.0f} {:.0f} {:.0f}) floor {:.0f}{}, from ({:.0f} {:.0f} {:.0f}), by {}", asked - left, b.at.y > high.y + 2000.0f ? "sky" : "out at", b.at.x, b.at.y, b.at.z, floor, grounded ? "" : "?", start.x, start.y, start.z, breach);
      if (out < 0) {
        for (const std::string& line : track) REXLOG_INFO("[beetle]   {}", line);
      }
      life = 0.0f;
    }
    if (life <= 0.0f) --left;
  }
  if (left == 0) REXLOG_INFO("[beetle] fuzz: {} of {} got out, {} steps, {:.3f} ms on average, {:.2f} at worst", out, asked, steps, spent / double(std::max<uint64_t>(1, steps)), worst);
}

// ---- BeetleHandle, in place of the call of g_seen.Add ----
  static std::set<std::pair<std::string, uint16_t>> temp_seen;  // TEMP_BEETLE: as before the fix
  const bool fresh = REXCVAR_GET(pd_temp_beetle_numbers) < 0 ? temp_seen.insert({m.from, m.number}).second : be::g_seen.Add(m.from, m.number);  // TEMP_BEETLE

// ---- PdBeetleTick, before "What every PC does with every beetle" ----
  BeetleFuzz(ctx, base);  // TEMP_BEETLE

// pd_temp_beetle_late N: others' beetles are told to have left N 60ths late, so that their end can come first (below 0: without
// the fix for that, g_ended). As a diff against src/main.cpp of the commit that added this:
/*
20680a20681,20682
> REXCVAR_DEFINE_INT32(pd_temp_beetle_late, 0, "PerfectDark", "TEMP_BEETLE: others' beetles are told to have left this many 60ths late (below 0: and without the fix for that)");
> 
21082c21084
<     if (const auto it = be::g_ended.find(m.owner); it != be::g_ended.end() && it->second.id == m.id) {  // it is gone already
---
>     if (const auto it = be::g_ended.find(m.owner); it != be::g_ended.end() && it->second.id == m.id && REXCVAR_GET(pd_temp_beetle_late) >= 0) {  // it is gone already
21320a21323
> std::vector<std::pair<pd::beetle::Message, float>> temp_late;  // TEMP_BEETLE
21323c21326,21328
<   if (pd::beetle::Decode(p.data, &m)) pd::beetle::g_inbox.push_back(m);
---
>   if (!pd::beetle::Decode(p.data, &m)) return;
>   if (REXCVAR_GET(pd_temp_beetle_late) != 0 && m.kind == pd::beetle::kLeaves) temp_late.push_back({m, std::abs(float(REXCVAR_GET(pd_temp_beetle_late)))});
>   else pd::beetle::g_inbox.push_back(m);
21360a21366,21367
>   for (auto& [m, wait] : temp_late) if ((wait -= dt60) <= 0.0f) be::g_inbox.push_back(m);  // TEMP_BEETLE
>   std::erase_if(temp_late, [](const auto& l) { return l.second <= 0.0f; });
*/
