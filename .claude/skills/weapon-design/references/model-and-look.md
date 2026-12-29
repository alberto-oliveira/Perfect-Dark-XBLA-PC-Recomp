# Model and look

The tools: `tools/models/README.md`. Traps in models and textures: `docs/handoff.md`, section 9.

**Contents:** rules; preparation; shape review; the user's edits and marks; texture review; into the game; what the Blender kit still lacks; taste.

## Rules

- **From scratch, on an existing skeleton.** Never a recoloured or altered vanilla gun.
- **Clearly different from the gun whose skeleton it uses**, unless the user says otherwise. Compare the two outlines from the side and from the player's eye: if they could be confused, change the shape, not the colours.
- **The user judges the model in Blender first.** That needs no running game, so rounds are quick. The game comes after both reviews.
- **Model files stay out of git**, in `F:\Workspace\pd-models\<name>\`. The scripts that make them (`make_<name>.py`, `blender/<name>_model.py`) are committed.

## Preparation

1. Follow the skeleton's joints through every reload and look at the vanilla gun doing it. The hands' path decides where the magazine goes and what must stay clear.
2. Agree on a direction in words before modelling: origin, signature shape, colours, what on the gun shows its state. Two or three options with a pick work well.

## Shape review

1. Build the shape in plain colours. Check your own renders first: from the side, from the player's eye, and at the reload's key frames.
2. Save a review file, `<name>_shape_v<N>.blend`. A new number every round: Blender may still have the last one open with unsaved edits.
3. In the file, have:
   - the gun, its parts named in plain words (`barrel`, `canister`);
   - a camera at the player's eye, as the view it opens in;
   - the vanilla gun of the skeleton in a hidden collection `reference`, to compare with.
4. Open it for the user, without blocking the session:
   `Start-Process "F:\Apps\Blender Foundation\Blender 5.2\blender.exe" -ArgumentList '"<file>"'`
   (another PC's path is in `docs/handoff.md`, section 2).
5. Ask for the check in a short message: what to look at, what you are unsure of, and that they can comment, edit or mark. Then go on with the mechanics.

Repeat until the user approves the shape. Textures wait for that, because a changed shape means a new bake. Trying out colours or materials meanwhile is fine.

## The user's edits and marks

The user may change the model directly, or mark what they want changed or dislike (with colours, drawn notes, added objects, text).

1. **Ask them to save, and work on a copy.** Never write over a file they have touched. Running a model script again saves over `<name>.blend`, so copy theirs elsewhere first.
2. **Compare it with the version you sent:** moved, added and deleted objects and points, new materials, annotations.
3. **Sort the differences:**
   - an edit is the shape they want: keep it, and refine it (clean edges, bevels, symmetry where it was meant);
   - a mark is a request: it says where, and never ends up in the model.
4. **Say how you read each one** before a big rework. If it isn't clear whether something is an edit or a mark, or a wish or a dislike, ask.
5. **Bring the edits into the model script**, so that the next build and the bake contain them. Compare the rebuilt model with the user's file: a rebuild that loses their edit is the worst outcome here. If an edit is too free for the script, load that part from their file and note it in the script.

Offer these mark colours, but accept any: magenta = change this, red = I don't like this.

## Texture review

1. Bake in the background, in full quality for a review. A `--quick` bake breaks thin lines and is only for your own checks.
2. Save `<name>_textured_v<N>.blend` and light it as near to the game as possible:
   - The highlights are painted into the texture by the bake, and the game adds little light of its own. So show the baked texture almost flat, not under bright studio lamps, which add a second set of highlights.
   - Shiny parts get a weak reflection, matching the strength in their material's name (`_e<strength>`).
   - View transform `Standard`, and the texture at the size the game uses.
   - The camera at the player's eye with the game's field of view, before a plain, fairly dark background.
3. **Calibrate against a gun that is already in the game:** put its `.blend` in the same light and compare it with one of its game screenshots. Adjust until they match, then use that light for the new gun. Known so far: Blender looks shinier than the game, and the vanilla Skedar Slayer draws at about 0.7 of its texture's brightness, while ours draw at full.
4. Open it and ask as before. Say what will still differ in the game, such as lights and effects drawn by code.

## Into the game

Only after the user has approved the shape and the textures.

1. Before taking a texture slot, run `tools/models/slot_users.py`: a slot that looks free may be drawn by an arena.
2. Import with `make_<name>.py --no-bake --install <override folder>`. It packs the exported `.glb` files, not the `.blend`, so check that they come from the approved version.
3. Copy the override files to every test copy and start with `-ExtraArgs pd_file_override`.
4. Settle the plan's model exceptions: where shots start, moving parts, lights on the gun.
5. Check by script: first person, another player's hands, the floor, the reload's key frames, and beside a vanilla gun. Compare with the approved Blender pictures, and correct differences in brightness before the user sees it.

## What the Blender kit still lacks

`tools/models/blender/gun_kit.py` was written for judging in the game. The first weapon made this way should add the following, and then delete this section:

- `--shape` only renders pictures: it must also save the review file.
- Scripts save over `<name>.blend`: review files need version numbers.
- A light like the game's, calibrated as above. The kit's lights are for the bake and for pictures.
- A comparison of the user's file with the one that was sent.

## Taste

Preferences from earlier guns, not laws. When a theme calls for something on the second list, say so and let the user choose.

**Liked**
- Guns that could be Perfect Dark's own: metallic, sleek, believable.
- Clean metal (`gun.clean`): a dark base, sharp slanting highlights, thin edges of light, a few strong lights. Darker and simpler has beaten more detail.
- One unusual shape as the signature, not many.
- A gun that shows its state: cells that fill, lights that follow the function, the next mine in the launcher.
- Real depth: bevels, recesses, screws and seams that are modelled. Lights that glow, set into the body.
- Reloads with some life.
- Full effects for firing: sound, muzzle, kick, trail. They should stay light on slower PCs.
- A flavour number in a name (MKII, DD-4E, N5).

**Rejected so far**

| What | Where |
|---|---|
| Worn, rusty metal; now overused | Charge Dart Rifle, Pulsar |
| Flat panels of colour: "looks like a toy", "stickers" | Toxious N5 |
| A recoloured vanilla gun: "just a different color magnum" | Chronos |
| Too close to the gun whose skeleton it uses | Hydra |
| Busy moving parts | PSG |
| Too many colours or materials on one gun | Stalker, Phantom |
| A literal theme, such as clocks: "always ends up looking a bit silly" | Chronos |
| Stone, ceramic or too much bone in place of metal | PSG, Warden, Phantom |
| Extra handles, or a hand that holds nothing | Toxious N5, Charge Dart Rifle |
| Hard painted streaks as highlights | Hydra |
