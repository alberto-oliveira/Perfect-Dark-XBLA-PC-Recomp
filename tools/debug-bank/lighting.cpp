// Debug bank: the lighting mod's debug code (TEMP_LIGHT). NOT BUILT: kept so the code can be
// recovered. Removed in the lighting cleanup (2026-12-22); last in place at f1a4ee5.
//
// What it was for:
//   - The lighting probe (pd_native_gpu.cpp): a full-screen pass of ours over the finished 3D
//     scene, cvars gpu_native_probe_light (1 red tint: where the 3D ends, 2 depth view, 3 crude
//     AO, 4 camera light, 5 depth-read check), gpu_native_probe_light_strength and
//     gpu_native_probe_light_at (0 before the game's first full-size resolve copy, 1 before the
//     depth-clearing quad: the world is drawn, the gun and the HUD come after). It answered the
//     step-1 go/no-go (docs/research/lighting.md "Probe results").
//   - AO tuning cvars gpu_native_ao_power (3.0), _bias (0.1), _radius (2.0, near-plane units
//     ~30 world units each) and gpu_native_ao_show (the occlusion as grey). Their defaults are
//     now constants (kAoPower, kAoBias, kAoRadius in pd_native_gpu.cpp).
//   - gpu_native_profile_frame -1 = profile the next frame (set from scenarios with cvar).
//   - Stage Look live tuning: pd_temp_light_look_rgb/_lo/_hi/_shade over the stage's line in
//     pd::atmo::kStageLooks (applied each frame in PdAtmoTick).
//   - Logs: [light] flash (a new br_flash in the player's room), [light] tick (fog written and
//     the strongest shade the game asked for objects, every 2 s), [light] ao: <why skipped>,
//     [light] ao pass (every 600 passes).
// Scenarios: tools/debug-bank/lighting-scenarios/ (light-probe, light-looks, light-ao,
// light-lift, light-phantom, light-gunfire).
// Hook: the probe and the AO ran from native_draw after read_state/bind_target
// (probe_light_before_draw, now ao_before_draw); no toml hook entries.

// ==== main.cpp: cvars (after pd_light_ao) ====
// TEMP_LIGHT: a Stage Look's tuning, live, over the stage's line in pd::atmo::kStageLooks
// (-1 = the line's own value).
REXCVAR_DEFINE_INT32(pd_temp_light_look_rgb, -1, "PerfectDark", "TEMP_LIGHT: the Stage Look's haze colour, 0xRRGGBB");
REXCVAR_DEFINE_DOUBLE(pd_temp_light_look_lo, -1.0, "PerfectDark", "TEMP_LIGHT: the Stage Look's haze start (live units)");
REXCVAR_DEFINE_DOUBLE(pd_temp_light_look_hi, -1.0, "PerfectDark", "TEMP_LIGHT: the Stage Look's haze end (live units)");
REXCVAR_DEFINE_DOUBLE(pd_temp_light_look_shade, -1.0, "PerfectDark", "TEMP_LIGHT: the Stage Look's object shade (0-1)");

// ==== main.cpp: lighting state + the shade sampling in PdAtmoObjects ====
// The lighting's state for this match (PdAtmoLevelStart, PdAtmoTick).
namespace {
int g_light_prev_flash = 0;        // TEMP_LIGHT: the player's room's br_flash last frame
uint64_t g_light_frame = 0, g_light_logged = 0;
const pd::atmo::StageLook* g_look_line = nullptr;  // this match's Stage Look line, if any
float g_temp_game_alpha = 0.0f;                    // TEMP_LIGHT: the objects' own shade, last seen
float g_temp_game_rgb[3] = {};
uint32_t g_temp_objects = 0, g_temp_objects_high = 0;
}  // namespace

