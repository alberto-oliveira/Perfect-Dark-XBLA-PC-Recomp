// Debug code of the Drone (branch drone, src/main.cpp, src/perfect_dark_app.h). Not built;
// kept only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file ("Drone: move the TEMP_DRONE debug code
// to the debug bank"). The scenarios that used it are in drone-scenarios/ (drone-handson
// stays in tools/test-scripts).
//
// What for (all lines start "[drone] TEMP" in the log):
// - PdDroneLookProbe, once a second on every PC: this PC's player's health, plain Laptop
//   sentries (left alone by the drone code), each drone's registered rooms next to the rooms
//   at its spot (the "it disappears in another room" fix, then the misplaced shot-down blast:
//   the list only grew), and each drone's position, room, model, scale, flight, flags and the
//   game's damage count (obj+0x4C / +0x4E);
// - the held weapon, its function and the drone clips/reserve (left-hand clip issue);
// - the brain's state changes; a step blocked by a wall; pushes out of walls (PdDroneKeepClear)
//   and the nearest wall each second ("TEMP gap": under ~20 = in the wall);
// - pd_drone_temp_sweep: lines around the drone that are clear one way only (the game's line
//   test from one side misses walls of the rooms beyond: the through-wall shots);
// - pd_drone_temp_noclear: the flight without PdDroneKeepClear, to compare;
// - every Laptop explosion and where each drone is then (replacement blasts);
// - the HUD tag, when it changes (screenshots don't hold the ImGui overlay).
// No hooks or toml entries were only for this code.

// ---- test cvars (next to the drone cvars) (src/main.cpp) ----
REXCVAR_DEFINE_BOOL(pd_drone_temp_noclear, false, "PerfectDark", "TEMP_DRONE: no push out of walls (to compare)");
REXCVAR_DEFINE_BOOL(pd_drone_temp_sweep, false, "PerfectDark", "TEMP_DRONE: log one-way sight lines around the drone every 5 s");

// ---- PdDroneLookProbe, called at the end of PdDroneTick (src/main.cpp) ----
// TEMP_DRONE: every second each PC logs its drones and plain sentries.
void PdDroneLookProbe(PPCContext& ctx, uint8_t* base) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  if (pl::LoadU32(base, pl::kLevelFrames) % 60 != 0) return;
  {  // This PC's player's health (bondhealth, 1 = full), when it changes (the drone's hits).
    static float last = -1.0f;
    if (const uint32_t me = pl::Player(base, 0)) {
      const float now = pl::LoadF32(base, me + 228);
      if (now != last) REXLOG_INFO("[drone] TEMP my health {:.3f}{}", now, GuestU32(base, me + 224) ? " (dead)" : "");
      last = now;
    }
  }
  // Plain Laptop sentries (not drones), to check they are left alone.
  {
    uint32_t prop = pl::LoadU32(base, dr::kPropList);
    for (int i = 0; prop && i < 4000; ++i, prop = pl::LoadU32(base, prop + dr::kPropNext)) {
      if (base[prop] != dr::kPropTypeObj) continue;
      const uint32_t obj = pl::LoadU32(base, prop + 4);
      if (!obj || base[obj + dr::kObjType] != dr::kObjTypeAutogun || dr::IsDrone(base, obj)) continue;
      if (!(pl::LoadU32(base, obj + dr::kObjFlags) & dr::kFlagThrownLaptop)) continue;
      const pl::Vec p = pl::LoadVec(base, prop + pl::kPropPos);
      REXLOG_INFO("[drone] TEMP plain sentry of {} at {:.0f} {:.0f} {:.0f}, model {:03X}", dr::NameOf(base, dr::OwnerSlot(base, obj)),
                  p.x, p.y, p.z, uint16_t(pl::LoadS16(base, obj + dr::kObjModelNum)));
    }
  }
  // TEMP_DRONE rooms probe: the rooms the prop is registered in, and the rooms at its
  // position (the game draws a prop only when one of its rooms is on screen).
  dr::ForEachDrone(base, [&](uint32_t prop, uint32_t obj, int slot) {
    const pl::Vec p = pl::LoadVec(base, prop + pl::kPropPos);
    const RicoScratch s(ctx);
    const uint32_t at = RicoRoomsAt(ctx, base, s, {p.x, p.y, p.z});
    std::string has, here;
    for (int i = 0; i < 8; ++i) {
      const int16_t r = pl::LoadS16(base, prop + pl::kPropRooms + uint32_t(i) * 2);
      if (r < 0) break;
      has += std::to_string(r) + " ";
    }
    for (int i = 0; i < 8; ++i) {
      const int16_t r = pl::LoadS16(base, at + uint32_t(i) * 2);
      if (r < 0) break;
      here += std::to_string(r) + " ";
    }
    REXLOG_INFO("[drone] TEMP rooms of {}'s drone: registered [{}] at its spot [{}]", dr::NameOf(base, slot), has, here);
  });
  dr::ForEachDrone(base, [&](uint32_t prop, uint32_t obj, int slot) {
    const pl::Vec p = pl::LoadVec(base, prop + pl::kPropPos);
    const pl::Vec r0 = pl::LoadVec(base, obj + dr::kObjRealRot);
    REXLOG_INFO("[drone] TEMP {}'s drone at {:.0f} {:.0f} {:.0f} room {} model {:08X} scale {:.3f} flight {:08X} flags {:08X} "
                "damage {}/{}",
                dr::NameOf(base, slot), p.x, p.y, p.z, pl::LoadS16(base, prop + pl::kPropRooms),
                pl::LoadU32(base, obj + 0x18), std::sqrt(r0.x * r0.x + r0.y * r0.y + r0.z * r0.z),
                pl::LoadU32(base, obj + dr::kObjProjectile), pl::LoadU32(base, obj + dr::kObjFlags),
                pl::LoadS16(base, obj + dr::kObjDamage), pl::LoadS16(base, obj + dr::kObjMaxDamage));
  });
}

