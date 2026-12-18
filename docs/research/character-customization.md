# Character and simulant customization: research

Can we bring back mixed heads and bodies, customize simulants (name, look, saved
simulants), put a photo of a real face on a character, and give each simulant its own
behaviour switches? This is a **static** pass (game image, generated code, the N64 decomp,
the game's data files), done on 2026-12-08. Nothing was tested in game yet: the
step 0 checks at the end come first when we build it.

Labels: **(verified)** = the code or data shows it plainly; **(guess)** = inferred, to be
checked in game.

## Summary

| Feature | Feasible? | Effort | Online |
|---|---|---|---|
| Mix heads and bodies (players and simulants) | Yes: the N64 head carousel is **still in the XBLA menus**; an XBLA-only "character group" check hides heads that don't match the body | small (one hook + a setting) | head and body are already sent as **two separate fields**: should just work |
| Simulant names | Yes | small-medium | each PC **regenerates** simulant names from type + difficulty, so custom names need the host blob |
| Randomize a simulant's look | Yes | small | head/body already synced |
| Saved simulants (a roster) | Yes, as our own file | medium (menus) | host-side only |
| Photo faces | Yes: XBLA heads are remastered meshes with **one 512x512 face texture** in a frontal layout, and texture override already works | medium (a Python tool) + no engine code | every PC needs the same override files (friends release ZIP) |
| Per-simulant behaviour switches + randomize | Yes, extends `pd_sims.h` | medium | host only: nothing to sync |

Suggested order: (1) head/body mixing, (2) simulant name + randomize, (3) per-simulant
behaviour switches, (4) the roster (it saves what 2 and 3 add), (5) photo faces (tool work,
can run in parallel at any time).

## 1. Mixed heads and bodies

### What the N64 did

`g_MpCharacterMenuDialog` ("Character") = a body-name label, a **head carousel** and a
**body carousel** (`setup.c` ~2350). Choosing a body resets the head to that body's
default head (`mp_get_mpheadnum_by_mpbodynum`) unless the head is a "perfect head".
Then any of the 75 heads could be picked for any body. Simulants have the same dialog
(`g_MpSimulantCharacterMenuDialog`, reached from Edit Simulant > Character).

### What the XBLA has (verified unless marked)

- **Tables:**
  - `g_MpHeads` **0x825DCC08**: 4-byte entries `{s16 head, u8 feature, pad}`, 73 entries + 1 hidden. Count = `sub_821CD950`/`sub_821CD970`: 73, or 74 when the byte at 0x82642070 is set (the 74th is head 0x97, an XBLA addition, unknown).
  - `g_MpBodies` **0x825DCE78**: 8-byte entries `{s16 body, s16 name text, s16 default head, u8 feature, pad}`, 61 + 1 hidden (body 0x98, head 0x97). Count = `sub_821CD9C0`.
  - Default head 1000 = random male (list 0x825DD068, 44 heads), 1001 = random female (0x825DD118, 5), 1002 = random from a 3-head list at 0x825DD12C (an XBLA addition; used by body 0x68).
  - `g_HeadsAndBodies` **0x825F53B0**, 20-byte entries (file at +2, hand file at +16).
- **Getters:** `mp_get_head_id` sub_821CD978, head feature sub_821CD990, `mp_get_body_id` sub_821CD9E0, `mp_get_mpbodynum_by_bodynum` sub_821CDA20, body name sub_821CDA78, body feature sub_821CDAA8, `mp_get_mpheadnum_by_mpbodynum` sub_821CDAD8.
- **Configs:** head = **+15**, body = **+16** in both the player configs (0x82641950, 216 B) and the simulant configs (0x826414F8, 116 B): same as N64 `mpchrconfig`.
- **The menus are all still there:**
  - Player Setup row `{04, opens dialog, text 0x501F "Character"}` at 0x825DEA08 -> dialog **0x825DDDF0** (title 0x508F, handler sub_821DB348) -> items 0x825DDDA0: label (sub_821D7118 = body name), **head carousel** (handler sub_821D7098), body carousel (sub_821DB218).
  - Edit Simulant row (text 0x5061) at 0x825DE210 -> dialog **0x825DE1CC** (title 0x5064, handler sub_821DB740) -> items 0x825DE190: **head carousel** (sub_821D7E78), body carousel (sub_821D7F60). Both carousels carry `LOCKABLEMINOR`.
  - Shared head carousel code: `mp_character_head_menu_handler` = **sub_821D6D38** (XBLA added a body argument in r8); shared body carousel code: sub_821D59D0.
- **What the XBLA changed:** a new check **sub_821D6CC0(mpheadnum, mpbodynum)** returns 1 when the head and the body belong to the same "character group". The group is a 4-bit field the XBLA put in each `g_HeadsAndBodies` entry (`(u16 at +0 >> 9) & 0xF`): 6 = Joanna, 3 = Elvis/Maians, 7 = Carrington, 5 = Mr Blonde, 8 = Trent, 4 = Cassandra, 1/2 = generic women, 0 = generic men. Its uses:
  - head carousel, op 21 (`IS_CAROUSEL_OPTION_HIDDEN` on N64) at 0x821D6F24: group mismatch -> 0; match -> "unlocked" (sub_822580B8 on 0x82652D08, then `challenge_is_feature_unlocked` sub_8219C168). The body carousel's op 21 has the same shape, so on XBLA op 21 seems to mean "available" (1 = shown) **(guess)**: a head of another group is not offered.
  - simulant body confirm (sub_821D7F60 at 0x821D7FC0): if the current head doesn't match the new body, the head is reset to the body's default.
  - The player body confirm (sub_821DB218 at 0x821DB288) resets the head like the N64 (unless the carousel's +4 flag is set).
- **Online (verified, code):** at match start `sub_821D28A0` fills each player config from the network player object: head from the replicated field at **+2840** (`stb r3,15(r31)` at 0x821D2A8C) and body from **+2744** (0x821D2AB8). A joining PC gets simulant heads and bodies the same way (`sub_8228DF58`, stores at 0x8228EE28 / 0x8228EE58). So a mixed character should show the same on every PC.

### How to do it

- One `return_on_true` hook at the start of sub_821D6CC0 that returns 1 while a new setting (e.g. `pd_mix_heads`, default on) is on. That alone should offer every head with every body, for players and simulants, and stop simulant heads from being reset.
- Optional: the body carousel resets the player's head; keep it (the N64 did it too: pick the body first, then the head) and say so in the README.
- Check, in game: the head carousel shows (step 0, F3 dump), how a mixed character looks (the XBLA remade the meshes: a neck seam or skin tone mismatch is possible, and some bodies may carry their own head), and that hit boxes / head shots work (the head is a separate model part).

## 2. Simulant names, random look, saved simulants

### Names (verified, code)

- Names are made by `mp_generate_bot_names` = **sub_821CEEF0** ("%s:%d\n" at 0x8200E920; the profile name, plus ":N" when several share a profile). `sub_821CE8E0` writes "Sim\n" first (guess: the N64 `mp_create_bot`/new-slot code).
- It is called from: the menus (sub_821D7AB0, sub_821D8050 = Difficulty, sub_821DA868), match start **sub_821D28A0**, load setup sub_821D03F8 / sub_821D14B8, and **a joined PC's setup receive sub_8228DF58** (at 0x8228EE80, right after storing each simulant's head and body).
- So a name typed on the host is overwritten on every PC each time names are regenerated. A custom name needs: a per-slot custom name table (host), sent to clients in a host blob key (8 slots x 15 bytes = 120 bytes, fits one 192-byte key), and a hook at the end of sub_821CEEF0 that writes the custom names over the generated ones, on every PC.
- Name entry: the N64 player name dialog uses a `MENUITEMTYPE_KEYBOARD` item (`g_MpPlayerNameMenuItems`); the XBLA has the same for the player name. A "Name..." row in Edit Simulant opening a keyboard dialog whose handler reads/writes the simulant's +0 (15 bytes, ends with "\n"). Find the XBLA player name dialog with the F3 dump and copy its item.

### Random look

- A "Randomize" row in Edit Simulant (and/or a setting "random look for new simulants"): pick an unlocked body, then a head (any head when mixing is on; else one of the body's group), write +15/+16. The game's own `mp_find_unused_head_and_body` avoids looks already in use (N64 `mplayer.c` ~2577); we can do the same in C++.
- Name generator for random names (a word list in the roster file).

### Saved simulants

- The game's **Save Settings** already stores simulants (N64 `mplayer.c` ~3880: type, difficulty, head, body, team), but **not names**, and nothing we add.
- Proposal: our own roster file beside the exe (e.g. `simulants.toml`): name, head, body, personality, difficulty, behaviour switches, team. Menus: "Save Simulant" in Edit Simulant, and "Add Saved Simulant..." next to "Add Simulant..." (a list dialog, built like the weapon slot dropdown in `perfect_dark_app.h`). Host-side only; the names go through the blob above.

## 3. Photo faces

### Findings (verified, data files)

- A head model (e.g. Joanna's head, file 0x19C) is an N64 modeldef whose display-list nodes (type 0x18) carry an **XBLA mesh link at node +2**, like the guns' GUNDL nodes: Joanna 0x19C -> mesh **0x967** (2 groups); a generic male head 0x7C5 -> mesh **0x988**; 0x1CD -> 0x960.
- The meshes are skinned (3 bones), 2900-3300 vertices, and each draws **one 512x512 DXT1 face texture**: Joanna 0x1324 (plus hair/eye sub-meshes), generic male 0x7C5 -> **0x138F**, plus a shared 128x64 texture 0x1306 (eyes/teeth, guess).
- The face texture is a **frontal, photo-based unwrap**: the face in the middle, ears at the sides, hair around (PNG upside down, as the game reads v upwards). That is close to what a front photo gives.
- `pd_file_override` already replaces a texture by number (`override\tex_XXXX.bin`, made by `tools/models/texpack.py`). So a photo face on an existing head needs **no engine code**.
- The N64 "Perfect Head" (Game Boy Camera) code is partly still there (`mp_get_num_heads2`, the perfect head branch in sub_821D6D38), but there is no camera and it would mean rebuilding the head-making code: the texture route is much simpler. Its design is still a good guide for the tool: the N64 decomp's `camdraw.c` (head editor, `editor_autocalibrate`, `editor_make_texture_type*`) turned the camera photo into head textures and put them on a few template heads, the "Beau" heads (HEAD_BEAU1-6), which you could pick and adjust. Our photo faces are the same idea, done offline, with generic heads as the templates.

### How to do it

- Use the ~50 generic heads (the dev heads in the random lists) as **photo slots**: each has its own face texture, so a friend's face replaces e.g. head 0x7C5's texture 0x138F and nothing else changes.
- A tool `tools/faces/make_face.py`:
  1. once per donor head: export the face texture and mark 5 points on it (eye centres, nose tip, mouth corners); keep them in a small JSON;
  2. per photo: find the same 5 points (by hand with a click tool, or automatically with a face-landmark library), warp the photo onto the donor layout (similarity + piecewise-affine), blend the edge into the donor's skin and hair with a soft mask, colour-match the skin;
  3. `texpack.py` -> `override\tex_XXXX.bin` (DXT1 + mips).
- A small setting or roster entry can name each photo slot ("Alberto", ...); the head carousel shows models only, so a label row with the name helps (the dialog's label row could show the head name when the head carousel has focus).
- **Limits:** the head shape is the donor's (pick a donor of similar build, gender, hair); lighting in the photo is baked in; DXT1 blurs fine detail. A per-person mesh (Blender / photogrammetry) is possible later with the gun-model tools (`glb2xbla.py`), but is a bigger project.
- **Online:** each PC loads its own override folder, and only the head number is sent, so every PC needs the same face files. They ship in the friends release ZIP (they are photos of real people: keep that ZIP private).

### Perfect Head probe (step 8a, 2026-12-10): GO

- **Players:** player spawn (sub_820F69C8) turns a head number past the game's 74 (mp_get_num_heads2, sub_821CD970, a constant) into `g_PheadModeldefs[n - 74]` (getter sub_821D0B10 called at 0x820F6B58). On both PCs the host spawned with the slot's head (TEMP_PHEAD fills slot 0 when the getter is first asked). The slots are cleared by sub_821D0AE8, called from sub_821016C0.
- **Simulants:** simulant spawn (sub_820CA048) has no Perfect Head case: it looks the head up in g_MpHeads (sub_821CD978 at 0x820CA07C) and reads past the table. A hook after that lookup (0x820CA080, r3 = head, r25 = slot x 116) gives -1 - slot, which chr model setup (sub_82144DB8, getter call at 0x82144ED8) takes as a Perfect Head. The spawn then stores the head number in the chr (`stb r30,6(r29)` at 0x820CA16C): -1 crashed later simulant code, so a hook at 0x820CA170 stores the donor's head number there instead.
- **rwdata:** the game's head path runs sub_821957D0 (the modeldef's rwdata size, +20) on a head before adding it to the body's; the Perfect Head path skips it (the camera code did it). A slot's modeldef needs it, or the model's rwdata is too small (crashes in simulant code).
- **Own mesh and texture:** a copy of the donor's N64 head file (the head's display-list node, type 0x18, links the XBLA mesh at node +2) linked to a copy of its mesh, whose face sub-mesh draws a taken-over texture slot (`tools/faces/face_files.py`: files 0x2A0 + 2i / 0x2A1 + 2i, slot 0xD20 + i), loaded with the game's model loader (sub_82196A58) into the slot: drawn with its own texture (checker test seen from the client), the donor head unchanged.
- **Menu:** the Character dialog's preview crashes with a head past 74 (lr 0x820E84D0, r30 = 0x4A): it has its own Perfect Head branch (the N64 drew a Beau head with the camera textures). To be hooked in step 8b.

### Perfect Heads built (step 8b, 2026-12-10)

- `src/pd_perfect_heads.h` reads `faces.toml` (override folder): face i = head 74 + i, drawn from file 0x2A0 + 2i when the override has it, else from its donor's N64 head file. The getter (sub_821D0B10) fills an empty slot itself (sub_82196A58 + sub_821957D0).
- **Head carousel:** the count (sub_821CD950) is 74 + the faces; the preview (sub_821D6D38 at 0x821D6E7C) shows the face's file instead of the camera branch (sub_820E84C0); "can be chosen" (0x821D6F24) is always true for a face.
- **Menu 3D character** (sub_821C2C18): a face goes on as its donor (0x821C2EC8), with the face's own file (0x821C2F50).
- **Profile reload:** leaving Player Setup saves the config to the gamer profile and reads it back (sub_821D9F88 -> sub_821CF4C8). The reader sends a head >= 74 into the camera code (0x821CF58C), which sets it to 0 when no camera file is named; a face's head jumps over that (to 0x821CF68C). The saved head is 7 bits, so faces up to head 127 fit.
- **Online:** the replicated head variable's range is already 0..255; the face's head number travels as is (the client saw the host's face in the match).

### Blender head probe (2026-12-13): GO

Question: can a face slot use a head shape edited in Blender instead of the donor's?
Done on face slot 2 ("Probe": the JM face on donor 84):

1. `xblamesh.py glb file_02A5.bin -o head.glb` (the slot's mesh: 3442 vertices, skinned on
   3 bones, 2 groups: the face and the sunglasses face_files.py collapsed to one triangle).
   In glTF space (y up) the head spans y 141-166 and the nose tip is at (0.24, 151.8, 14.9).
2. Headless Blender, `roundtrip.py ... --pull 0.24 151.8 14.9 0 0 6 2.2`: 984 vertices
   around the nose tip moved up to 6 units forward.
3. `glb2xbla.py head_edited.glb --template-n64 file_02A4.bin --template-mesh file_02A5.bin
   --mesh-id 2A5 --file-id 2A4`: 2077 vertices (Blender merges the duplicates), the same
   1320 face triangles, skin weights kept; the empty sunglasses group stays empty.
4. Installed as the slot's mesh: the Character dialog and a match (scenario `face-model`,
   the client looking at the host from the front and both sides) draw the long nose on
   the body, on both PCs, no crash.

So a custom head = edit the face slot's own mesh (already relinked to the slot's texture)
and bring it back with the slot's files as the template; no game code. Keep the neck
vertices and their weights (they meet the body), and stay near the donor's size: hits
still use the N64 head file. Not tried: a new texture layout (UVs) or size, and a mesh
made from scratch instead of edited.

### Heads of their own shape (make_head.py, 2026-12-13)

Built on the Blender probe: a face slot's mesh reshaped from photos (tools/faces/README.md).
Findings on the way:
- The face detector on the donor's unwrapped texture is off by about 0.2 units around the
  nose and mouth; on a front render of the donor (Blender, orthographic, flat light) it is
  right, and each render pixel traces back to the front-most triangle (3D point + UV).
- The game's head meshes wind their triangles clockwise: the cross product of a triangle's
  edges points into the head.
- Texture UV v runs with the UPRIGHT image (the stored texture flipped).
- Fitting the photo to the texture in 2D (thin-plate through the points) leaves the
  nostrils beside the nose once the head is reshaped; projecting the photo onto the
  reshaped mesh (plus a small thin-plate correction at the points) puts them on it.
- From the front photo alone, the sides of the head get stretched photo (a smear on the
  cheek); a profile photo, mirrored for the far side, gives them properly (and sideburns).
- Several photos give 3D points (scaled orthographic cameras, alternating least squares,
  symmetric): 3-7 photo pixels of error on press photos.

## 4. Per-simulant behaviour switches

### What exists

- `src/pd_sims.h` (PR #21): retaliate, sidestep, retreat, lose track, weapons by range; global host settings `pd_sims_*` (main.cpp ~3182) read into `pd::sims::Rules`; per-simulant state in `pd::sims::Sim`. The host runs every simulant's brain, so **nothing needs syncing**.
- Vanilla personalities (config +111) are `if (type == N)` checks (bot_tick_unpaused at 0x820C6698, 0x820C6B54, 0x820C761C and others: see `docs/research/simulants.md`).

### How to do it

- A per-slot bit mask (`Sim::switches`) beside the global rules: a behaviour runs when both the global setting and the simulant's bit are on.
- A "Behaviours..." row in Edit Simulant opening a dialog of checkbox rows (one per behaviour) + "Randomize" (each bit on with a probability, e.g. 50%), and a setting "random behaviours for new simulants".
- Optional, larger: split the vanilla personalities into traits that can mix (targeting: normal/prey/judge/feud/venge/peace; speed: normal/speed/turtle; weapons: normal/rocket/fist/shield; nerve: normal/kaze/coward). Each personality read would need a hook that answers for the trait in question. Medium-large; do it only if the simple switches feel too thin.
- Per-simulant tuning sliders are cheap once the dialog exists: aim error, reaction time (the shoot delay from `g_BotDifficulties` 0x825C07B8), run speed.

### Traits: every personality check (audit 2026-12-10, built in step 6)

Every `lbz rD,111(rA)` of a simulant config in the simulant code (the `sub_823Dxxxx`
reads of +111 are other structures). Each is replaced by a hook (`PdHookTrait*`,
`jump_address_on_true` = the next instruction) that puts in rD the simulant's trait of
that check's group (main.cpp `PdTraitSite`). Personalities: 1 Peace, 2 Shield,
3 Rocket, 4 Kaze, 5 Fist, 6 Prey, 7 Coward, 8 Judge, 9 Feud, 10 Speed, 11 Turtle, 12 Venge.

| Site | Function | Load | Compared with | Group |
|---|---|---|---|---|
| 820C2830 | sub_820C2590 (bot_tick_unpaused) | r11,111(r11) | 11, 2 (shield) | Turtle (speed) or Shield (weapons) |
| 820C3A90 | sub_820C3A08 (bot_calculate_max_speed) | r10,111(r11) | 11, 10 | speed |
| 820C4554 | sub_820C4538 | r9,111(r10) | 1 | targeting (Peace) |
| 820C45F4 | sub_820C45D8 | r10,111(r11) | 7 | nerve (Coward) |
| 820C4AD0 | sub_820C46C0 | r8,111(r9) | 1 | targeting |
| 820C4BB0 | sub_820C46C0 | r9,111(r10) | 1 | targeting |
| 820C5A68 | sub_820C54A0 | r9,111(r10) | 2 | weapons (Shield) |
| 820C6698 | sub_820C6268 | r10,111(r11) | 4 | nerve (Kaze) |
| 820C6B54 | sub_820C6268 | r10,111(r11) | 4 | nerve (Kaze) |
| 820C761C | sub_820C6268 | r11,111(r11) | 12, 9, 8, 6 | targeting (Venge, Feud, Judge, Prey) |
| 820CA608 | sub_820CA5E8 | r9,111(r11) | 4 | nerve (Kaze) |
| 820CB3EC | sub_820CB318 (botinv) | r11,111(r9) | 3, 2 | weapons |
| 820CB5C0 | sub_820CB318 | r10,111(r11) | 3 | weapons (Rocket) |
| 820CB6EC | sub_820CB318 | r9,111(r10) | 3 | weapons |
| 820CB72C | sub_820CB318 | r9,111(r11) | 3 | weapons |
| 820CBC04 | sub_820CBBF8 | r9,111(r10) | 5 | weapons (Fist) |
| 820CC60C | sub_820CC318 (botinv) | r10,111(r11) | 1 | targeting (Peace) |
| 820CC808 | sub_820CC318 | r10,111(r11) | 3 | weapons |
| 82128B70 | sub_82128200 (chr_damage) | r10,111(r11) | 11 | speed (Turtle's shield) |
| 82128CE4 | sub_82128200 (chr_damage) | r10,111(r11) | 11 | speed (Turtle's shield) |

## 5. Other ideas

- **Per-simulant handicap** (health/damage), reusing the handicap mod's code paths.
- **Favourite weapon**: a simulant prefers one weapon (a bonus in `botinv_score_weapon`, the hook from the weapons-by-range behaviour).
- **Size**: a small or tall simulant (the chr model scale; N64 `canvaryheight`). Needs syncing (blob) and a look at hit boxes.
- **Nemesis**: a saved simulant that remembers its kills and deaths against each player across matches and targets its rival (VengeSim/FeudSim logic + roster stats).
- **Squads**: save a group of simulants and add them all with one row.
- **Mystery simulant**: random personality/behaviours, hidden until the match ends.
- **Kill messages**: a simulant "taunts" in the HUD after a kill (host -> blob -> each PC shows a HUD message).

## 6. Custom outfits (2026-12-14, probe: GO)

Question: can a custom character get a new outfit (a new body), not just a new face?
Plan: docs/plans/outfits.md; code: src/pd_outfits.h; tool: tools/outfits/outfit_files.py.

- **A body is a `g_HeadsAndBodies` entry** (N64 `body.c`): the chr's body number gives its
  model file, sex, height, hand model and group. The table has no room (0x98 entries,
  indexed by number all over the code), so an outfit does not get an entry: like a photo
  face, it is its donor everywhere and only its model is its own.
- **The model is passed in:** chr model setup `sub_82144DB8` (N64
  `body_instantiate_model_to_addr(bodynum, headnum, bodymodeldef, ...)`) uses its
  `bodymodeldef` argument and only falls back to the table's when it is 0. Callers:
  player spawn sub_820F69C8 (0x820F6E4C, its own modeldef: the table's cached one or a
  copy in the player's buffer), simulants via sub_82145448 / `body_instantiate_model`
  sub_82145290 (0 = the table's), the menus' 3D character sub_821C2C18 (0x821C3070, the
  file it loaded into its own buffer), and sub_82145B48 (body 108, not a character).
- **Where the spawns read the config's body:** player_choose_body_and_head sub_820F6650
  reads config (+16 of `g_PlayerConfigs[currentplayerstats->mpindex]`) at 0x820F6740 and
  calls the body id getter at 0x820F6744; simulant spawn sub_820CA048 at 0x820CA088 /
  0x820CA08C (r25 = slot x 116). The menu takes the MP body from its params (menu model
  +12, `MENUMODELPARAMS_GET_MP_BODYNUM`), calls the getter at 0x821C2EA4 and reads the
  body's file at 0x821C2F04 (r26).
- **The MP body getters:** count sub_821CD9C0 = 61, or 62 while the byte at 0x82642070 is
  set (written by the XBLA-only sub_82259310; it also adds head 73); body id sub_821CD9E0
  (n <= 62 from g_MpBodies, 63 -> body 0x6B Dr Caroll, else 0x56); name sub_821CDA78,
  feature sub_821CDAA8 and default head sub_821CDAD8 clamp an unknown number to entry 0.
  g_MpBodies has 62 entries (61 = the XBLA hidden body 0x98, head 0x97); Mr Blonde is
  entry 16 (body 0x5B, head 8). The group check sub_821D6CC0 uses the getter; only two
  unlock functions (sub_8219BA90, sub_8219CB60) read the table directly.
- **Numbers:** outfits are 64 + i (62 and 63 are taken or garbage, 61 depends on the
  flag, which can differ between PCs). The body travels online in the same replicated
  variable class as the head (+2744 / +2840, 0..255) and the profile keeps 7 bits.
- **The carousel:** the shared body carousel (sub_821D59D0) uses the entry index as the
  body number (the player handler stores it at 0x821DB2E8). With the count at 64 +
  outfits and op 21 ("can be chosen", 0x821D5B3C) answering no for 61-63, scrolling skips
  them: left from body 0 gives the outfit (64), left again 60.
- **Files:** Mr Blonde's body file 0x4E links one XBLA mesh, 0x9B1 (6642 vertices, 15
  bones), with two textures: 0x13D7 (1024x512: shoulders and collar, the turtleneck's
  knit, the trousers) and 0x13D8 (1024x1024: the coat front and back, the sleeves, a
  hand, a shoe sole). The outfit's copy: file 0x2D0 + 2i linked to mesh 0x2D1 + 2i, its
  textures in the 4i-th.. streamed slots from 0xD40 up.
- **Probe (scenario `outfit-check`):** a checker copy of Mr Blonde as outfit 0: the
  Character dialog (player and simulant) shows it with ADM's head; in a match the client
  sees the host in it; a death and a respawn keep it (the respawn reuses the model: no
  new load). The model is loaded twice per match start (the player reset sub_821016C0
  calls the Perfect Head reset after the simulants spawned), never more.
- **Own name (2026-12-14):** the body name getter sub_821CDA78 reads g_MpBodies[n]+2 (text
  id) and ends with `b 0x821886E8` (langGet) at 0x821CDAA0. A hook at its entry gives an
  outfit's borrowed text id and jumps there. Body names end in a line break. The whole
  text table is loaded all the time; the borrowed ids are N64 PerfectHead Game Boy
  Camera lines of bank 40 (0x5130, 0x5135, ...: listed in pd_outfits.h).
- **Own first-person hands (2026-12-14):** g_HeadsAndBodies +16 = the hand file (Mr Blonde
  0x532, an N64 gun-style model: GUNDL links `group << 12 | mesh` to mesh 0xA04, textures
  0x152E sleeve and 0x151C hands). Read by the gun load sub_8217B268 (r28 at 0x8217B2EC;
  0x4E5 Dark Combat hands instead when byte 0x8264BA88 == 1; joined at 0x8217B2F8) and by
  sub_82172188 (r30 at 0x821721D4), both after sub_820F6650 (g_Vars.currentplayer
  0x82648BF8+1192, its +112 = the config index). Swapping the file there loads the
  outfit's hands (they draw normally).
- **Added geometry (2026-12-14):** new vertices and triangles can be appended to a body
  mesh's sub-mesh (shift the later sub-meshes' first triangle); a vertex weighted like
  its nearest body vertex follows the animation.
- **Resident texture slots (2026-12-15):** 422 textures are resident (Textures.raw record
  u16 +50 = 1 on disk; the manager keeps that state at run time): loaded once at start-up
  in sub_82262D60, before the override's slot takeover, and never streamed. The request
  sub_82263688(manager 0x82655BE0, n) only streams a texture in state 0 (state 2 =
  requested, then sub_82263470 loads it, 3 = loaded; 4-6 = marked at a stage change,
  back to 3 when requested again). A mesh registration (sub_8226A598) requests all its
  sub-meshes' textures. So a taken-over RESIDENT slot draws nothing: the first Judge's
  sleeve in 0xD42. In 0xD00-0xDFF the resident ones are 0xD42, 0xD72, 0xD74, 0xDA0-0xDA5,
  0xDB7-0xDFF; outfit_files.py skips them.
- **FBI agent (MP body 36, body 0x72, 2026-12-15):** N64 file 0x1C9 -> mesh 0x954 (4148
  vertices, 1 sub-mesh, texture 0x12FA 1024x1024: coat, trousers, shirt and tie, shoes,
  neck skin, badge picture); hands 0x535 -> mesh 0x9FA (0x1524 sleeve, 0x150F hands).
  The badge is a thin box of 10 triangles standing on a hole in the coat's front.
  Names of the MP bodies' files: the file-name pointer table (file n's name at
  0x825D3940 + 4n in the image: `C<name>Z` bodies, `G<name>Z` hands; e.g. 0x1C9 CfbiguyZ).
- **President (MP body 51, body 0x79, 2026-12-17):** N64 file 0x23B CpresidentZ -> mesh
  0x9B9 (4800 vertices, 1 sub-mesh, texture 0x13F9 1024x1024: jacket, trousers, black
  waistcoat with buttons, turquoise shirt, pocket square and cuffs, teal tie with a
  diamond pattern, the hand's skin, shoes); hands 0x52E Ghand_presidentZ -> mesh 0xA07
  (0x152F hands, 0x1532 sleeve with a turquoise cuff). Group 0 (any head).
- **Limits:** the name shown is the donor's; first-person hands are the donor's hand
  model; the shape is the donor's (texture only, as the first faces were).

## Step 0 checks (when we build it)

1. F3 dump of Player Setup > Character and Edit Simulant > Character: confirm the dialogs 0x825DDDF0 / 0x825DE1CC, that the head carousel row shows, and which heads it offers.
2. Probe hook on sub_821D6CC0 returning 1: mix a Maian head on a human body and a male head on Joanna; look at the neck, the menu preview and in a match; head shot damage.
3. Online: 2 copies, mixed character on the client and a mixed simulant on the host; log +15/+16 on both PCs at match start.
4. Names: type a simulant name on the host, check it on the client after the setup is sent and after match start.
5. Face: replace 0x138F with a checker (`texpack.py --checker`) and find which head shows it; then a first photo.

## Tests the user will do (anticipated)

- Character: mixed heads on own player and on simulants (menu preview, in match, online seen from the other PC).
- Simulants: rename, randomize, save and load from the roster, behaviour switches per simulant (feel), online names on the client.
- Faces: how the photo faces look up close and at distance, in menus and in match.

## Address table

| What | Address |
|---|---|
| g_MpHeads | 0x825DCC08 (4 B, 73(+1)) |
| g_MpBodies | 0x825DCE78 (8 B, 61(+1)) |
| random head lists | male 0x825DD068 (44), female 0x825DD118 (5), XBLA 0x825DD12C (3) |
| g_HeadsAndBodies | 0x825F53B0 (20 B; group = (u16 +0 >> 9) & 0xF) |
| head/body group check (XBLA) | sub_821D6CC0(mphead, mpbody) |
| head carousel (shared) | sub_821D6D38; player sub_821D7098, simulant sub_821D7E78 |
| body carousel (shared) | sub_821D59D0; player sub_821DB218, simulant sub_821D7F60 |
| Character dialogs | player 0x825DDDF0 (items 0x825DDDA0), simulant 0x825DE1CC (items 0x825DE190) |
| Player Setup "Character" row | 0x825DEA08 |
| Edit Simulant rows | Difficulty 0x825DE1E8 (dropdown, sub_821D8050), Change Type 0x825DE1FC (sub_821D8270), Character 0x825DE210 (text ids 0x505F-0x5061 = N64 L_MPMENU_095-097) |
| head from body | sub_821CDAD8 |
| simulant names | sub_821CEEF0; callers sub_821D28A0 (match start), sub_8228DF58 (client receive), sub_821D7AB0, sub_821D8050, sub_821DA868, sub_821D03F8, sub_821D14B8 |
| network head/body fields | +2840 head, +2744 body (sub_821D28A0 0x821D2A8C / 0x821D2AB8) |
| Joanna head | file 0x19C -> mesh 0x967 -> face texture 0x1324 |
| generic male head (sample) | file 0x7C5 -> mesh 0x988 -> face texture 0x138F |
