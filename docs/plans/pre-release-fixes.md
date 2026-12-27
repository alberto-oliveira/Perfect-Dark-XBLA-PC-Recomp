# Pre-release fixes (before friends release mods.5)

Branch `pre-release-fixes` from `dev`, worked on in the worktree `F:\Workspace\git\pd-wt`
(host `out\build\win-amd64-release`, clients `F:\Workspace\pd-clients\pd-wt-client` and
`pd-wt-client-2`). Claude builds, tests with scripted scenarios, and commits each step once
its test passes; the user reviews at the end, then cleanup, PR to `dev`, and after the merge
the friends release (branch `friends-release-5` is rebased on it).

## 1. Mod settings in their own file, replaced by every release

**Why.** Setup writes `perfect_dark.toml` only when it is missing, so a release can never
change a mod setting a friend already has (mods.5 needed a one-time migration for the
Detonator Crossbow's explosion). The user wants to rebalance between releases; the friends'
own changes to mod settings may be lost (they are mostly looks).

**Which settings.** Exactly the list of `pd_weapon_settings.h` `Sections()`: everything the
F8 panel shows (the custom weapons, the simulants' behaviours, the ragdolls, the characters
block). The PC's own settings (keys, mouse and aim sensitivity, graphics and lighting,
handicaps, the weapon slots, the atmosphere choices, `pd_file_override`, the give-up and
panel keys) stay in `perfect_dark.toml`.

**Design.**
- The file is `mod_settings.toml`, **beside the game's exe**: `resources\runtime` in a
  release (a folder every ZIP replaces), the build folder in a dev build.
