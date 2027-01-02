// Debug code of the Plasma Rifle (branch plasma-rifle, src/main.cpp). Not built; kept only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file; last in place in 600eaf4. The development scenarios that read its lines are in
// plasma-scenarios/ (plasma-handson and plasma-handson-villa, which need none of it, stay in tools/test-scripts).
//
// What for (always on; every line has "TEMP_PLASMA"):
// - every message on every PC (fired, blown, landed, coats, bursts, fades), this PC's health and clip: most scenarios are read from these.
// - the scope: what decides about it, when it opens and closes, and when the zoom turns round. This found the blinking scope
//   (plasma-scope, plasma-toggle: count the "view goes" lines; each needs a press, an opening or a closing).
// - the walk's input, to find where the stick's place is kept while aiming.
// - `aimat <player> <dy> ahead`: aims at the visor's mark ahead of somebody who walks (plasma-visor).
// - the visor as a list of shapes beside each `shot`, as the game's pictures leave it out; plasma-scenarios/visor_preview.py paints
//   it over the picture.
// No hooks, settings or toml entries were only for this code. The "[plasma] ... rules" lines are still in the game.

// ---- main.cpp PlasmaHandle, after g_seen.Add: every message, on every PC ----
  {  // TEMP_PLASMA: every event
    constexpr const char* kNames[] = {"?", "fired", "blown", "landed", "coats", "bursts", "fades"};
    REXLOG_INFO("[plasma] TEMP_PLASMA {} {} #{} value {:02X} at {:.0f} {:.0f} {:.0f} on '{}' (from {}) b {:.2f} {:.2f} {:.2f}", m.owner, kNames[m.kind], m.id, m.value, m.a.x, m.a.y, m.a.z, m.who, m.from, m.b.x, m.b.y, m.b.z);
  }

// ---- main.cpp PdPlasmaTick, after dt60 ----
  {  // TEMP_PLASMA: this PC's player being hurt, and the clip
    static float had = 0.0f;
    static uint32_t rounds = 0;
    const float has = PdGeminiReadLife(base, PdGeminiName(base, 0)).value;
    if (std::fabs(has - had) > 0.005f) REXLOG_INFO("[plasma] TEMP_PLASMA health {:.2f} -> {:.2f}", had, has);
    had = has;
    const uint32_t player = PlasmaHolder(base);
    const uint32_t clip = player ? pl::LoadU32(base, player + pd::custom::kPlayerHands + pd::psg::kHandLoadedAmmo) : rounds;
    if (clip != rounds) REXLOG_INFO("[plasma] TEMP_PLASMA clip {} -> {}", int32_t(rounds), int32_t(clip));
    rounds = clip;
  }

// ---- main.cpp PdPlasmaAim, after `wanted` ----
  {  // TEMP_PLASMA: everything that decides about the scope, when it changes
    static std::string last;
    const std::string now = std::string("holds ") + (holds ? "1" : "0") + " function " + std::to_string(function) + " state " + std::to_string(state) +
                            " held fire " + (pd::dart::HoldsFire() ? "1" : "0") + " menu " + (pz::g_menu ? "1" : "0") + " aims " + std::to_string(pl::LoadU32(base, player + kPlayerAims)) + " options " + std::to_string(pl::LoadU32(base, 0x82641950 + 112));
    if (holds && now != last) REXLOG_INFO("[plasma] TEMP_PLASMA scope: {} (ready {})", now, ready);
    last = now;
  }

// ---- main.cpp PlasmaVisor, before scope.open ----
  if (player && me) {  // TEMP_PLASMA: the view's angle turns round (each time the zoom changes its mind)
    static float last = 60.0f, way = 0.0f;
    const float now = pd::sniper::ViewFovY(base, me), change = now - last;
    if (std::fabs(change) > 0.05f) {
      if (change * way <= 0.0f) REXLOG_INFO("[plasma] TEMP_PLASMA view goes {} from {:.1f}", change > 0 ? "out" : "in", last);
      way = change;
    }
    last = now;
  }

// ---- main.cpp PdPlasmaWalk, after the PlasmaHolder check ----
  {  // TEMP_PLASMA: what the walk is told
    static uint32_t count = 0;
    std::string all;
    for (uint32_t at = 0; at < 184; at += 4) {
      if (const int32_t v = int32_t(pl::LoadU32(base, move + at))) all += " " + std::to_string(at) + "=" + std::to_string(v);
    }
    if (++count % 20 == 0) REXLOG_INFO("[plasma] TEMP_PLASMA move{}", all);
  }

