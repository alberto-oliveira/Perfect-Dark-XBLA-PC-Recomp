// Perfect Dark XBLA PC Recomp - the autopilot: plays this PC's player, for unattended test
// matches (docs/plans/free-play.md).
//
// It plays with the controls a person has: the left stick, the buttons and triggers of the test
// pad (pd_test_input.h), and mouse movement. So what it does takes the same path through the game
// as real play. It only runs when the test pipe is on and a script says `auto on`.
//
// Finding the way:
//   Every arena has a net of points the simulants walk along (waypoints), each with a list of the
//   points that can be reached from it. Graph reads that net, and Route finds the shortest way
//   through it (A*). The game has a route finder too, but it writes its steps into the shared
//   waypoints, where the simulants' own searches use them, so we only read.
//
//   A step in a waypoint's list is the other point's number, plus a flag for a one-way step:
//     0x4000  from here to there only (a drop): we may take it
//     0x8000  from there to here only: we may not
//
// Getting unstuck (Walk): no progress for 1.5 s = press Use (a door), then step aside, then avoid
// that step of the net and look for another way. After 10 s it logs "stuck" and picks a new goal.
//
// Fighting (Fight): it only shoots at enemies it can see, after a moment to react, and its aim
// drifts around the target, more with a lower `skill`. It keeps walking its route meanwhile: the
// stick is worked out relative to the view, so where it goes and where it looks are separate.
//
// The game glue (walls, pad, mouse) is in main.cpp, PdAutopilotTick.
//
// Header-only, C++17.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <queue>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "pd_autopilot_weapons.h"
#include "pd_player.h"
#include "pd_stages.h"

namespace pd::autopilot {

namespace pl = pd::player;
using pl::Vec;

// ---- The net of waypoints ----------------------------------------------------------------------
constexpr uint32_t kStageSetup = 0x82643828;  // g_StageSetup: +0 the waypoints, +0x1C the pads file
constexpr uint32_t kWaypointSize = 16;        // s32 pad, s32* neighbours (ends in -1), s32 group, s32 step
constexpr uint32_t kOnlyOutwards = 0x4000, kOnlyInwards = 0x8000;
constexpr uint32_t kPadFlagAiCrouch = 0x4000, kPadFlagAiDuck = 0x10000;

inline float Flat(const Vec& a, const Vec& b) { return std::hypot(a.x - b.x, a.z - b.z); }
inline float Dist(const Vec& a, const Vec& b) { return std::hypot(Flat(a, b), a.y - b.y); }

// How far a waypoint is off the height of someone whose feet are at `feet`. The points hang
// anywhere from the floor to about 190 above it, so inside that range it is nothing.
inline float HeightOff(const Vec& point, float feet) {
  const float above = point.y - feet;
  return above < -40.0f ? -40.0f - above : above > 200.0f ? above - 200.0f : 0.0f;
}

struct Node {
  Vec at;
  bool usable = true;  // false: a lift, or a place to crawl through (not handled)
  std::vector<int> next;
};

struct Graph {
  uint32_t waypoints = 0, pads = 0;  // where it was read from: another stage has other addresses
  int stage = -1;
  std::vector<Node> nodes;
  // Steps that got us stuck, and until when (seconds) they are avoided.
  std::map<std::pair<int, int>, double> avoid;

