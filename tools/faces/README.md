# Photo faces

A photo face is an extra head, listed after the game's 74 heads in every head carousel
(Player Setup > Character, Edit Simulant > Character). It is a copy of a **donor head**
whose face texture is replaced with a photo, using the N64's cut "Perfect Head" slots
(`src/pd_perfect_heads.h`). There are 18 slots: face i is head 74 + i.

**Faces are of real people.** Photos, face textures and `faces.json` (if you keep one to
remember who is in which slot) stay out of git (`.gitignore`), and faces ship only in the
private friends ZIP (`packaging/modpack.txt`, `face` lines).

## Setup (once)

```
python -m pip install --user pillow numpy mediapipe
curl -L -o tools\faces\face_landmarker.task https://storage.googleapis.com/mediapipe-models/face_landmarker/face_landmarker/float16/1/face_landmarker.task
```

`mediapipe` and its model (`face_landmarker.task`, gitignored) are the face detector: it
places the landmarks for you and ranks the donors. Without it, `make` still works, with the
points clicked by hand (and the 5-point warp). The dense warp and the previews also need
Blender (on the PATH, `--blender <blender.exe>`, or the default
`F:\Apps\Blender Foundation\Blender 5.2\blender.exe`).

Run `make_face.py` as `python tools\faces\make_face.py ...`, **without** `-I`: `-I` hides
packages installed with `pip --user`. It also needs the game unpacked with pdunpack
(`--unpack`, default `F:\Workspace\pd-unpack`, beside the folder of the clone) and the
game's `Textures.raw` (`--raw`, default the clone's `game\DataFiles\Textures.raw`).

## Making a face

Pick a photo: the face straight on, eyes open, even light, nothing covering the face. Any
size; JPEG or PNG. Then:

1. **Find a donor.** The donor gives the head's shape, hair, ears and neck, so pick one that
   looks like the person:

   ```
   python tools\faces\make_face.py suggest photos\alex.jpg
   ```

   It ranks the donors by face shape (eyes, brows, nose and lips), skin tone and hair
   colour, lists the best 8 (`--top N`) and writes `tools\faces\out\alex_suggest.png`: the
   photo already fitted on each of them. Mind donors with a beard or a goatee: the beard
   outside the face oval stays.
2. **Pick the donor in the game.** In a Character dialog (Player Setup > Character, or
   Edit Simulant > Character; the `face-view` test scenario opens the first one), go through
   the head carousel and press **P** on the head you want as the donor. Any head works:
   one of the game's heads is the donor itself, a photo face (or a try, below) gives its
   own donor. "DONOR HEAD 34" shows, and `face_pick.txt` in the override folder remembers
   it; the last pick counts. 58 of the game's 74 heads can be donors (`donors.json`): on
   the others (Joanna and the other story characters, masks) P shows "NOT A DONOR".

   To compare the photo itself on a few donors first (optional):

   ```
   python tools\faces\make_face.py tryon photos\alex.jpg --install game\DataFiles\override
   ```

   It installs the best 6 (`--count N`, or `--donors 34,46` to choose) in the slots after
   your faces, named "Try 1: head 34" and so on; press P on the one you like.

   Then make the face on the picked donor (and clear the tries) in one go:

   ```
   python tools\faces\make_face.py keep photos\alex.jpg
   ```

   It takes the first "Try" slot, or the slot after your faces, names the face after the
   photo ("alex") and installs it in `game\DataFiles\override`; `--slot N`, `--name
   "Alex"`, `-o <png>` and `--install <folder>` choose otherwise. (`clear 3-8 --install
   ...` takes the tries out without keeping one.)
3. **Or make the face** in its slot (0-17) with a donor you chose yourself:

   ```
   python tools\faces\make_face.py make photos\alex.jpg --donor 34 -o tools\faces\out\alex.png ^
       --slot 3 --name "Alex" --install game\DataFiles\override
   ```

