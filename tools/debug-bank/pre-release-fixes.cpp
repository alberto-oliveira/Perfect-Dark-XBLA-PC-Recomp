// Debug bank: the pre-release fixes' debug code (TEMP_XBOWCAL). NOT BUILT: kept so the code
// can be recovered. Removed in the pre-release fixes cleanup (2026-12-23); last in place at b76fc0c.
//
// What it was for: measuring the Detonator Crossbow's own blast (step 3,
// docs/plans/pre-release-fixes.md): which explosion each PC makes, with its row's values,
// and how much damage each player takes. Scenario: tools/debug-bank/pre-release-fixes-scenarios/
// xbow-blast (the client 300, 200 and 140 units from a lodged bolt; -ExtraArgs for other
// settings). Lessons: player health is player+228 (bondhealth; chr+256 stays 0 for players);
// the owner's own explosion goes through explosion_create, so only the other PCs pass the
// explosion_create_complex hook; a player within ~100 units picks a lodged bolt up.
// Hooks: none of its own. It used the Drone's explosion_create_complex hook (0x8214A0A0,
// PdHookDroneExplosion, r26 = the type's row, r29 = the type) and the crossbow's existing
// bolt hooks (PdHookXbowBoltMadeLocal/Replay, PdHookXbowBoltTick); no toml entries.

// ==== perfect_dark_hooks.cpp: PdHookDroneExplosion, at its end ====
  // TEMP_XBOWCAL (pre-release fixes step 3): every explosion's type and strength, on every PC.
  REXLOG_INFO("[xbowcal] explosion type {} at ({:.0f}, {:.0f}, {:.0f}): blast radius {:.0f}, damage radius {:.0f}, "
              "damage {:.2f}", r29.s32, at.x, at.y, at.z, pl::LoadF32(base, r26.u32 + 0x14),
              pl::LoadF32(base, r26.u32 + 0x18), pl::LoadF32(base, r26.u32 + 0x28));

// ==== main.cpp: PdXbowBoltCreated, after `if (!obj) return;` ====
  REXLOG_INFO("[xbowcal] bolt {:08X} made, detonator {}", obj, detonator);  // TEMP_XBOWCAL

// ==== main.cpp: PdXbowBoltTick, first thing after `namespace xbow = pd::crossbow;` ====
  {  // TEMP_XBOWCAL: the detonate bits as each bolt ticks, when they change
    static uint32_t last = 0xFFFFFFFF;
    const uint32_t bits = xbow::LoadU32(base, xbow::kDetonatingMines);
    if (bits != last) {
      REXLOG_INFO("[xbowcal] bolt tick {:08X}: detonating bits {:X}, detonator bolt {}, timer {}", obj, bits,
                  xbow::g_detonator_bolts.count(obj), base[obj + xbow::kObjTimer240] * 256 + base[obj + xbow::kObjTimer240 + 1]);
      last = bits;
    }
  }

// ==== main.cpp: PdXbowBoltTick, after the prop_explode call (sub_82205A18) ====
  REXLOG_INFO("[xbowcal] bolt {:08X} prop_explode type {} -> {}, tries {}, parent {:08X}", obj, xbow::g_explosion,
              call.r3.u32, tries, xbow::LoadU32(base, prop + xbow::kPropParent));  // TEMP_XBOWCAL

// ==== main.cpp: before PdNoteGameFrame ====
// TEMP_XBOWCAL (pre-release fixes step 3): every player's damage taken (1 - bondhealth:
// chr damage stays 0 for players), logged when it changes, to measure the Detonator's blast (with the explosion log in PdHookDroneExplosion).
float xbowcal_damage[8] = {};
void PdXbowCalFrame(uint8_t* base) {
  namespace pl = pd::player;
  for (int n = 0; n < 8; ++n) {
    const uint32_t player = pl::Player(base, n);
    if (!player) continue;
    const uint32_t prop = pl::PropOf(base, player);
    if (!prop) continue;
    const float damage = 1.0f - pl::LoadF32(base, player + 228);  // 1 - bondhealth
    if (damage != xbowcal_damage[n]) {
      const pl::Vec at = pl::LoadVec(base, prop + pl::kPropPos);
      REXLOG_INFO("[xbowcal] player {} damage {:.3f} -> {:.3f} ({:+.3f}) at ({:.0f}, {:.0f}, {:.0f})", n,
                  xbowcal_damage[n], damage, damage - xbowcal_damage[n], at.x, at.y, at.z);
      xbowcal_damage[n] = damage;
    }
  }
}


// ==== main.cpp: PdNoteGameFrame, its first line ====
  PdXbowCalFrame(base);  // TEMP_XBOWCAL
