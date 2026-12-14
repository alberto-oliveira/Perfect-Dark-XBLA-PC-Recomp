# Character customization mod: plan

## Context

On 2026-12-08 you asked for research only into a "character and simulant customization" mod
(`docs/research/character-customization.md`, untracked in the main clone; memory note
`character-customization-research`). It covers four things:

1. Mix any head with any body, as the N64 allowed. The XBLA added a "character group" check that hides heads from another group.
2. Better simulant customization: a name, a random look, and saved simulants.
3. A photo of you or a friend as a character's face (the N64's cut "Perfect Head" idea).
4. Per-simulant behaviour toggles, with a randomize option.

Your choices (2026-12-10):
- **All four parts on one branch**, one PR at the end.
- **Extras**: per-simulant tuning sliders, favourite weapon, squads.
- **Vanilla personalities split into mixable traits**.
- **Click tool** for the photo faces.

The focus is netplay. The host runs every simulant's brain, so behaviour, traits and tuning need no syncing. Names do: every PC rebuilds them. Head and body numbers already sync.

## Testing rules for this mod (user, 2026-12-10)

- Claude builds and runs the test copies and scripted scenarios without asking. It closes them with `Stop-Process -Name perfect_dark -Force`, and checks that no `perfect_dark` process is running first, because the `pd-wt` worktree shares the addresses.
- Claude commits each step once its scripted test passes, without waiting for you between steps.
- Your hands-on tests come at the end, before cleanup and the PR, with a `charcust-handson` scenario.
- Step 0 copies these rules into a new CLAUDE.md section.
- Main clone `F:\Workspace\git\pd`, branch **`character-custom`** from `origin/dev`.
- Test clients are `F:\Workspace\pd-clients\pd-client` and `pd-client-2`.

## Design

### Files

| File | What |
|---|---|
| `src/pd_characters.h` (new) | Head/body mixing switch, the random look picker (unlocked bodies, heads not already in use; same idea as the N64 `mp_find_unused_head_and_body`), and the addresses from the research table. |
| `src/pd_sim_profiles.h` (new) | `Profile` per simulant config slot (0-7, slot = (config − 0x826414F8) / 116): name, behaviour bit mask, traits, tuning %, favourite weapon. Also the name blob encode/decode and the roster file (read/write, squads). |
| `src/pd_sims.h` | Behaviour checks read `Allowed(n, Behaviour)` = global `g_rules.x` **and** the simulant's bit. Trait values, tuning factors and the favourite weapon are looked up per simulant. |
| `src/main.cpp` | New settings; the `PdSims*` bodies use the per-simulant lookups; the favourite-weapon bonus goes in `PdSimsScoreWeapon` (~3707). |
| `src/perfect_dark_hooks.cpp` + `perfect_dark_config.toml` | New hooks: group check, name regeneration, trait sites, tuning sites. |
| `src/perfect_dark_app.h` | Menu patches (new rows and dialogs), the name-entry kind for simulants, the host blob tick. |
| `src/pd_perfect_heads.h` (new, if step 8a says go) | Revives the N64 Perfect Head slots (`g_PheadModeldefs` 0x82641908) with photo faces read from `faces.toml`. |
| `tools/faces/make_face.py` + `README.md` (new) | Photo → face texture tool (plus the mesh copy for the Perfect Head route). |
| `tools/test-scripts/<new scenarios>`, `packaging/README.txt`, `packaging/modpack.txt` | Tests, player docs, shipping face files. |

### Settings (`REXCVAR_DEFINE_*` in main.cpp; commented block via `pd_weapon_settings.h` `Sections()`)

- `pd_mix_heads` (bool, default true): any head on any body.
- `pd_sims_random_look` (bool, default false): new simulants get a random look.
- `pd_sims_random_behaviours` (bool, default false): new simulants get random behaviour switches and traits.
- `pd_sims_roster` (string, default `simulants.toml`): the roster file beside the exe.

### 1. Head/body mixing