// The objects' shade colour (FogCol at r9+6080..6092): true if written here. An
// atmosphere blends them toward its shade colour (Blackout: less while gunfire lights the
// room); a darker shade the game asked for (a room with its lights off) still wins.
// A Stage Look replaces the game's own object fog with its light shade (see below).
bool PdAtmoObjects(uint8_t* base, uint32_t r9, float game_alpha) {
  namespace pl = pd::player;
  const pd::atmo::Look& look = pd::atmo::g_look;
  if (game_alpha > g_temp_game_alpha) {  // TEMP_LIGHT: the game's own shade, the strongest seen
    g_temp_game_alpha = game_alpha;
    g_temp_game_rgb[0] = pl::LoadF32(base, r9 + 6080);
    g_temp_game_rgb[1] = pl::LoadF32(base, r9 + 6084);
    g_temp_game_rgb[2] = pl::LoadF32(base, r9 + 6088);
  }

// ==== main.cpp: PdAtmoTick, tuning block and logs ====
// in their own units. Blackout: gunfire in the player's room thins its fog.
void PdAtmoTick(uint8_t* base) {
  namespace pl = pd::player;
  namespace atmo = pd::atmo;
  atmo::g_flash = 0.0f;
  const atmo::Look& look = atmo::g_look;
  if (!look.fog || pl::LoadU32(base, pl::kGVars + 1336) == 0) return;
  ++g_light_frame;
  if (look.stage_look && g_look_line) {  // TEMP_LIGHT: a Stage Look's tuning, over its line
    atmo::Look& k = atmo::g_look;
    k = atmo::LookOfStage(*g_look_line);
    const int rgb = REXCVAR_GET(pd_temp_light_look_rgb);
    if (rgb >= 0) {
      k.r = uint8_t(rgb >> 16), k.g = uint8_t(rgb >> 8), k.b = uint8_t(rgb);
      k.sr = k.r / 255.0f, k.sg = k.g / 255.0f, k.sb = k.b / 255.0f;
    }
    if (REXCVAR_GET(pd_temp_light_look_lo) >= 0.0) k.fog_lo = float(REXCVAR_GET(pd_temp_light_look_lo));
    if (REXCVAR_GET(pd_temp_light_look_hi) >= 0.0) k.fog_hi = float(REXCVAR_GET(pd_temp_light_look_hi));
    if (REXCVAR_GET(pd_temp_light_look_shade) >= 0.0) {
      k.sa = float(REXCVAR_GET(pd_temp_light_look_shade));
      k.shade = k.sa > 0.0f;
    }
  }
  float lo = look.fog_lo;
  int16_t room = -1;
  const int flash = PdPlayerRoomFlash(base, &room);
  if (look.blackout) {
    // While the player's room is lit by gunfire, the fog starts further away.
    atmo::g_flash = atmo::FlashLight(flash);
    lo = look.fog_lo + (look.fog_hi - look.fog_lo) * atmo::g_flash * 0.5f;
  }
  pl::StoreF32(base, kLiveEnv, lo);
  pl::StoreF32(base, kLiveEnv + 4, look.fog_hi);
  base[kLiveEnv + 8] = look.r;
  base[kLiveEnv + 9] = look.g;
  base[kLiveEnv + 10] = look.b;
  // TEMP_LIGHT: a line when a flash starts (a new shot), at most every 15 frames.
  if (flash > g_light_prev_flash && g_light_frame - g_light_logged >= 15) {
    g_light_logged = g_light_frame;
    REXLOG_INFO("[light] flash: room {} br_flash {} -> {:.2f}, fog {:.1f}..{:.1f}", room, flash, atmo::g_flash, lo,
                look.fog_hi);
  }
  g_light_prev_flash = flash;
  // TEMP_LIGHT: every 2 s, the fog written and the highest shade the game asked for objects.
  if (g_light_frame % 120 == 0) {
    REXLOG_INFO("[light] tick: fog {:.1f}..{:.1f} rgb {} {} {}, shade {} {:.2f}, game shade max {:.2f} rgb {:.2f} {:.2f} "
                "{:.2f}, objects {} ({} over 0.5)",
                lo, look.fog_hi, look.r, look.g, look.b, look.shade ? "on" : "off", look.sa, g_temp_game_alpha,
                g_temp_game_rgb[0], g_temp_game_rgb[1], g_temp_game_rgb[2], g_temp_objects, g_temp_objects_high);
    g_temp_game_alpha = 0.0f;
    g_temp_objects = g_temp_objects_high = 0;
  }
}


// ==== main.cpp: level start ====
  g_look_line = atmo::g_look.stage_look ? atmo::FindStageLook(look_stage) : nullptr;

// ==== main.cpp: PdLightFrame's log ====
  // TEMP_LIGHT: a line when the reason changes.
  static int last_why = -1;
  if (why != last_why) {
    REXLOG_INFO("[light] ao: {} (strength {:.2f})", light::AoSkipName(why), strength);
    last_why = why;
  }
  light::g_ao_skip = why;

// ==== pd_lighting.h: why the AO is skipped ====
// Why the AO isn't drawn this frame (for the TEMP_LIGHT log), 0 when it is.
enum AoSkip : int { kAoDrawn = 0, kAoOff, kAoNoMatch, kAoZoomed, kAoVision };
inline std::atomic<int> g_ao_skip{kAoOff};
inline const char* AoSkipName(int why) {
  static const char* const kNames[] = {"drawn", "off", "no match", "zoomed", "vision mode"};
  return kNames[std::clamp(why, 0, 4)];
}

// ==== pd_native_gpu.cpp: cvars ====
// TEMP_LIGHT (lighting research, docs/research/lighting.md): a pass of our own over the
// finished 3D scene, just before the game copies it (see probe_light_pass).
REXCVAR_DEFINE_INT32(gpu_native_probe_light, 0, "GPU",
                     "TEMP_LIGHT lighting probe, a pass over the 3D scene before the game copies it: 0 off, "
                     "1 red tint (where the 3D ends), 2 depth view, 3 ambient occlusion, 4 gunfire light");
REXCVAR_DEFINE_DOUBLE(gpu_native_probe_light_strength, 1.0, "GPU",
                      "TEMP_LIGHT: how strong the probe's effect is (0-4)");
// TEMP_LIGHT: the ambient occlusion's tuning (pd_lighting.h, ao_pass).
REXCVAR_DEFINE_DOUBLE(gpu_native_ao_power, 3.0, "GPU", "TEMP_LIGHT: the ambient occlusion's darkening factor");
REXCVAR_DEFINE_DOUBLE(gpu_native_ao_bias, 0.1, "GPU",
                      "TEMP_LIGHT: the ambient occlusion's bias (how far above a surface a point must be)");
REXCVAR_DEFINE_DOUBLE(gpu_native_ao_radius, 2.0, "GPU",
                      "TEMP_LIGHT: the ambient occlusion's radius, in near-plane units (about 30 world units each)");
REXCVAR_DEFINE_BOOL(gpu_native_ao_show, false, "GPU", "TEMP_LIGHT: show the ambient occlusion itself, as grey");
REXCVAR_DEFINE_INT32(gpu_native_probe_light_at, 1, "GPU",
                     "TEMP_LIGHT: where the probe's pass runs: 0 before the game's copy of the scene (the HUD is "
                     "already in it), 1 before the first draw without depth after the 3D world (the HUD's first)");

// ==== pd_native_gpu.cpp: present_frame ====
  if (REXCVAR_GET(gpu_native_profile_frame) == -1)  // TEMP_LIGHT: -1 = profile the next frame (scenarios)
    rex::cvar::SetFlagByName("gpu_native_profile_frame", std::to_string(g.frames + 2));

// ==== pd_native_gpu.cpp: the probe pass ====
// --- TEMP_LIGHT: lighting probe (docs/research/lighting.md) -------------------
//
// One full-screen triangle drawn into the scene target just before the game's
// first full-size copy of it in a frame (native_resolve_copy). At that moment the
// 3D world is drawn; whether the HUD is too is what mode 1 shows (a red HUD = the
// HUD is drawn before the copy, and a post effect here would cover it as well).
// The pass reads the scene depth (unbound from the target for the pass) and only
// BLENDS onto the picture, so it needs no copy of the colour:
//   1 tint:  a red veil (alpha blend)
//   2 depth: the depth as grey (alpha blend): checks the depth is readable here
//   3 AO:    a crude ambient occlusion from the depth alone (multiply: dst * ao)
//   4 light: a light at the camera that brightens near surfaces at the screen's
//            centre, as a shot's flash could (dst * (1 + light))
// The game's depth is reversed (1 at the near plane, cleared to 0 = far away), so
// 1 / depth grows with the distance (for a perspective projection it is the view
// distance in near-plane units; the real near plane is not read yet).
constexpr char kProbeLightShader[] = R"(
#ifdef __spirv__
struct Consts { float4 p; uint4 m; };
[[vk::push_constant]] ConstantBuffer<Consts> pc;
#define P pc.p
#define M pc.m
#else
cbuffer Consts : register(b0) { float4 P; uint4 M; };  // P: strength, width, height, scene scale; M.x: mode
#endif

#ifdef VS
float4 main(uint id : SV_VertexID) : SV_Position {
  float2 uv = float2((id << 1) & 2, id & 2);  // one triangle over the whole target
  return float4(uv * 2.0 - 1.0, 0.0, 1.0);
}
#else
#ifdef MSAA
Texture2DMS<float> depth_tex : register(t0);
float depth_at(int2 p) { return depth_tex.Load(p, 0); }
#else
Texture2D<float> depth_tex : register(t0);
float depth_at(int2 p) { return depth_tex.Load(int3(p, 0)); }
#endif

// Distance (in near-plane units) of a pixel; far away for the sky and cleared pixels.
float dist_at(int2 p) {
  p = clamp(p, int2(0, 0), int2(P.yz) - 1);
  return 1.0 / max(depth_at(p), 1e-6);
}

float4 main(float4 pos : SV_Position) : SV_Target {
  const int2 p = int2(pos.xy);
  const float s = P.x;
  const uint mode = M.x;
  if (mode == 1) return float4(1.0, 0.0, 0.0, saturate(0.25 * s));
  const float d = depth_at(p);
  // 5: what the depth read gives: green 0, blue NaN, red > 0 (brighter = nearer), white < 0.
  if (mode == 5) {
    uint w = 0, h = 0;
#ifdef MSAA
    uint n = 0;
    depth_tex.GetDimensions(w, h, n);
#else
    depth_tex.GetDimensions(w, h);
#endif
    if (w == 0) return float4(1.0, 0.0, 1.0, 1.0);  // magenta: nothing bound
    if (w != uint(P.y)) return float4(1.0, 1.0, 0.0, 1.0);  // yellow: a texture of another size
    if (isnan(d)) return float4(0.0, 0.0, 1.0, 1.0);
#ifdef MSAA
    // Sample 0 is 0: cyan if another sample isn't (the depth is there, sample 0 isn't).
    if (d == 0.0 && max(max(depth_tex.Load(p, 1), depth_tex.Load(p, 2)), depth_tex.Load(p, 3)) != 0.0)
      return float4(0.0, 1.0, 1.0, 1.0);
#endif
    if (d == 0.0) return float4(0.0, 1.0, 0.0, 1.0);
    if (d < 0.0) return float4(1.0, 1.0, 1.0, 1.0);
    return float4(0.25 + 0.75 * saturate(d), 0.0, 0.0, 1.0);
  }
  if (mode == 2) {
    const float g = pow(saturate(d), 0.25);  // spreads the reversed depth: near is white
    return float4(g, g, g, saturate(s));
  }
  if (mode == 3) {
    if (d <= 0.0) return float4(1.0, 1.0, 1.0, 1.0);  // nothing drawn here: no occlusion
    const float c = 1.0 / d;
    float occlusion = 0.0;
    const float radius = 12.0 * P.w;  // in scene pixels, so it looks the same at any Render Scale
    [unroll] for (int i = 0; i < 12; ++i) {
      // Points on a spiral around the pixel (golden angle), at 30-100% of the radius.
      const float a = float(i) * 2.39996;
      const float r = radius * (0.3 + 0.7 * frac(float(i) * 0.618));
      const float n = dist_at(p + int2(cos(a) * r, sin(a) * r));
      const float closer = (c - n) / c;  // > 0: the neighbour is in front of this pixel
      // Occludes when a little in front; much further in front is another object (no halo).
      occlusion += saturate(closer * 20.0) * (closer < 0.25 ? 1.0 : 0.0);
    }
    const float ao = 1.0 - saturate(s * 0.6 * occlusion / 12.0);
    return float4(ao, ao, ao, 1.0);
  }
  if (mode == 4) {
    if (d <= 0.0) return float4(0.0, 0.0, 0.0, 1.0);
    const float c = 1.0 / d;
    const float2 centre = P.yz * 0.5;
    const float radial = saturate(1.0 - length((pos.xy - centre) / centre.y));  // a soft disc at the centre
    const float light = s * 0.8 * exp(-c / 150.0) * radial;  // fades with the distance
    return float4(light * float3(1.0, 0.85, 0.6), 1.0);  // warm, like a muzzle flash
  }
  return float4(0.0, 0.0, 0.0, 0.0);
}
#endif
)";

