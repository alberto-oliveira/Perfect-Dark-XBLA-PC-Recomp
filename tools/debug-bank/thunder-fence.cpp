// Debug code of the Thunder Fence, "Arclight MKII" in the game (branch thunder-fence, src/main.cpp). Not built; kept only so the
// code can be recovered.
//
// Removed in: the cleanup commit that added this file; last in place in 52afc51. The
// development scenarios that used it are in thunder-fence-scenarios/ (fence-handson and
// fence-stop-handson stay in tools/test-scripts).
//
// What for (set with `cvar` by the test scripts):
// - pd_temp_fence_log: logs nodes, fences, whom they stop, blasts and the overload; and CROSSED when a
//   fighter this PC runs got through an enemy's fence. (In PdFenceHurt, `before` was the life before
//   PdRiposteHurt.)
// No toml hooks were only for this code. The "[fence] ... rules" lines are still in the game.

// ---- test cvar, after:  REXCVAR_DEFINE_STRING(pd_fence_enemy_colour, "#FF4A2A", "PerfectDark", "Thunder Fence: the colour of the fence ----
REXCVAR_DEFINE_BOOL(pd_temp_fence_log, false, "PerfectDark", "TEMP_FENCE: log nodes, fences, whom they stop, and the overload");

// ---- top of the section, after:  namespace { ----
bool FenceLog() { return REXCVAR_GET(pd_temp_fence_log); }  // TEMP_FENCE

// ---- in PdFenceHurt, after:  PdRiposteHurt(ctx, base, who, damage, by, pd::fence::kWeapon); ----
  if (FenceLog()) REXLOG_INFO("[fence] TEMP {} hurts {}: {:.2f}, life {:.2f} -> {:.2f}", by, who, damage, before, PdGeminiReadLife(base, who).value);

// ---- in PdFenceBlowUp, after:  PdFenceShowBlast(ctx, base, n, FenceStops(ctx, base, n.owner, PdGeminiName(base, 0)), false); ----
  if (FenceLog()) REXLOG_INFO("[fence] TEMP node {} of {} blows up", n.id, n.owner);

// ---- in PdFenceHandle, after:  if (!fe::g_seen.insert({m.from, m.number}).second) return;  // it came twice ----
  if (FenceLog()) {
    constexpr const char* kNames[] = {"", "fired", "node hit", "touched", "overload", "struck", "fizzled"};
    REXLOG_INFO("[fence] TEMP {} {} {} id {} value {} at {:.0f} {:.0f} {:.0f} (to {:.0f} {:.0f} {:.0f})", m.owner, kNames[m.kind], m.who, m.id,
                m.value, m.a.x, m.a.y, m.a.z, m.b.x, m.b.y, m.b.z);
  }

// ---- in PdFenceHandle, after:  const fe::Node shot = *it; ----
      if (FenceLog()) REXLOG_INFO("[fence] TEMP node {} of {} is shot to pieces", shot.id, shot.owner);

// ---- in PdFenceLink, after:  PdPlaySoundAt(ctx, base, pd::gemini::kSoundBind, b.at); ----
        if (FenceLog()) REXLOG_INFO("[fence] TEMP a fence of {}: {} - {}, {:.0f} long, from {:.0f} {:.0f} to {:.0f} {:.0f} high{}", f.owner, a.id, b.id,
                                    fe::Dist(a.at, b.at), f.bottom[0], f.bottom[1], f.top[0], f.top[1], f.against_us ? ", stops us" : "");

// ---- in PdFenceTick, after:  fe::g_back.left60 = std::max(0.0f, fe::g_back.left60 - dt60); ----
  if (FenceLog()) {  // TEMP_FENCE: did a fighter this PC runs get through an enemy's fence?
    static std::map<std::string, rico::Vec> was;
    for (int n = 0; n < 16; ++n) {
      const std::string who = PdGeminiName(base, n);
      rico::Vec feet, head;
      if (!PdGeminiRuns(base, who) || !PsgBody(base, n, &feet, &head)) {
        was.erase(who);
        continue;
      }
      const auto last = was.find(who);
      const bool walked = last != was.end() && rico::Length(feet - last->second) < 60.0f;  // (not a teleport)
      for (const fe::Fence& f : fe::g_fences) {
        if (!walked || !FenceStops(ctx, base, f.owner, who)) continue;
        const float dx = f.b.x - f.a.x, dz = f.b.z - f.a.z;
        const auto side = [&](const rico::Vec& p) { return (p.x - f.a.x) * dz - (p.z - f.a.z) * dx; };
        const float k = ((feet.x - f.a.x) * dx + (feet.z - f.a.z) * dz) / std::max(1.0f, dx * dx + dz * dz);
        if (side(feet) * side(last->second) < 0.0f && k > 0.0f && k < 1.0f && feet.y < f.top[0] && head.y > f.bottom[0]) {
          REXLOG_INFO("[fence] TEMP {} CROSSED a fence of {} at {:.0f} {:.0f} {:.0f} (k {:.2f}, fence {:.0f} frames old)", who, f.owner, feet.x, feet.y, feet.z, k, f.age60);
        }
      }
      was[who] = feet;
    }
  }