  bool Read(const uint8_t* base, int stage_number) {
    *this = {};
    stage = stage_number;
    waypoints = pl::LoadU32(base, kStageSetup);
    pads = pl::LoadU32(base, kStageSetup + 0x1C);
    if (!waypoints || !pads) return false;
    // The file's size isn't kept; pad offsets are 16 bits, so 1 MB is only a bound.
    const pd::stages::PadsFile file{base + pads, 0x100000};
    for (uint32_t w = waypoints; nodes.size() < 4096; w += kWaypointSize) {
      const int32_t padnum = int32_t(pl::LoadU32(base, w));
      if (padnum < 0) break;
      Node node;
      pd::stages::Pad pad;
      if (file.Read(padnum, &pad)) {
        node.at = {pad.x, pad.y, pad.z};
        node.usable = pad.lift == 0 && (pad.flags & (pd::stages::kPadFlagAiWaitLift | pd::stages::kPadFlagAiOnLift |
                                                     kPadFlagAiCrouch | kPadFlagAiDuck)) == 0;
      } else {
        node.usable = false;
      }
      const uint32_t list = pl::LoadU32(base, w + 4);
      for (uint32_t n = 0; list && n < 64; ++n) {
        const int32_t step = int32_t(pl::LoadU32(base, list + n * 4));
        if (step < 0) break;
        if (!(uint32_t(step) & kOnlyInwards)) node.next.push_back(step & 0x3FFF);
      }
      nodes.push_back(std::move(node));
    }
    for (Node& n : nodes) {  // a number outside the net would be a misread
      n.next.erase(std::remove_if(n.next.begin(), n.next.end(), [&](int i) { return size_t(i) >= nodes.size(); }),
                   n.next.end());
    }
    return !nodes.empty();
  }

  bool Avoided(int a, int b, double now) const {
    const auto it = avoid.find({a, b});
    return it != avoid.end() && it->second > now;
  }

  // The shortest way from node `from` to node `to`, both included. Empty = there is none.
  std::vector<int> Route(int from, int to, double now) const {
    const size_t n = nodes.size();
    if (from < 0 || to < 0 || size_t(from) >= n || size_t(to) >= n) return {};
    std::vector<float> cost(n, 1e30f);
    std::vector<int> back(n, -1);
    using Entry = std::pair<float, int>;  // the length so far + the straight line left, the node
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    cost[size_t(from)] = 0.0f;
    open.push({0.0f, from});
    while (!open.empty()) {
      const int at = open.top().second;
      open.pop();
      if (at == to) break;
      for (int next : nodes[size_t(at)].next) {
        if (!nodes[size_t(next)].usable || Avoided(at, next, now)) continue;
        const float c = cost[size_t(at)] + Dist(nodes[size_t(at)].at, nodes[size_t(next)].at);
        if (c >= cost[size_t(next)]) continue;
        cost[size_t(next)] = c;
        back[size_t(next)] = at;
        open.push({c + Dist(nodes[size_t(next)].at, nodes[size_t(to)].at), next});
      }
    }
    if (from != to && back[size_t(to)] < 0) return {};
    std::vector<int> way{to};
    while (way.back() != from) way.push_back(back[size_t(way.back())]);
    std::reverse(way.begin(), way.end());
    return way;
  }