struct ProbeLight {
  uint32_t scene_gen = UINT32_MAX;  // the scene targets the objects below were made for
  RenderSampleCounts samples = RenderSampleCount::COUNT_1;
  bool failed = false;
  std::unique_ptr<RenderPipelineLayout> layout;
  std::unique_ptr<RenderShader> vs, ps;
  std::unique_ptr<RenderTextureView> depth_view;
  std::unique_ptr<RenderDescriptorSet> set;
  std::unique_ptr<RenderFramebuffer> fb;  // the scene's colour without its depth
  std::unique_ptr<RenderPipeline> pipe[6];  // by mode
  uint64_t done_frame = UINT64_MAX;
  uint32_t passes = 0;
} g_probe_light;

bool probe_light_ready(uint32_t mode) {
  ProbeLight& p = g_probe_light;
  // New scene targets (a resize can put them at the same address): start again.
  if (p.scene_gen != g_scene_targets_gen || p.samples != g.msaa.sampleCount) {
    p = ProbeLight{};
    p.scene_gen = g_scene_targets_gen;
    p.samples = g.msaa.sampleCount;
  }
  if (p.failed) return false;
  if (!p.layout) {
    p.failed = true;  // until it is up
    const std::string msaa = g.msaa.sampleCount > 1 ? "#define MSAA 1\n" : "";
    std::vector<uint8_t> vs, ps;
    std::string errors;
    if (!pd::native_shaders::CompileDxil("#define VS 1\n" + std::string(kProbeLightShader), L"vs_6_0", vs, errors) ||
        !pd::native_shaders::CompileDxil(msaa + kProbeLightShader, L"ps_6_0", ps, errors)) {
      REXKRNL_WARN("TEMP_LIGHT probe shader: {}", errors.substr(0, 400));
      return false;
    }
    const RenderShaderFormat format = g_vulkan ? RenderShaderFormat::SPIRV : RenderShaderFormat::DXIL;
    p.vs = g.device->createShader(vs.data(), vs.size(), "main", format);
    p.ps = g.device->createShader(ps.data(), ps.size(), "main", format);
    RenderDescriptorSetBuilder sb;
    sb.begin();
    sb.addTexture(0);
    sb.end();
    RenderPipelineLayoutBuilder lb;
    lb.begin();
    lb.addPushConstant(0, 0, 32, RenderShaderStageFlag::VERTEX | RenderShaderStageFlag::PIXEL);
    lb.addDescriptorSet(sb);
    lb.end();
    p.layout = lb.create(g.device.get());
    p.set = sb.create(g.device.get());
    // The scene depth read as a float texture (as the depth resolve pass reads it).
    p.depth_view = g.scene_depth->createTextureView(
        RenderTextureViewDesc::Texture2D(g_vulkan ? RenderFormat::D32_FLOAT : RenderFormat::R32_FLOAT));
    p.set->setTexture(0, g.scene_depth.get(), RenderTextureLayout::SHADER_READ, p.depth_view.get());
    const RenderTexture* color = g.scene.get();
    p.fb = g.device->createFramebuffer(RenderFramebufferDesc(&color, 1));
    if (!p.vs || !p.ps || !p.layout || !p.set || !p.depth_view || !p.fb) return false;
    p.failed = false;
  }
  if (!p.pipe[mode]) {
    RenderGraphicsPipelineDesc d;
    d.pipelineLayout = p.layout.get();
    d.vertexShader = p.vs.get();
    d.pixelShader = p.ps.get();
    d.multisampling = g.msaa;  // must match the scene target
    d.renderTargetCount = 1;
    d.renderTargetFormat[0] = kSceneFormat;
    RenderBlendDesc b = RenderBlendDesc::AlphaBlend();  // modes 1 and 2
    if (mode == 3) {  // dst * src
      b.srcBlend = RenderBlend::ZERO;
      b.dstBlend = RenderBlend::SRC_COLOR;
    } else if (mode == 4) {  // src * dst + dst = dst * (1 + src)
      b.srcBlend = RenderBlend::DEST_COLOR;
      b.dstBlend = RenderBlend::ONE;
    }
    // Colour only: the scene's alpha is left as the game drew it.
    b.renderTargetWriteMask = uint8_t(RenderColorWriteEnable::RED) | uint8_t(RenderColorWriteEnable::GREEN) |
                              uint8_t(RenderColorWriteEnable::BLUE);
    d.renderTargetBlend[0] = b;
    p.pipe[mode] = g.device->createGraphicsPipeline(d);
    if (!p.pipe[mode]) {
      REXKRNL_WARN("TEMP_LIGHT probe pipeline for mode {} failed", mode);
      p.failed = true;
      return false;
    }
  }
  return true;
}

