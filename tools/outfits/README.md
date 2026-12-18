# Custom outfits

New multiplayer bodies made from one of the game's bodies: its skeleton and animations,
with their own textures, name, first-person hands and (optionally) extra geometry.
Plan: `docs/plans/outfits.md`. Research: `docs/research/character-customization.md` §6.
Game side: `src/pd_outfits.h` and the `Outfits` hooks in `perfect_dark_config.toml`.

## How an outfit works

Outfit `i` (0-15) is **MP body 64 + i**. It sits left of body 0 in the Character
carousel (Player Setup and Edit Simulant). In the game it behaves exactly as its
**donor** (a game MP body: default head, animations, hit boxes). What is its own:
the model (swapped when a character spawns and in the menu's 3D preview), the name
(`outfits.toml`, shown in the carousel; it borrows an unused N64 text id) and, when it
has them, the first-person hands (swapped when the player's gun is loaded):

| file                              | what                                                      |
|-----------------------------------|-----------------------------------------------------------|
| `file_<0x2D0 + 2i>.bin`           | the donor's N64 body file, linked to the mesh below       |
| `file_<0x2D1 + 2i>.bin`           | the donor's XBLA mesh, drawing the outfit's textures      |
| `tex_<slot>.bin`/`.hdr` | the outfit's k-th texture (the body's in its mesh's order, then the hands') in its k-th slot: outfit `i` has the `4i`-th to `4i+3`-th **streamed** texture slots from 0xD40 up (0xD42, 0xD72 and 0xD74 are resident and skipped: outfit 0 = 0xD40, 0xD41, 0xD43, 0xD44) |
| `file_<0x2F0 + 2i>.bin`           | (optional) the donor's first-person hands, linked to:     |
| `file_<0x2F1 + 2i>.bin`           | the hands' XBLA mesh, drawing the outfit's hand textures  |
| `outfits.toml`                    | the list: `[[outfit]] name = ".."  donor = <MP body>`     |

All of them go in the override folder (`game/DataFiles/override`) and need the
`pd_file_override` cvar. **Every PC in a match needs the same outfits** (the body number
goes over the network, the files don't).

## Tools

Run them without python's `-I` flag (they need Pillow and numpy from the user packages).

- `outfit_files.py <slot> --donor <MP body> (--checker | --texture HEX=PNG ...) -o <dir>
  [--name ..] [--mesh <mesh.bin>] [--hand-texture HEX=PNG ...] [--install <folder>]`:
  makes an outfit's files from upright PNGs at the donor texture's size. A texture not
  given keeps the donor's picture. `--checker` is the test pattern of the probe.
  `--mesh` takes a reshaped copy of the donor's mesh (same bones and textures).
  `--hand-texture` makes the first-person hands files (only the textures given get the
  outfit's own slots). `--install` copies the files and updates `outfits.toml`.
- `donors.json`: the donors known so far (MP body → body id, N64 file, hands file).
- `blender_body.py`: Blender renders of a body (front, three-quarter, side, back, chest
  close-up), used by the `--preview` of the outfit scripts.
- `make_judge.py [--slot 0] [--name Judge] [--preview] [--install <folder>]`: ADM's
  outfit "Judge" (outfit 0): the FBI agent's (MP body 36) coat and trousers dark, his
  shirt and shoes kept, his blue tie red (its pattern kept), his badge flattened into
  the coat and painted over (the badge is a thin box over a hole in the coat: deleting
  it would show the coat's inside), and dark first-person sleeves. Output in
  `tools/outfits/out/judge`.
- `make_adm_coat.py [--slot 1] [--name "Judge (Blonde)"] [--preview] [--install <folder>]`:
  the first Judge (no longer installed; `make_judge.py` borrows its helpers): Mr Blonde's
  (MP body 16) coat and shoes in black, a white shirt over the turtleneck with **modelled**
  collar points and tie (new triangles laid over the body's surface, each new vertex
  weighted like the body vertex nearest to it), and black first-person sleeves. Its
  output goes to `tools/outfits/out/adm_coat`.
- `make_suits.py [--first-slot 1] [--only navy,grey,tan] [--preview] [--install <folder>]`:
  the President's (MP body 51) three-piece suit in new colours, one outfit per entry of
  its `SUITS` list (name, suit, shirt and tie colours): "Navy Suit" (white shirt, red tie),
  "Grey Suit" (white shirt, blue tie), "Tan Suit" (light blue shirt, burgundy tie), in
  outfits 1-3. Every part keeps its pattern and shading (each texel scaled by its
  brightness over the part's median), so a new suit is one more line in `SUITS`. The
  President's dark brown hands get a lighter skin (`SKIN`): the hand in the body
  texture, the first-person hands (0x152F) and the wrist strip of the sleeve. Output in `tools/outfits/out/suits/<key>`.

## Making a new outfit

1. Export the donor's textures upright: `python tools/models/textures.py <Textures.raw>
   <pd-unpack>/tex <dir> <hex,hex> --opaque`, then flip them top to bottom (the export
   is the game's way up). The mesh's own sub-meshes say which texture is which.
2. Find what each part of a texture is. A Blender render of the body with one texture
   tinted shows it. `make_head.surface_map` gives each texel's 3D point, so a script can
   paint by position on the body (as `make_adm_coat.py` does for the collar and tie).
3. Paint the PNGs, then `outfit_files.py ... --install game/DataFiles/override`. New
   geometry: add triangles to a copy of the mesh (`make_adm_coat.py`'s `Builder` lays
   sheets over the surface) and give it with `--mesh`.
4. Check: `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -Mute -Scenario
   outfit-check -ExtraArgs pd_file_override` (it expects the outfit in slot 0).

## Limits

- The skeleton, animations and hit boxes stay the donor's; geometry can be added but
  the body's own shape is kept (ADM's shirt still has the turtleneck's tube under its
  collar).
- At most 4 textures per outfit (body and hands together).
- The name is only the carousel's (in a match, players show their own names).
