// Debug bank: the Argos R1 (src/pd_argos.h). Not built.
//
// ArgosDumpGun: how a weapon's joints move in the first person, seen from its body's joint: what the launcher's model was
// fitted to. Called in PdArgosRender's place (before the gun is drawn, while its matrices are floats), with weapon 28 held and
// pd_temp_argos_log on; scenario argos-hands. Lines "[argosgun]". Last in place in the commit "the launcher's third shape".

REXCVAR_DECLARE(bool, pd_temp_argos_log);  // TEMP_ARGOS
// TEMP_ARGOS: how the Tranquilizer's joints move, seen from its body's joint (33), in the mesh's units.
void ArgosDumpGun(PPCContext& ctx, uint8_t* base) {
  namespace pl = pd::player;
  const uint32_t me = pl::Player(base, 0), hand = me + pd::custom::kPlayerHands, matrices = GuestU32(base, hand + 912);
  if (!REXCVAR_GET(pd_temp_argos_log) || !matrices || base[me + pd::custom::kPlayerWeapon] != 28) return;
  const auto row = [&](int joint, int r) { return RicoLoadVec(base, matrices + joint * 64 + r * 16); };
  const rico::Vec o = row(33, 3);
  const auto in = [&](rico::Vec v) {  // a direction, seen from the body
    return rico::Vec{rico::Dot(v, row(33, 0)) / rico::Dot(row(33, 0), row(33, 0)), rico::Dot(v, row(33, 1)) / rico::Dot(row(33, 1), row(33, 1)), rico::Dot(v, row(33, 2)) / rico::Dot(row(33, 2), row(33, 2))};
  };
  std::string out;
  const auto add = [&](const char* name, rico::Vec v) { out += fmt::format(" {} {:.3f} {:.3f} {:.3f}", name, v.x, v.y, v.z); };
  add("eye", in(o * -1.0f) * 0.1f);  // (the matrices are seen from the eye: it is at 0, and looks along -z)
  add("ahead", in({0.0f, 0.0f, -10.0f}));
  add("up", in({0.0f, 10.0f, 0.0f}));
  for (int j : {5, 20, 35, 36, 37, 38}) {
    add(fmt::format("j{}", j).c_str(), in(row(j, 3) - o) * 0.1f);
    add("x", in(row(j, 0)));
    add("y", in(row(j, 1)));
  }
  for (int part : {0x28, 0x29, 0x2a, 0x35, 0x42}) out += PsgPartShown(ctx, base, me, part) ? " 1" : " 0";
  REXLOG_INFO("[argosgun] {}", out);
}