- **The hook:** one `return_on_true` hook at the start of `sub_821D6CC0(mphead, mpbody)`. It returns 1 while `pd_mix_heads` is on, so the player and simulant head carousels offer every head, and a simulant's head is no longer reset when its body changes.
- **Player body change:** the player body carousel still resets the head (`sub_821DB218`), as on the N64: pick the body first, then the head. The README says so.
- **Online:** head (+15) and body (+16) already travel as separate fields (`sub_821D28A0`, `sub_8228DF58`), so there is no network code.

### 2. Names, random look, roster, squads

- **Names:**
  - `Profile.name` (up to 14 characters).
  - A void hook at the end of `sub_821CEEF0` (mp_generate_bot_names) writes the custom names over the generated ones (config +0, ending in `"\n"`). It runs on every PC.
  - The host sends the 8 names in a new host blob key **"SIMN"**: version byte, slot mask, then the names one after another, at most ~130 bytes (limit 192). This follows the handicap pattern (`perfect_dark_app.h` ~5595): the host re-sends only when the bytes change, and a joined PC decodes only when `seq` changes.
- **Edit Simulant rows** (a new items list copied from the vanilla one, with the vanilla rows checked first, like the other patches):
  - **Name...**: a dropdown row whose op 6 calls `RequestNameEntry` with a new kind 2 (the ImGui `PdNameEntryDialog`, ~403). `OnNameEntryClosed` stores the name in the slot's profile.
  - **Randomize Look**: a selectable that writes +15/+16.
  - **Behaviours...**: opens the dialog in part 3.
  - **Save to Roster**.
- **Simulants dialog (0x825DE27C) rows:**
  - **Add Saved Simulant...**: a dropdown listing the roster.
  - **Add Squad...**: a dropdown listing the squads.
  - **Save Squad**: saves the current simulants as a squad, named through the name entry.
  - To add a simulant from code, call the game's own add-simulant function. Step 0 finds it from the Add Simulant dialog handler.
- **Roster file `simulants.toml`** beside the exe:
  - `[[simulant]]` entries: name, head, body, difficulty, personality, switches, traits, tuning, favourite weapon.
  - `[[squad]]` entries: a name plus a list of simulant names.
  - Read with the TOML library the SDK already uses (step 0 checks which). Written with the `.tmp` + `MoveFileExW` pattern (`pd_native_shaders.cpp:81`). Host only.

### 3. Per-simulant behaviours, traits, tuning, favourite weapon

- **Behaviours... dialog.** It is built like the handicap dialog (`BuildNetHandicapDialog` ~7815): spinner rows (type 0x0C) with `PdTwoStateHandler` for Off/On, and value spinners modelled on the Aim Sensitivity row. Its rows:
  - **Switches** (Off/On): Retaliate, Sidestep, Retreat, Lose Track, Weapons by Range. A behaviour runs only when its global `pd_sims_*` setting is also on.
  - **Traits** (spinners):
    - Targeting: Normal / Peace / Prey / Judge / Feud / Venge
    - Speed: Normal / Speed / Turtle
    - Weapons: Normal / Rocket / Fist / Shield
    - Nerve: Normal / Kaze / Coward
  - **Tuning** (spinners, 50-200 % in steps of 10): Aim error, Reaction time, Run speed.
  - **Favourite weapon** (dropdown of the MP weapons, custom ones included).
  - **Randomize**: each switch is on at 50 %, each trait is random.
- **Traits, how:**
  - Each vanilla personality starts as its traits (PreySim → Targeting Prey, everything else Normal). Picking a personality in the vanilla menu resets the traits to match.
  - The game reads the personality (config +111) about 30 times in the simulant code (`lbz rX,111(rY)` in `tools/re/out/asm.txt`, mostly between lines 650k and 673k). The N64 has only ~18 `BOTTYPE_*` checks, in `bot.c`, `botinv.c`, `botcmd.c` and `chraction.c`.
  - Step 6 matches every XBLA site to its N64 check and gives it a category: targeting, speed, weapons or nerve.
  - At each site, a hook placed just **after** the `lbz` swaps the loaded register with that simulant's trait value for that category (the "swap" pattern from the crossbow mod; it is safe because the value is only compared to constants). There is one hook function per category, placed at several addresses.
  - Sites outside the simulant brain (menus, name generation, `mplayer.c` setup) are left alone.
