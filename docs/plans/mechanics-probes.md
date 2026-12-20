# Mechanics probes (branch `mechanics-probes`, 2026-12-20)

Bottom-up weapon design: instead of planning a weapon, build and prove the mechanics a
weapon could be made of. Each step ends with a tested building block (a header with a
small API) plus its findings in `docs/research/mechanics-probes.md`. The weapons
themselves are designed later, together.

The static research behind steps 1-4 is in `docs/research/mechanics-probes.md`.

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
| 5+ | The other research items, cheapest first: pull/tether (6), control of the victim (14), player size (9), chain hits (8), health links (15), objects created in a match (4), light (10), smoke (11), sounds (12), decoys (13), homing (7), echoes (16), doors (17), throwable camera (18) | one probe each; a building block where it works | per item |

## Debug hooks and switches planned

- `TEMP_NETMSG`: `pd_temp_netmsg_send` (send one packet of N bytes), `pd_temp_netmsg_id`.
- `TEMP_SHAREDBIT`: a switch putting two existing custom weapons on the shared bit.
- `TEMP_LAUNCH`: a switch that launches a named player (through the message).
- `TEMP_ZONE` / `TEMP_NBOMB`: place a zone / log N-Bomb damage per PC.

## Hands-on at the end

Feel of a launch and of low gravity, zone visuals, and whatever the later steps add.
