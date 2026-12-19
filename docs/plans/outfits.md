# Custom outfits (branch character-refinements)

Goal: new bodies ("outfits") for the custom characters, made from a game body. First
version: ADM's black coat, from Mr Blonde's white coat (MP body 16, body 0x5B): black
instead of white, a white shirt collar instead of the turtleneck, a red necktie. It is a
test of the pipeline; the real outfit comes after.

Research: docs/research/character-customization.md, "6. Custom outfits".

## Design (like the photo faces)

- Outfit i = MP body number **64 + i** (the game's are 0-60, 61 is an XBLA hidden body,
  62 nothing, 63 Dr Caroll). The number is what the config (+16) keeps, what travels
  online (the replicated body field, same class as the head's) and what the profile saves
  (7 bits: up to 127).
- Everywhere but the model, an outfit is its donor body: the MP body getters (body id,
  name, feature, default head) answer for the donor, so the chr's body number, hands,
  height, voice and group are the donor's.
- The model: a copy of the donor's N64 body file linked to a copy of its XBLA mesh, whose
  sub-meshes draw the outfit's own texture slots. Loaded with the game's model loader the
  first time it is needed in a stage, kept until the stage's memory is reset.
  - players and simulants: their spawn notes "this spawn is outfit i" where it reads the
    config's body (0x820F6744 / 0x820CA08C); chr model setup (sub_82144DB8, its entry)
    then takes the outfit's model instead of the donor's;
  - the menus' 3D character reads the donor's file number (0x821C2F08): the outfit's.
- The body carousel: its count (sub_821CD9C0) includes the outfits; entries 61-63 are not
  offered (op 21 "can be chosen" = no; 61 only while the game's own flag hides it).
- Files: `outfits.toml` in the override folder (`[[outfit]] name, donor` = an MP body
  number), files 0x2D0 + 2i (N64 body file) / 0x2D1 + 2i (mesh), texture slots
  the 4i-th to 4i+3-th streamed slots from 0xD40 up (resident slots skipped; up to 4 per outfit). A PC without an outfit's files draws its donor.
  Every PC needs the same files (friends release, as the faces).
- Tools: `tools/outfits/outfit_files.py` (the files from PNGs, or `--checker`), and a
  script per outfit that paints its textures from the donor's
  (`tools/outfits/make_adm_coat.py`).

## Steps

1. **Probe (go/no-go):** `src/pd_outfits.h` + the hooks; outfit 0 = Mr Blonde with
   checker textures. Scenario `outfit-check` (2 copies, `pd_file_override`): the host's
   body carousel goes left from body 0 (expect the outfit, then 60: 61-63 skipped), the
   host wears the outfit, simulant 0 too; in a match the client looks at both. Expect: the
   checker body in the menu and on both PCs, the head on it, no crash. If the model swap
   or the carousel does not work, stop and report. **Done: GO** (f2efe55).
2. **ADM's coat:** the two textures painted from Mr Blonde's (coat and trousers black with
   their folds kept, buttons and shoes kept, the turtleneck's knit painted as a white
   shirt collar with a red tie). Renders (Blender) first, then the scenario's shots.
   **Done:** `tools/outfits/make_adm_coat.py`, installed as outfit 0; outfit-check passes
   with it (menu, both PCs, respawn).
2b. **Judge (the user's look, 2026-12-14):** shoes black too; the collar points and the
   tie modelled (triangles added to the mesh, `--mesh`); first-person sleeves black (the
   outfit's own hands: file 0x2F0 + 2i, hooks at the gun load 0x8217B2F8 and its size
   check 0x821721D8); the outfit's own name in the carousel (hook at the name getter's
   entry, borrowed N64 text ids 0x5130...). outfit-check has first-person shots.
2c. **Judge from the FBI agent (the user's look, 2026-12-15):** Mr Blonde's coat is not
   the best start: the FBI agent (MP body 36: one texture 0x12FA, hands 0x535 / mesh
   0x9FA) gives a suit with a real shirt and tie. `tools/outfits/make_judge.py`: dark coat
   and trousers, red tie, badge flattened and painted over; installed as outfit 0, the
   Mr Blonde version as outfit 1 "Judge (Blonde)". **Fix:** the first-person sleeves were
   invisible because texture slot 0xD42 is a resident texture (loaded once at start-up,
   so the takeover never applies and the slot is never streamed); outfit_files.py now
   skips resident slots (found with the test-pipe `texstate` verb, TEMP_OUTFITS, now in
   tools/debug-bank/outfits.cpp).
3. **Docs:** tools/outfits/README.md, the research doc, modpack lines for the friends
   release.

## Debug / logs

- `[outfits]` log lines: the list read, an outfit model loaded (file, modeldef), each swap
  (player/simulant/menu).
- `simdump` already prints each config's body.

## Anticipated hands-on tests (yours, at the end)

- The outfit in Player Setup > Character and Edit Simulant > Character (carousel order,
  the name shown, the preview), on yourself and on simulants, with ADM's head.
- In a match, both PCs: the look up close and far, deaths (ragdoll), respawns.
- First person: the black sleeves (they show at the screen's bottom edge in some poses:
  reloads, two-handed guns, punches).
- Known limits: the turtleneck's tube stays under the shirt (the collar and tie are
  added on top); skeleton, animations and hit boxes are Mr Blonde's.
