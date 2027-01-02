# Reverse-engineering findings: the address book

Guest addresses, struct offsets and engine behaviour of Perfect Dark XBLA (this build's
`default.xex`), found 2026-11-06 to 2026-12-24 while making the mods.

**Don't read this file whole. Grep it** by address (`0x8212`), function (`sub_82128200`), N64 name
(`chr_damage`) or topic (`explosion`, `beam`, `waypoint`), then read around the hit. Headings list
the topics: `grep -n '^## ' docs/research/re-findings.md`.

How to read it:
- Names follow the N64 decomp (github.com/n64decomp/perfect_dark). `sub_X` = the recompiled function.
  "N64 ~7350" = a line of the matching decomp file. "static" = read from the code, not tested in game.
- `(guess)`, "likely" and `(G)` are unproven. Everything else was seen in the image, the generated
  code or a log at the time, but re-check an address before hooking it.
- Entries are dated and roughly in the order found. Where two disagree, the later one wins.
- More addresses per topic: `docs/research/*.md` (custom-weapons, stage-files, gun-models, simulants,
  character-customization, lighting, mechanics-probes). Hooks already placed, each with a comment:
  `perfect_dark_config.toml`.
- Found 2026-11-06..10 from generated/default (asm comments), the unpacked XEX image (tools/re), runtime logs and the N64 decomp.  Numbering follows the N64 decomp (github.com/n64decomp/perfect_dark).

## Globals

