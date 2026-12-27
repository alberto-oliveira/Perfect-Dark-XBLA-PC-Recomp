// Debug bank: the message probe (branch bolt-mine-fixes, 2026-12-27, removed before its first commit).
//
// What it was for: to see which game messages arrive twice under packet loss and how to tell. It logs the
// first 176 bytes of every game message (types 27 and up) as it is handled, on the PC that received it.
// Found: a repeat has the same contents from +112 on, 0.46-0.54 s later. The header (+0 to +111) holds
// pointers and old memory, and no number that the original and the repeat share: the sender's rising
// number (+56, sub_822C4140) is 0 on the receiver.
// Some vtables (+0): 8201B5BC a throw or a projectile's shot (+112 place, +124 and +136 directions, +156
// weapon, +157 is it a shot, +160 function?, +164 the sync id), 8201B644 damage.
//
// It lived in src/perfect_dark_hooks.cpp. Its toml entry:
//
//   # TEMP_MSG: every game message about to be handled (sub_822D8400, `mr r4,r31`; r31 = the message).
//   [[midasm_hook]]
//   address = 0x822D84BC
//   name = "PdHookTempMessage"
//   registers = ["r31"]

// TEMP_MSG: a repeated message is found by its contents; which fields of its header tell it apart?
void PdHookTempMessage(PPCRegister& r31) {
  const uint8_t* m = HookBase() + r31.u32;
  std::string head, body;
  for (int i = 0; i < 112; ++i) head += fmt::format("{:02X}{}", m[i], i % 4 == 3 ? " " : "");
  for (int i = 112; i < 176; ++i) body += fmt::format("{:02X}", m[i]);
  REXLOG_INFO("[msg] {:08X} head {} body {}", r31.u32, head, body);
}