- A release ships `packaging\mod_settings.toml` (the values that differ from the code's
  defaults, today the Carom's 15 bounces and kill bounce) into `resources\runtime`; the
  ZIP overwrites the friend's copy, and that is the rebalancing.
- At start-up, once the SDK has read `perfect_dark.toml`:
  - `mod_settings.toml` exists: every listed setting goes back to its code default, then
    the file's values are applied. The file is the whole truth: a mod value left in
    `perfect_dark.toml` from an older release is ignored.
  - it doesn't (a dev build or a test client from before this change): the values come
    from `perfect_dark.toml` as now, so nothing is lost.
- Every save (`SavePcSettings`, the F8 panel's close) writes the commented block (as the
  `perfect_dark.toml` block today) to `mod_settings.toml`, and takes the listed settings
  and the old block out of `perfect_dark.toml`.
- `packaging\perfect_dark.toml` loses its mod tuning lines (they move to the new file).
- The launcher's MODS page loses the "host weapon tuning" pill (Yours / Defaults / Custom):
  it wrote those keys into `perfect_dark.toml`, and the release now owns them.
- `Make-Release.ps1` stages the file (and checks it parses: key = value lines only);
  README and the runbook say what it is.

**Debug.** `[settings]` log lines: which file the mod settings came from, how many values,
and every write. No TEMP code expected.

**Test (scripted, 2 copies, scenario `mod-settings`).**
- T1 migration: the host has mod values in `perfect_dark.toml` and no `mod_settings.toml`.
  After the start, `mod_settings.toml` holds them; `perfect_dark.toml` has none of the keys.
- T2 the file wins: `mod_settings.toml` with `pd_rico_bounces = 7`, `perfect_dark.toml`
  with a stray `pd_rico_bounces = 15` and `pd_xbow_power = 50` (not in the file) -> the host
  logs 7 bounces and power 100 (default).
- T3 the F8 panel saves to `mod_settings.toml` (modmenu change + close), not to
  `perfect_dark.toml`.
- T4 the release: `Make-Release.ps1` puts `mod_settings.toml` in `resources\runtime`, the
  audit passes, the launcher builds.

## 2. The Phantom's ghost view decided by the host

**Why.** X-ray, the Slayer picture and no view play very differently, so it is a rule.

**Design.** `pd_phantom_ghost_view` becomes a `[host]` setting (default `xray`): it joins
`pd::phantom::Rules`, the `PHNT` blob goes to version 4 (17 values), and `g_ghost_view`
follows the rules (the host's online). The X-ray range stays each PC's own.

**Test (scripted, 2 copies, `phantom-rules`).** The host sets `slayer`, the client's own
setting is `xray` -> the client logs the host's rules with `view slayer`; back to `xray`
on the host reaches the client.

## 3. The Detonator Crossbow's own blast (blast radius, damage radius, damage)

**Feasibility (done from the N64 source, `explosions.c`).** An explosion's strength is its
row in `g_ExplosionTypes` (0x825CBC70, 44 B a row): `blastradius` (+0x14) is the damage
sphere's radius at the start, growing to `damageradius` (+0x18) over the explosion's
`duration` (+0x1C); `damage` (+0x28) scales the hit (with distance falloff). The Phantom
already rewrites row 2 at install, so writing a row works. Rewriting row 21 (medium) or 13
(large) would change SuperDragon grenades and rockets too, so the bolts get **their own
row: 20**, a big blast no code in the N64 source makes (rows 10, 15, 19 and 20 have no
name and no user). Each PC makes the row the same way from the host's rules, so a bolt's
explosion (made on the owner's PC, sent to the others by type) looks and hurts the same.

**Design.**
- `pd_xbow_explosion` (small / medium / large / 1-25) now picks the blast's **look**: its
  row is copied into row 20 (flames, smoke, sound, duration).
- New `[host]` settings write the strength over it: `pd_xbow_blast_radius` (120),
  `pd_xbow_damage_radius` (230), `pd_xbow_damage` (1.5); 0 = the look's own value. F8 rows.
- The bolts explode as type 20 (`pd::crossbow::g_explosion` -> 20, the row rewritten when
  the rules change); the `XBOW` blob goes to version 3 with the three values.

**Debug (TEMP_XBOWCAL).** A log in explosion_create_complex (0x8214A0A0, the Drone's hook
point) of every explosion's type and its row's three values on every PC, to confirm that
nothing else makes type 20 and that the client's row matches the host's.

**Test (scripted, 2 copies, `xbow-blast`).** The client stands 100, 200 and 300 units from
a bolt the host lodges in the floor; the host detonates; the client's health is logged
before and after (`peek`). Defaults: hurt at 100 and 200, not at 300 (beyond 230). Then
`pd_xbow_damage_radius 400` hurts at 300, `pd_xbow_damage 3` hurts about twice as much.
The TEMP log shows type 20 with the host's values on both PCs.

**Result (2026-12-22): passed.** The distances became 300, 200, 140 (nearest last, as it may
kill): a player within about 100 units of a lodged bolt picks it up as ammo, on the owner's
PC, so the host steps away at once after firing and the client starts parked away. Damage
is read from bondhealth (player+228; chr damage stays 0 for players). The hit follows the
N64 formula: on the first frame, per axis `1 - |d| / damageradius`, the smallest squared,
times `damage * 8` (1 = 0.125 health); then a small extra each frame while the blast lasts
(the radius grows from `blastradius` to `damageradius`). Measured (the bolt 150 below the
client's centre): defaults none at 300, +0.027 at 200, +0.176 at 140 (about 0.33 in all);
radius 400 + damage 3: +0.195 at 300, a kill at 200. For comparison, the vanilla medium
(140/270/3.5) kills at 140. The host's own explosion goes through explosion_create, not
the complex one, so only the other PCs log it in the hook (the owner logs prop_explode).
Mod settings given on the command line (`-ExtraArgs`) now win over `mod_settings.toml` for
that run.

## After the user's review

**Shipped values (2026-12-23, the user's hands-on):** the release's `mod_settings.toml` sets
the crossbow's damage radius 220 and damage 0.3: a bolt lodged in a player must not kill at
once, and bolts hit players easily, so the blast is weaker than a normal explosion. The
built-in defaults stay 120 / 230 / 1.5. (Since 2026-12-27 they are 120 / 220 / 0.3 too.)

**Cleanup done 2026-12-23:** TEMP_XBOWCAL in `tools/debug-bank/pre-release-fixes.cpp`, the
`xbow-blast` scenario in `tools/debug-bank/pre-release-fixes-scenarios/`; PR to `dev`.

Cleanup (TEMP_XBOWCAL to `tools/debug-bank/pre-release-fixes.cpp`), PR to `dev`. Then the
friends release: rebase `friends-release-5` on `dev`, drop its settings-revision-2
migration (the shipped `mod_settings.toml` replaces it), rebuild the ZIP, update the
Portuguese page (Phantom view is the host's; the crossbow's blast settings).