  // Every node that can be reached from `from`.
  std::vector<int> Reachable(int from, double now) const {
    std::vector<int> out;
    if (from < 0) return out;
    std::vector<bool> seen(nodes.size());
    out.push_back(from);
    seen[size_t(from)] = true;
    for (size_t i = 0; i < out.size(); ++i) {
      const int at = out[i];
      for (int next : nodes[size_t(at)].next) {
        if (seen[size_t(next)] || !nodes[size_t(next)].usable || Avoided(at, next, now)) continue;
        seen[size_t(next)] = true;
        out.push_back(next);
      }
    }
    return out;
  }
};

// ---- What the autopilot sees and does in one frame -----------------------------------------------
// Another player or a simulant.
struct Fighter {
  std::string name;  // a gamertag, or "#8".. for a simulant: the same on every PC
  Vec chest;
  bool enemy = true;
  bool seen = false;  // no wall between
};

struct Senses {
  double now = 0.0;  // seconds
  float dt = 0.0f;   // since the last frame
  Vec eye;           // the player's prop: at eye height
  float feet = 0.0f;
  float theta = 0.0f, verta = 0.0f;  // where it looks, degrees
  int weapon = 0;        // in the right hand
  bool second = false;   // its 2nd function is chosen
  bool through = false;  // it looks through the Hunter's beetle: `eye` is the beetle's place, and the body stands still
  int loaded = 0;        // rounds in the clip
  std::vector<Fighter> fighters;  // the living ones
  std::function<bool(const Vec&, const Vec&)> wall;  // is there one between two points?
};

struct Controls {
  float forward = 0.0f, right = 0.0f;      // the left stick, -1..1
  float turn_right = 0.0f, turn_up = 0.0f; // degrees, this frame
  bool use = false;                        // press Use (doors, lifts)
  bool fire = false;                       // hold the trigger
  bool aim = false;                        // hold Aim
  // One press each:
  bool function = false, reload = false, next_weapon = false;
  int equip = 0;  // take this weapon in hand, with ammo for it (0 = nothing)
};

enum class Goal { kRoam, kGoto, kHunt, kHold };

// `auto ...` lines of a script, for the game thread.
inline std::mutex g_mutex;
inline std::vector<std::vector<std::string>> g_commands;
inline void Submit(std::vector<std::string> words) {
  std::lock_guard lock(g_mutex);
  g_commands.push_back(std::move(words));
}
inline std::vector<std::vector<std::string>> TakeCommands() {
  std::lock_guard lock(g_mutex);
  return std::exchange(g_commands, {});
}

// ---- The pilot -----------------------------------------------------------------------------------
struct Pilot {
  bool on = false;
  Goal goal = Goal::kRoam;
  Vec goal_at;           // kGoto, and where kHunt last knew its target
  std::string hunted;    // kHunt: a gamertag
  Graph graph;
  std::mt19937 random{1};

  std::vector<int> way;  // the route's nodes, and the one we walk to now
  size_t step = 0;
  float best = 0.0f;       // the nearest we have been to that node
  double progress_at = 0;  // when we last got nearer
  double used_at = 0;      // when Use was last pressed
  double stuck_since = 0;  // the first time this trouble showed; 0 = none
  int side = 1;

  // For the log: `auto status`.
  int shots = 0;  // times the trigger went down
  int goals = 0, reached = 0, reroutes = 0, stuck = 0, noway = 0;
  float walked = 0.0f;
  Vec last;
  std::string only;                 // `auto only <word>`: moves with that word in their name, where a weapon has some
  std::vector<std::string> events;  // what the glue should log

  // Fighting.
  int skill = 50;            // 0..100: reaction, turning speed, aim
  std::vector<int> loadout;  // weapons given at every new life
  bool given = false;        // ... and in this one they were
  std::string target;        // who it fights now, "" = nobody
  double saw_at = 0;         // since when it sees them
  double lost_at = 0;        // when it last saw them
  Vec target_at;
  float drift_x = 0, drift_y = 0;  // the aim's error, degrees
  float off = 0;             // how far the view is from the target, degrees
  bool on_target = false, near_target = false;
  std::string skip;          // turn to somebody else than this one, if there is one
  double function_at = 0, weapon_at = 0, reload_at = 0, chase_at = 0;
  double armed_at = 0;       // when it last had a gun in hand
  bool sees = false;         // somebody to fight is in sight (for the recorder)
  // The move it makes with its weapon.
  int mischief = 0;          // % of the steps that something odd interrupts
  const Move* move = nullptr;
  int move_weapon = 0;
  size_t move_step = 0;
  double step_until = 0, move_wait = 0;
  int function_tries = 0;
  float wall_theta = 0, wall_verta = 0;

  float Random01() { return std::uniform_real_distribution<float>(0.0f, 1.0f)(random); }

  void NewStage() {
    way.clear();
    step = 0;
    stuck_since = 0;
    target.clear();
    move = nullptr;
  }

