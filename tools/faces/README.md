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
python -m pip install --user pillow numpy
```

Run `make_face.py` as `python tools\faces\make_face.py ...`, **without** `-I`: `-I` hides
packages installed with `pip --user`. You also need the game unpacked with pdunpack
(`F:\Workspace\pd-unpack`, with `files\` and `tex\`) and the game's `DataFiles\Textures.raw`.

## Making a face

1. Pick a photo: the face straight on, eyes open, even light, nothing covering the face.
   Any size; JPEG or PNG.
2. Run, with a free slot (0-17) and a name:

   ```
   python tools\faces\make_face.py make photos\alex.jpg --donor 17 -o tools\faces\out\alex.png ^
       --unpack F:\Workspace\pd-unpack --raw game\DataFiles\Textures.raw ^
       --slot 1 --name "Alex" --install game\DataFiles\override
   ```

3. A window shows the photo. Drag a box around the face to zoom in on it (Esc zooms back
   out; you can zoom at any time). Then click, in order, the **left eye** (its centre), the
   **right eye**, the **bottom of the nose** (where it meets the upper lip, between the
   nostrils), the **left mouth corner** and the **right mouth corner** ("left" as seen in
   the picture). Right click takes the last point back; Enter accepts.
4. The tool warps the photo so those points land on the donor's, moves its colours toward
   the donor's skin, and blends it in with a soft oval (the donor's hair, ears and neck
   stay). It writes `alex.png` (the texture as the game stores it, upside down) and
   `alex_upright.png` to look at. It prints the points, so `--points x,y,...` can redo it
   without clicking.
5. With `--slot`, `face_files.py` makes the slot's game files and `--install` copies them
   and updates `faces.toml` in the override folder.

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

`donors.json` lists the heads a face can be made from. Each entry has:
- the head's N64 head file (`n64`);
- the XBLA mesh that file links (`mesh`);
- the face texture that mesh draws (`face_texture`);
- the 5 landmarks on that texture (`points`, written by `make_face.py donor <head>`, which
  shows the texture upright to click on).

| Donor | What |
|---|---|
| 17 (default) | generic male, short dark hair |
| 72 | generic male, short dark hair, broader face |
| 63 | generic male; **wears sunglasses** (the photo's eyes don't show) |

Most of the game's heads wear sunglasses: a separate sub-mesh drawing texture 0x1306 over
the eyes. Good donors don't (their mesh draws only the face texture). Finding a
new donor's files is described in `docs/research/character-customization.md` ("Photo
faces").

## The files of face slot i

| File | What |
|---|---|
| `file_<0x2A0 + 2i>.bin` | a copy of the donor's N64 head file, linked to the mesh below |
| `file_<0x2A1 + 2i>.bin` | a copy of the donor's mesh, its face drawing texture slot 0xD20 + i |
| `tex_<0xD20 + i>.bin/.hdr` | the face texture |
| `faces.toml` | the list of faces (shared by all slots) |

`face_files.py` makes them from a texture PNG; `face_files.py <slot> --checker ...` makes a
test-pattern face.
