// Debug code of Gemini (branch gemini, src/main.cpp). Not built; kept only so the code can be
// recovered.
//
// Removed in: "Gemini: move the TEMP_GEMINI debug code to the debug bank", and again, as it is here, at the
// end of the rework (docs/plans/gemini-rework.md). The scenarios that used it are in gemini-scenarios/
// (gemini-handson stays in tools/test-scripts). gemini-bind and gemini-model are the first version's,
// with Self-Bind; the others fit the reworked weapon.
//
// What for (set with `cvar` by the test scripts; each one but _hurt_who resets itself):
// - pd_temp_gemini_bind: bonds two fighters without a shot ("<name>,<name>"; this PC's own
//   name first = a Self-Bind);
// - pd_temp_gemini_hurt: a set damage to this PC's player, or to the fighter this PC runs named
//   in pd_temp_gemini_hurt_who ("~8" = the simulant "#8");
// - pd_temp_gemini_shield: a shield for this PC's player;
// - pd_temp_gemini_kills: logs who killed whom, to compare the credit between PCs;
// - pd_temp_gemini_quit: ends this copy at once, as a crash would (the bond with a leaver).
// No hooks or toml entries were only for this code. The other "[gemini]" log lines (bonds,
// echoes, shocks, ends) are still in the game.

// ---- test cvars (after the pd_gemini_* cvars) (src/main.cpp) ----
REXCVAR_DEFINE_STRING(pd_temp_gemini_bind, "", "PerfectDark",
                      "TEMP_GEMINI: bind two fighters, \"<name>,<name>\" (this PC's player owns the bond)");
REXCVAR_DEFINE_DOUBLE(pd_temp_gemini_hurt, 0.0, "PerfectDark", "TEMP_GEMINI: deals this damage to this PC's player");
REXCVAR_DEFINE_STRING(pd_temp_gemini_hurt_who, "", "PerfectDark",
                      "TEMP_GEMINI: pd_temp_gemini_hurt goes to this fighter this PC runs (\"~8\" = the first simulant: # starts a comment in scripts)");
REXCVAR_DEFINE_DOUBLE(pd_temp_gemini_shield, 0.0, "PerfectDark", "TEMP_GEMINI: gives this PC's player a shield (8 = full)");
REXCVAR_DEFINE_BOOL(pd_temp_gemini_kills, false, "PerfectDark", "TEMP_GEMINI: logs who killed whom, how often, as this PC counts it");
REXCVAR_DEFINE_BOOL(pd_temp_gemini_quit, false, "PerfectDark", "TEMP_GEMINI: closes this copy at once, as if its game had crashed");

// ---- at the end of PdGeminiTick, after PdGeminiShow (src/main.cpp) ----
  // TEMP_GEMINI: a bond or damage asked for by a test script.
  if (std::string bind = REXCVAR_GET(pd_temp_gemini_bind); !bind.empty()) {
    std::replace(bind.begin(), bind.end(), '~', '#');
    rex::cvar::SetFlagByName("pd_temp_gemini_bind", "");
    const size_t comma = bind.find(',');
    if (comma != std::string::npos) {  // our own name first = tied to us
      const std::string first = bind.substr(0, comma);
      PdGeminiSend(ctx, base, {gm::kBond, gm::g_next_bond++, me, first, bind.substr(comma + 1), 0,
                               float(first == me ? gm::g_rules.self_seconds : gm::g_rules.seconds)});
    }
  }
  if (const float hurt = float(REXCVAR_GET(pd_temp_gemini_hurt)); hurt > 0.0f) {
    rex::cvar::SetFlagByName("pd_temp_gemini_hurt", "0");
    REXLOG_INFO("[gemini] TEMP hurt {:.3f}", hurt);
    std::string who = REXCVAR_GET(pd_temp_gemini_hurt_who);
    std::replace(who.begin(), who.end(), '~', '#');
    PdGeminiDamage(ctx, base, who.empty() ? PdGeminiName(base, 0) : who, hurt, PdGeminiName(base, 0));
  }
  if (const float shield = float(REXCVAR_GET(pd_temp_gemini_shield)); shield > 0.0f) {
    rex::cvar::SetFlagByName("pd_temp_gemini_shield", "0");
    const PPCContext saved = ctx;
    ctx.r1.u64 = saved.r1.u32 - 0x400;
    ctx.r3.u64 = PdGeminiChr(base, PdGeminiName(base, 0));
    ctx.f1.f64 = shield;
    sub_821169C0(ctx, base);  // chr_set_shield
    ctx = saved;
    REXLOG_INFO("[gemini] TEMP shield {:.3f}", shield);
  }
  if (REXCVAR_GET(pd_temp_gemini_kills)) {
    rex::cvar::SetFlagByName("pd_temp_gemini_kills", "false");
    for (int killer = 0; killer < 12; ++killer) {
      const int kslot = PdPhantomSlotOfChrIndex(ctx, base, pd::chr::ChrIndexOfMpNumber(base, killer));
      const uint32_t config = PdPhantomConfigOfSlot(kslot);
      if (!config || !PdGeminiChr(base, PdGeminiName(base, killer))) continue;
      for (int victim = 0; victim < 12; ++victim) {
        const int vslot = PdPhantomSlotOfChrIndex(ctx, base, pd::chr::ChrIndexOfMpNumber(base, victim));
        const int count = vslot >= 0 && vslot < 16 ? pl::LoadS16(base, config + 36 + uint32_t(vslot) * 2) : 0;
        if (count) REXLOG_INFO("[gemini] kills: {} killed {} x{}", PdGeminiName(base, killer), PdGeminiName(base, victim), count);
      }
    }
  }
  if (REXCVAR_GET(pd_temp_gemini_quit)) TerminateProcess(GetCurrentProcess(), 0);