  // The node to start from: near, on our floor, with no wall between.
  int NodeNear(const Senses& s, const Vec& at, float feet, bool look) const {
    std::vector<std::pair<float, int>> found;
    for (size_t i = 0; i < graph.nodes.size(); ++i) {
      const Node& n = graph.nodes[i];
      if (!n.usable) continue;
      // A height difference counts triple: the point under the floor is not the nearest one.
      found.push_back({Flat(n.at, at) + 3.0f * HeightOff(n.at, feet), int(i)});
    }
    const size_t count = std::min<size_t>(found.size(), 12);
    std::partial_sort(found.begin(), found.begin() + long(count), found.end());
    if (look) {
      for (size_t i = 0; i < count; ++i) {
        Vec to = graph.nodes[size_t(found[i].second)].at;
        to.y = std::max(to.y, feet + 60.0f);  // not along the floor
        if (!s.wall(at, to)) return found[i].second;
      }
    }
    return count ? found[0].second : -1;
  }

  void StartStep(const Senses& s) {
    best = 1e30f;
    progress_at = s.now;
  }

  bool SetRoute(const Senses& s, int to) {
    way = graph.Route(NodeNear(s, s.eye, s.feet, true), to, s.now);
    step = 0;
    StartStep(s);
    return !way.empty();
  }

  void NewGoal(const Senses& s) {
    stuck_since = 0;
    ++goals;
    bool ok = false;
    if (goal == Goal::kRoam) {
      std::vector<int> all = graph.Reachable(NodeNear(s, s.eye, s.feet, true), s.now);
      if (all.size() < graph.nodes.size() / 4 && !graph.avoid.empty()) {
        graph.avoid.clear();  // the steps we avoid cut us off from the rest: open them again
        all = graph.Reachable(NodeNear(s, s.eye, s.feet, true), s.now);
      }
      int to = -1;
      // Mostly toward an enemy, seen or not: players have the radar.
      std::vector<const Fighter*> enemies;
      for (const Fighter& f : s.fighters) {
        if (f.enemy) enemies.push_back(&f);
      }
      if (!enemies.empty() && Random01() < 0.85f) {
        const Vec at = enemies[random() % enemies.size()]->chest;
        const int node = NodeNear(s, at, at.y - 110.0f, false);
        if (std::find(all.begin(), all.end(), node) != all.end()) to = node;
      }
      // Else the farthest of three picks: walks that cross the arena.
      const bool hunting = to >= 0;
      for (int i = 0; i < 3 && !hunting && !all.empty(); ++i) {
        const int pick = all[random() % all.size()];
        if (to < 0 || Dist(graph.nodes[size_t(pick)].at, s.eye) > Dist(graph.nodes[size_t(to)].at, s.eye)) to = pick;
      }
      ok = to >= 0 && SetRoute(s, to);
    } else {
      ok = SetRoute(s, NodeNear(s, goal_at, goal_at.y, false));
    }
    if (!ok) {
      ++noway;
      graph.avoid.clear();  // perhaps we closed the only way ourselves
    }
  }