// ---- PdDroneOwnerTick: the hand log (src/main.cpp) ----
  {  // TEMP_DRONE: the held weapon and its selected function (the hand's gset +3), on change
    static int last = -1;
    const uint32_t clip = pl::LoadU32(base, hand + dr::kHandLoadedAmmo) * 4 +
                          pl::LoadU32(base, me + cw::kHandLeft + dr::kHandLoadedAmmo);  // right x4 + left
    const uint32_t reserve = pl::LoadU32(base, me + dr::kPlayerAmmoHeld + dr::kAmmoType * 4);
    const int now = (int(base[me + cw::kPlayerWeapon]) << 8 | base[hand + 3]) * 256 + int(clip) * 8 + int(reserve);
    if (now != last) {
      REXLOG_INFO("[drone] TEMP hand: weapon {} function {} (drones: clip {} left hand {} reserve {})", now >> 16,
                  (now >> 8) & 0xFF, clip / 4, clip % 4, reserve);
    }
    last = now;
  }

// ---- PdDroneKeepClear: the old flight, to compare (src/main.cpp) ----
  if (REXCVAR_GET(pd_drone_temp_noclear)) return pos;  // TEMP_DRONE: the old flight, to compare

// ---- PdDroneBrainTick: state changes and the sight sweep (src/main.cpp) ----
  {
    static dr::State logged = dr::State::kHold;  // TEMP_DRONE: state changes
    if (b.state != logged && b.state != dr::State::kHold && b.state != dr::State::kZip) {
      REXLOG_INFO("[drone] TEMP state {}", dr::StateName(b.state));
    }
    logged = b.state;
  }
  // TEMP_DRONE sight sweep (pd_drone_temp_sweep): every 5 s, lines from the drone to a ring
  // of points around it at a standing chest's height. Logs the points it sees while the line
  // back from the point to the drone is blocked (or starts in no room): one-way sight, the
  // through-wall shots of the third hands-on.
  if (REXCVAR_GET(pd_drone_temp_sweep)) {
    static float sweep = 3.0f;
    if ((sweep -= dt) <= 0.0f) {
      sweep = 5.0f;
      int clear = 0, oneway = 0, both = 0;
      std::string where, seen;
      const float y = b.pos.y - dr::kGuardHeight + 126.0f;
      for (int r = 200; r <= 1000; r += 100) {
        for (int a = 0; a < 48; ++a) {
          const float t = a * 6.2831853f / 48.0f;
          const pl::Vec p{b.pos.x + std::sin(t) * r, y, b.pos.z + std::cos(t) * r};
          if (!PdSwapLineClear(ctx, base, b.pos, p, kSwapCdWalls)) continue;
          ++clear;
          if (r >= 500 && PdDroneSees(ctx, base, b.pos, p) && ++both <= 8)
            seen += fmt::format(" ({:.0f} {:.0f} {:.0f})", p.x, p.y, p.z);
          if (PdSwapLineClear(ctx, base, p, b.pos, kSwapCdWalls)) continue;
          const RicoScratch s(ctx);
          const bool roomless = pl::LoadS16(base, RicoSafeRooms(base, s, RicoRoomsAt(ctx, base, s, {p.x, p.y, p.z}))) < 0;
          if (++oneway <= 12) where += fmt::format(" ({:.0f} {:.0f} {:.0f}{})", p.x, p.y, p.z, roomless ? " noroom" : "");
        }
      }
      REXLOG_INFO("[drone] TEMP sweep from {:.0f} {:.0f} {:.0f}: {} clear, {} one-way{}; seen 500+ away:{}",
                  b.pos.x, b.pos.y, b.pos.z, clear, oneway, where, seen);
    }
  }

