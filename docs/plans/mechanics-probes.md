# Mechanics probes (branch `mechanics-probes`, 2026-12-20)

Bottom-up weapon design: instead of planning a weapon, build and prove the mechanics a
weapon could be made of. Each step ends with a tested building block (a header with a
small API) plus its findings in `docs/research/mechanics-probes.md`. The weapons
themselves are designed later, together.

The static research behind steps 1-4 is in `docs/research/mechanics-probes.md`.

**Status (2026-12-20): parked.** All probes passed and the hands-on tour was OKed. The
code is not in `dev`: the headers, the main.cpp probes, the hooks and the scenarios are in
`tools/debug-bank/mechanics-probes/` and `tools/debug-bank/mechanics-probes-scenarios/`
(or at 129e86c on this branch), to be brought back when a weapon uses them. Paths like
`src/pd_status.h` below refer to that code.

## Rules for this branch

- Claude builds, runs the copies and scripted scenarios itself, and commits each step
  once its scripted test passes. Hands-on tests (anything that needs eyes or feel) are
  collected at the end.
- Online first. Simulants are covered where they are cheap.
- Probe code is tagged `TEMP_<TOPIC>` (cvars `pd_temp_*`) and moves to the debug bank
  in the cleanup.

## Steps

| # | Mechanic | Building block | Test |
|---|---|---|---|
| 1 | Custom network message (probe 1) | `src/pd_net_msg.h`: `Send(channel, bytes)`, inbox drained on the game thread | `netmsg-probe` (3 copies): every PC's packets reach both others once, 8/48/200 bytes |
| 2 | One shared function bit (probe 5) | `pd_custom_weapons.h`: weapons on the shared bit keep their choice in a native table, swapped at equip | `sharedbit-probe` (2 copies): two weapons on the shared bit keep separate functions through switches; the other PC sees the held one's |
| 3 | Launching another player (probe 2) | `src/pd_motion.h`: launch / push with a vertical part, applied on the victim's own PC (message from step 1) | `launch-probe` (2 copies): the host launches the client; the client's feet rise and land |
| 4 | Zones (probe 3) | `src/pd_zones.h`: zones sent with step 1, each PC applies them to its own player (the host to simulants); N-Bomb online damage checked | `zone-probe`, `nbomb-probe` (2-3 copies) |
| 5 | Control of the victim (14), health links (15) | `src/pd_status.h`: status effects on a player (invert, jam, blind, shield), sent with step 1 to the target's PC | `status-probe` (2 copies) |
| 6 | Player size (9) | `pd_status.h` kSize: every PC scales the player's model, its own PC the eye height | `size-probe`, `size-hit` (2 copies) |
| 7 | Light (10) | `pd_zones.h` kDark: every PC switches off the lights of the rooms a dark zone touches, and back on when it ends | `dark-probe` (2 copies) |
| 8 | Chain hits (8) | `pd_status.h` kDamage (damage credited to an owner) + main.cpp `PdChainHit` | `chain-probe` (2 copies) |
| 9 | Sounds at a point (12) | `src/pd_sound.h`: every PC plays {sound, point} with ps_create | `sound-probe` (2 copies) |
| 10 | Smoke (11) | `src/pd_smoke.h`: every PC makes {type, point} with smoke_create_simple | `smoke-probe` (2 copies) |
| 11 | Doors (17) | `pd_zones.h` kSeal: every PC locks the doors in a seal zone (a key no one holds) until it ends | `seal-probe` (2 copies) |
| 12 | Decoy radar blips (13) | `pd_zones.h` kBlip: every PC's radar draws a dot at a blip zone (hook after the radar's own dot) | `blip-probe` (2 copies) |
| 13 | Homing (7) | main.cpp `PdHomingSteer`: every PC turns its own copy of a bolt's velocity (obj+0x48 -> +4) toward the same target | `homing-probe` (2 copies) |
| 13b | The game's homing rocket online (7) | main.cpp `PdRocketProbeTick` (TEMP_ROCKET): logs every flying rocket and its target (+0xE8) on each PC | `rocket-probe` (2 copies): the locked rocket curves the same on both PCs; only the shooter's holds the target |
| 13c | Drone (user's weapon idea) | `src/pd_drone.h` + main.cpp `PdDroneProbeTick` (TEMP_DRONE): a thrown Laptop sentry flown by its owner's PC (moves on channel 7), its own lock with a range, its bullets off (hook 0x82207B08) | `drone-probe`, `drone-hit` (2 copies): flies and patrols on both PCs, locks/chases/loses; hits on the floor only |
| 14+ | The other research items: objects created in a match (4), decoy bodies (13), echoes (16), throwable camera (18). Pull/tether (6) is covered by step 3 (a launch toward a point) | one probe each; a building block where it works | per item |

## Debug hooks and switches planned

- `TEMP_NETMSG`: `pd_temp_netmsg_send` (send one packet of N bytes), `pd_temp_netmsg_id`.
- `TEMP_SHAREDBIT`: a switch putting two existing custom weapons on the shared bit.
- `TEMP_LAUNCH`: a switch that launches a named player (through the message).
- `TEMP_ZONE` / `TEMP_NBOMB`: place a zone (types 1-6) / log N-Bomb damage per PC.
- `TEMP_STATUS`: `pd_temp_status` puts a status effect (types 1-6) on a named player.
- `TEMP_DRONE`: `pd_temp_drone` ("mode,speed,radius,lock": 1 zip, 2 chase + patrol, 3 hold, 4 hover), `pd_temp_drone_aim` (look at the sentry), `pd_temp_drone_aim_dy`, `pd_temp_drone_hp` (maxdamage on this PC), `pd_temp_drone_bullets`, `pd_temp_drone_upright`; hook `PdHookDroneFiring` 0x82207B08.
- `TEMP_ROCKET`: `pd_temp_rockets` logs every flying rocket (0x53/0x54), its velocity and homing target.
- `TEMP_HOMING`: `pd_temp_homing` ("target,turn,speed") steers every flying crossbow bolt on this PC and logs it.
- `TEMP_SEAL`: `pd_temp_doors` logs every door and the bytes of each door that change.
- `TEMP_SMOKE`: `pd_temp_smoke` makes smoke in front of a named player on every PC (the first logs the types' table).
- `TEMP_SOUND`: `pd_temp_sound` plays a sound at a named player on every PC.
- `TEMP_CHAIN`: `pd_temp_chain` runs a chain hit from a named player; every player's kills are logged.

## Hands-on at the end

Feel of a launch and of low gravity, zone visuals, the blind overlay, sizes, homing bolts (speed, turn), smoke screens (types 5/6/10), how sounds at a point carry (distance, direction, walls), how dark a
blackout should be (it is near pure black now), and whatever the later steps add.
