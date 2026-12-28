// Debug bank (not built): whose pain grunt the game plays, and the head and body it goes by.
//
// Used 2026-12-28: whoever wore a photo face heard its man's voice from every other player, Joanna too
// (pd_perfect_heads.h CurrentPlayerFace read the config index from the player instead of from its
// statistics). Never committed in place; removed on branch gemini-rework. The scenario that hurts
// everybody: tools/test-scripts/gemini-reload.
//
// perfect_dark_config.toml:
//
//   # TEMP_VOICE: whose pain grunt this is, and the head it goes by.
//   [[midasm_hook]]
//   address = 0x82116290
//   name = "PdHookTempVoice"
//   registers = ["r3", "r4"]

// TEMP_VOICE
void PdHookTempVoice(PPCRegister& r3, PPCRegister& r4) {
  const uint8_t* base = HookBase();
  if (!r3.u32) return;
  namespace ph = pd::perfect_heads;
  const int head = int8_t(base[r3.u32 + 6]), body = base[r3.u32 + 16] << 8 | base[r3.u32 + 17];
  REXLOG_INFO("[voice] chr {:08X} kind {} head {} ({}) body {} ({})", r3.u32, r4.s32, head,
              ph::IsMaleHead(base, uint32_t(head)) ? "man" : "woman", body, ph::IsMaleHead(base, uint32_t(body)) ? "man" : "woman");
}
