# Custom outfits

New multiplayer bodies made from one of the game's bodies: same model, own textures.
Plan: `docs/plans/outfits.md`. Research: `docs/research/character-customization.md` §6.
Game side: `src/pd_outfits.h` and the `Outfits` hooks in `perfect_dark_config.toml`.

## How an outfit works

Outfit `i` (0-15) is **MP body 64 + i**. It sits left of body 0 in the Character
carousel (Player Setup and Edit Simulant). In the game it behaves exactly as its
**donor** (a game MP body: name, default head, animations, hit boxes). Only the model
is swapped, when a character spawns and in the menu's 3D preview, to the outfit's own
files:

| file                              | what                                                      |
|-----------------------------------|-----------------------------------------------------------|
| `file_<0x2D0 + 2i>.bin`           | the donor's N64 body file, linked to the mesh below       |
| `file_<0x2D1 + 2i>.bin`           | the donor's XBLA mesh, drawing the outfit's textures      |
| `tex_<0xD40 + 4i + k>.bin`/`.hdr` | the outfit's k-th texture (in the donor mesh's order)     |
| `outfits.toml`                    | the list: `[[outfit]] name = ".."  donor = <MP body>`     |

All of them go in the override folder (`game/DataFiles/override`) and need the
`pd_file_override` cvar. **Every PC in a match needs the same outfits** (the body number
goes over the network, the files don't).

## Tools

Run them without python's `-I` flag (they need Pillow and numpy from the user packages).

- `outfit_files.py <slot> --donor <MP body> (--checker | --texture HEX=PNG ...) -o <dir>
  [--name ..] [--install <override folder>]`: makes an outfit's files from upright PNGs
  at the donor texture's size. A texture not given keeps the donor's picture.
  `--checker` is the test pattern of the probe. `--install` copies the files and updates
  `outfits.toml`.
- `donors.json`: the donors known so far (MP body → body id, N64 file).
- `blender_body.py`: Blender renders of a body (front, three-quarter, side, back, chest
  close-up), used by the `--preview` of the outfit scripts.
- `make_adm_coat.py [--slot 0] [--name "ADM coat"] [--preview] [--install <folder>]`:
  ADM's coat, Mr Blonde's (MP body 16) coat in black with a white shirt collar and a
  red tie painted over the turtleneck. Its output goes to `tools/outfits/out/adm_coat`.

## Making a new outfit

1. Export the donor's textures upright: `python tools/models/textures.py <Textures.raw>
   <pd-unpack>/tex <dir> <hex,hex> --opaque`, then flip them top to bottom (the export
   is the game's way up). The mesh's own sub-meshes say which texture is which.
2. Find what each part of a texture is. A Blender render of the body with one texture
   tinted shows it. `make_head.surface_map` gives each texel's 3D point, so a script can
   paint by position on the body (as `make_adm_coat.py` does for the collar and tie).
3. Paint the PNGs, then `outfit_files.py ... --install game/DataFiles/override`.
4. Check: `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -Mute -Scenario
   outfit-check -ExtraArgs pd_file_override` (it expects the outfit in slot 0).

## Limits

- The name shown is the donor's (outfits have no name of their own in the menus yet).
- First person: the hands and sleeves are the donor's own hand model.
- Only textures change: the shape stays the donor's (ADM's collar is painted on the
  turtleneck).