- **Tuning:**
  - Reaction time scales the shoot delay read from `g_BotDifficulties` (0x825C07B8).
  - Aim error scales the "zero speed" read from the same table.
  - Run speed scales the result of `bot_calculate_max_speed` (sub_820C3A08).
  - The exact read sites are found in step 7 with `fnaddr.py`.
- **Favourite weapon:** a factor (×1.5) on that weapon's score in `PdSimsScoreWeapon`, which is already hooked. It applies even when "weapons by range" is off.

### 4. Photo faces: revive the scrapped "Perfect Head" path (fallback: texture override)

**What survives of Perfect Head** (checked 2026-12-10, static):

- **N64 final.** Head numbers past the vanilla heads (`mpheadnum >= mp_get_num_heads2()`) are "perfect heads":
  - `player_choose_body_and_head` sets `isperfecthead`;
  - spawn takes the head modeldef from `mp_get_phead_modeldef(i)` = `g_PheadModeldefs[i]`;
  - the menu preview (menu.c ~1782, setup.c ~1911) draws a "Beau" template head with the photo textures.
  - Nothing ever fills `g_PheadModeldefs`, because the Game Boy Camera feature was cut.
- **XBLA image:**
  - The camera code's strings are still there (`.\camera\camdraw.cpp`, "Cam_Make2", "BONDVIEW : Calling GBCHeadGet -> slotno=%d").
  - `g_PheadModeldefs` = **0x82641908** (18 slots), reset by **sub_821D0AE8**, read by **sub_821D0B10**.
  - Player spawn still takes that branch at **0x820F6B30**: it prints GBCHeadGet, calls sub_821D0B10, and uses the result as the head.
  - The research doc also found the perfect-head branch in the head carousel (sub_821D6D38).

**Design (if step 8a says go):** each photo face becomes an **extra head** after the vanilla ones (as the N64 meant), instead of replacing a generic head.

- **Assets** (made by the tool, per face):
  - a copy of a donor head's XBLA mesh file under a new mesh number, whose material points at a new texture number;
  - the face texture in that number (`texpack.py --slot <donor>`).
  - Both go in the override folder, so the vanilla heads stay intact. The gun-model work already added meshes this way (Test Gun 0x50, Carom).
- **`faces.toml`** beside the exe: an ordered list of `{name, donor head, mesh, texture}`. The order is the perfect-head index, so every PC needs the same file (friends ZIP).
- **`src/pd_perfect_heads.h` (new):**
  - After `sub_821D0AE8` resets the slots (a hook at its end), load each face's donor head modeldef with the game's own loader (the one spawn uses, sub_82196a58).
  - Point its display-list nodes' XBLA mesh link (node +2) at the face's mesh.
  - Store it in `g_PheadModeldefs[i]`.
- **Menus:** the head carousel count goes up by the number of faces (hook the head count used as `mp_get_num_heads2`). The label row shows the face's name. The menu preview's perfect-head branch draws the cloned modeldef instead of a Beau head with camera textures.
- **Simulants:** step 8a checks whether simulant spawn has the same branch. If not, a hook in simulant spawn sends head numbers past the vanilla heads through `sub_821D0B10`.
- **Online:**
  - The head number is a byte in the replicated field (+2840) and the simulant setup, so `numheads + i` travels as is.
  - A PC that lacks face i falls back to the donor head (the hook returns the donor modeldef), so it never gets a NULL head.

**Fallback (if 8a says no-go):** replace the face texture of one of the ~50 generic heads (random lists 0x825DD068 / 0x825DD118) through `pd_file_override`. That needs no engine code. Sample: head file 0x7C5 → mesh 0x988 → texture **0x138F**.

