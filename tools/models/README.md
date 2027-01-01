# tools/models

Tools for getting gun models and textures out of the game's data files, and changed ones back in (with `pd_file_override`, see the research file).

**Important:** on XBLA, the N64 model files hold the skeleton and parts, but the game draws a remastered mesh that each GUNDL node links to (`xblamesh.py`). Edit that mesh to change how a gun looks; edits to the N64 display lists show only with `patch_model.py --n64-render`. Background and addresses: `docs/research/gun-models.md`.

| Tool | What it does |
|---|---|
| `pdunpack\build.bat` | Builds `pdunpack.exe` with the LLVM clang. The LZX decoder comes from the SDK's copy of libmspack. |
| `pdunpack.exe pack <PackedSegFile> <ids\|all> <dir>` | Extracts packed files as `file_XXXX.bin`, inflated and byte-identical to what the game loads (N64 modeldef for models). |
| `pdunpack.exe tex <Textures.raw> <ids\|all> <dir>` | Extracts texture texels as `tex_XXXX.bin`, in the Xenos layout the GPU uses: tiled 8888 or DXT, 16-bit byte-swapped. |
| `gunindex.py <image.bin> <files dir> [-o models.json]` | Lists every gun's high- and low-detail first-person files and their texture numbers. |
| `slot_users.py <files dir> <image.bin> [D00-E9C] [--override <dir>]` | Which stages, models and meshes draw each texture slot, or "free". Run it before a mod takes over a slot. |
| `textures.py <Textures.raw> <tex dir> <png dir> [ids\|all] [--opaque]` | Turns `tex_XXXX.bin` into `tex_XXXX.png` (largest mip only), plus `textures.json` with each texture's format and sizes. |
| `model2gltf.py <file_XXXX.bin> -o gun.glb [--textures <png dir>]` | Converts a gun model to glTF for Blender: one object per GUNDL node (named with its part number), one material per texture, and empties for the joints. Also writes `gun.json` with the parts, and the file offset of every exported vertex (for a later re-import). |
| `patch_model.py <in> <out> [--scale\|--offset PART x y z] [--n64-render] [--pad N]` | Edits an N64 model file in place (test edits; `--n64-render` drops the links to XBLA's meshes so the N64 display lists draw). |
| `xblamesh.py info\|glb\|scale ...` | XBLA's remastered gun meshes (the ones the game actually draws): header and sub-meshes, `.glb` export with the HD texture, and a test edit (scale one bone's vertices). |
| `texpack.py <Textures.raw> <number> <image.png\|--checker> -o tex_XXXX.bin` | A PNG at the texture's stored size -> replacement texels for `override\tex_XXXX.bin` (DXT1, DXT3, DXT5, tiled 8888; base level only). |
| `texpack.py ... --slot <donor>` | Takes over texture slot `<number>` with the donor's format and size (e.g. `--slot 11`, a 256x256 DXT1): also writes `tex_XXXX.hdr`. Mip levels are made unless `--no-mips`. |
| `xbla_format.py` | Reads and writes XBLA mesh files (used by the tools below). |
| `glb2xbla.py <gun.glb> --template-n64 <file> --template-mesh <file> --mesh-id <hex> --file-id <hex> -o <dir>` | A Blender export -> an XBLA mesh file plus a copy of the template N64 model file linked to it. |
| `recolour.py <in.png> <out.png> --skin\|--flash` | Recolours a texture by hue (metal near-white, green details blue; or a green flash red). |
| `blender/roundtrip.py` | Run by Blender (`blender --background --factory-startup --python roundtrip.py -- in.glb out.glb [--stretch AXIS SIGN CUT FACTOR] [--pull X Y Z DX DY DZ RADIUS]`): imports, optionally stretches (everything past a cut) or pulls (the vertices around a point, with a soft falloff), exports glTF for `glb2xbla.py`. |
| `make_phantom.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-bake]` | The Phantom: its model from scratch (`blender/phantom_model.py`: a Skedar launcher with ribs of bone over the soul in its chamber, on the Rocket Launcher's skeleton), the spirit it fires (slots 0xD8A-0xD8B), the Wraith Hands (the Combat Knife with a glowing spectral cyan blade), and the cyan fire of its explosions (the 50 flame frames 0xE1F-0xE50 turned cyan, in slots 0xD50-0xD83 without 0xD72/0xD74). |
| `make_slowgun.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-bake]` | Chronos: its model from scratch (`blender/chronos_model.py`: a barrel frozen as it flies apart behind a plain muzzle, on the Magnum's skeleton) and its violet flash. |
| `make_chameleon.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-bake]` | The Chameleon: its model from scratch (`blender/chameleon_model.py`: a Skedar pistol with green plates and a long silencer, on the silenced Falcon's skeleton). |
| `gun_build.py`, `blender/gun_kit.py` | What the three above share: from a gun's Blender script to its game files, and the shapes, textures and pictures in Blender. `--shape` after a model script's `--` gives quick pictures without a texture. |
| `make_crossbow.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-bake] [--only weapon\|bolt\|detonator]` | The Demolition Bow (the Detonator Crossbow in the code), modelled from scratch on the crossbow's skeletons (`blender/crossbow_model.py`): a compound bow with an open channel; limbs and string bend with the crossbow's joints. Its bolt (`blender/xbow_bolt_model.py`) is a model of its own (0x1AC = file 0x316), the left hand's detonator is `blender/detonator_model.py` in orange. Files 0x310-0x317, slots 0xD95-0xD97 |
| `make_swapmine.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-bake]` | The Swap Mine, modelled from scratch (`blender/swapmine_model.py`): two hooked halves of gunmetal round a lens, a cyan and a magenta line. Its first-person file holds the detonator too. Files 0x287-0x28A, slot 0xD0D |
| `make_drone.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-bake] [--only drone\|launcher\|detonator]` | The Drone, modelled from scratch: the drone that flies (`blender/drone_model.py`, 0x299/0x29A, slot 0xD18; its mesh hangs on node type 0x18, `node_type`), the launcher with the folded drone in it (`blender/drone_launcher_model.py`, 0x271-0x274, slot 0xD19) and the detonator (0x275/0x276, slot 0xD1C). |
| `make_sniper.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-bake]` | The Longshot, modelled from scratch on the Sniper Rifle's skeletons (`blender/longshot_model.py`): fluted barrel, angular scope, skeleton stock. Files 0x28B-0x28E, slot 0xD11 |
| `make_fence.py <work dir> [--blender <blender.exe>] [--install <override>] [--quick] [--no-bake]` | The Arclight MKII ("Thunder Fence" in the code), modelled from scratch on the Devastator's skeletons (`blender/fence_model.py`), and its mines' skin. Writes 0x2CC-0x2CF, 0xD90-0xD91 |
| `make_psg.py <work dir> [--blender <blender.exe>] [--install <override>] [--quick] [--no-bake]` | The PSG, modelled from scratch on the Reaper's skeletons (`blender/psg_model.py`), and its orb's textures. The game code turns its prongs. Writes 0x2C8-0x2CB, 0xD8C-0xD8F |
| `make_pulsar.py <work dir> [--blender <blender.exe>] [--install <override>] [--quick] [--no-bake]` | The Pulsar DD-4E, modelled from scratch on the RC-P120's skeletons (`blender/pulsar_model.py`), its yellow and green shards and waves, and the skins of its orbs. Files 0x2B4-0x2B7, slots 0xD98-0xD9C, 0xD9E-0xD9F |
| `make_hydra.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-bake]` | The Hydra, modelled from scratch on the Callisto's skeletons (`blender/hydra_model.py`): a coiled serpent with three heads, plates with carved scrolls, skinned to the Callisto's joints so the reload moves it. The lights of its charge are drawn by the game code (`PdHydraGunRender`). Files 0x2B8-0x2BB, slot 0xD94 |
| `make_argos.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-bake] [--only launcher\|spider]` | The Argos R1, modelled from scratch: the launcher on the Tranquilizer's skeletons (`blender/argos_model.py`), with the spider's egg in a ring, and the spider (`blender/argos_spider_model.py`), whose shape goes into `src/pd_argos_mesh.h`, because the game code draws it. `argos_spider_model.py -- <dir> --textured --review <N>` saves it for Blender as the game shows it. Files 0x318-0x31B, slots 0xF9B, 0xF9C |
| `make_gas.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-bake]` | The Toxious N5, modelled from scratch on the SuperDragon's skeletons (`blender/gas_model.py`): a white and blue Carrington Institute gun with a clear canister. The gas in the canister is drawn by the game code (`PdGasGunRender`). It also makes the puff, the mine's skin and the green fire. Files 0x2BC-0x2BF, slots 0xD9D, 0xF83-0xF92, 0xD32-0xD3C |
| `make_beetle.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-bake] [--only gun\|loose]` | The Hunter ("Beetle" in the code), on the Mauler's skeletons, and the flying beetle that our code draws (`src/pd_beetle_mesh.h`); both from `blender/beetle_model.py` |
| `make_plasma.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-bake]` | The Plasma Rifle, on the AR34's skeletons: files 0x328-0x32B, textures 0xFA1 and 0xFA2 (the same with dark green lights, for the 2nd function) |
| `make_hijack.py <work dir> --blender <blender.exe>` | The CI Rogue, modelled from scratch on the Cyclone's skeletons (`blender/hijack_model.py`): a steel gun with a claw of three prongs. Two textures, blue lights for Turn and amber ones for Snatch. Files 0x31C-0x31F, slots 0xF98-0xF99. The other options are in the script |
| `make_dart.py <work dir> [--blender <blender.exe>] [--install <override>] [--quick] [--no-bake]` | The Charge Dart Rifle, modelled from scratch on the FarSight's skeleton: `blender/dart_model.py` builds it (with the Shredder's and Gemini's helpers) and bakes its texture; the script also makes its beam, ring and spark textures (0xD84-0xD86). The FarSight's reload brings an orb to the gun, so the model has an electrical intake where the animation takes it in (`PORT`), and the orb is a cell in a copper cage (joint 47). Files 0x2C0-0x2C3 as model 0x1B8, the gun's texture 0xD87. |
| `make_gemini.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-render]` | Gemini, modelled from scratch: `blender/gemini_model.py` builds it from curves in Blender (headless), bakes its colour texture from a detailed version and renders pictures; then the Phoenix's N64 files are copied with the new meshes (first person 0x29B/0x29C, third person and pickup 0x29D/0x29E as model 0x1B5, texture slot 0xD1D). `--quick`: a coarser bake, for trying things. Two things a model from Blender needs: the game reads v upwards (the export flips it), and the texture's empty space must be filled with nearby colour, or it darkens the seams in the small mip levels. |
| `make_shredder.py <work dir> --blender <blender.exe> [--install <override>] [--quick] [--no-bake]` | The Shredder: its bolts and energy wave (slots 0xD24-0xD26), and its model from scratch: `blender/shredder_model.py` builds it from prisms and tubes, bakes four worn materials and painted highlights into one texture (0xD28), on the Shotgun's N64 files (first person 0x2A8/0x2A9, third person and pickup 0x2AA/0x2AB as model 0x116), with blue muzzle flashes (0xD29-0xD2D). |

Notes on what Blender shows:
- The model is in its rest pose. Part 42 is the magazine; part 43 is the reload magazine, which animations move with the hand (on the Mauler it sits beside the gun).
- Objects ending in `_toggle` are parts the game shows only sometimes. Part 90 is the muzzle flash (quads crossing the barrel or silencer); on the Falcon 2, parts 45 and 47 are the scope and the silencer.
- Shiny metal is reflection-mapped (texgen, `0x60000` geometry mode): its material ends in `_reflect`, and its UVs are made from the normals, as a fixed approximation of what the game does per frame.
- Lit surfaces get the game's normals; unlit ones get its vertex colours (`COLOR_0`, e.g. the flash tint).
- Only the translucent pass (`_xlu` materials) uses alpha; PD's opaque pass ignores texture alpha.
- Units are the game's: the Falcon 2 is about 400 units long, and the gun points along +Z.

`<ids>` is `all` or a list of hex ids and ranges, e.g. `377,38D` or `329-32F`. Packed file ids start at 1 (file N = entry N-1); texture numbers start at 0. The game image is `tools/re/out/image.bin` (made by `tools/re/unxex.py`).

Example (everything takes a few seconds):

```
tools\models\pdunpack\build.bat
mkdir F:\Workspace\pd-unpack\files F:\Workspace\pd-unpack\tex
tools\models\pdunpack\pdunpack.exe pack game\DataFiles\PackedSegFile all F:\Workspace\pd-unpack\files
tools\models\pdunpack\pdunpack.exe tex game\DataFiles\Textures.raw all F:\Workspace\pd-unpack\tex
python -I tools\models\gunindex.py tools\re\out\image.bin F:\Workspace\pd-unpack\files -o F:\Workspace\pd-unpack\models.json
python -I tools\re\modeldump.py F:\Workspace\pd-unpack\files\file_0377.bin 05000000
python -I tools\models\textures.py game\DataFiles\Textures.raw F:\Workspace\pd-unpack\tex F:\Workspace\pd-unpack\png all
python -I tools\models\model2gltf.py F:\Workspace\pd-unpack\files\file_0377.bin -o F:\Workspace\pd-unpack\falcon2.glb --textures F:\Workspace\pd-unpack\png
```

Keep the extracted files outside the repository: they are the game's data.

## Making a gun (the workflow proven by the proof gun)

1. **Start from a gun:** `xblamesh.py glb file_09E5.bin -o falcon2.glb --textures <png dir>` (the Falcon 2's first-person mesh; `gunindex.py` and the GUNDL links of the N64 file name the others). In Blender this is an armature (`bone_<n>`) and one object per group (`g<group>_bone<b>`).
2. **Model:** change or replace the objects. Keep the group number at the start of each object's name; a group is a part the game shows or hides (Falcon 2: g0 frame and slide, g1 magazine, g2 reload magazine held by the hand, g3 slide, g4 silencer). Either keep the armature weights, or use rigid objects named `g<group>_bone<n>`: each one moves with bone n. The first-person view is about 1/10 of the N64's units, with the muzzle along +z.
3. **Texture:** name each material `tex_<XXXX>` (+ `_e<0-255>_m0` for shiny metal, the Falcon's is `_e60_m0`). Use a texture slot nobody needs: `texpack.py Textures.raw <slot> gun.png --slot <donor> -o tex_<slot>.bin`, with a donor of the size and format you want (`textures.json` lists them).
4. **Export** glTF 2.0 (.glb) from Blender, then:
   `glb2xbla.py gun.glb --template-n64 file_039C.bin --template-mesh file_09E5.bin --mesh-id 274 --file-id 273 -o out`
   (free ids: any empty PackedSegFile entry, e.g. 0x271-0x276, below 0x1000). Do the same for the third-person mesh with the templates `file_0348.bin` / `file_0842.bin` (unskinned, one group, muzzle along -x, about 8.5x larger).
5. **Serve:** copy `out\*` and the texture files into `game\DataFiles\override\` on every PC, run with `pd_file_override = true`, and give the custom weapon its files in `src/pd_custom_weapons.h` (`model_hi`, `model_lo`, `model_number`, `model_file`). A joined PC logs whether it has the host's files.
