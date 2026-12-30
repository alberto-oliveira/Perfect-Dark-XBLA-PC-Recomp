// Which custom weapons go through glass? (2026-12-29, branch gemini-rework.) Never in a commit's src; here as a diff of
// src/main.cpp against a5d274e. `pd_temp_glass true` on every PC: it logs who is hurt and the gun's function, and keeps
// everybody alive; the "[glass]" lines say where the PSG's orb, the Arclight's node, the Pulsar's orbs and the
// Shredder's bounces go. Scenarios glass-a to glass-d (glass-scenarios/): Felicity, client 1 behind the bulletproof
// pane 102, client 2 in the open as the control. No hooks, no toml entries.
// diff --git a/src/main.cpp b/src/main.cpp
// index 2c1b7f0..6256c2e 100644
// --- a/src/main.cpp
// +++ b/src/main.cpp
// @@ -2265,6 +2265,7 @@ void RicoSparks(PPCContext& ctx, uint8_t* base, rico::Vec at, rico::Vec dir, ric
//  
//  int PdPlaySoundAt(PPCContext& ctx, uint8_t* base, uint16_t sound, const pd::player::Vec& at);
//  
// +REXCVAR_DEFINE_BOOL(pd_temp_glass, false, "PerfectDark/Debug", "TEMP_GLASS: log damage, stay alive");
//  namespace {
//  // Finds the next surface of `b`, which flies from `start` along b.dir: fills to_go, wall,
//  // normal and room. `room` = the room `start` is in (-1 = look it up). First as the game's
// @@ -2299,6 +2300,7 @@ void ShredNextSurface(PPCContext& ctx, uint8_t* base, pd::shredder::Bolt& b, ric
//    }
//    b.pos = start;
//    b.to_go = rico::Length(at - start);
// +  if (b.bounce > 0 && b.deals_damage) REXLOG_INFO("[glass] bounce {} from {:.0f} {:.0f} {:.0f} to {:.0f} {:.0f} {:.0f}", b.bounce, start.x, start.y, start.z, at.x, at.y, at.z);
//  }
//  
//  // The energy gun's shot over the Shotgun's blast, where the new bolt `b` starts.
// @@ -12763,6 +12765,7 @@ void PdPsgLaunch(PPCContext& ctx, uint8_t* base, const std::string& owner, rico:
//    ShredNextSurface(ctx, base, line, eye, -1);
//    const float reach = std::clamp(line.to_go - ps::kRadius, 0.0f, float(ps::g_rules.range));
//    const rico::Vec a = eye + dir * std::min(reach, ps::kFirstStep), b = eye + dir * reach;
// +  REXLOG_INFO("[glass] psg ends {:.0f} {:.0f} {:.0f}", b.x, b.y, b.z);
//    ps::Message m;
//    m.kind = ps::kSent;
//    m.owner = owner;
// @@ -13665,6 +13668,7 @@ bool PdFenceFire(PPCContext& ctx, uint8_t* base, const std::string& owner, rico:
//    ShredNextSurface(ctx, base, line, eye, -1);
//    const rico::Vec wall = eye + dir * std::min(line.to_go, fe::kRange);
//    bool sticks = line.wall && line.to_go <= fe::kRange;
// +  REXLOG_INFO("[glass] fence line ends {:.0f} {:.0f} {:.0f} wall {}", wall.x, wall.y, wall.z, line.wall);
//    if (sticks) {  // a door or an object?
//      const RicoScratch s(ctx);
//      rico::Vec at, normal;
// @@ -14954,6 +14958,19 @@ void PdScorpTick(PPCContext& ctx, uint8_t* base) {
//    inbox.swap(sc::g_inbox);
//    for (const sc::Message& m : inbox) PdScorpHandle(ctx, base, m);
//    PdScorpSounds(ctx, base);
// +  if (REXCVAR_GET(pd_temp_glass)) {  // TEMP_GLASS: who is hurt, and in which function the gun is
// +    static float had = 0.0f;
// +    static int gun = -1;
// +    const uint32_t me = pd::player::Player(base, 0);
// +    const float now = PdGeminiReadLife(base, PdGeminiName(base, 0)).value;
// +    if (now < had - 0.001f) REXLOG_INFO("[glass] hurt {:.3f}", had - now);
// +    if (me && pd::phantom::g_dt60 >= 0.0f) pd::player::StoreF32(base, me + pd::gemini::kPlayerHealth, 10.0f);
// +    had = PdGeminiReadLife(base, PdGeminiName(base, 0)).value;
// +    const uint32_t hand = me ? me + pd::custom::kPlayerHands : 0;
// +    const int is = hand ? base[hand] * 16 + (base[hand + 3] & 1) : -1;
// +    if (is != gun) REXLOG_INFO("[glass] gun {:02X} function {}", is >> 4, is & 1);
// +    gun = is;
// +  }
//  
//    // Whom a salvo fired now would seek: this player sees a bracket on each.
//    if (frame % 3 == 0) {
// @@ -15546,7 +15563,11 @@ void PdPulsarTick(PPCContext& ctx, uint8_t* base) {
//    }
//  
//    // The orbs move, in whole steps.
// -  const auto wall = [&](rico::Vec from, rico::Vec to, rico::Vec* at, rico::Vec* normal) { return PulsarWall(ctx, base, from, to, at, normal); };
// +  const auto wall = [&](rico::Vec from, rico::Vec to, rico::Vec* at, rico::Vec* normal) {
// +    const bool hit = PulsarWall(ctx, base, from, to, at, normal);
// +    if (hit || (from.z < 723.0f) != (to.z < 723.0f)) REXLOG_INFO("[glass] pulsar {:.0f} {:.0f} {:.0f} -> {:.0f} {:.0f} {:.0f} {}", from.x, from.y, from.z, to.x, to.y, to.z, hit ? "meets a wall" : "CROSSES the pane");
// +    return hit;
// +  };
//    pu::g_part60 += std::min(dt60, 10.0f);
//    const int steps = int(pu::g_part60);
//    pu::g_part60 -= float(steps);