**Tool, both routes** (`tools/faces/make_face.py`):
- **Tool steps:**
  1. `donor <tex>`: export the donor texture with `textures.py` and click 5 points (eye centres, nose tip, mouth corners). They are saved in `tools/faces/donors.json`.
  2. `make <photo> <donor>`:
     - A tkinter window to click the same 5 points on the photo.
     - A similarity fit plus a piecewise-affine warp onto the donor layout.
     - The skin colour matched to the donor.
     - A soft feathered mask blending the photo into the donor's hair and ears.
     - The image flipped vertically, as the game stores it.
  3. `texpack.py` (DXT1 + mips) writes `override\tex_XXXX.bin`, and `--install` copies it.
  4. Perfect Head route only: it also writes the mesh copy (new mesh number, texture id rewritten, using the gun-model tools' mesh reader/writer) and adds the face to `faces.toml`.
- **Sharing:** `faces.json` (gitignored, private) maps each slot to a person. Photos and face `.bin` files stay out of git (`.gitignore`). `modpack.txt` gets a `face` line type, so they ship only in the private friends ZIP.

## Debug code (`TEMP_CHARCUST`, moved to `tools/debug-bank/character-custom.cpp` at cleanup)

- **F3 addition:** logs each player and simulant config (name, +15, +16, +111, +112) and each simulant's profile (switches, traits, tuning, favourite weapon).
- **`TEMP_PHEAD` probe (step 8a):** fills `g_PheadModeldefs[0]` and logs each call to sub_821D0B10 (slot, the modeldef it returns, who spawns with it).
- **Trait-site logger:** the first time each hooked site runs for a simulant, it logs the site address, category, vanilla value and swapped value. This confirms that each site matches its category.
- **Test-pipe commands that stay:**
  - `simdump` logs the same as the F3 addition, so scripts can check both PCs.
  - `simname <slot> <text>`, `simprofile <slot> <key> <value>`, `roster save|add <name>` stand in for the ImGui name entry and keep scenarios short.

## Steps (each is committed once its scripted test passes)

**0. Setup and checks.**
- Create the branch, commit the research doc and this plan as `docs/plans/character-custom.md`, add the CLAUDE.md section and the memory file.
- With `-TestPipe` plus F3, check:
  - the Player Setup > Character and Edit Simulant > Character dialogs (0x825DDDF0 / 0x825DE1CC) and that their head carousel shows;
  - the Edit Simulant item list;
  - how the game knows which simulant slot is being edited;
  - the Add Simulant function;
  - the TOML library in the SDK.
- Add `simdump`.

**1. Mixing.**
- Hook `sub_821D6CC0` and add `pd_mix_heads`.
- Scenario **`chars-mix`** (2 copies):
  - The client picks a Maian head on a human body through the menus.
  - The host adds a simulant with a male head on Joanna's body.
  - `simdump` at match start on both PCs: the values match.
  - Screenshots of the menu preview and in the match.

**2. Names.** The name hook plus the "SIMN" blob plus the Name... row (ImGui kind 2) plus `simname`. Scenario **`sims-names`** (2 copies): the host names two simulants. On the client, `simdump` after the setup arrives and again at match start shows the names. Changing a simulant's difficulty (which regenerates names) keeps them.

**3. Random look.** The Randomize Look row and `pd_sims_random_look`. Added to `sims-names`: the looks differ from each other and are the same on both PCs.

**4. Behaviour switches.** The per-slot bit mask, the Behaviours... dialog (switch rows and Randomize), and the `Allowed()` lookups in main.cpp. Scenario **`sims-switches`** (host + 1 client, 2 simulants): one with Retaliate off, one on, both with `pd_sims_log`. The `[sims]` log shows only the one with it on retaliating.

**5. Favourite weapon and tuning.**
- The favourite-weapon row and its scoring bonus.
- The tuning rows and hooks; their sites are found here.
- Scenario **`sims-tuning`**:
  - The weapon score log shows the favourite weapon's ×1.5.
  - The `TEMP` log shows the scaled shoot delay, zero speed and run speed.

**6. Traits.**
- The audit of every +111 read (asm vs N64 source), written into the research doc's address table.
- The category hooks and the trait rows.
- Scenario **`sims-traits`**: one simulant with Targeting Judge + Speed Turtle + Weapons Fist. The trait-site logger shows the swapped values at the expected sites, it stays unarmed, and its run speed is 3.5.

**7. Roster and squads.**
- `simulants.toml` read/write; the Save to Roster, Add Saved Simulant..., Add Squad... and Save Squad rows; `pd_sims_roster`; `roster` commands.
- Scenario **`sims-roster`**:
  - Save a custom simulant.
  - Remove it.
  - Add it back from the roster.
  - `simdump` matches the original.
  - Save and add a squad of 3.
  - Names show on the client.

**8a. Perfect Head check (go/no-go, `TEMP_PHEAD` probe).**
- A probe fills `g_PheadModeldefs[0]` with a plain copy of a generic head's modeldef (no new mesh yet).
- A `poke` sets the host's head to `numheads + 0`.
- Scenario **`phead-probe`** (2 copies). It checks:
  1. the host spawns with that head (screenshot, `[test]` log of sub_821D0B10's result);
  2. the client sees it;
  3. the same for a simulant;
  4. what the head carousel and the menu preview do with that number;
  5. that head shots still work.
- Then a second probe: the modeldef's mesh link points at a copied mesh with a `--checker` texture, to confirm that a new mesh number renders.
- **Go** = 1-3 and 5 work, plus the copied mesh renders (the menu can be fixed with hooks). **No-go** = use the fallback route in 8b.

**8b. Photo faces.**
- Go:
  - `pd_perfect_heads.h`, the reset hook, the carousel count, name and preview hooks, and the simulant spawn hook if 8a needs it;
  - `faces.toml` and the tool's mesh step.
- No-go: the texture override of a generic head.
- Both routes:
  - `make_face.py`, `donors.json` for the first donors, and the `face` line type in `modpack.txt` / `Make-Release.ps1`.
  - Check: a test photo (any face picture you give me, or a stand-in) on a donor.
  - Scenario **`face-check`**: the host picks the face for itself and a simulant; screenshots in the menu and in the match, from both PCs.

**9. Docs.** `packaging/README.txt` (mixing, simulant editing, roster, faces), `tools/faces/README.md`, `tools/test-scripts/README.md` (new commands), the scenario **`charcust-handson`** (2 copies, simulants with different profiles, up to the match start).

**10. Hands-on (you).** The command plus the checklist below.

**11. Cleanup and PR.** `TEMP_CHARCUST` code goes to the debug bank. Then:
`gh pr create --repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --base dev`.

Each step's test command is:
`"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -MuteAll -Scenario <name>`.
Steps with hook changes add `-Codegen` if the script doesn't detect the toml change itself.

## Risks

| Risk | Fallback |
|---|---|
| A mixed head looks bad (neck seam, skin tone, a body with its own head) | Keep the setting; the README lists the bad pairs; optionally hide those bodies' heads. |
| Head shots on a mixed head break | Check it in step 1 (Laptop Gun at the head); if broken, only offer heads of the same skeleton class. |
| A trait site also feeds non-simulant code | The swap applies only when the config belongs to a simulant slot; otherwise the value passes through. |
| No reachable Add Simulant function | Write the config fields directly and set the slot's "in use" bit (as the N64 `mp_add_bot` does). |
| Perfect Head path broken or stubbed in a way hooks can't fix (8a) | The texture override of a generic head (no engine code). |
| A copied head mesh under a new number doesn't render | Keep the perfect-head slots, but point them at the donor mesh with the donor texture overridden, so each face still uses up one generic head. |
| Photo warp looks off on the 3D head | Pick a donor head closer in shape, add more landmark points (jaw, brows), and tweak the blend mask. |

## Verification

- **Scripted (Claude, each step):** the scenarios above, on host + 1 client. A step passes when:
  - `[test] done` shows in both logs;
  - the `simdump` values are equal on both PCs;
  - the expected `[sims]`/TEMP log lines appear;
  - screenshots are taken and checked;
  - there is no crash.
- **Hands-on (you, at the end):** `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -MuteAll -Scenario charcust-handson` (2 copies; 3 to see names from a second client). Check:
  - mixed heads on your player and on simulants: menu preview, in the match, and seen from the other PC;
  - head shots on mixed heads;
  - simulant names, randomize, roster save/add, squads;
  - how the behaviour switches, traits and tuning feel;
  - photo faces up close and at a distance, in the menu and in the match.
