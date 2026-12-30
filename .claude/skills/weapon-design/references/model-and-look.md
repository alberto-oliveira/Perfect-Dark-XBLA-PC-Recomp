# Model and look

The tools: `tools/models/README.md`. Traps in models and textures: `docs/handoff.md`, section 9.

**Contents:** rules; preparation; shape; textures; into the game; the hands-on; the user's edits and marks; what the Blender kit still lacks; taste.

## Rules

- **From scratch, on an existing skeleton.** Never a recoloured or altered vanilla gun.
- **Clearly different from the gun whose skeleton it uses**, unless the user says otherwise. Compare the two outlines from the side and from the player's eye: if they could be confused, change the shape, not the colours.
- **Version 1 goes into the game without the user's approval.** They judge it at the hands-on, in the game and in Blender side by side. Until then you are the critic: look at your renders as they would, with "Taste" below at hand.
- **Model files stay out of git**, in `F:\Workspace\pd-models\<name>\`. The scripts that make them (`make_<name>.py`, `blender/<name>_model.py`) are committed.

## Preparation

1. Follow the skeleton's joints through every reload and look at the vanilla gun doing it. The hands' path decides where the magazine goes and what must stay clear.
2. Measure the vanilla gun where a hand holds it. The hand is posed for exactly that grip: a thicker one, or a body that reaches back over it, cuts through the hand (the Argos R1's did).
3. Agree on a direction in words, with the concept or the plan: origin, signature shape, colours, what on the gun shows its state. Two or three options with a pick work well. This is the user's say before version 1, so ask what is unclear here.

## Shape

1. Build the shape in plain colours.
2. Render it from the side, from the player's eye, from the front and at the reload's key frames, beside the vanilla gun of the skeleton.
3. Ask of the pictures: does it say what the weapon does? Is there one signature shape? Could it be confused with another gun? Does it fall under "Rejected so far"? A launcher that deploys something should look like a device, with the thing itself in view, not like a gun with barrel and stock.
4. Improve it until the answers are good, and only then bake: a changed shape means a new bake.

## Textures

1. Bake in the background, in full quality. A `--quick` bake breaks thin lines and is only for a first look.
2. Look at the baked texture under light as near to the game's as possible:
   - The highlights are painted into the texture by the bake, and the game adds little light of its own. So show the baked texture almost flat, not under bright studio lamps, which add a second set of highlights.
   - Shiny parts get a weak reflection, matching the strength in their material's name (`_e<strength>`).
   - View transform `Standard`, and the texture at the size the game uses.
   - The camera at the player's eye with the game's field of view, before a plain, fairly dark background.
3. **Calibrate against a gun that is already in the game:** put its `.blend` in the same light and compare it with one of its game screenshots. Known so far: Blender looks shinier than the game, and the vanilla Skedar Slayer draws at about 0.7 of its texture's brightness, while ours draw at full.
4. Things that our code draws, as the Argos' spider, need the same care: they are part of the model, and get their own review file.
   - The bake sees each point straight on, so a flat top mirrors one spot of the sky and looks plain. Lamps to both sides draw streaks along it (`showroom` in `argos_spider_model.py`).
   - Bake pieces that lie inside one another one by one. Together, what is buried is black, and spreads into what is seen from afar.

## Into the game

1. Before taking a texture slot, run `tools/models/slot_users.py`: a slot that looks free may be drawn by an arena.
2. Import with `make_<name>.py --no-bake --install <override folder>`. It packs the exported `.glb` files, not the `.blend`, so check that they come from the version you want.
3. Copy the override files to every test copy and start with `-ExtraArgs pd_file_override`.
4. Settle the plan's model exceptions: where shots start, moving parts, lights on the gun.
5. Check by script: first person, another player's hands, the floor, the reload's key frames, and beside a vanilla gun. Zoom in on the hands.
6. Compare with the Blender pictures. **What looks wrong only in the game is a mapping or drawing error, not the material:** find it instead of changing the look to hide it. Drawing the model offline with a suspected error, and comparing that with the screenshot, settles it quickly.

## The hands-on

1. Save the review file, `<name>_textures_v<N>.blend`, from exactly what is in the game (`--review <N>`). A new number every round: Blender may still have the last one open with unsaved edits. It has:
   - the gun with its textures, its parts named in plain words (`barrel`, `canister`);
   - a camera at the player's eye, as the view it opens in;
   The kit puts the vanilla gun, hidden in a collection `reference`, only in the plain-coloured file (`--shape --review <N>`).
2. Open it when you send the hands-on request, without blocking the session:
   `Start-Process "F:\Apps\Blender Foundation\Blender 5.2\blender.exe" -ArgumentList '"<file>"'`
   (another PC's path is in `docs/handoff.md`, section 2).
3. Say in the request that the game is for how it works in practice, and Blender for pointing out what must change: they can comment, edit or mark. Offer the mark colours below. Say what differs between the two, such as lights and effects drawn by code.
4. Work what they say into the scripts, put it into the game, check it, and come back with the next number.

## The user's edits and marks

The user may change the model directly, or mark what they want changed or dislike (with colours, drawn notes, added objects, text). They may also draw boxes on a screenshot of the game.

1. **Ask them to save, and work on a copy.** Never write over a file they have touched. Running a model script again saves over `<name>.blend`, so copy theirs elsewhere first.
2. **Compare it with the version you sent:** moved, added and deleted objects and points, new materials, annotations.
3. **Sort the differences:**
   - an edit is the shape they want: keep it, and refine it (clean edges, bevels, symmetry where it was meant);
   - a mark is a request: it says where, and never ends up in the model.
4. **Say how you read each one** before a big rework. If it isn't clear whether something is an edit or a mark, or a wish or a dislike, ask.
5. **Bring the edits into the model script**, so that the next build and the bake contain them. Compare the rebuilt model with the user's file: a rebuild that loses their edit is the worst outcome here. If an edit is too free for the script, load that part from their file and note it in the script.

Offer these mark colours, but accept any: magenta = change this, red = I don't like this.

## What the Blender kit still lacks

`tools/models/blender/gun_kit.py` saves numbered review files (`--review <N>`, with `--shape` for the plain colours). Still missing; whoever adds one deletes its line:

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
| A launcher that looks like a gun instead of a device; a drum of spares | Argos R1 |
| Matte metal: "a bit plain" (dark polished gunmetal was "perfect"; bright steel was tried and dropped) | Argos R1's spider |