Each command first shows the photo with the 5 landmarks the detector found: the **left
eye** (its centre), the **right eye**, the **bottom of the nose** (where it meets the upper
lip, between the nostrils), the **left mouth corner** and the **right mouth corner** ("left"
as seen in the picture). Drag a point to move it; drag a box elsewhere to zoom in (Esc zooms
out). Press Enter to accept. `--auto` takes the detector's points without the window. If
no face is found, click the 5 points in order (right click takes the last one back). The
tool prints the points, so `--points x,y,...` redoes it the same way.

The tool warps the photo onto the donor's face, moves its colours toward the donor's skin,
and blends it in along the face's outline, with a soft edge (the donor's hair, ears and neck
stay). `make` and `keep` use the **dense warp**: about 150 of the detector's 478 points
(eyes, brows, nose, lips and the face outline) land on the same points of the donor, so the
nostrils, the lips and the jaw fall where the head's own are. The donor's points come from a
front render of the donor head (Blender, cached in `tools\faces\cache\front_<head>.json`),
and a landmark you drag in the window moves the dense points around it. The tool prints how
much of the face the warp folds over (it should be 0%). `--warp five` uses only the 5
landmarks, as `suggest` and `tryon` do (quicker, no Blender); `--preview` renders the donor
head wearing the face (`<texture>_preview\preview.png`). It
writes `alex.png` (the texture as the game stores it, upside down) and `alex_upright.png` to
look at. With `--slot`, `face_files.py` makes the slot's game files, removes the donor's
sunglasses if it has them, and `--install` copies the files and updates `faces.toml` in the
override folder.

Start the game with `pd_file_override` on (a release always reads its mod pack). The faces
are the last entries of the head carousel.

Options: `--skin 0-1` (0.6) is how far the photo's colours move toward the donor's skin:
lower keeps the photo's own tone, but shows a seam at the edge. `--feather` (0.25) is how
soft the mask's edge is.

## A head of its own shape (make_head.py)

`make_face.py` puts the photo on the donor's head as it is, so a face that differs from the
donor (a longer nose, a longer face) never quite fits: the nose and nostrils land beside the
head's own. With a few more photos, `make_head.py` also **reshapes the head** to the person
and paints it from all the photos:

```
python tools\faces\make_head.py photos\alex_front.jpg --profile photos\alex_side.jpg ^
    --side photos\alex_34.jpg --donor 84 --slot 1 --name "Alex" --preview
```

- the first photo is **straight on**: most of the texture comes from it;
- `--profile`: a **side view** (45-90 degrees): the depth of the face (nose, chin, brow) and
  the sides of the head (cheeks, sideburns), mirrored for the other side;
- `--side`: more turned views (a three-quarter one): depth only. Use it for a small or
  blurry photo.

Photos: even light (no lamp straight above), the camera at eye height and 1.5-2 m away
(zoomed in: a phone held close makes the nose look bigger), a neutral face, the same
hair and light in all of them. Pick the donor first (P in the Character dialog): its hair,
ears and neck stay.

What it does: the face detector finds 478 points on each photo; seen from several angles
they give the face in 3D. The donor's same points come from a front render of the donor
(Blender), traced back onto its mesh. The mesh is bent so the donor's points move to the
person's (the neck rim stays, so the head still meets the body), and every texel of the
face is looked up in the photos like a projector, each photo counting by how squarely it
sees that spot. `face_files.py --shape` then makes the slot's files with the new shape.