  // Walks along the route. Fills in the stick, and the direction to look when there is
  // nothing better to look at.
  void Walk(const Senses& s, Controls* c, float* want_theta) {
    if (goal == Goal::kHold) return;
    if (goal == Goal::kHunt) {  // after one player: a new route every 2 s, as they move
      for (const Fighter& f : s.fighters) {
        if (f.name == hunted) goal_at = {f.chest.x, f.chest.y - 110.0f, f.chest.z};
      }
      if (Dist(goal_at, {s.eye.x, s.feet, s.eye.z}) < 250.0f) return;  // near enough
      if (s.now - chase_at > 2.0 && stuck_since == 0) {  // (not while getting unstuck: it would start over)
        chase_at = s.now;
        way.clear();
      }
    }
    if (way.empty() || step >= way.size()) {
      NewGoal(s);
      if (way.empty()) return;
    }
    const Vec feet{s.eye.x, s.feet, s.eye.z};
    // There? The last point needs to be met a little closer than those on the way.
    while (step < way.size()) {
      const Vec& to = graph.nodes[size_t(way[step])].at;
      if (Flat(to, feet) > 60.0f || HeightOff(to, s.feet) > 60.0f) break;
      ++step;
      stuck_since = 0;
      StartStep(s);
    }
    if (step >= way.size()) {
      ++reached;
      return;
    }
    const Vec& to = graph.nodes[size_t(way[step])].at;
    const float left = Flat(to, feet) + HeightOff(to, s.feet) * 0.5f;
    if (left < best - 15.0f) {
      best = left;
      progress_at = s.now;
      stuck_since = 0;
    }
    float theta, verta;
    pl::AnglesTowards(feet, to, &theta, &verta);
    *want_theta = theta;
    float push = 1.0f, aside = 0.0f;

    const double still = s.now - progress_at;
    if (still > 1.5) {
      if (stuck_since == 0) {
        stuck_since = progress_at;
        side = random() % 2 ? 1 : -1;
      }
      const double phase = std::fmod(still - 1.5, 3.0);
      if (phase < 1.5) {
        // A door: press Use facing it, then keep walking while it opens.
        if (s.now - used_at > 1.4) {
          used_at = s.now;
          c->use = true;
        }
      } else {
        aside = float(side);
        push = phase < 2.2 ? -0.5f : 0.6f;  // back off a little, then past it
      }
      if (still > 4.5 && step > 0) {  // another way
        ++reroutes;
        const int a = way[step - 1], b = way[step], end = way.back();
        graph.avoid[{a, b}] = s.now + 60.0;
        const double since = stuck_since;
        if (!SetRoute(s, end)) way.clear();
        stuck_since = since;
      } else if (still > 4.5 && still < 4.6) {
        side = -side;
      }
      if (stuck_since != 0 && s.now - stuck_since > 10.0) {
        ++stuck;
        events.push_back("stuck at " + std::to_string(int(s.eye.x)) + " " + std::to_string(int(s.feet)) + " " +
                         std::to_string(int(s.eye.z)) + " going to " + std::to_string(int(to.x)) + " " +
                         std::to_string(int(to.y)) + " " + std::to_string(int(to.z)));
        if (step > 0) graph.avoid[{way[step - 1], way[step]}] = s.now + 120.0;
        way.clear();
        stuck_since = 0;
        return;
      }
    }
    // The stick is relative to the view: turn the walking direction into it.
    const float d = (theta - s.theta) * 3.14159265f / 180.0f;
    // `d` to the right of the view: forward by its cosine, right by its sine.
    c->forward = push * std::cos(d) - aside * std::sin(d);
    c->right = push * std::sin(d) + aside * std::cos(d);
  }

  // Turns toward an angle, at most `speed` degrees a second.
  static void TurnTo(const Senses& s, float theta, float verta, float speed, Controls* c) {
    const float dtheta = std::remainder(theta - s.theta, 360.0f), dverta = verta - s.verta;
    const float most = speed * s.dt;
    // A part of what is left each frame, so it slows down as it gets there.
    const float part = std::min(1.0f, 10.0f * s.dt);
    c->turn_right = std::clamp(dtheta * part, -most, most);
    c->turn_up = std::clamp(dverta * part, -most, most);
  }

  // Picks whom to fight: the one it already fights while seen, else the nearest seen.
  const Fighter* PickTarget(const Senses& s) {
    const Fighter* best_one = nullptr;
    for (const Fighter& f : s.fighters) {
      if (!f.enemy || !f.seen) continue;
      if (f.name == target && f.name != skip) return &f;
      if (f.name == skip && best_one) continue;
      if (best_one && best_one->name == skip) best_one = nullptr;
      if (!best_one || Dist(f.chest, s.eye) < Dist(best_one->chest, s.eye)) best_one = &f;
    }
    return best_one;
  }

