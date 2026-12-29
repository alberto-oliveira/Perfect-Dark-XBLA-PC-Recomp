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