// ---- main.cpp PdPlasmaAim, at its end ----
  if (pz::g_scope.on != was_on || pz::g_scope.level != level) {
    REXLOG_INFO("[plasma] TEMP_PLASMA scope {} at {:.0f}x", pz::g_scope.on ? "open" : "closed", pz::g_rules.zoom[pz::g_scope.level]);
  }

// ---- main.cpp PdPlasmaAim, before TakeAim ----
  const bool was_on = pz::g_scope.on;
  const int level = pz::g_scope.level;

// ---- main.cpp, the test pipe's kFace, after `target.y += r.b`: `aimat <player> <dy> ahead` ----
        // TEMP_PLASMA: 3 = at the Plasma Rifle's mark ahead of them.
        const auto walker = pd::plasma::g_walkers.find(PdGeminiName(base, r.number));
        if (r.c == 3.0f && walker != pd::plasma::g_walkers.end()) {
          const rico::Vec ahead = pd::plasma::Ahead(RicoLoadVec(base, player + rico::kPlayerCamera), {target.x, target.y, target.z}, walker->second.speed);
          target = {ahead.x, ahead.y, ahead.z};
        }

// ---- perfect_dark_app.h, the `aimat` command ----
      request.c = arg(2) == "ahead" ? 3.0f : 2.0f;  // 2 = b is a height offset from the eyes (3: TEMP_PLASMA, its mark)

// ---- perfect_dark_app.h, the `shot` command, after WritePng's thread: the visor's shapes beside the picture, for plasma-scenarios/visor_preview.py ----
          {  // TEMP_PLASMA: the visor isn't in the picture; tools/visor_preview.py paints it on
            const auto shapes = PlasmaShapes();
            if (!shapes.empty()) std::ofstream(folder / (arg(0) + ".visor.txt")) << pd::plasma::visor::Dump(shapes);
          }

// ---- pd_plasma_visor.h, at its end ----
// The list as text, for tools/visor_preview.py: kind, width, align, colour, points, text.
inline std::string Dump(const std::vector<Shape>& shapes) {
  std::string out;
  char part[96];
  for (const Shape& s : shapes) {
    std::snprintf(part, sizeof part, "%d %.4f %.2f %.3f,%.3f,%.3f,%.3f", int(s.kind), s.wide, s.align, s.colour.r, s.colour.g, s.colour.b, s.colour.a);
    out += part;
    for (size_t i = 0; i < s.at.size(); ++i) {
      std::snprintf(part, sizeof part, " %.4f,%.4f", s.at[i].x, s.at[i].y);
      out += part;
      if (i < s.corners.size()) std::snprintf(part, sizeof part, ",%.3f,%.3f,%.3f,%.3f", s.corners[i].r, s.corners[i].g, s.corners[i].b, s.corners[i].a), out += part;
    }
    if (!s.text.empty()) out += " |" + s.text;
    out += "\n";
  }
  return out;
}

// ---- The blast and glass (2027-01-01, branch friends-release-8) ----------------------------------------------
// Never in a commit's src. Scenario: tools/test-scripts/plasma-glass. No hooks, no toml entries.
// In PlasmaBreaksGlass, before "if (away > reach)": each pane a blast looks at (flags 0x20000 = can't be broken).
//     REXLOG_INFO("[TEMP_PLASMA] blast {:.0f} {:.0f} {:.0f}: pane {:08X} at {:.0f}, flags {:08X}, damage {} of {}", at.x, at.y, at.z, p.obj, away,
//                 pd::player::LoadU32(base, p.obj + 8), pd::player::LoadS16(base, p.obj + 76), pd::player::LoadS16(base, p.obj + 78));
// In PdPlasmaTick, before the shots fly: the number of panes that stand, on every PC.
//   {  // TEMP_PLASMA: how many panes stand, whenever that changes
//     static size_t panes = 0;
//     GlassBetween(base, {}, {});
//     if (pd::glass::g_panes.size() != panes) REXLOG_INFO("[TEMP_PLASMA] panes standing: {} -> {}", panes, pd::glass::g_panes.size());
//     panes = pd::glass::g_panes.size();
//   }