// Called with the scene bound, before its first full-size copy of the frame.
void probe_light_pass(uint32_t dest) {
  const int32_t mode = REXCVAR_GET(gpu_native_probe_light);
  ProbeLight& p = g_probe_light;
  if (mode < 1 || mode > 5 || p.done_frame == g.frames) return;
  p.done_frame = g.frames;  // once a frame: the game copies the scene more than once
  if (!probe_light_ready(uint32_t(mode))) return;
  // With gpu_native_profile_frame, the pass's GPU time is the "TEMP_LIGHT pass" op (the
  // mark before it closes the game's last draw).
  prof_mark("TEMP_LIGHT before");
  // The depth leaves the target to be read; the colour stays a render target.
  g.cmd->barriers(RenderBarrierStage::GRAPHICS, {RenderTextureBarrier(g.scene.get(), RenderTextureLayout::COLOR_WRITE),
                                                 RenderTextureBarrier(g.scene_depth.get(), RenderTextureLayout::SHADER_READ)});
  g.cmd->setFramebuffer(p.fb.get());
  g.cmd->setGraphicsPipelineLayout(p.layout.get());
  g.cmd->setPipeline(p.pipe[mode].get());
  g.cmd->setGraphicsDescriptorSet(p.set.get(), 0);
  struct {
    float strength, width, height, scale;
    uint32_t mode, pad[3];
  } consts = {std::clamp(float(REXCVAR_GET(gpu_native_probe_light_strength)), 0.0f, 4.0f), float(g_scene_w),
              float(g_scene_h), float(g_scene_scale), uint32_t(mode), {}};
  g.cmd->setGraphicsPushConstants(0, &consts, 0, sizeof(consts));
  const RenderViewport viewport(0.0f, 0.0f, float(g_scene_w), float(g_scene_h), 0.0f, 1.0f);
  g.cmd->setViewports(&viewport, 1);
  const RenderRect scissor(0, 0, int32_t(g_scene_w), int32_t(g_scene_h));
  g.cmd->setScissors(&scissor, 1);
  g.cmd->drawInstanced(3, 1, 0, 0);
  prof_mark("TEMP_LIGHT pass");
  // Back as the game left it: depth bound for writing, and our own layout gone
  // (the next draw binds the game's layout, viewport, scissor and pipeline again).
  g.cmd->barriers(RenderBarrierStage::GRAPHICS, RenderTextureBarrier(g.scene_depth.get(), RenderTextureLayout::DEPTH_WRITE));
  g.layout_bound = false;
  g.bound_fb = nullptr;
  bind_target();
  if (p.passes++ % 600 == 0)
    REXKRNL_INFO("TEMP_LIGHT probe mode {} at {} (copy to {:08X}): frame {}, after draw {} ({} passes), depth written {} "
                 "clear {} gen {}", mode, REXCVAR_GET(gpu_native_probe_light_at), dest, g.frames + 1, g.draws, p.passes,
                 g.depth_written, g.depth_clear, g.depth_gen);
}