- g_Vars 0x82648BF8 (+0x0C level frame count; +100 players[8] (u32 ptrs); +132 playerstats[] (128 bytes each; stats+112 = the player's config index); +1188 current player; +1192 current player stats; +1196 current player number; +1336 MP match running; the prop array: +1368 maxprops, +1372 props (92 bytes each), +1376 activeprops, +1380 its tail, +1384 freeprops; +1764 MP setup mode; +1768 stage number; +1820 Teams dropdown value in the unused setup list). setCurrentPlayerNum is sub_821F5400. g_MpSetup 0x82641898 (+12 options, bit 0 = One-Hit Kills; +16 scenario; +17 stage; +22 u16 slot mask, bits 0-3 = LOCAL controllers in use (sub_8225E498, sub_821CB8F0/sub_821CB908); +24 weapons[6]; +32 saved-file id).
- **The frame's drawing buffers** (1 MB each since `PdDrawingBuffers`; the game's own were 160 KB with three players, from the size tables 0x825CBC0C (commands) and 0x825CBC2C (corners), a u32 for 1 to 8 players, read by gfx_reset sub_82146F90): corners and matrices, next free place 0x8262BF8C, start/start/end 0x8262BF94; drawing commands, start/start/end 0x8262BFA0; which of the two is in use: byte 0x8262BF88. The allocators (sub_821472B0 corners, sub_821472E0 a matrix, sub_82147310 colours) never check the end, and overrunning crashes: Area 51 with 4 simulants reached 541 KB. `DrawRoomFor` (main.cpp) also guards what the mods draw. A quiet view uses about 30 KB and 16 KB; a beam of light with two strands takes about 5 KB of corners.
- g_MpAllChrPtrs 0x826418C0: after a match, for about the first 4 frames of the next stage, it still lists the freed characters, and their prop pointers (chr+28) are garbage (0x8100FFFC seen). Reading through one crashed joined PCs: check it with `pd::chr::IsProp` (`pd_chr.h`), as `IsLiveChr` does.

## Player config table 0x82641950

- 8 entries of 216 bytes (index < 8 = human, sub_821CF200): +0 display name ("Player N" in a match); +75 (0x4B) the real gamertag (net_player_name), filled only in a network match; +109 signed byte = local pad number, -1 = remote player; +0xCD handicap. In a network match each machine puts ITSELF at cfg 0 (host: cfg0 "Zqhost", cfg1 "Zqclient"; client: the reverse), and player i uses cfg i. In the lobby remote players are NOT in config slots yet. Player defaults (incl. handicap 128): sub_821D0E20.

## Handicap

- sub_821CB7F8 = N64 mp_handicap_to_value (u8 -> multiplier: 0 = 0.1, 127/128 = 1.0, 255 = 10; <127: (h/127)^2*0.9+0.1; >127: t=(h-128)/127+1, 3t^2-2).
- Damage = sub_82128200 (N64 chr_damage). The handicap only affects DAMAGE TAKEN: after switching to the victim (prop type 6 = player), damage /= victim's value (reads at 0x8212922C, 0x82129318).
- The attacker's handicap is never read. The only multiply (0x82128BA4, 0x82128D24) is the shield path, current player's value.
- At each read: r3 = handicap byte, r8 = cfg index*216. Online, each hit is calculated by the SHOOTER's machine with its own table, and nothing sends handicaps between machines (Phoenix self-damage test, 2026-11-10).

## Handicap writers (all write 128 = 100%)

- 0x8225F824 `bl 0x821d0b28` in sub_8225F758, the join path (r3 = slot, r4 = value; sub_821D0B28 = set handicap). It runs on returning to the Combat Simulator screen and was the cause of the reset; fixed by a hook. 0x821CFE68 in sub_821CFDD8 after a profile is deserialised into a slot (sub_821CF4C8, a bitstream reader). 0x821D0E7C in sub_821D0E20 (defaults). sub_821D28A0 at match setup. sub_82260F88's `stb r23,205(r1)` is a stack UI struct, not a handicap.

## Handicaps dialog

- menudialogdef 0x825DE0BC (title 0x54B9, no dialog handler), rows at 0x825DE030: 4 sliders {08 SS 00 00, 00020010, label 0x821D7970, 000000FF, handler 0x821D7860} where byte 1 (SS) = slot, then separator, Restore Defaults (handler 0x821D79B8: writes 128 to slots 0-3 only), end.
- Slider handler ops: 9 get, 6 set, 10 label text, 24 hidden (= slot bit not set in g_MpSetup+22). Label 0x821D7970 returns the config pointer (name at +0).
- Opened by the row 0x825E044C {04000000 00000004 000054B9 00000000 825DE0BC}.

## Game Setup menus (three, title 0x5011)

- Local Multiplayer = def 0x825DEB2C, items 0x825DEB48; Host Match = def 0x825FAF74, items 0x825FAE70 (F3-confirmed). Both have 12 rows + end marker (type 0x1D at index 12): Scenario, Options (handler 0x821E1388), Arena, Weapons, Limits, Simulants (index 5: type 04, text 5019, opens 0x825DE27C), Teams, separator, Load Settings (label fn 0x82281F10), Save Settings (0x821DA260), separator, Finished Setup.
- Differences in Host Match: Teams is a type 0x0C dropdown (handler 0x82281FD0) and Finished Setup's handler is 0x82281F58 (Local: Teams opens 0x825DE444, Finished 0x821DA440).
- The N64-era list is def 0x825E04EC / items 0x825E03C0 (not shown).
- Menu formats: menuitem 20 bytes {u8 type, u8 param (+1), flags u32 (+4), text id or label function (+8), param3 (+12, a callback on some rows, e.g. Scenario 0x821E12A8; not free), handler, or dialog when flags & 0x4 (+16)}. menudialogdef 24 bytes {type, title text id (+4), items (+8), handler (+12), ...}. Handlers get an op code in r3 (6 = selected). The live dialog is at 0x82639B48; its +0 is the def.

## MP weapon slots/spawns (2026-11-12)

- g_MpSetup+24 weapons[6] holds INDICES into g_MpWeapons (47 entries, N64 order; 0 Nothing, 37 Shield (#91), 46 Disabled (#92)). mpGetMpWeaponByLocation = sub_821CC458 (only callers: setupPlaceWeapon sub_821FE370 and the ammo-crate case of setupCreateProps sub_821FFCC8).
- Setup list at *(0x82643838), type byte +3 (8 weapon, 52 end), stride sub_821FD198*4, weapon obj +92 = location 240+L (replaced by the weapon number when placed), +6 pad.
- Pickups are synced online by creation-order prop IDs, so all PCs must agree on slots + shuffle. The game replicates only GunType0-5 (host sub_82290A10, client sub_8228DF58).
- Weapons dialog 0x825DD810 (items 0x825DD748): set dropdown sub_821D53C0, slot rows 3-8 handler sub_821D52F8 (slot in item+12, ops 1/3/6/7); NO Gun Options row in XBLA.
- Weapon set byte 0x82649327 (17 Random Five, 18 Random, 19 Custom).

## Weapon pickups (2026-11-13)

- setupGenericObject sub_821FDCF0 inits a weapon object (type 8) with sub_8221E410 = objInit(obj, file, 0, 0) + prop->type = 4 + sub_8220D778(prop, 0, -1); sub_8220D778 = weaponSetGunfireVisible(prop, visible, room): for gun-skeleton models (file+4 == 0x825E4064) sets model parts 0 and 2 (muzzle flash) visibility, room != -1 also adds a light (sub_821548A8).
- Then sub_8218F3D0 = modelSetScale. setupCreateProps' ammo-crate case makes NO crate when the weapon entry's first ammo quantity (byte 2) is 0. g_Vars+1344 is read by only 8 functions (not a general online flag); no online flag known yet.

## Weapons and custom weapons (2026-11-13..22, detonator crossbow mod; code in src/pd_custom_weapons.h, hooks in perfect_dark_config.toml "Custom weapons")

- g_Weapons 0x825D32C0: exactly 0x5E u32 weapondef pointers (0x00-0x5D), other data right after (cannot grow in place; 38 functions hold its address, so a copy elsewhere is possible: docs/research/next-weapons.md, 7). weapon_find_by_id = sub_82185A10; gset_get_weapondef bounds-checks by the table size. weapondef = N64 struct (0x50 bytes): +0 u16 hi file, +2 lo file (crossbow 0x38D/0x4BA, remote mine 0x393), +0x14 functions[0], +0x18 functions[1], +0x1C/+0x20 ammo, +0x24 aim settings, +0x44 shortname, +0x46 name (text ids), +0x4C flags.
- Crossbow def 0x825D1660 (func0 0x825D15E0 the 1-damage dizzy bolt, type 0x201; func1 0x825D1568 the lethal bolt; names 0x4C21); remote mine def 0x825D0F98 (Detonate funcdef 0x825D0F60).
- Free numbers in MP: 0x51 Hammer, 0x52 Screwdriver (and 0x5B/0x5C) point at the empty placeholder 0x825CE510 (names 0x4C00); solo-only items 0x2D-0x50 (keycards 0x45-0x4C share text 0x4CE4).
- Weapon objects keep their weapon number at obj+92 (+0x5C).
- The NETWORK carries any weapon number (a remote shot of 0x51 replays as 0x51).
- GUN LINE: the game treats weapon numbers 0x01-0x2C (N64 WEAPON_PSYCHOSISGUN; NUM_CYCLEABLE_WEAPONS 45) as guns, above as items. A borrowed number needs these checks passed (hook kinds: "Pass" = jump past the check, no register change; "AsBase" = the compared register gets the base weapon's number, only where it is dead afterwards):
  - Pass: inventory cycle fwd 0x82105F14 r3 -> 0x82105F1C, back 0x82106130 r3 -> 0x82106138 (sub_82105DC8/sub_82105FF0, inv_choose_cycle_*; r3 also picks the weapon, so no swap); "previous weapon" 0x8217C6E4 r25 -> 0x8217C6EC (sub_8217C4A8); weapon wheel (hold Q) = am_assign_weapon_slots sub_82198858 (weapon from sub_821066B8; shows w<66 or 93/68/77): 0x821988D0 r11 -> 0x821988F0, 0x82198A18 r8 -> 0x82198A30.
  - AsBase: weapon switch checks sub_82172308 (fwd: 0x82172368 r10, 0x82172384 r11) / sub_82172408 (back: 0x82172468 r10, 0x82172498 r11), then calls sub_82105DC8/sub_82105FF0; third-person model sub_821F4C68 entry r3 (jump table, `cmplwi r3,87`; crossbow model 0x10D); pickup sound sub_8220C698 entry r3 (`cmpwi r3,45` -> keycard sound); fire paths' crossbow checks `cmplwi r11,27`: local sub_8217F5A0 at 0x8217F9B8, remote replay sub_82171430 at 0x821715E0 (r11 = the shot message's weapon, 144(r1)).
  - Not gun-line (checked, leave): sub_82105C98/D20/63D0/64F0/7108 (all-guns cheat, player+6296), sub_8221CAD8 0x8221CDD4 (text-override pickups only), sub_8222C828/C8C0 (a 2-34 weapon list of some XBLA screen), sub_8221CAD8 = the pickup handler (regular pickups give ANY weapon number).
  - sub_82101298 (loads the models a weapon's shots use) reads g_Weapons[n]->functions: no hook needed.
- PRIMARY/SECONDARY CHOICE: one bit per weapon at player config cfg(216 B)+199, 6 bytes (weapons 1-48, bit = weapon-1), used only for weapons 1-35 (`cmpwi rX,36; bge` after `lbz player+5544`); out of range the switch does nothing (calls the print stub sub_82303F50).
- Bits of weapons 36-48 are unused -> each custom weapon takes one (13 max). 22 range checks (Pass, jump to addr+8) and 22 bit sites (at each `srawi rD,rS,3`, rS = weapon-1 -> the spare bit's index) in sub_820F2988 (input/toggle), sub_8217E4E0, sub_821807A0, sub_82106FE8, sub_821775F0, sub_8217D148, sub_82197AD8, sub_82197E98 (full address lists in perfect_dark_config.toml).
- Lesson: hunt range checks for 36 as well as 34/35.
- NAMES: text = one flat table, slot = bank start (u32s at 0x825F76A8) + index, text id = bank<<9 | index; gun bank 38 has 261 slots (0x4C00-0x4D04); an id beyond a bank's slots lands in the next bank.
- Solo-only items with unique name ids (borrowable): 0x4CE1 (0x42), 0x4CE2 (0x43), 0x4CE3 (0x44 name), 0x4CE5 (0x4E), 0x4CF0 (0x4F), 0x4CE6 (0x50 necklace; used by the Detonator).
- Override with PerfectDarkApp::OverrideText once TextTableLoaded. Pickup messages: weapon_get_pickup_text = sub_8220CD78 (called by the message queue sub_8220CE58) passes the table 0x825E29D0 (86 rows of 16 B {u32 weapon, u16 text, u16 text2, u8 determiners[5], pad}, ends at weapon 0; lookup sub_8220C0F0) in r8 at 0x8220CE30 (hook at 0x8220CE34 swaps in an extended copy).
- The table just before it, 0x825E2880 (20 rows, used by sub_8220C778), is NOT the pickup one.
- MP weapon table entries past the game's 47 ("virtual" indices 47+, heap) via pd::weapons::EntryAddress; the slot dropdown handler (perfect_dark_app.h WeaponSlotRow, ops 1 count / 3 name / 6 picked / 7 shown) lists them after the game's own options (op 3 name via sub_821886E8(text id)).

## Projectiles, mines and explosions (2026-11-13..22, detonator crossbow mod)

- Weapon-object tick = sub_82214A40 (r31 obj, r27 prop, r11 weapon number; obj+98 s16 timer240; obj+64 hidden: owner player in bits 28-31 (the shooter's LOCAL player number on each PC), flag 4 = DELETING).
- Remote-mine branch loc_82214E38 (`cmplwi 34`): explodes EVERY weapon-34 prop whose owner bit is set, no "thrown" check (so level mine pickups, owner bits 0, are hit by each PC's own player 0).
- Bolt branch loc_82215080 (`cmplwi 86`, WEAPON_BOLT); end of the weapon branches 0x82215678 (jump_address_on_true target).
- Bolts: two fire paths make them, local sub_8217F5A0 (from hand attack sub_821FC9D8; bolt made at `bl 0x8221EC10`, result at 0x8217F9D4) and the replay of a remote player's shot sub_82171430 (from queue sub_822B2FE0, 16 x 52 B at 0x82664858; result at 0x821715F4). Every PC makes its own copy of every bolt, at IDENTICAL prop/obj addresses; bolts and mines have prop+48 net id -1 and prop+44 sync id -1. Bolts in a dying player vanish (vanilla).
- Detonate: g_PlayersDetonatingMines 0x82643AE0 (bit per player, cleared every frame), set by player_activate_remote_mine_detonator sub_8220D220(playernum) (callers sub_820F2988 input, sub_821FC9D8 hand attack). XBLA REPLAYS a remote player's press on every PC. (Only the trigger's: the shortcut E+R / pad A+X, 0x820F4A70, sets the bit on that player's own PC alone. Checked 2026-12-28.)
- prop_explode = sub_82205A18(prop r3, type r4); false when explosion_create fails. Explosion types: table 0x825CBC70 (44-byte rows, = N64): 22 Phoenix (blast 100/radius 200/dmg 0.25), 21 SuperDragon grenade (140/270/3.5), 12 (140/280/4), 13 rocket (200/400/4), 17 huge. explosion_create sub_821476E8: 6 slots (MAX_EXPLOSIONS), a slot frees when its explosion ages out (also ticks in rooms far away); refuses with no free slot or when the prop's rooms[0] == -1 (prop+58 s16 rooms; a free prop outside every room can never explode).
- Networked: explosion_create sends a message (sub_822ABB20); receiver sub_822AFA30 reads msg+144 = the source prop's sync id -> sub_821FA840 marks the prop with that id DELETING (walks the list at g_Vars+1376, child +28, next +32; does NOT skip -1) -> sub_8214A048 explosion_create_complex (floor scorch only near the floor: wall scorches show only on the exploding PC).
- So: explode only on the owner's PC (IsLocalPlayer: cfg+109 >= 0), other PCs just delete their copy.
- Scorch marks of an object stuck to a surface use its realrot row 1 (up axis) times bbox ymin. Collision helpers: cd_test_los_oobok_findclosest_autoflags sub_820E4E88 (r3 from, r4 rooms, r5 to, r6 CDTYPE flags; 0 = hit), cd_get_obstacle_pos sub_820DDDC0(pos, line, file), cd_get_obstacle_normal sub_820E7070 (g_CdGeo 0x82629E40); CDTYPE = N64 (BG 0x20, DOORS 0x02, PATHBLOCKER 0x10, OBJS 0x01); model bbox node sub_82202DA8 (bbox ymin +12, zmax +24).
- Guest scratch for calls: ctx.r1-0x400, callee r1 = that - 0x200.
- Host settings to joined PCs: netplay::SetHostBlob / LatestHostBlob (one blob per key, max 192 B; keys in use: docs/handoff.md section 7).

## Models and rendering (2026-11-22, detonator crossbow mod stage 3)

- Projectiles (bolts = weapon 86 objects) go through the same obj_render -> scenario_highlight_prop colour (0x821E1900) as pickups, and through chr_render_attached_object (0x8210A0AC) when stuck in a player: one overlay hook colours both (stage 5 blinking bolts: vary the overlay strength by g_Vars+0x0C).
- g_ModelStates 0x825F42E8, 8 B per model number: {u32 loaded file (0 until loaded), u16 file id, u16 scale}. Crossbow third-person model 0x10D = file 0x360; Hammer 0x198 = file 0x75E. setupLoadModeldef = sub_821FD640(model number): loads via sub_82196A58(file id) and stores at 0x821FD678 (r3 = model, r30 = number*8). Pickups use the MP table entry's model (+6).
- First-person gun files load per equip in the gun loader sub_82170488 (r31 = current player g_Vars+1188): file_load_to_addr(player+5594 file id, 17, buffer r30) at 0x82170520; player+5544 = the weapon being equipped at that point; player+5593 load state, +5600/+5604 memory pointer/remaining. The loaded gun file is UNRELOCATED (pointers 0x05xxxxxx = file offsets); third-person models are relocated to real addresses (GUNDL display lists stay 0x05-relative, base = rodata baseaddr).
- Model file = N64 modeldef {root, skel, parts, s16 numparts, s16 nummatrices, f32 scale, s16 rwdatalen, s16 numtexconfigs, texconfigs}; texconfigs 12 B {s32 texture NUMBER, w, h, level, format, depth, s, t, pad} (textures are separate, loaded by number); guns use GUNDL nodes (type 4: opagdl, xlugdl, baseaddr, vertices, numvertices); display lists are F3D with PD's gSPColor (op 0x07, colour table); the colour tables are mostly packed NORMALS, used with lighting + texgen (geometry 0x60000) -> tinting vertex colours breaks lighting.
- Dumps of 0x38D (crossbow 1st person), 0x360 (3rd person), 0x393 (remote mine 1st person), 0x4E5 are in out\build\win-amd64-release\dumps; parser tools/re/modeldump.py.
- RENDER COLOUR semantics: a model's render colour is NOT a multiplier: its RGB is laid over the model with its alpha as the amount (shown = model*(1-A) + RGB*A). The game's colour is the room's darkness (dark RGB, more alpha when darker). Evidence: Hold the Briefcase highlights green alpha 0x40, a charging Mauler blends towards 0xFF00007F (colour_blend: per channel (a*w + b*(255-w))>>8). To tint: compose overlays (pd::custom::TintRgba).
- Where models get their colour: first-person gun = renderdata.envcolour from gunshadecol (player+5692..5695) in the gun renderer sub_821761F8, stored at 148(r1), all paths join at loc_821767D8 (r29 = hand, its weapon number in its first byte); r28 = the colour from BEFORE the Mauler blend, used for the HANDS (arms; N64 bondgun.c ~8398), so leave it.
- Objects (pickups): obj_render sub_82219F50 builds an s32[4] colour from obj->shadecol and in MP passes it to scenario_highlight_prop = sub_821E1900(prop r3, colour r4) (scenario table 0x825DF8D0, 72-byte rows, highlight slot +40; also called by the chr renderer sub_821130D8).
- Guns held by players are NOT drawn by obj_render: chr_render_attached_object sub_8210A070(prop, renderdata, xlupass, chr) draws attached props with the CHR's renderdata via model_render sub_82194778 (call at 0x8210A0AC, returns to 0x8210A0B0; r31 = the prop, r30 = renderdata). modelrenderdata = N64 layout (+0x0C gdl, +0x30 context, +0x34 envcolour, +0x38 fogcolour = the chr/object colour, +0x3C cullmode); the chr renderer keeps it at 128(r1).

## Poison (thrown combat knife), found 2026-11-11 from asm.txt + N64 decomp chr.c

- the XBLA code matches N64 chr_set_poisoned / chr_tick_poisoned. sub_821093A8 = chr_set_poisoned(chr r3, prop r4): in MP adds 3360 to chr+0x358 (s16 poisoncounter, units of lvupdate240 at g_Vars+52 = 4/frame at 60 fps, so 14 s), sets chr+232 (poisonprop); its 'DoPoison %d' / 'Killing off an attempt to poison a corpse' prints go to a no-op stub (sub_82303F50) and it poisons corpses anyway. sub_82109478 = chr_tick_poisoned: alive -> counter -= lvupdate240, and every 720 (3 s) crossing calls sub_8212DD90 (chr_damage_by_dizziness -> sub_82128200 chr_damage, so the victim's handicap applies) with 1.3 (f32 at 0x82002EE8); dead/dying (chr+7 actiontype 4/5) in MP -> counter capped at 3600 and KEPT (zeroed only with One-Hit Kills, g_MpSetup+12 bit 0); it is reset only in chr_allocate, not on respawn.
- BUT 4J FIXED the respawn part: sub_820FDA68 ('RWI : bondstartnewlife', N64 player_start_new_life) zeroes the respawning player's chr+856 (poison) and chr+728 (blur): `sth r30,856(r11)` at 0x820FDB9C, `sth r30,728(r11)` at 0x820FDBA0 (generated/default/perfect_dark_recomp.2.cpp ~3141).
- N64 player_spawn only reset the blur. The user's tests (online and vs a bot, 2026-11-11) showed no repeat frags, matching this.
- Fix: a midasm hook at 0x820FDB9C with jump_address_on_true = 0x820FDBA0 (pattern: PdHookSkipArcadeLogo).

## Local split-screen (2026-11-11; NOT pursued: the user focuses on netplay only)

- with two pads connected both move player 1's menus and pad 2 cannot join the Combat Simulator. Likely cause (not yet proven by a test): the SDK signs in only user 0; XamUserGetSigninState (rexglue-sdk/src/kernel/xam/xam_user.cpp:74) returns 0 for users 1-3 and XamUserGetSigninInfo returns X_E_NO_SUCH_USER for them.
- The game calls it through sub_82595908 (a bare `b` to the import stub 0x825BB294) from ~25 functions, incl. the Combat Simulator ones sub_8225A6E8/8225AA18/8225AA48/8225AC48 (AC48 loops users and skips those not signed in), sub_8225B6A8, sub_8225D540, sub_8225D850, sub_82260498.
- N64 join logic (menutick.c ~364): pad i pressing START with no menu open joins player i. Pads get SDL slots in connection order (sdl_input_driver.cpp:503).

## Input

- player input step sub_820F2988 (also holds the remote mine's A+B / E+R detonate shortcut: `lwz r10,324(r1)` current weapon, `cmpwi r10,34` at 0x820F3DE8; if passed it stores 264(r1)=1, clears 220/224/156(r1), and later 0x820F4A60-74 clears right hand mode/modenext (player+1664/1668) and calls sub_8220D220; N64 bondmove.c ~1050); right stick X/Y via sub_82187900/sub_82187990 into r1+296/r1+300, passed to sub_820F1D20 at 0x820F2C40. player+296 = aiming mode.
- Mouse look writes vv_theta at player+0x14C. Holding Q steers the Slayer rocket with the mouse.

## Network/SDK

- a host-to-client channel exists: netplay::SetHostValue(u32) / LatestHostValue (rexglue-sdk/include/rex/kernel/xam/netplay.h; clients poll the host on UDP 3076 or via the relay), already used for the music track (src/main.cpp ~564-625). The 784-byte records at 0x82654250 are LOCAL user profiles (indexed 0-3; name at +130), not network players.

## Data files

- PackedSegFile = u32 count (2616) + 16-byte entries {offset, size, compressed size (0 = stored), 0xFFFFFFFF}; XMem LZX compression (sub_822BD2A0); offline decoder: tools/models/pdunpack.
- Text: bank start 0x825F76A8, table pointer 0x825F77D0, text id = bank<<9 | index, lookup sub_821886E8; banks load on demand, so dump text at runtime (GuestTextAddress).
- XStr_Original.cmp loaded by sub_8226C690. PD_CustWeaponList.dat (99 bytes) reader not found. The block at 0x82638470 holds 4 slider bytes put through the handicap curve; purpose unknown.

## Online lobby player list (2026-11-19, runtime scans + write watch, then generated code)

- network object = *(u32*)0x826646D4 (lis -32154 + 18132; used in ~1148 places); records at object +1032, 8 x 48 bytes: +0 byte 1 = in use (records in use come first, join order, host first), +1 flag (sub_822DBD00), +4 ?, +16 XUID (8), +24 gamertag (NUL-terminated). sub_82289AA0(object) rebuilds them EVERY FRAME in the lobby: sub_82284198 clears all 8, then walks the game's player container (*(0x826646D4) -> sub_822D09A8 -> sub_822E0040(.,1), node+20 = player; skips when sub_822D9700(player) != 0) and fills XUID (sub_822D9940) and name.
- Stale records beyond the count keep old names. The object is on the heap (0x40064B90 / other runs differ). In the lobby the slot mask g_MpSetup+22 stays 0x0001 on the host (joined players reach player configs only at match start).
- Handicaps slider handler sub_821D7860: r3 op, r4 item (+1 = slot), r5 data; op 9 *data = cfg[slot]+205, op 6 store, op 10 sprintf the multiplier*100 into *(data+4), op 24 return 1 = hidden (slot bit clear in g_MpSetup+22).
- Label sub_821D7970 returns the cfg (name at +0) or an empty string. Restore Defaults sub_821D79B8 writes 128 to slots 0-3.

## First-person gun engine (2026-11-22, stage 4a research; N64 bondgun.c)

- One gun model per player: bgun_tick_master_load loads hands (handfilenum) -> gun (gset_get_filenum) -> casings into the player's gun memory, then for BOTH hands model_init(&hand->gunmodel, gunctrl.gunmodeldef, ...) + bgun_create_model_cmd_list; the per-hand tick (bgun_tick_hand, N64 ~7350: `modeldef = gunctrl.gunmodeldef`, ammo visibility, gun anims, eject) and the renderer use it for both hands.
- Hands (arms) = a separate hand model per hand, posed by the gun model's matrices (handmodel.matrices = gunmodel.matrices).
- XBLA gun loader sub_82170488 (state byte player+5593; file id +5594; +5596 -> where the modeldef goes; +5600/+5604 -> memory ptr/remaining; texpool at player+5608; +5624..5632 saved fileinfo).
- State 1 (model): file_load_to_addr sub_82197290(id, 17, ptr, size) at 0x82170520 -> file_get_loaded_size sub_82197398 (+0xE00 for textures) -> tex_init_pool sub_8224B5D8(pool, end, remaining) -> model_promote_type_to_pointer sub_82196928(modeldef) -> XBLA extras sub_82194F30(model, player+5580; only if model == player+5576) / sub_82194F20(model) / model_promote_offsets_to_pointers sub_82195498(modeldef, 0x05000000, modeldef) / sub_82194F10() -> state 2.
- State 3 (display lists): modeldef0f1a7560 = sub_821967A0(modeldef, file id, 0x05000000, modeldef, texpool, 0) -> model_allocate_rw_data sub_821957D0(modeldef) -> tex_get_pool_left_pos sub_823544C8(pool) -> memory pointer advanced -> state 4 (loaded).
- (N64 state 2 loads textures with tex_load per texconfig; XBLA's state 2 at loc_821705DC calls sub_8224B5F0, likely tex_load.)
- Gun renderer sub_821761F8 (per hand; r26 = player, r29 = hand): renderdata at 96(r1) (envcolour 148(r1)); gun model instance at hand+900 (model_render sub_82194778 at 0x821769A4), hand model at hand+1332 drawn at 0x821769E4 if gunctrl.handmodeldef (player+5564) is set, after copying the matrices (hand+912 -> hand+1344) and model_update_relations sub_82190DC0.
- Remote mine = a dual-wielding weapon: on equip `if weaponnum == REMOTEMINE: dualwielding = true` (N64 ~5332), both hands weapon 34; the left hand is the DETONATOR by `handnum == HAND_LEFT && weaponnum == REMOTEMINE` checks (N64 ~1106, 2681, 2824: no fire/reload for it; ~4906 aim; ~5531 cycling ignores it; ~7368 isdetonator: position 6.5/-16.5/-16, eject part 0x2A; ~6401 bgun_start_detonate_animation plays var80070200 on the left hand).
- Part visibility per hand comes from the weapondef's gunviscmds (+0x3C, run by bgun_update_ammo_visibility).
- bgun_tick_hand caches a NON-ANIMATING gun's joint matrices once into hands[RIGHT].unk0dd8 (XBLA: flag unk0dd4 player+3580, block player+3584, test `cmpwi r30,0` at 0x821759E8, per-frame path 0x82175AB0) and both hands reuse it: two different models in the hands need the left one to skip it.
- The eject callback (bgun0f0a45d0 = sub_82174208: matrix index global 0x8262E928, callback 0x82630298; part 42 for the detonator, else 55) only acts while a hand ejects.
- Hand state = hand+1540 (N64 hand.state; RELOAD 1), visible = hand+7 (read by the renderer at 0x82176494). bgun_give_max_ammo = sub_8217D6D8(force); inv_give_single_weapon = sub_82107108(weapon).
- Remote mine first-person model file 0x393 (dump in out\build\win-amd64-release\dumps): 4 parts: 0x37 and 0x2A position nodes, 0x28 and 0x29 TOGGLE nodes (the mine and the detonator), 2 position-node trees (hand bones), 37 matrices, 15 texconfigs. Crossbow 0x38D parts: 0x37, 0x42, 0x28, 0x29, 0x2A.
- "Which weapon is this hand holding" (stage 4a, verified by tests): bgun_get_weapon_num(hand) = sub_821722D0 (31 callers) returns the PLAYER's weapon (player+5544) for any hand in use, NOT the hand's own gset; it is also INLINED in ~11 places (pattern `lbz 1640(player+hand*1956)` then `lbz 5544(player); extsb`): 0x821722FC, 0x82174F50 (bgun_tick_hand, r20), 0x82176490, 0x82178AFC, 0x82178C70, 0x82178D24, 0x8217AC6C, 0x8217C008, 0x8217C2FC, 0x8217CCF4, 0x8218071C (toml: PdHookCustomLeftHandWeapon / ...WeaponAddr).
- Any mod giving the two hands different weapons must answer all of them. The idle-crossbow glitch was the shared non-animating matrix cache (0x821759E8 -> skip to 0x82175AB0 for the left hand).
- Final code: src/pd_custom_weapons.h (left_weapon / left_model_file registry fields) + perfect_dark_config.toml "left hand" section.
- Test helpers used in stage 4a, kept in tools/debug-bank/detonator-crossbow.cpp (TEMP_DET): give weapons at match start (inv_give_single_weapon sub_82107108(weapon) + bgun_give_max_ammo sub_8217D6D8(1)); the first `btn b` switch press after a give is ignored. In-match pad mapping for scripts: `btn b` previous weapon, `btn y` next, `btn rb` primary/secondary (or Detonate), `btn x` reload, `trig 0 255 <ms>` fire, `rstick` look.

## Players, shots and hits (2026-11-24, custom weapons research)

- XBLA player = N64 struct player + 8 in the first part (verified from bondstartnewlife sub_820FDA68 and chr_damage): +4 memcampos, +20 memcamroom, +116 vv_manground, +120 vv_ground, +188 prop, +332 vv_theta, +388/+392/+396 bondshotspeed (knockback velocity; chr_damage adds vector*0.75 at 0x8212973C), +792 bondprevpos, +884 bond2 {theta vec, radius +896, pos +900, look +912, up +924}, +5544 weapon, +5546 switchtoweaponnum, +5698/+5700/+5702 floor col/flags/type, +6616 floor room, +6636 vv_eyeheight (prop y = ground + this), +6692 prev theta, camera copy +7112 room / +7128 pos / +7140 look / +7152 up.
- Local player = players[0] on every PC.
- Functions: bg_find_rooms_by_pos sub_820D56C8(pos, inrooms, aboverooms, max, &best) (rooms 140 B each at *(0x8263xxxx), numportals +5, bbox +24..+44); cd_find_ground_at_cyl_ctfril sub_820E7AF8(pos r3, radius f1 (takes r4's slot), rooms r5, floorcol r6, floortype r7, floorflags r8, floorroom r9, r10, stack 84(r1)) returns f1, about -4.29e9 when no floor; prop_deregister_rooms sub_821FA2F8; scenario_choose_spawn_location sub_821E1BF8; bgun_equip_weapon sub_82172258 (XBLA adds a call to sub_82172188); inv_give_single_weapon sub_82107108; bgun_give_max_ammo sub_8217D6D8.
- Float arguments take a GPR slot in this ABI (f1 = arg 2 -> the next int arg is r5).
- Shots: chr_damage sub_82128200 (r3 chr, f1 damage, r5 vector, r6 gset {weapon +0, func +3}, r7 attacker prop, r8 hitpart, r9 damageshield); shot_create sub_821FC8C0 (called 6x by hand_tick_attack sub_821FC9D8; XBLA: when networked (sub_82283D20) and human (sub_821CF200) it builds the shot from the hand's position hand+2516 and the view angles via sub_8217C1E0, else bgun_calculate_player_shot_spread sub_8217BF88), then shot_calculate_hits sub_821FBAA8 (r3 hand, r4 isshooting, r5/r6 2d pos/dir, r7 gunpos3d, r8 gundir3d, f1 distance; uses 300.0 at 0x82000B08 for the laser stream and 65536.0 at 0x82003014), then sub_82171F20 (bgun_set_last_shoot_info); prop_find_aiming_at sub_821FC758. beam_create sub_82182130 (r3 beam, r4 weapon, r5 from, r6 to; N64 beam layout); callers sub_821823A8 (x2, beam_create_for_hand), sub_82118C70, sub_82222C50.
- More (custom weapons research, full list in docs/research/custom-weapons.md on branch weapon-research): player-hit function sub_821274A0 (shooter + network handlers sub_822AE858/sub_822AEA98; knockback 0.75 at 0x821277D4; no weapon number in the message); chr_damage_by_laser sub_8212DDE0 (r3 chr, f1, r5 vec, r6 gset, r7 attacker) kills off screen with credit; chr_damage_by_dizziness sub_8212DD90; gset_get_blur_amount sub_82116010; gset_has_function_flags sub_821866B8; bgun_disarm sub_8217FED0; bmove_dampen_shotspeed sub_820F2098 (cap f12 at 0x820F20CC); beam_render sub_82182A30 (colour join 0x82182C90); g_BoltBeams 0x8262E958; boltbeams_render sub_821844F0; bgun_set_hit_pos sub_821776F0 (player+3004/+4960); world->camera matrix sub_8214B718 (player+5992), cam->world sub_8214B788 (+6004), mtx transform sub_822431A8 / rotate sub_822430C0; autogun_tick sub_82206E58 (sync: send sub_82290770, receive sub_8228DBF0); object tick sub_82227B30; player_launch_slayer_rocket sub_820F9138 (player+620, +16 visionmode); per-player boost player+7324/+7328, bgun_add_boost sub_82178668, move tick sub_820F4D40 (clock x2 for boost); hidden walk speed cfg+0x1C (sub_821030C0/sub_821031C0).
- Laptop sentry: laptop_deploy sub_8221E5C8 (called by sub_821709E8; returns the obj, r31 at 0x8221E934); autogun fields = N64: yzero +96, ymaxleft +100 / ymaxright +104 (±12.56), yrot +108, xzero +116, xrot +120, maxspeed +128, beam ptr +156.
- Ricochet Laser (2026-11-25, full list in docs/research/custom-weapons.md "Implementation notes"): Laser checks bgun_create_fx 0x82174E70 r26, hit sounds 0x82176C64 r7 / 0x821772AC r11, gset_populate 0x821863D4 r8, shot_calculate_hits 0x821FBC0C r10 / 0x821FC268 r11, obj_hit 0x82222608 r11, pickup sound 0x8220C614 r4, beam_create_for_hand 0x82182428 r11 (+0x82182440 r25 beams' weapon, r28 player); beam_tick sub_82183688; g_Fireslots 0x8262E560 (48 B, beam +4); world beam render spot 0x820FC7A4 (after boltbeams_render in player render sub_820FC6E0, r3 gdl); beam_render(gdl, beam, 0, 0). chrdata = N64 offsets (cshield +0x180, fireslots +0x17C, damage +0x100).
- FuncBit hook rule: hook the FIRST use of weapon-1 (clrlwi mask may precede srawi). WEAPON_MPSHIELD 0x5B. Laser beam_create consts: cap 10000, min 500, speed 0.25*len, streak 0.6*len (cap 3000).
- Weapon numbers = N64: 1 Unarmed, 2 Falcon 2, 6 Mauler, 14 Laptop, 19 Shotgun, 20 Reaper, 24 Rocket Launcher, 25 Slayer, 27 Crossbow, 28 Tranquilizer, 29 Laser, 30 Grenade, 31 N-Bomb, 35 Combat Boost.

## Stages and setup loading (2026-11-19, static)

- g_Stages 0x825C2790 (61 x 0x38, N64 layout and N64 file ids; pads +0xC, setup +0xE, mpsetup +0x10); g_StageIndex u32 0x825C1150.
- File id N = PackedSegFile entry N-1 (no remap). file_load_to_new sub_82197200(id, method) -> stage-pool heap buffer; file_load_to_addr sub_82197290; g_FileInfo 0x826302F0 (8 B: loadedsize, allocsize; 4037 entries); g_LoadType byte 0x8262BF84. setup_load_files sub_821FF700 (called by lv_init sub_8218A528): g_Vars+1336 picks mpsetup; setup load bl at 0x821FF7C4 (returns 0x821FF7C8), pads load 0x821FF834. g_StageSetup 0x82643828 (N64 struct: waypoints, waygroups, cover, intro, props (=0x82643838), paths, ailists, padfiledata).
- Setup format = N64 (obj type byte +3, sizes via sub_821FD198, table 0x821FD1CC). N64 solo mp_setup files are empty stubs.

## Arenas

- g_MpArenas 0x825DD560 (17 x 6 B, same as N64, last = Random stage 1). Arena row opens dialog 0x825DDF80, list item handler sub_821DB818 (op1 count fixed 17; writes g_MpSetup+17 at 0x821DB9C8, then publishes via sub_822F0850 if online).
- Name label sub_821DA2C0. Random sub_821D51A0. Parallel tables 0x825FA0F0 (17 stages) / 0x825FA150 (names) read past the end by sub_8227E590/sub_82281160 for unknown stages.
- Online stage = session property +1464: host sub_82290A10 (0x822915D4), client sub_8228DF58 stores at 0x8228E3C8 unchecked; sub_822F0850 range-checks (desc +88/+89, limits unknown).

## Files, archive and Textures.raw (2026-11-25, gun model research; full notes docs/research/gun-models.md)

- archive object 0x82652968 (entry table ptr 0x82652B24, handle 0x82652B2C): sub_822549A0(archive,id) = inflated size, sub_822549C0(archive,id,dest,0) = load (24-slot prefetch cache, else read; XMemDecompress sub_822BD2A0 only if compressed).
- ALL loads use them (file_get_inflated_size sub_821971F0, file_load_to_new sub_82197200, file_load_to_addr sub_82197290; prefetch sub_82254BE0/F00).
- XMem framing: chunk `FF uu uu cc cc`+data or `cc cc`+data (0x8000), joined = one LZX stream, window 17 bits: libmspack lzxd decodes OFFLINE, byte-identical. 989 of 2616 entries stored.
- Gun buffer capacity sub_821701F0 = 150 KB (0x825CD86C); player+5600/+5604 are POINTERS. Textures.raw: u32 count 5747, 52 B 4J records {off, w, h, n64 w, n64 h, inflated, compressed, ..., u16 +50 state 1 resident/2 requested/3 loaded}, 52 B D3D headers, data at 4+104*count; index = texture number; formats 6 (8888 tiled) / 18 DXT1 / 19 / 20 DXT5 (16-bit swapped).
- Manager 0x82655BE0, opened by sub_82262D60 (resident inflate, texels r28 after 0x82262FF4); streaming sub_82263470 (inflate bl at 0x82263614, r29 texels, r30 index*52; then XGOffsetResourceAddress sub_823F4398).
- File 0x7E5 = 5747x8 B flags, not a mapping.

## XBLA gun meshes (2026-11-25, gun model research; docs/research/gun-models.md)

- XBLA draws REMASTERED meshes: each N64 GUNDL node's u16 at +2 = sub-mesh<<12 | XBLA file id (0xFFFF = draw the N64 DL, e.g. muzzle flash part 90); model fix-up sub_82195030 loads it, sub_8226A598 registers (128 x 28 B slots at mgr+124).
- Matches use the LO first-person file (weapondef +2). Falcon 2 0x39C->0x9E5 (hi 0x377->0x9E4), Mauler 0x4CB/0x379->0xA2E/0xA2D, crossbow 0x38D->0x9D2, hands 0x4E5->0x9D0; third person Falcon model 0xF5 = file 0x348 -> 0x842.
- Mesh format: header {nverts, vtx off, idx off, nsub, sub off, nbones, f32 1000, off}, bone mats 48 B at 0x20, sub-mesh {first tri, count, tex | flags<<16}, vertex 48 B {pos, uv, normal, ARGB, 2 weights, 3 bones+count} (36 B unskinned), u16 indices; model space ~N64/10.
- HD textures: Falcon 0x14D1 (512 DXT1), Mauler 0x15D7, crossbow 0x148A, 3rd-person Falcon 0xF93.

## Custom gun models phase 2 (2026-11-26)

- XBLA mesh header +0x1C = group table {first sub, count, bone} (node link group = top 4 bits); sub-mesh word = {u8 env-map index (tex 0xE93+n), u8 reflection strength, u16 texture (bit 15 xlu?)}; draw loop sub_82269470 (group bone -> shader const).
- Vertex skin: up to 3 bones, 2 stored weights; bone matrices = inverse bind. Mips: SDK texture/util.cpp layout (packed tail <=16).
- Texture slot takeover: patch record +20 and headers +2872/+2876 after open (hook 0x8224B84C); XMemDecompress writes the OLD size back through &record+20 (`addi r7,r11,20`), so restore it in the serve hook.
- Third-person model fn sub_821F4C68 returns model number (hook return_on_true). Model 0xF6 (LEEGUN1, file 0x349) is preloaded every run: never point it at an empty entry.

## Winding

- XBLA mesh triangles are clockwise from the front (glTF counter-clockwise): swap corners 2/3 when converting.

## HUD weapon name

- = inventory slot equipcuritem (inv_get_name_id_by_index); a held weapon not in the inventory shows slot 0 "Unarmed" (test scripts: give before equip).

## Borrowed model numbers

- 0xF6 (LEEGUN1) is the MAGSEC 4 third-person/pickup model (weapon 5)! Safe ones are in neither sub_821F4C68 jump table (0x821F4C88, weapons 0-87) nor MP table pickups (entry +6): 0x111 FLASHBANG, 0x116 ECMMINE (both taken since: docs/handoff.md section 7). Others 0x11F-0x123 are projectiles.

## Remote Turret (2026-11-27, full list in docs/research/custom-weapons.md "Remote Turret: implementation notes")

- thrown-projectile maker sub_821709E8 (Laptop check 0x82170B28 r11, laptop_deploy result r3 at 0x82170B34); sentry owner bits (obj+0x40 >> 28) = the owner's player number ON THAT PC, so they differ between PCs (name owners by gamertag); autogun goals 84(r1)=yrot, 88(r1)=xrot; player_tick normal-branch camera call 0x821005E0 (r3 pos stack, r6/r7); bwalk_apply_move_data sub_821044B8 called at 0x820F4498 (its `addi r3` at 0x820F4494: skip from there to 0x820F449C); bgun_tick_gameplay sub_821807A0 called with the local trigger at 0x820F4190 (r3); gun renderer sub_821761F8 (once per frame, &gdl); explosion msg deletes by prop+44 sync id but DEACTIVATES sentries (flags |= 0x10000000); own-laptop pickup sub_822211E8 (li r3,14 at 0x822214B0/C4); Laptop Gun files fp 0x385/0x4C7 -> mesh 0xA22 (tex 0x1591), tp model 0x105 file 0x358 -> mesh 0x855 (tex 0xFC4); model 0x19F scale 4096.
- Player: isdead +224, speedsideways +368, speedforwards +376; hand +3 weaponfunc, +12 triggeron.

## More from the Remote Turret work (2026-11-27; full list docs/research/custom-weapons.md "Engine findings", branch custom-weapon-findings)

- player struct: no shift up to +0xC8 (visionmode +16 u16, devicesactive +196, badrockettime +200), +8 from ~+0xD0 (isdead +224, speedsideways +368, speedforwards +376); ammoheldarr player+6096 (+4/type); hand +3 weaponfunc, +12 triggeron, +544 loadedammo[2], +1540 state; player +208 bondactivateorreload is NOT set by the port's Reload button.
- MP ammo crates only have slots for ammo types 1-19 (setup.c priammotype < 20; the way round it: "Ammo crates" below); AMMOTYPE_DART 0x11 used by no weapon; weapon_get_pickup_ammo_qty sub_8220CB10 (exit 0x8220CD60, r3 rounds, r31 weapon obj) gives 1 round for unknown types; g_AmmoTypes 0x825CDAA8 (12 B, s32 capacity = reserve max); ammodef +0 type +4 casing +8 s16 clip +0xC reload anim +0x10 flags; AMMOFLAG_NORESERVE makes bgun_set_ammo_quantity ADD to the clip; get ammo qty by weapon sub_82177A50 / by type sub_821778A8 (clip+reserve); bgun_reload_if_possible sub_8217CCA8 (from level tick sub_8218AB68).
- **The weapon that comes with ammo**: sub_8220C8B0(type, quantity, sound, message), called for every pickup (sub_8221CAD8), also gives the weapon of a thrown weapon's ammo type: 7 -> 0x1E, 9 -> 0x1A, 12 -> 0x22, 13 -> 0x21, 14 -> 0x20, 18 -> 0x1F, 20 -> 0x31, 21 -> 0x23, 30 -> 0x57, 32 -> 0x35. Types 30 (Thunder Fence) and 32 (Hijack) are ours in multiplayer: `PdHookAmmoWithoutWeapon` (0x8220C9B4) skips the rest of the list for them.
- **Muzzle flashes** are pictures of each gun's own: the Falcon 2 0x325-0x328 (yellow), the CMP150 and the Laptop Gun 0x3E1-0x3E8 (orange).
- Throw without DISCARDWEAPON needs ammoindex >= 0 (loadedammo[ammoindex]--). Special funcdef with unknown special number = a no-op function the mod can drive.
- Local trigger -> bgun_tick_gameplay at 0x820F4190 (r3); toggle step reads trigger 0 once. Camera call normal branch 0x821005E0 (r3 pos stack, r6/r7); walk apply call 0x820F4498 (skip 0x820F4494 -> 0x820F449C); gun renderer sub_821761F8 (hands block 0x821769A8..0x821769EC); weapondef view pos +0x2C/+0x30/+0x34 read every frame; own body drawn only for camera mode 2/Slayer: sub_820FD4A8 at 0x820FD6C4 (r11 cam mode, r30 player); Slayer interlace: lv render 0x8218BA40, sounds 0x8218A4B8; visionmode 3 = one frame of static; held gun 3rd person: 0x8210A0A8 (r31 prop, r28 chr) -> 0x8210A0B0; OBJFLAG2_INVISIBLE 0x80000 local-only hide; cloak = devicesactive |= 0x40 + cloak ammo (type 0x14), syncs online (CHRHFLAG_CLOAKED 0x20000000 at chr+0x14).
- Autogun: owner bits differ between PCs (see above); goals 84(r1)=yrot 88(r1)=xrot world angles; autogun_tick_shoot sub_82207DC0 fires from barrel tips only on screen, shot start 168(r1) at 0x82208058; explosion msg deactivates (not deletes) sentries by prop+44 sync id; sentry model gun turns about the wrong axis on sloped surfaces (engine limit).
- Mesh: v runs up, triangles clockwise; parts can be added in Python via xbla_format.py. Model 0x19F free in MP but scale 4096.
- Scripts: btn x = Reload, cannot "use" objects.

## Slow Gun static research (2026-11-28, docs/research/custom-weapons.md "Slow Gun: static research")

- hit BLUR CODE = chr_damage r31 (28->1, 86->2, 31->3 with func flag 512) passed as r10 to the hit SEND sub_822ABD68 (bl 0x8212A598; gset r22); receivers read it in sub_821274A0 at 0x821278C0 (lbz r10,375(r1); 1-3 add blur to chr+728 of r28), shooter's own call 0x8212A760 passes 0.
- Mauler checks (cmplwi 6): gset_populate 0x82186370 r8, gset_get_damage sub_821864A8 0x82186540 r9, bgun_tick_gameplay2 sub_8217CD40 0x8217CED0 r11 (-> bgun_tick_mauler_charge sub_82175F98), can-fire-again sub_82179A40 0x82179C60 r10, shot sound sub_82179620 0x821799B4 r10, beam_create_for_hand 0x8218245C r11 / 0x821825F8 r6; bgun_create_fx switch starts 0x82174E38 (r26; existing AsBase 0x82174E70 only sees >28).
- Charge: hand+572 float 0-5 (=mm_lasertype union), rate 0.05*freal, drain loadedammo[0] (hand+544) at 0x821760A4. GUN CLOCK: per-hand tick sub_82174EC8 <- bgun_tick_gameplay2 <- sub_820FC6E0 at 0x820FC798 (outside the move tick's boost window 0x820F4DB0..0x820F56C4).
- Mouse look online = port's OnMouseLookDelta (net_look_theta_). Magnum fp lo 0x4BD -> mesh 0x9DA (tex 0x14BE, 7 groups), tp model 0xF8 file 0x34B -> mesh 0x83C; free model 0x1A1 (door decoder; 0x13 used by Hack That Mac).

## Chameleon (2026-11-29, docs/research/custom-weapons.md "Chameleon")

- Farsight wall skip in shot_calculate_hits 0x821FBD6C (`cmplwi r10,22`, gset at 328(r1)) -> jump 0x821FBF34 skips all wall code; the game hit test still only sees on-screen players.
- View mode in bgun_tick_gameplay2 sub_8217CD40: scanner branch 0x8217CE00 (r9=0, r29=2), else 0x8217CE50, join 0x8217CECC; player+16 visionmode, ecol +601..603, epcol +632..634.
- X-ray range stores in sub_820D9270: +36 at 0x820D93A4, +40 at 0x820D9400 (Felicity 400). RCP120 cloak: device 0x80 (player+196); gun tick 0x8217CF08..0x8217D0D4 (`cmplwi r11,13` 0x8217CF2C, clear on other weapon 0x8217D018); chr tick sub_82108BD0 `cmplwi r9,13` 0x8210904C; chr_uncloak_temporarily sub_82108B90 (120 frames at 0x82108BB4, chr+730); chr_get_cloak_alpha sub_821092E8 (exit 0x82109394; chr+737 bit0 finished, bits1-7 frac).
- XBLA RCP120 secondary is an auto SHOT (type 0x101) named Cloak, not a special. hand_tick_attack switch 0x821FCB00 (r26 type, r27 weapon).
- Gun renderer skips the gun in X-ray at 0x8217627C (-> 0x821762C0 draws it). Radar sub_821F5D10 cloak check 0x821F5FB8. Weapon 3 = silenced Falcon (4 = scope): fp 0x39C/mesh 0x9E5 (sub 7 silencer), tp model 0xFB file 0x34E mesh 0x844, tex 0x14D1/0xF93.
- MODEL_XRAYSPECS 0x19E free in MP.

## Hook context lesson (2026-11-30, weapon fixes)

- HookContext() is the guest THREAD's context (ThreadState), not the PPCContext copy our native code passes to a game function (`PPCContext call = ctx; sub_X(call, base)`).
- A hook reached inside such a call (e.g. chr_damage entry reached from RicoDamage/poison) sees the OUTER registers via HookContext(): a TEMP hook crashed on chr = 1.
- Hooks that may run inside our own calls must take their registers as arguments (toml `registers`). chr_set_shield = sub_821169C0 (r3 chr, f1 amount; also shows the health bar).
- Boost tick sub_821787E0 sets GLOBAL g_Vars+1684/+1676 (speedpillon/time) while any player is boosted. beam_render arg3 (r5) = tex_select z-buffer flag. shot_calculate_hits: Stream range 300.0 -> f27 at 0x821FBC6C (Stream-only path from 0x821FBC74; f27 also at 0x821FC048/0x821FC6E0).
- Player hit message (sub_822ABD68 at 0x8212A598): f1 damage, f2 health amount (damage x 0.125); MP player hits showed no hitpart multiplier.

## Stage files and custom maps (2026-12-01, step 0; full notes docs/research/stage-files.md)

- XBLA bg/tiles/pads = N64 formats (all 16 arenas round-trip in tools/maps/pdmap). Room DLs are pure N64 GBI (no remastered meshes). Vertex = 12 bytes. Mostly raw, but Pipes/G5/Sewers/Base/Car Park/Ravine have rzip (1173) parts.
- g_Stages +0x00 = stage NUMBER (N64 STAGE_*), not the decomp comment index: Felicity 0x43, Complex 0x1F, Temple 0x25, Base 0x39, Grid 0x47, etc. (pdmap/stages.py).
- Free slots (stub files, own files, scale 1): 0x3A (MP2: bg 0x2A, tiles 0x1E8, pads 0x1E7, setup 0x1E5, mp 0x1E6), 0x3E, 0x3F, 0x40, 0x46, 0x48-0x4B. Avoid 0x24/0x2B (shared), 0x36 (scale 0.1), 0x4C (0.5).
- Gravity: walk tick sub_821032A0; player +116 vv_manground, +120 vv_ground, +128 bdeltapos.y (vertical speed per 60 Hz frame); gravity f32 0x82002C7C (0.2778); at 0x821039C0 f13 = gravity, r11 = player (new fall speed at 0x821039C8). Falling > 4 s kills.

## Waypoints and walking (2026-12-03, custom maps step 6)

- waypoints at g_StageSetup 0x82643828 (16 B: pad, neighbours ptr, group, step); route builder sub_821EFC48 floods steps from the start with sub_821EFB88 (skips neighbours flagged 0x8000) and walks back from the goal with sub_821EF9B8 (skips 0x4000); a neighbour listed on one end only -> NULL deref.
- Vanilla one-way links: start lists end|0x4000, end lists start|0x8000 (waygroups the same). Walk tick sub_821032A0: gravity 0.2778 (f32 0x82002C7C) in f13 at 0x821039C0; player +116 feet (manground), +120 ground, +128 vertical speed per 60th, +388 knockback velocity. chr_move_to_pos sub_8211E9D8 (r3 chr, r4 pos, r5 rooms, f1 angle, r7 force); bg_find_rooms_by_pos sub_820D56C8.

## XBLA skies (2026-12-03, custom maps, commit 8f39a02)

- the N64 env tables (fog 0x825C1288 44 B, no-fog 0x825C14F0 56 B, live env 0x825C1180) do NOT decide the XBLA sky. Sky renderer sub_8223B0C8: classic path only if byte 0x82656744 set; else draws the remastered skybox at *(0x82644720) (read every frame). lv_init sub_8218A528 -> sub_8223AF80 stores stage at 0x826446A4, then the skybox from sub_822397C8 (switch on stage 9..79, jump table 0x822397EC) with stw at 0x8223AFC8 (hook PdHookMapSky). 9 skyboxes 0x825E9F58..0x825E9F98 (table with looks in docs/research/stage-files.md); default 0x82644750 = none (black), incl. custom slots.
- Arena table g_MpArenas rows: Villa 0x45 = row 11, Felicity 0x43 = row 15.

## Map mechanics found in the Atrium rework (2026-12-03)

- ladder = collision tile flags 0x5E + drawn quad tex 0xE3 at 0.64 texels/unit (Warehouse), bots climb via linked foot/top waypoints; manual sliding door = Grid's door without DOORFLAG_AUTOMATIC, opens with Use (gamepad A / key E; test pipe `btn a`), slow (~3 s); Grid's glass object lies flat with pad up=(0,1,0) (breakable skylight). Details: docs/research/stage-files.md.

## Swap gun findings (2026-12-04, branch swap-gun; details in docs/research/custom-weapons.md "Swap gun")

- hit message flags = disarm 1 bit (+138) + blur code 2 bits (+139) + two 1-bit flags (+136/+137) + 8-bit quantised floats; blur codes set at 0x8212A530 (28 Tranq=1, 86 bolt=2, 31 N-Bomb=3); (1,0) = Unarmed disarm punch (also simulants').
- Detonate press sub_8220D220(player) = sets bit in g_PlayersDetonatingMines 0x82643AE0; callers 0x820F4A70 (local input/E+R) and hand fire dispatch sub_821FC9D8 0x821FCC74 (replays remote presses on every PC); hook `or r11,r7,r11` 0x8220D24C (r7 bit, r31 player). player_die = sub_820FE100 (chr+236 lastshooter / +238 timeshooter, N64 offsets); player_die_by_shooter = sub_820FD1F0 (r3 shooter, runs on the dying player's own PC for every death incl. falls; records via sub_82181D88 and sends sub_822ABF30; hook 0x820FD200 rewrites credit - verified). bgun_disarm sub_8217FED0(r3 attacker prop, r4 0=drop). bot_disarm 0x820C3DF0(chr, attacker prop).
- Object prop = obj+20. Bolt timer240 (obj+98): -1 flying, 13->1 landed. Remote players' positions arrive smoothed (a teleport = several steps <200 units).
- Callisto = weapon 12: fp lo 0x4C6 -> mesh 0xA1C (tex 0x1574), tp model 0x103 = file 0x356 -> mesh 0x84F (tex 0xFB4, same atlas layout); weapon->tp model jump table 0x821F4C88 (sub_821F4C68). Fp joints: 33 body, 35/36 shell sides, 37/38 belly sides, 39 back, 40-42 orb (their moves in a reload: custom-weapons.md, Hydra).
- Meshes: game reads v UP (PNG row = (1-v)*h; Blender shows it flipped); new parts need ONE constant UV per part (UVs spanning a small patch -> tiny mip -> black).
- Text ids L_GUN_140 0x4C8C / L_GUN_141 0x4C8D used (Tag/Swap).

## Simulants online (2026-12-05, static; details + address table in docs/research/simulants.md)

- bot_tick sub_820C9150 branches at 0x820C9248: owner (host) -> bot_tick_unpaused (call 0x820C926C, returns 0x820C9270); puppet -> 0x820C97DC (reads weapon/firing/dual via sub_822884A8 fields +2936/+3020/+3104, run/stand from movement at 0x820C99E0).
- Movement sync sub_822901B0 (pos +1284, velocity +1368, angles +1452/+1536 16-bit, flags +1620). sub_821CF2C0(chr) = this PC owns it; sub_821CF200(mp num) = remote.
- Sim config +111 personality, +112 difficulty; g_BotDifficulties 0x825C07B8 (6 x 32 B); bot_calculate_max_speed sub_820C3A08; botcmd_tick_dist_mode sub_820CA5E8 (guess); bot_choose_general_target sub_820C46C0 (guess).

## Sniper research (2026-12-06, static)

- chr_damage hit part 8 = HEAD (x4, loc_82129160), 15 = TORSO (x2); 200/201 -> torso; 100/110 -> 0; applies to MP players (before the player branch 0x821291F0). chr_test_hit sub_82113B98, hit_create sub_821F8078, chr_hit sub_8210BB58 (hit r4 at 0x821FC0B4, hitpart hit+8).
- Sniper weapondef 0x825D1A30 (func0 0x825D19C8: recovery 16, dmg 1.2, sound 0x8058, penetration 1; func1 0x825D1A08 crouch special; aimsettings 0x825D19A8 flags 5).
- Zoom: gunzoomfovs[3] player+5916 (sniper idx 0), zoominfovy +6256; gset_get_gun_zoom_fov sub_82185DD0, zoom_out sub_82185E98 / zoom_in sub_82185F88 (called 0x820F4248/0x820F425C in sub_820F2988); final fov -> player_tween_fov_y at 0x820F4450; zoom = 60/fov.
- Aim mode player+296. Spread final f31 at 0x8217C064 (sub_8217BF88). Online f30 at 0x8217C358 (sub_8217C1E0), simulants sub_82171D10; all read the function's +0x20, and take a quarter for the first bullet of a burst when the weapon's aim settings (def +0x24) have flag 4 at +0x1C. Local trigger -> bgun_tick_gameplay 0x820F4190 (r3). Glass: obj_attachment_test_hit sub_8220B618, obj_hit sub_822222B0, obj_damage sub_82220930 (glass branch 0x82220CBC), glass_destroy sub_8220B388; hit loop 0x821FC030..0x821FC194, hits[] r1+364 stride 104, penetration 360(r1).
- Shot sound getter sub_82186628 (funcdef +0x3A), snd_start call 0x82179998. IR scanner = devicesactive bit 0x08 (player+196, inhibit +7292): HUD render sub_820FC6E0 NV branch 0x820FC8CC / IR 0x820FC928; chr_render IR red 0x82113500, cloak skip 0x8211331C; goggle globals 0x8262CA8C..; player_draw_fade sub_820F7B50; sky_set_overexposure sub_8223AA70.

## Laser sight (2026-12-07, sniper mod; static + one netplay peek)

- lasersight.c: 4 slots of 72 B at 0x8262EAD8 (id -1 = free; ids = hand numbers 0/1); lasersight_exists sub_82184658(id, &index), set_beam sub_821853C8(id, r4, near, far), set_dot sub_821854B0(id, pos, rot), free sub_82185560(id), init sub_821855D8; render dot sub_821846C8 (from player render sub_820FC6E0 at 0x820FC7B4, after the gun renderer), render beam sub_82184D80 (gun renderer sub_821761F8 at 0x821763E8). bgun_update_lasersight = sub_82173620(hand, modeldef, handnum, mtxs): needs gun-model PART 52 (model_get_part sub_8218EE28; returns if missing); X-ray (devices bit 0x02) takes another path; dot from hand+1716 flag, pos/rot hand+1720..1740 (set by sub_82177750).
- Gate in sub_82174EC8 at 0x82175F24: PLAYERCOUNT sub_821F51B8() == 1 AND byte 0x8264BA88 != 1 AND hand visible (hand+7) AND weapon r20 in 2..4 (Falcon 2 variants), else lasersight_free; same count/flag gate before the beam render at 0x821763C8.
- PLAYERCOUNT in netplay (g_Vars+1744 = 1) returns byte g_Vars+1818 = the number of players in the match (2 in a 2-PC match): so online the Falcon's laser is OFF; peeked 0x8264BA88 = 0.
- Holder-only: nothing networked, other players never see it.

## Cuckoo (2026-12-16; full list in docs/research/custom-weapons.md "Cuckoo")

- explosions hurt PLAYERS only on the owner player's PC (others: objects only) -> own the blast locally and rewrite the player-hit messages' attacker (hook 0x8212A598, r3); explosion source "none" = -2 (sub_821FA840 doesn't skip -1); melee hits run chr_damage on BOTH attacker's and victim's PCs; thrown sync id is -1 at make time. inv_give_single_weapon sub_82107108, bgun_equip_weapon sub_82172258, inv_remove_item_by_num sub_82107298, chr_damage_by_dizziness sub_8212DD90, explosion_create_complex sub_8214A048; bots: botinv_give_single_weapon sub_820CB078, switch sub_820CBC58, remove sub_820CAF98, botinv_tick sub_820CC318; death drop loop 0x82221C94 (skip -> 0x82221D50).
- Model numbers 0x195/0x197/0x198 are weapon TP models (NOT free); free taken: 0x1A2/0x1A4/0x1A6; files 0x28F-0x298, slots 0xD13-0xD17 taken.
- The game draws the Combat Knife from a LOW MIP: small colour spots blur -> colour new parts by vertex colour over a big white square.

## Explosion fire + texture streaming (2026-12-18, Phantom)

- explosion_render sub_8214A1A8 frame loop 0x8214A500: two `lwz r11,-26204(r26)` (0x8214A500/0x8214A51C) = table ptr 0x826499A4 -> 0x825F2D30, 50 pairs of u32 texture numbers 0xE1F-0xE50 (resident), set with gfx 0xA5 (sub_82250250: w0 = 0xA5010000 | slot<<17 | texnum); r23 = explosion, its type at +980. tex_request = sub_82263688(mgr 0x82655BE0, number): state 0 -> 2 + stream (sub_82263470), aged 4/5/6 -> 3; record states age 3->4->5->6->0 (sub_82262AE8). sub_8224B5F0/B618/B670/B7A0/B7C0 only mark the u8 table *(0x8264A344) (texture-use recorder, sub_8224B8E8 writes/reads a file).
- Explosion record (prop+4): +0 its prop, 40 balls of 24 bytes from +16 (pos f32[3], size +12, turn +16, frame s16 at record+36+24i, 0 = none, box u8 +22), age s16 +976, type +980, boxes that cut the balls off: count u8 +983, 28 bytes each from +1008. Tick sub_821491E0: from age 8 until the duration, each frame 1 + rate * age / duration new balls in free places. Table row: +0/+4 half width/height of the box they appear in, +8/+0xC its growth a tick, +0x10 ball size, +0x18 damage radius, +0x1C s16 duration (XBLA: a quarter of the N64's), +0x1E s16 rate, +0x20 flare speed, +0x24 u8 smoke, +0x26 u16 sound, +0x28 damage (2026-12-29).
- Record +12/+16 = N64 w/h scale the N64 UVs. Projectile tick = sub_82223548, called from the object tick sub_82227B30 at 0x822284B0 (r26 obj; weapon tick after it).
- Drawing of a remastered mesh sub_82269470: r27 = the mesh's header at 0x822694D0 (+20 = joints, 0 = a stiff piece, as third-person guns are); it uploads only the joints from the group's bone onwards, at most 38, so a part on a lower joint isn't drawn (2027-01-01); each sub-mesh's texture is bound at `bl 0x8226B128` 0x82269DA0 (r5 = number): another number there gives a gun another texture (2026-12-28, the Scorpion). It must have been asked for with tex_request, and its record's u16 +50 be 3 (loaded).
- Resident textures in 0xD00-0xFFF: 0xD42, 0xD72, 0xD74, 0xDA0-0xDA5, 0xDB7-0xE9C.
- Drone (2026-12-20, docs/research/custom-weapons.md "Drone"): obj_free_permanently sub_822129C8(obj,1,0) (prop_explode does NOT free an autogun); explosion_create_complex sub_8214A048 hook point 0x8214A0A0 (r31 src prop, r30 pos, r29 type, r26 g_ExplosionTypes entry: +0x18 damageradius, +0x28 damage; explosions don't touch obj+0x4C); chr_compare_teams sub_8211DB50 (2 = enemies); player health = player+228 bondhealth (chr+256 stays 0 for players); Laser blast sound SFXMAP_8043 (funcdef +0x3A), stream has none (loop SFX 0x8065 by handle); ps_create sub_8222B0E8; leavers keep their player slot.

## Simulant count online: why 12 characters is the limit (2026-12-11)

- Data is sized for 8 simulants: configs 0x826414F8 (8 x 116 B); u16 slot mask g_MpSetup+22 bits 4-11; u32 mask 0x82641478 bits 8-15 (net numbers 8+slot). Simulants dialog 0x825DE27C, 8 slot rows (handler sub_821D83F0; rows 4-7 hidden at 0x821D841C).
- Unlock gate = MPFEATURE_8BOTS (0x40) through challenge_is_feature_unlocked sub_8219C168: mp_has_unused_bot_slots sub_821CEC70, allocation sub_821D1550 (runs on EVERY PC).
- The 4-simulant trim that broke online matches is inlined in sub_8219C850 (0x8219CA44-0x8219CA68): it reads byte 0x826382E0 bit 0 directly. Fixed by PdHookKeepEightSims (0x8219CA5C -> 0x8219CA6C).
- Online cap: sub_8227F650 at 0x8227F9FC removes simulants when players (sub_82288F50) + simulants (sub_821CEC28, which miscounts: 0 or 8) > 12. Second cap: sub_822BD998 (from sub_822BE0B8). 12 is an engine limit (per-character arrays [12]; compact index sub_821CE5A0): going past it is not feasible.

## Weapon pickups that respawn as something else (2026-11-13)

- propEnable = 0x821F7518 (leaf, r3 = prop, prop+1 |= 4), then sub_821FA2C8: called by the host's object tick (sub_822196D8, loc_82219884) and by the client's respawn message handler (sub_822B06F8). Skip it while the level frame (g_Vars+0x0C) is 0: the stage is being made.
- Swapping a pickup's weapon: new model from sub_8218E648(g_ModelStates entry's file), old one freed with sub_8218E0D8; the final scale (model+20) is also BAKED into the object's 3x3 matrix obj+28 (sub_822438C8, sub_82212470 -> sub_82242E10), so scale that too, and move prop+8 y by the change in floor lift (sub_82212550), or pickups grow and float.
- Ammo crate = setup object type 20: 19 slots at +92 {u16 model, u16 quantity}; it belongs to the weapon object placed just before it.

## Ammo crates: who reads the slots (2026-12-26)

- Every loop over a crate's slots uses the slot's number as the ammo type: setupCreateProps (fill 0x8220084C-0x8220089C, models 0x822008C8), obj_test_for_pickup sub_8221D290 (0x8221D724), the player's pickup sub_8221CAD8 (0x8221CC50, gives through ammo_handle_pickup sub_8220C8B0(type, rounds, sound, message)), bot_pickup_prop sub_820C2A28 (0x820C2BD4, botact_give_ammo_by_type sub_820CCDD0), bot_test_prop_for_pickup sub_820C2E50 (0x820C316C), bot_find_pickup sub_820C54A0 (0x820C575C), botinv_give_prop sub_820CB188 (0x820CB20C), and the shot-open crate in sub_82220930 (0x82220DBC, needs a slot model: multiplayer crates have none).
- Everything past the slots takes types up to 0x20: ammo held (players and simulants), bot_find_pickup's lists (36 entries), g_AmmoTypes, the message's name table.
- All 364 crates in the stage files have 19 empty slots ({0xFFFF, 0}). botact_get_weapon_by_ammo_type = sub_820CD188 (types 7-18 only, 0 for a gun's ammo). A prop's +2 s16 = its time to come back in 60ths (1200 when taken), +1 bit 0x04 = it is there (propEnable); in obj_tick sub_822196D8 a joined PC waits for the host's message (0x82219884).
- Props out of sight are paused (prop_pause; g_Vars+1400 = the first paused one; prop+81 bit 0x10 = active) and not ticked, so their time doesn't run. prop_execute_tick_operation sub_821FA9F8 wakes a taken one with prop_unpause sub_821F89E0; the network handlers (sub_822B06F8, sub_822B1228, sub_822B1F00) don't: fixed by PdHookRemotePickupTaken.

## The view's height and sliding doors (2026-12-27, src/pd_game_fixes.h)

- struct player: +116 feet, +120 floor, +128 fall speed (up is positive), landing dip +136 (height) / +140 (sum) / +144 (time) / +148 (fall), +172/+176 crouch, +180 crouch offset, +948 head animation (-1 while dying), +972 head height, +1052 head height standing still, +1156 the head model's anim, +6628 view height, +6636 eye height (159).
- Walk tick sub_821032A0: 0x82103BC0..0x82103C24 = the landing dip (up to 90 units), run on every landing, stairs and ramps included.
- The player's render sub_820FC6E0 (our drawing: 0x820FC7A4) runs once a frame for every player in the match, with g_Vars+1188 = that player. Only this PC's own turn (players[0]) is seen; the others' only fill the frame's buffers.
- Head update sub_820F0150, at 0x820F068C: sp+80 the head's place (sp+84 its height), sp+96 up, sp+112 look. Now and then, as an animation starts or changes, the height is senseless for 2-3 frames (-1.25 of the standing one; normal 0.88 to 1.00); the game smooths it, so the view sinks for about a second. It comes from the start of an animation (next line).
- modelSetAnimation2 = sub_82195E48: an animation that starts between two keyframes (fraction x) gets the root's height at the one before as now - (next - now) * x / (1 - x), stored at 0x8219621C (r29 model, r30 the root's data, r31 animation): anything when x is near 1, and it grows from start to start. The players' head model = player+1124; root data (N64 modelrwdata_chrinfo): +4 ground, +8/+12/+16 place, +36/+40/+44 next keyframe, +52/+56/+60 the one before, +68/+80 the same of the animation being blended out. A head's root is at 98 to 109 (the head itself at 160).
- door_init sub_8221F690 (slide and start stored by 0x8221F880, r31 = the door), door_update_tiles sub_8221F1C0. struct doorobj: s16 pad +6, prop +20, flags u16 +112 (0x80 = moves in a straight line), type u16 +114, frac +124, start +140, slide +152 (place = start + slide * frac).
- A closed door must stay on its portal's plane: moved 6 units off it, it isn't drawn from the other room and the sky shows.

## Fog and room brightness (2026-12-19; more in docs/research/stage-files.md "Atmosphere")

- env_choose_and_apply sub_820DCE20 (with fog sub_820DC718, without sub_820DCB70). Fog table 0x825C1288 (s16 stage, 44 B); Deep Sea's override entry's stage field 0x825C1364.
- lights_set_for_room sub_821519C8 builds the N64 lights at r31 (hook point 0x82151A9C). Room brightness sub_82151418 = br_flash (room+82) + settled (room+75).
- The objects' own fog: env_get_obj_shade_mode sub_820DD370 (prop r3, f32 out[4] r4; only called by obj_render and the chr renderer): 2 = none (exit 0x820DD380), 1 = blend by out[3], 0 = past the fog, not drawn. obj_merge_colour_fracs sub_82203A00 mixes it into the shade. The first-person gun has none. The shade itself, prop_calculate_shade_colour sub_82203548 = the floor's colour x the room's light, so a dark room's is a dark grey, not black.
- sub_820C15C0 runs EVERY FRAME; lv_init sub_8218A528 is the once-per-stage-load place.

## Hits, blasts and single shots (2026-12-25, the Riposte)

- sub_821274A0's entry runs on the victim's PC for every gun hit from another PC. The message names no weapon and its r9 is 0 for plain shots too, so it can't tell a punch or poison from a shot. The damage arrives in 8 bits: at least 0.031.
- A blast's damage (chr_damage_by_explosion sub_8212DF58, r7 = where it went off) is worked out on the PC of whoever set it off, for every victim; it then travels as an ordinary hit message.
- Punches run chr_damage on both PCs.
- Which way a simulant faces: aibot's look angle (pd_sims.h kAibotLookAngle, radians), forward = (sin, cos) on (x, z), the same on every PC. A player's theta counts the other way: forward = (-sin, cos). aibot->roty (+164) is the way it walks, and is not kept on a client.
- A hit worked out on the PC that runs the victim (a simulant hit on the host, or the host's OWN PLAYER hit by a simulant) takes the health inside chr_damage; sub_821274A0 is not called (byte 145(r1) = "the victim is remote"). chr_damage's f1 is before the hit part's factor (head 8: x4; body 15: x2, 200: x1, 201: x0.5; `PartMultiplier` in pd_sniper.h).
- Weapon function +0x10 holds burst flags (0xF); the K7's is 0x2 (3 rounds). A copy of its function set to type "single" still fires 3 rounds until they are cleared.
- Text 0x4CE8 is "Boost" (the Combat Boost): don't replace it. 0x4CEF is used only in the solo game.

## Characters: skeleton, death, drawing (2026-12-31, ragdoll rework)
- Human skeleton (skel 9): 15 joints; matrices 15-18 are blends that the remastered meshes don't use. A limb's bone lies along its joint's own x axis (+ or - by side and model), local z = the way the body faces. Joint ranges in the game's animations: elbow -2..-118 degrees and knee 0..123, both pure hinges; the forearm doesn't twist, the hand does (+-100).
- A multiplayer death is chr_die sub_82122718, which gets no hit data: the death animation is picked at random. Direction, damage and body part are only known in chr_damage sub_82128200 (r5 vector, f1, r8), on the PC that works the hit out; the others get sub_821274A0 (r3 attacker, r4 victim: numbers in the match; f2 health).
- Number in the match -> character: the configurations of g_MpAllChrPtrs (0x826418C0), in the same order, are at 0x82642030; player configurations 0x82641950 + 216 n (numbers 0-7), simulant ones 0x826414F8 + 116 n (numbers 8 and up).
- Props: a freed prop keeps its type byte but loses its record (prop+4 = 0). An explosion prop is type 7; its record's age is an s16 at +976, and it burns on long after the blast.
- chr_render sub_821130D8: the blob shadow is the call at 0x82113AFC (f1 x, f2 chr->ground, f3 z, f5 radius). splats_create sub_821640D0 (blood; r10 type: 0 hit, 1 puddle under a dead body, 2 drops), splat_create_one sub_82163C38. pos_is_onscreen sub_8220F668 (r3 prop, r4 position, f1 size, r6).
- Collision: the ground test sub_820E7CE8 counts everything (CDTYPE_ALL); the line test sub_820E4E88 takes CDTYPE bits in r6, and OBJS (0x01), CLOSEDDOORS (0x1000) work there as in the N64 code.
- A dead simulant fades away from about 3 s after its death and respawns at about 5.4 s.

## Aim, the view, pickups (2026-12-31, the Hunter)

- 0x820F34A0 (player's input step sub_820F2988): where all ways of working out whether the player aims have met; player + 296 (s32) = aims. sub_821DBBC8(pad): 0 = aim is held, else a press turns it on or off. In the options word 0x826419C0 that is bit 0x10 of the last byte.
- 0x821005E0 (player_tick sub_820FF678, at its call of player_move_camera_from_pos_rooms): r3 = the camera's place, r6 / r7 = the place and rooms it is found from. player + 16 (u16): 2 = the Slayer's picture, 3 = one frame of static.
- 0x820FD6C4 (player_tick_third_person sub_820FD4A8, r11 = camera mode): mode 2, the CamSpy's, also draws one's own body.
- 0x8221D498 (obj_test_for_pickup sub_8221D290, r28 = the weapon on the floor): jump to 0x8221DAFC = it stays there.
- 0x821808E0 (player's tick sub_821807A0, r31 = a weapon number): 0x3D-0x3F and the grenades and mines leave the inventory when their ammo is empty; 0x82180948 = this one stays. inv_find_single_weapon sub_82105A18(weapon): the item or 0.

- player + 6092 (u32, read at sub_82178918): the reasons for having no sight, as bits; 0 = the sight is drawn. 0x4000 is the Plasma Rifle's.
- The walk's input at 0x820F4498: + 20 by the stick, + 112 / + 148 the stick's x / y (up to 75, also while aiming), + 168 strafe (full speed from 36), + 172 walk (from 51).
- Aim settings (weapon definition + 0x24, 32 bytes): + 0 f32 the view's angle while aiming (read each frame by sub_82185DD0), + 0x1C flags (1 = manual zoom).
- Explosion table row: + 0x24 (u8) smoke type, 0 = none.

## Rooms in memory (2026-12-31)

- g_Rooms = *0x82629620, 140 bytes a room: +2 (u16) loaded: 0 = not, else frames since it was last seen; +64 number of vertex batches, +68 the batches (0 when not loaded), +128 size.
- bg_load_room sub_820D88A0(room); bg_unload_room sub_820D2278(room); bg_garbage_collect_rooms sub_820D2370(bytes, desperate); bg_find_room_vtx_batches sub_820D2D70(room). The tick that unloads rooms not seen for a while: sub_820D70D0.
- bg_test_hit_in_room sub_820D4DC8 finds nothing in a room that isn't loaded.

## Odds and ends (from the per-mod notes)

- bgun_get_weapon_num is also inlined, right hand only, in sub_8217BE78, sub_8217BF08, sub_8217D148, sub_8217D528; and at 0x82180F70 (statistics only).
- bot_find_pickup sub_820C54A0 (guess), bot_tick_unpaused sub_820C6268, chr_die sub_82122718 (guess).
- portal_find_rooms sub_820DC1A8 copies only 8 start rooms: a longer or unterminated list corrupts memory and crashes in the room renderer (sub_820D9EA0, 0x820D9F34). Pass at most 7 valid rooms + -1.
- beam_render_generic sub_82182620; boltbeam_set_automatic sub_821844B8. sub_82226C48 is NOT autogun_tick.
- Screen blur = amount*130/5000 + 100, capped at 230 (amount capped at 5000), passed to sub_8215B3B0.
- Multiplayer body file-name table: 0x825D3940 + 4n. Explosion type 2's row: 0x825CBCC8.
- Laptop sentry: laptop_deploy's ammo calls 0x8221E858 / 0x8221E8A4; own-turret pickup rounds 0x822214F0 -> 0x822215D4; shot probe point 0x82207DFC.
- Crashes with lr 820D179C or 820D8644 on a custom map: the light transfer table overflow (every room sees every other); fix only on branch `tower` ("Glass floor rooms and the light transfer table" in its stage-files.md).