// ---- PdDroneBrainTick: a blocked step (after b.hold = 0.5f) (src/main.cpp) ----
          b.hold = 0.5f;
          REXLOG_INFO("[drone] TEMP blocked at {:.0f} {:.0f} {:.0f}", b.pos.x, b.pos.y, b.pos.z);

// ---- PdDroneBrainTick: the push out of walls (was: if moved, log once a second, then b.pos = kept) (src/main.cpp) ----
    if (PdDroneDist(kept, b.pos) > 0.5f) {
      static float said = 0.0f;  // TEMP_DRONE: pushes out of walls, at most one line a second
      if ((said -= dt) <= 0.0f) {
        said = 1.0f;
        REXLOG_INFO("[drone] TEMP kept clear: {:.0f} {:.0f} {:.0f} -> {:.0f} {:.0f} {:.0f}", b.pos.x, b.pos.y,
                    b.pos.z, kept.x, kept.y, kept.z);
      }
      b.pos = kept;
    }

// ---- PdDroneBrainTick: the nearest wall each second (after the move) (src/main.cpp) ----
    static float gap_due = 1.0f;  // TEMP_DRONE: the nearest wall each second (under ~20: in it)
    static float gap_min = 1e9f;
    static const float kD = 0.7071068f;
    static const pl::Vec gap_dirs[10] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {kD, 0, kD},
                                         {kD, 0, -kD}, {-kD, 0, kD}, {-kD, 0, -kD}, {0, 1, 0}, {0, -1, 0}};
    for (const pl::Vec& dir : gap_dirs) gap_min = std::min(gap_min, PdDroneWallDist(ctx, base, b.pos, dir, 60.0f));
    if ((gap_due -= dt) <= 0.0f) {
      gap_due = 1.0f;
      REXLOG_INFO("[drone] TEMP gap {:.0f} (nearest wall over the last second)", gap_min);
      gap_min = 1e9f;
    }
  }

// ---- PdDroneTick: where Laptop explosions go off (before PdDroneBrainTick) (src/main.cpp) ----
  for (const pd::drone::Boom& e : pd::drone::g_booms) {  // TEMP_DRONE: where explosions go off
    if (e.type != pd::drone::kExplosionLaptop) continue;
    std::string drones;
    pd::drone::ForEachDrone(base, [&](uint32_t prop, uint32_t, int slot) {
      const pl::Vec p = pl::LoadVec(base, prop + pl::kPropPos);
      drones += fmt::format(" {}'s at {:.0f} {:.0f} {:.0f};", pd::drone::NameOf(base, slot), p.x, p.y, p.z);
    });
    REXLOG_INFO("[drone] TEMP Laptop explosion at {:.0f} {:.0f} {:.0f}; drones:{}", e.at.x, e.at.y, e.at.z, drones);
  }

// ---- PdDroneTick: the call (src/main.cpp) ----
  PdDroneLookProbe(ctx, base);  // TEMP_DRONE

// ---- DrawDrone: the HUD tag log (src/perfect_dark_app.h) ----
    {  // TEMP_DRONE: the tag, when it changes (screenshots don't hold the overlay)
      static std::string last;
      const std::string now = std::string(label) + "|" + state;
      if (now != last) REXLOG_INFO("[drone] TEMP hud: {}", now);
      last = now;
    }