// ==== pd_native_gpu.cpp: ao_pass's show pipeline and log ====
  b.blendEnabled = false;  // TEMP_LIGHT: the occlusion itself, as grey
  d.renderTargetBlend[0] = b;
  p.pipe_show = g.device->createGraphicsPipeline(d);
  const bool show = REXCVAR_GET(gpu_native_ao_show);  // TEMP_LIGHT
  g.cmd->setPipeline(show ? p.pipe_show.get() : p.pipe_b.get());
  g.cmd->setGraphicsDescriptorSet(p.set_b.get(), 0);
  consts.mode = show ? 2 : 1;
  if (p.passes++ % 600 == 0)  // TEMP_LIGHT
    REXKRNL_INFO("[light] ao pass: strength {:.2f}, frame {}, after draw {} ({} passes)", strength, g.frames + 1, g.draws,
                 p.passes);

// ==== pd_native_gpu.cpp: probe_light_before_draw (with the probe) ====
// gpu_native_probe_light_at 1: where the 3D world ends. The frame goes: the sky
// (no depth), the world (rooms, props, characters: depth written), the glows (depth
// tested), then a full-screen quad that CLEARS the depth (written with ALWAYS, colour
// off), the first-person gun, and the HUD (no depth). The pass runs just before that
// depth-clearing quad: the world's depth is complete, and the gun and the HUD come
// after it. If a frame has no such quad, it runs before the first draw without depth
// after the world (the HUD's first).
uint64_t g_probe_z_frame = UINT64_MAX;  // the frame in which a draw wrote depth
// The ambient occlusion (ao_pass) runs at the same point, before the probe.
void probe_light_before_draw(bool z_enable, bool z_write, uint32_t z_func, uint32_t write_mask) {
  const bool probe = REXCVAR_GET(gpu_native_probe_light) != 0 && REXCVAR_GET(gpu_native_probe_light_at) == 1;
  if (!g.bound_scene || (!probe && g_ao.done_frame == g.frames)) return;
  const bool ao = g_ao.done_frame != g.frames && pd::light::AoNow() > 0.0f;
  if (!probe && !ao) return;
  const bool depth_clear_quad = z_enable && z_write && z_func == 7 && write_mask == 0;
  if (depth_clear_quad || (!z_enable && g_probe_z_frame == g.frames)) {
    if (g_probe_z_frame == g.frames) {  // once a frame (done_frame)
      if (ao) ao_pass();
      if (probe) probe_light_pass(depth_clear_quad ? 1 : 0);
    }
    return;
  }
  if (z_enable && z_write) g_probe_z_frame = g.frames;
}

// ==== pd_native_gpu.cpp: native_resolve_copy ====
  // TEMP_LIGHT: the lighting probe's pass over the finished 3D scene.
  if (g.bound_scene && dw == g_scene_w && dh == g_scene_h && REXCVAR_GET(gpu_native_probe_light_at) == 0)
    probe_light_pass(dest);