  // Aims and fires. True = it has somebody to look at.
  bool Fight(const Senses& s, Controls* c) {
    const Fighter* f = PickTarget(s);
    if (!f) {
      if (s.now - lost_at > 3.0) target.clear();
      // Goes to have a look where they were, once.
      if (!target.empty() && goal == Goal::kRoam && s.now - chase_at > 6.0) {
        chase_at = s.now;
        if (!SetRoute(s, NodeNear(s, target_at, target_at.y - 110.0f, false))) way.clear();
      }
      return false;
    }
    if (f->name != target) {
      target = f->name;
      saw_at = s.now;
    } else if (s.now - lost_at > 0.5) {
      saw_at = s.now;  // back in sight: react again
    }
    lost_at = s.now;
    target_at = f->chest;

    // The aim wanders: a random push each frame, and a pull back to the middle.
    const float wild = 5.0f * float(100 - skill) / 100.0f;  // degrees
    const float push = wild * std::sqrt(s.dt) * 1.2f;  // (it ends up about 0.7 x wild off, on average)
    drift_x += push * (Random01() * 2.0f - 1.0f) * 1.7f - drift_x * 1.5f * s.dt;
    drift_y += push * (Random01() * 2.0f - 1.0f) - drift_y * 1.5f * s.dt;
    float theta, verta;
    pl::AnglesTowards(s.eye, f->chest, &theta, &verta);
    TurnTo(s, theta + drift_x, verta + drift_y, 150.0f + 3.5f * float(skill), c);

    off = std::hypot(std::remainder(theta - s.theta, 360.0f), verta - s.verta);
    // Close enough to fire: about a body's width, and a little hope.
    on_target = off < 0.5f + std::atan2(40.0f, Dist(s.eye, f->chest)) * 57.3f + 0.3f * wild;
    near_target = Dist(s.eye, f->chest) < 200.0f;
    // Fists run straight at them; with a gun it stays about, instead of walking on past the fight.
    const bool chases = PlaybookOf(s.weapon).chases;
    const bool leaving = goal == Goal::kRoam && Dist(s.eye, f->chest) > 700.0f && s.now - chase_at > 4.0;
    if ((chases ? s.now - chase_at > 2.0 : leaving) && stuck_since == 0) {
      chase_at = s.now;
      if (!SetRoute(s, NodeNear(s, target_at, target_at.y - 110.0f, false))) way.clear();
    }
    return true;
  }

  // Picks the weapon's next move (pd_autopilot_weapons.h), if one fits now.
  void PickMove(const Senses& s, bool sees) {
    const Playbook& book = PlaybookOf(s.weapon);
    std::vector<const Move*> fit;
    for (const Move& m : book.moves) {
      if (m.who == kAnyone || (sees && on_target && (m.who != kNear || near_target))) fit.push_back(&m);
    }
    if (!only.empty()) {
      std::vector<const Move*> named;
      for (const Move* m : fit) {
        if (std::string(m->name).find(only) != std::string::npos) named.push_back(m);
      }
      if (!named.empty()) fit = std::move(named);
    }
    // With nobody in sight, not all the time: a player walks about too.
    if (fit.empty() || (!sees && Random01() > 0.25f)) {
      move_wait = s.now + 0.3 + (sees ? 0.0 : 1.5 * Random01());
      return;
    }
    move = fit[random() % fit.size()];
    move_weapon = s.weapon;
    move_step = 0;
    step_until = 0;
    wall_theta = s.theta + 360.0f * Random01();
    wall_verta = -40.0f + 60.0f * Random01();
  }