// ---- The second round (2026-12-29, branch glass-stops-weapons) ------------------------------------
// The same idea, against src/pd_glass.h; never in a commit's src. The lines that were added to src/main.cpp, in
// order: the bounces in ShredNextSurface, the switch before GlassBetween, the PSG's and the Arclight's lines, the
// Arclight's joins in PdFenceLink, the block after PdScorpSounds (who is hurt, the rules, the panes and their
// state, a probe of a pane's edge), and the Pulsar's contacts. No hooks, no toml entries. Scenarios: glass-e (arcs
// and pulls on and off), glass-h (what flies), glass-s (the fence), glass-f (Grid's floor), glass-k (Atrium: a pane
// breaks and grows back, the roof).
// REXCVAR_DEFINE_BOOL(pd_temp_glass, false, "PerfectDark/Debug", "TEMP_GLASS: log damage, stay alive");
//   if (b.bounce > 0 && b.deals_damage) REXLOG_INFO("[glass] bounce {} from {:.0f} {:.0f} {:.0f} to {:.0f} {:.0f} {:.0f}", b.bounce, start.x, start.y, start.z, at.x, at.y, at.z);
//   REXLOG_INFO("[glass] psg ends {:.0f} {:.0f} {:.0f}", b.x, b.y, b.z);
//   REXLOG_INFO("[glass] fence line ends {:.0f} {:.0f} {:.0f} sticks {}", wall.x, wall.y, wall.z, sticks);
//       if (REXCVAR_GET(pd_temp_glass)) {
//         static std::set<std::pair<uint16_t, uint16_t>> told;
//         if (told.insert({a.id, b.id}).second) REXLOG_INFO("[glass] join? {:.0f} {:.0f} {:.0f} - {:.0f} {:.0f} {:.0f}: wall {} back {}, glass {}", a.at.x, a.at.y, a.at.z, b.at.x, b.at.y, b.at.z,
//             PdDartWall(ctx, base, a.at, b.at, false), PdDartWall(ctx, base, b.at, a.at, false), GlassBetween(base, {a.at.x, a.at.y, a.at.z}, {b.at.x, b.at.y, b.at.z}));
//       }
//   if (REXCVAR_GET(pd_temp_glass)) {
//     static float had = 0.0f;
//     static bool probed = false;
//     if (!probed && pd::player::Player(base, 0) && pd::glass::g_panes.size() == 8) {
//       probed = true;
//       const pd::player::Vec l{2885, -470, 588}, r{2950, -660, 945};
//       REXLOG_INFO("[glass] probe slant: wall there {} back {}, glass there {} back {}", PdDartWall(ctx, base, l, r, false), PdDartWall(ctx, base, r, l, false),
//                   GlassBetween(base, {l.x, l.y, l.z}, {r.x, r.y, r.z}), GlassBetween(base, {r.x, r.y, r.z}, {l.x, l.y, l.z}));
//       for (const float y : {-500.0f, -540.0f, -590.0f}) {
//         std::string t;
//         for (int x = 2850; x <= 3250; x += 5) {
//           const pd::player::Vec from{float(x), y, 650.0f}, to{float(x), y, 800.0f};
//           t += PdDartWall(ctx, base, from, to, false) ? '#' : GlassBetween(base, {from.x, from.y, from.z}, {to.x, to.y, to.z}) ? 'g' : '.';
//         }
//         REXLOG_INFO("[glass] probe y {:.0f}: x 2850 + 5 each: {}", y, t);
//       }
//     }
//     static std::map<uint32_t, std::string> states;
//     uint32_t prop = pd::player::LoadU32(base, pd::drone::kPropList);
//     std::set<uint32_t> there;
//     for (int i = 0; prop && i < 4000; ++i, prop = pd::player::LoadU32(base, prop + pd::drone::kPropNext)) {
//       const uint32_t obj = base[prop] == pd::drone::kPropTypeObj ? pd::player::LoadU32(base, prop + 4) : 0;
//       if (!obj || (base[obj + 3] != 0x2A && base[obj + 3] != 0x2F)) continue;
//       there.insert(prop);
//       const int regen = pd::player::LoadS16(base, prop + 2);
//       const std::string t = fmt::format("flags {:02X} regen {} room {} hidden {:08X} hidden2 {:08X} geo {:08X}", base[prop + 1] & 0xFC, regen > 60 ? 2 : regen > 0 ? 1 : 0,
//           pd::player::LoadS16(base, prop + 40), pd::player::LoadU32(base, obj + 12), pd::player::LoadU32(base, obj + 16), pd::player::LoadU32(base, obj + 68));
//       if (states[prop] != t && !states[prop].empty()) REXLOG_INFO("[glass] pane {:08X} was {}; now {} (regen {})", prop, states[prop], t, regen);
//       if (states[prop].empty() && states.size() < 4) REXLOG_INFO("[glass] pane {:08X} starts {}", prop, t);
//       states[prop] = t;
//     }
//     for (auto it = states.begin(); it != states.end();) {
//       if (!there.count(it->first)) { REXLOG_INFO("[glass] pane {:08X} left the list", it->first); it = states.erase(it); } else ++it;
//     }
//     static size_t fences = 0, nodes = 0;
//     if (pd::fence::g_fences.size() != fences || pd::fence::g_nodes.size() != nodes) REXLOG_INFO("[glass] nodes {} joined {}", pd::fence::g_nodes.size(), pd::fence::g_fences.size());
//     fences = pd::fence::g_fences.size(), nodes = pd::fence::g_nodes.size();
//     static int gun = -1, rules = -1, panes = -1;
//     const uint32_t me = pd::player::Player(base, 0);
//     const float now = PdGeminiReadLife(base, PdGeminiName(base, 0)).value;
//     if (now < had - 0.001f) REXLOG_INFO("[glass] hurt {:.3f}", had - now);
//     if (me) pd::player::StoreF32(base, me + pd::gemini::kPlayerHealth, 10.0f);
//     had = PdGeminiReadLife(base, PdGeminiName(base, 0)).value;
//     const uint32_t hand = me ? me + pd::custom::kPlayerHands : 0;
//     const int is = hand ? base[hand] * 16 + (base[hand + 3] & 1) : -1;
//     if (is != gun) REXLOG_INFO("[glass] gun {:02X} function {}", is >> 4, is & 1);
//     gun = is;
//     const int has = pd::dart::g_rules.glass + 2 * pd::psg::g_rules.glass + 4 * pd::fence::g_rules.glass + 8 * pd::hydra::g_rules.glass;
//     if (has != rules) REXLOG_INFO("[glass] rules dart {} psg {} fence {} hydra {}", has & 1, has >> 1 & 1, has >> 2 & 1, has >> 3 & 1);
//     rules = has;
//     GlassBetween(base, {0, 0, 0}, {0, 0, 1});
//     if (int(pd::glass::g_panes.size()) != panes) {
//       REXLOG_INFO("[glass] panes {}", pd::glass::g_panes.size());
//       for (const auto& p : pd::glass::g_panes) {
//         std::string t;
//         for (int i = 0; i < p.corners; ++i) t += fmt::format(" {:.0f},{:.0f},{:.0f}", p.corner[i].x, p.corner[i].y, p.corner[i].z);
//         REXLOG_INFO("[glass] pane-shape {} {:.0f} {:.0f}{}", p.flat ? 1 : 2, p.top, p.bottom, t);
//       }
//     }
//     panes = int(pd::glass::g_panes.size());
//   }
//   const auto wall = [&](rico::Vec from, rico::Vec to, rico::Vec* at, rico::Vec* normal) {
//     const bool hit = PulsarWall(ctx, base, from, to, at, normal);
//     if (hit) REXLOG_INFO("[glass] pulsar meets {:.0f} {:.0f} {:.0f} normal {:.2f} {:.2f} {:.2f}", at->x, at->y, at->z, normal->x, normal->y, normal->z);
//     return hit;
//   };
//
