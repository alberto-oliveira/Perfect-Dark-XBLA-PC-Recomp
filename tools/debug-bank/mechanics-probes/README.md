# Mechanics probes (branch `mechanics-probes`, 2026-12-19/20)

Not built; kept so the probe code can be recovered when the mechanics are turned into
weapons. What each probe showed is in `docs/research/mechanics-probes.md`, the steps in
`docs/plans/mechanics-probes.md`. The scenarios are in `../mechanics-probes-scenarios/`
(the hands-on tour is `mechanics-handson`).

Removed in: the cleanup commit that added this folder ("Mechanics probes: move the probe
code to the debug bank"). The last commit with everything in place is 129e86c on
`mechanics-probes`: checking out its `src/` and `perfect_dark_config.toml` brings it all back.

## Files

- `pd_net_msg.h`: the custom network message (rides on the Lift call message 46, +112 =
  0x5A marks ours); channels 1 probe, 2 motion, 3 zones, 4 status, 5 sound, 6 smoke, 7 drone.
- `pd_motion.h`: launching another player (vertical speed and per-player gravity).
- `pd_status.h`: status effects on a player (invert, blind, jam, shield, hurt, size, damage).
- `pd_zones.h`: zones each PC applies to its own player (gravity, slow, dark, seal, blip).
- `pd_sound.h`, `pd_smoke.h`: a sound and smoke at a point on every PC.
- `pd_drone.h`: the drone (a flying Laptop sentry) moves.
- `mechanics-probes.patch`: the diff of `src/main.cpp` (the probe ticks, the `pd_temp_*`
  cvars, PdChainHit, PdHomingSteer, PdRadarDecoys, PdSharedBitTick, the drone),
  `src/perfect_dark_hooks.cpp`, `src/perfect_dark_app.h` (Invert look sign, Blind flash),
  `src/pd_custom_weapons.h` (the shared function bit) and `perfect_dark_config.toml`
  against `dev` at the branch start (bed1eaf).

## Hooks (perfect_dark_config.toml)

| Address | Name | Registers | For |
|---|---|---|---|
| 0x822B04C8 | PdHookNetMsgWrite | r3, r4 (return_on_true) | Lift call write: our bytes |
| 0x822B0418 | PdHookNetMsgRead | r3, r4 (return_on_true) | Lift call read, always replaced |
| 0x822B0368 | PdHookNetMsgHandle | r3 (return_on_true) | Lift call handle: ours to the inbox |
| 0x820F4190 | PdHookStatusJam | r3 | the trigger of a jammed player |
| 0x821F6314 | PdHookRadarDecoys | r3 | decoy radar dots after the own dot |
| 0x82207B08 | PdHookDroneFiring | r31 | a drone sentry's own bullets off |