Options: `--bald` is for a bald, clean-shaven person: the photos also paint the scalp and
the sides of the face back to the ears (the donor's sideburns and stubble go; the ears keep
the donor's texture), everything above the brows that the photos do not see (the crown, the back of the head) is
filled from the scalp around it, and what is left of the donor's hair (texels that are grey, darker and
less colourful, or yellower than the donor's skin) is filled with the skin around it. Pick
a donor with short or little hair (22, 45, 56; the donor's glasses are never drawn);
`--grey-hair 0-1` (0) turns the donor's hair grey to white for an older person: the
texels `--bald` would take as hair (outside the face, not the chin and stubble in front of
the ears) keep their strands but are lifted and lose their colour, before the photos go
over them (1 = light grey; strands of the photo's own hair at the hairline stay as they
are); `--hair-colour auto|R,G,B` tints the same texels (not the ears) to another colour,
keeping their strands and shadows, for a person whose hair colour differs from the donor's
(a blond person on a dark-haired donor): `auto` takes it from the front photo just above
the forehead (printed), but blond hair photographs pale, so an explicit colour often looks
better (DT: `225,203,160`; the game's lighting makes hair look yellower than the
preview). With either option the ears' top and back, which the donor's UV layout puts on
hair texels, are painted with the skin of the ear beside them. `--hair-volume <eye
distances>` (0) pushes the scalp out above the forehead for fuller hair than the donor's,
lifting the fringe up and a little back (0.3 is a clear quiff; the face itself does not
move); `--forehead <eye distances>` (0) raises the hairline for a photo whose fringe comes
down over the forehead: the photo also paints the temples where it shows skin there, and
the forehead is stretched up into the hair in the texture (its wrinkles and the photo's
own hairline move with it; 0.3 is a clear change); `--detail 0-2` (0) strengthens the photo's wrinkles, folds and bags under the eyes,
which the resampling and the blend soften (an older face looks younger without them; 1 is
a good start, 2 gets blotchy), only where the front photo sees the face squarely;
`--strength` (1.0) is how far the head moves toward the measured shape (0.5 = half
way); `--pitch <degrees>` turns the face up a little (< 0: down) when it looks down in the
game (the tool prints the face's measured pitch beside the donor's); `--shade 0-1` (0) replaces the photo's broad light and shadow with the donor's (for a
photo with hard light); `--skin` as in `make_face.py`. `--preview` renders the new head
(front, three-quarter, side, and the texture) into the work folder,
`tools\faces\out\<front photo>_head\preview.png` (front, three-quarter, side, back, top
and the texture), so it can be checked before the game. `PD_HEAD_DEBUG=<folder>` writes the
masks that decide where each texel comes from (photos, filled, covered).
The scenario `face-model` shows the last face in a match from both sides.

Needs Blender as well (on the PATH, or `--blender <blender.exe>`); the donor's front render
points are cached in `tools\faces\cache\front_<head>.json`.

## Sharing faces

`faces.toml` lists the faces in slot order (`name`, `donor`, and `female = true` for a
face that should have a woman's voice in a match; without it a face sounds like a man,
whatever its donor head). **Every PC in a match needs
the same `faces.toml` and the same files**: a head number travels online, not the face.
A PC that lacks a face's files draws its donor head instead (never a crash).

For the friends release, add a line per face to `packaging/modpack.txt` (`face 1`); the
release then ships that slot's four files and `faces.toml`.

## Donors

`donors.json` lists the 58 heads a face can be made from, with a short description each.
Each entry has:
- the head's N64 head file (`n64`);
- the XBLA mesh that file links (`mesh`);
- the face texture that mesh draws (`face_texture`);
- the 5 landmarks on that texture (`points`; found by the face detector, or clicked with
  `make_face.py donor <head>`, which shows the texture upright);
- `sunglasses`: 47 of them wear sunglasses, a sub-mesh drawing texture 0x1306 over the
  eyes. Their face textures have eyes painted underneath, and `face_files.py` removes the
  sunglasses from the face's copy of the mesh (`--keep-glasses` keeps them).

`make` uses donor 17 (short dark hair) unless `--donor` says otherwise. The donor
textures and the detector's points on them are cached in `tools\faces\cache`
(gitignored; delete it after changing a donor). Finding a new donor's files is
described in `docs/research/character-customization.md` ("Photo faces").

## The files of face slot i

| File | What |
|---|---|
| `file_<0x2A0 + 2i>.bin` | a copy of the donor's N64 head file, linked to the mesh below |
| `file_<0x2A1 + 2i>.bin` | a copy of the donor's mesh, its face drawing texture slot 0xD20 + i |
| `tex_<0xD20 + i>.bin/.hdr` | the face texture |
| `faces.toml` | the list of faces (shared by all slots) |

`face_files.py` makes them from a texture PNG; `face_files.py <slot> --checker ...` makes a
test-pattern face.
