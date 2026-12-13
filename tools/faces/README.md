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
points clicked by hand.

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

The tool warps the photo so those points land on the donor's, moves its colours toward the
donor's skin, and blends it in with a soft oval (the donor's hair, ears and neck stay). It
writes `alex.png` (the texture as the game stores it, upside down) and `alex_upright.png` to
look at. With `--slot`, `face_files.py` makes the slot's game files, removes the donor's
sunglasses if it has them, and `--install` copies the files and updates `faces.toml` in the
override folder.

Start the game with `pd_file_override` on (a release always reads its mod pack). The faces
are the last entries of the head carousel.

Options: `--skin 0-1` (0.6) is how far the photo's colours move toward the donor's skin:
lower keeps the photo's own tone, but shows a seam at the edge. `--feather` (0.25) is how
soft the oval's edge is.

## Sharing faces

`faces.toml` lists the faces in slot order (`name`, `donor`). **Every PC in a match needs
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