  // Runs the move: the trigger, Aim and the function button.
  void Play(const Senses& s, bool sees, Controls* c) {
    if (move && move_weapon != s.weapon) move = nullptr;  // another gun came to hand
    if (!move) {
      if (s.now >= move_wait) PickMove(s, sees);
      if (!move) return;
    }
    if (step_until == 0) {  // it begins: the right function first
      if (move->function != kAny && (move->function == kSecond) != s.second) {
        // (Some guns need most of a second for it, the Argos for one: a second press too soon would undo the first.)
        if (s.now - function_at > 1.3) {
          if (++function_tries > 3) move = nullptr, function_tries = 0, move_wait = s.now + 1.0;
          function_at = s.now;
          c->function = true;
        }
        return;
      }
      function_tries = 0;
      events.push_back(std::string("move ") + std::to_string(s.weapon) + " " + move->name);
      BeginStep(s, c);
    }
    if (s.now >= step_until) {
      if (++move_step >= move->steps.size()) {
        if (move->who == kOther) skip = target;
        move = nullptr;
        return;
      }
      // Mischief: something a careful player would not do, in the middle of it.
      if (Random01() * 100.0f < float(mischief)) {
        static const char* const kWhat[] = {"next weapon", "reload", "function", "jumps to another move"};
        const size_t what = random() % 4;
        events.push_back(std::string("mischief ") + std::to_string(s.weapon) + " " + move->name + ": " + kWhat[what]);
        c->next_weapon = what == 0;
        c->reload = what == 1;
        c->function = what == 2;
        move = nullptr;
        return;
      }
      BeginStep(s, c);
    }
    const uint32_t does = move->steps[move_step].does;
    c->fire = (does & kFire) != 0;
    c->aim = (does & kAim) != 0;
    if (does & kLookWall) TurnTo(s, wall_theta, wall_verta, 400.0f, c);
  }
  void BeginStep(const Senses& s, Controls* c) {
    const Step& step_now = move->steps[move_step];
    step_until = s.now + step_now.least + (step_now.most - step_now.least) * Random01();
    if (step_now.does & kPress) c->function = true;
    if (step_now.does & kFire) ++shots;
    if (step_now.does & kLookWall) {
      wall_theta += 60.0f + 120.0f * Random01();
      wall_verta = -40.0f + 60.0f * Random01();
    }
  }

  // The reload, and another weapon now and then.
  void Handle(const Senses& s, Controls* c) {
    // Out of ammo, or disarmed: the game puts up the fists. After a second it gets one of its own
    // weapons back, or most of a match would be boxing.
    if (s.weapon > 1) armed_at = s.now;
    if (!loadout.empty() && s.now - armed_at > 1.0) {
      armed_at = weapon_at = s.now;
      weapon_at += 10.0 + 10.0 * Random01();
      c->equip = loadout[random() % loadout.size()];
      return;
    }
    if (s.loaded <= 0 && !move && s.now - reload_at > 3.0) {
      reload_at = s.now;
      c->reload = true;
    } else if (s.now >= weapon_at && (!move || weapon_at + 6.0 < s.now)) {
      const bool mine = std::find(loadout.begin(), loadout.end(), s.weapon) != loadout.end();
      // (With a single weapon, as in the stress matches, it keeps to it.)
      if (weapon_at != 0 && !(mine && loadout.size() == 1)) c->next_weapon = true;
      // A weapon it was given is held longer than one it only picked up.
      weapon_at = s.now + (mine || loadout.empty() ? 10.0 + 10.0 * Random01() : 2.0 + 2.0 * Random01());
    }
  }

  // Looking through the beetle: no walking, it fights from there or looks around.
  Controls TickThrough(const Senses& s) {
    Controls c;
    sees = Fight(s, &c);
    if (!sees) TurnTo(s, s.theta + (int(s.now / 6.0) % 2 ? 30.0f : -30.0f), -5.0f, 70.0f, &c);
    Play(s, sees, &c);
    Handle(s, &c);
    way.clear();  // the body stands still: afterwards it looks for a way anew
    stuck_since = 0;
    StartStep(s);
    return c;
  }

  Controls Tick(const Senses& s) {
    Controls c;
    if (s.through) return TickThrough(s);
    if (Dist(last, s.eye) < 200.0f) walked += Dist(last, s.eye);  // (more is a respawn)
    last = s.eye;
    float theta = s.theta;
    Walk(s, &c, &theta);
    sees = Fight(s, &c);
    if (!sees) TurnTo(s, theta, 0.0f, 400.0f, &c);
    if (!sees || s.now - saw_at > 0.6 - 0.0045 * skill) Play(s, sees, &c);
    Handle(s, &c);
    return c;
  }
};

inline Pilot g_pilot;

}  // namespace pd::autopilot
