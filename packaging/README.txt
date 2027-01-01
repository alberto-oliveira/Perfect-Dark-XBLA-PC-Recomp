PERFECT DARK XBLA PC RECOMP
===========================
Version @VERSION@

A native Windows port of the Xbox 360 (Xbox LIVE Arcade) release of Perfect
Dark, built with the ReXGlue static recompiler. This download contains no
original game program, artwork, music or other game data. You supply your own
legally obtained package; the launcher imports the game data from it.

THIS IS A MODDED BUILD
----------------------

This copy was made by a friend and sent to you privately. It adds mods to
the port: new custom weapons with their own models (the Demolition Bow,
the Shredder, Chronos, the Stalker, the Swap Mine, the Longshot sniper
rifle, the Phantom, the Drone, Gemini, the Charge Dart Rifle, the
Warden, the PSG, the Arclight MKII, the Scorpion, the Pulsar DD-4E, the
Hydra, the Toxious N5, the Argos R1, the CI Rogue, the Hunter
and the Plasma Rifle), two new
arenas (the Atrium and Spires, in the Arena list's "Custom Maps" group), map atmospheres (dusk, night, blackout, fog), handicaps, smarter simulants (they
sidestep, retreat, fight back and can lose track of you), ragdolls
(characters who die fall as limp bodies), simulants you can name, tune and
save, any head on any body, photo faces and new outfits, solo missions as
multiplayer arenas, lighting options and more. The custom gun models, maps,
faces and outfits are in resources\modpack; the models are made from the
game's own and the faces are of real people, so please do not upload or pass
on this ZIP. Everyone in a match needs the same version (shown in the setup
window and in the game's Settings).

  - The mods' options are on the MODS page of the setup window (click MODS
    above the options): online play, the custom gun models, N64 knife
    poison, shuffled weapon respawns, solo stages in the Random arena,
    and skipping the legal screen. "Host" options
    only count on the copy that hosts the match. To open the setup window
    again later, hold Shift while opening "Perfect Dark.exe".
  - In the game, F8 opens MOD SETTINGS: the custom weapons' and simulants'
    settings, changed during a match (see MOD SETTINGS below).
  - F9 opens ARENA MODIFIERS: the map atmosphere and the Stage Looks, set
    by the host (see ARENA MODIFIERS below).
  - It does not update itself. For a new version, ask whoever sent it to you
    and extract the new ZIP over this folder: your imported game data, saves
    and settings are kept.
  - Problems: tell whoever sent it to you, with your newest log from
    resources\runtime\logs. Please do NOT report them to the original
    project: its authors did not make these mods.

IMPORTANT
---------

You need your own copy of Perfect Dark XBLA: the Xbox 360 package for

  Perfect Dark (Xbox LIVE Arcade)
  Xbox 360 Title ID: 584109C2
  Package file: 4287CC74C591DB37B577DAEA43BB6E51692D7A8E58 (the 2010
  release) or 8292DB976888C5DCD68C695F11B3DFED5F4512E858 (the re-release).
  Both carry the same game; other builds are refused.

The first time you start the game it reads the package you provide, checks
that it is the supported version and imports the game data from it into this
folder. After that the package is not needed any more.

Requirements:
  Windows 10 or 11 (64-bit) and a DirectX 12 capable graphics card.
  Nothing else needs installing: the Microsoft Visual C++ runtime the game
  uses is included.

FIRST-TIME SETUP
----------------

1. Extract the release ZIP to a writable folder (not Program Files, and not
   inside the ZIP). You get one folder, "Perfect Dark".
   Tip: put your package file beside "Perfect Dark.exe", or in a folder
   called "Game Package" next to it, and it is found automatically.
2. Open "Perfect Dark.exe". The first time, the setup window opens.
3. If your package was found it is checked and imported straight away.
   Otherwise drag the package file or the folder holding it onto the window,
   or click "Browse Package". The launcher checks it first and tells you if
   it is the wrong file or an unsupported version; the import starts as soon
   as it is accepted. You can cancel it at any time.
4. Tick any extras you want (all optional, all off unless ticked):
     Start in fullscreen, Create desktop shortcut, All cheats unlocked,
     100% story completion, Unlock all multiplayer content, Auto-Aim on.
   All cheats unlocked makes every cheat available in the Cheats menu; you
   still switch on the ones you want. 100% story completion marks every
   mission complete on every difficulty (missions you never finished show a
   best time of 59:59; real times are kept). It is written into your save,
   so it stays after you untick it. Auto-Aim on starts new players with
   Auto-Aim on, as on the Xbox (handy on a Steam Deck); players you already
   have keep theirs, set in Player Setup > Control.
   Game language picks the language of the game's menus, briefings and
   subtitles: English, French, German, Italian or Spanish (click it to
   change). You can also change it in the game, in Help & Options >
   Settings > Display Interface > Language. The PC port's own menu labels
   stay in English.
5. Click "Play" once it says READY TO PLAY. The extras you ticked are applied
   at that moment.

From then on, opening "Perfect Dark.exe" starts the game straight away.
Hold Shift while opening it to get the setup window back.
The launcher only reads your package; it never changes, moves or deletes it,
and it is not needed again. Nothing is installed outside this folder and no
administrator rights are needed. It does not download anything and does
not contact Xbox LIVE.

WHERE THINGS LIVE
-----------------

Everything stays inside the extracted "Perfect Dark" folder:

  Perfect Dark.exe            Open this to play (and to set up the first time)
  README.txt, licenses\       This file and the third-party notices
  resources\
    runtime\                  The game program and its DLLs
      logs\                   Game and setup logs
    assets\                   Game data imported from your package
    modpack\                  The custom gun models, maps, faces, outfits and the
                              squad of the modded build
    userdata\                Saves, leaderboards, achievements, caches and
                              perfect_dark.toml (settings and key bindings)

Paths are relative, so the folder can be moved or copied anywhere (a USB
drive works too). To back up your progress, copy resources\userdata.

SETUP AGAIN, UPDATING AND OLDER RELEASES
----------------------------------------

To change your extras or import your package again, hold Shift while
opening "Perfect Dark.exe" (keep holding until the window appears), or start
it with --setup (for example from a shortcut whose target ends in
"Perfect Dark.exe" --setup). Importing again replaces resources\assets only;
saves and settings in resources\userdata are kept. If a needed file goes
missing, opening Perfect Dark.exe shows the setup window again by itself.

To update this modded build, extract the new ZIP you were sent over this
folder and let it replace the files (your resources\assets and
resources\userdata are kept), or into a new folder: setup finds the old copy
next to it and imports from it. Check for Updates in the game is switched
off in this build, so it can never replace the mods with the original port.

Coming from an older release (Setup Perfect Dark.exe and a Game folder):
extract this release into the old release folder or next to it. The launcher
finds the old Game folder and offers it alongside any package, so you do not
need the package again, and your saves and settings come with it. The old
folder is never changed or deleted; remove it yourself once you are happy.

KEYBOARD AND MOUSE
------------------

  Mouse and keyboard controls are always on. The default layout is:

  Move                  W A S D
  Look                  Mouse
  Fire                  Left mouse button
  Aim                   Right mouse button
  Zoom                  Middle mouse button
  Reload                R
  Use / activate        E
  Next weapon           Mouse wheel up
  Previous weapon       Mouse wheel down
  Weapon menu           Q (hold, move the mouse towards an item, release)
  Secondary fire        F
  Crouch                Ctrl
  Objectives            Tab
  Pause                 Esc
  Mouse sensitivity     1.5, invert look off
  Aim sensitivity       100% (of the mouse sensitivity, while aiming)
  In menus              Point with the mouse to highlight, left button selects,
                        right button goes back, wheel moves a row at a time.
                        W / S and E still work.
  Title screen          Any key or a left click starts.

An Xbox controller works too.

Diagonals: holding two movement keys (W+A, W+D) moves as fast as the fastest an
Xbox controller's thumbstick can go on a diagonal, so keyboard and controller
players are on equal terms in multiplayer. Both are about 40% faster than walking
straight ahead (strafe-running), as in the original game. Settings in
resources\userdata\perfect_dark.toml, if you want to change that:
  mnk_diagonal_reach = 117    how far the keyboard may push the stick on a diagonal,
                              in percent of a round stick's travel (100 to 141)
  mnk_strafe_running = true   no limit: the N64-style diagonal (about 48% faster than
                              straight ahead, more than any controller can do)

CHANGING KEYS
  Open Help & Options > Settings > Keyboard & Mouse. Select an action (E), then
  choose "Change key", "Add a second key" or "Reset to default". When the row
  says "Press a key...", press the key, mouse button (the side buttons too:
  Mouse 4 and Mouse 5) or mouse wheel you want.
  Esc cancels. If the key already belongs to another action, the two swap.
  Changes apply at once and are saved. Mouse Sensitivity, Aim Sensitivity and
  Invert Look are on the same page. Esc, F4, F7 and F9 are reserved and cannot
  be bound.

AIM SENSITIVITY
  While you hold Aim (right mouse button) the mouse turns at Aim Sensitivity,
  a percentage of Mouse Sensitivity (10% to 150% in steps of 10%; 50% = half
  as fast, for fine shots). Settings > Keyboard & Mouse > Aim Sensitivity.
  Mouse Sensitivity itself goes from 0.1 to 3.0 in steps of 0.1.

  Zoomed views (the Longshot's scope, the Farsight, the small zoom some guns
  have while aiming) also turn slower by as much as they are zoomed, so the
  mouse moves the picture about as far at every zoom. To turn that off, set
  pd_aim_zoom_match = false in resources\userdata\perfect_dark.toml.
  pd_aim_sensitivity there takes any value from 10 to 300 (percent).
  Only the mouse is affected, not a controller's stick.

  Stuck somewhere (a Swap Mine teleport gone wrong)? Hold K for 1.5 s in a
  match to give up: your player dies as from a fall. Another key: set
  pd_giveup_key = "K" in resources\userdata\perfect_dark.toml to another
  letter or digit ("" turns it off).

DISPLAY
  Settings > Graphics adds Resolution (1280 x 720 up to 3840 x 2160),
  Game Display (Windowed / Fullscreen), Vsync and Show FPS. Changes apply
  immediately.

  The game is drawn by Plume, a renderer that draws it natively with
  DirectX 12, or with Vulkan: Settings > Graphics > Graphics API (the game
  restarts to switch). DirectX 12 is the default; try Vulkan if DirectX 12
  gives you trouble on your graphics driver. If your PC cannot run Vulkan,
  the game stays on DirectX 12.

  If something looks wrong or the game will not start drawing, the Classic
  renderer of earlier versions (an emulated Xbox 360 graphics chip) is still
  there: close the game, open resources\userdata\perfect_dark.toml in Notepad,
  add the line  gpu_native = false  and start the game again. Remove the line
  to go back to Plume.

  Render Scale (Settings > Graphics) sets the internal rendering sharpness:
  1x, 2x or 3x the Xbox's 1280 x 720. It starts at 1x; higher looks sharper
  and needs a stronger graphics card. The scales other than the current one
  say "(requires restart)": choosing one restarts the game to apply it, or,
  during a mission or a match, applies it the next time the game starts.

  Upscaling (Settings > Graphics, next to Render Scale) sets how the picture is
  scaled to your window or screen: Off (smooth, the original look) or FSR
  (AMD FSR 1 upscaling). FSR helps most with Render Scale 1x on a large
  screen, the fast setting for a slower graphics card or integrated graphics.
  Sharpness, below it, sharpens the picture: Off, Low, Medium or High (AMD
  CAS sharpening, or FSR's own sharpening when Upscaling is FSR). It works at
  any Render Scale and helps most at 1x. Changes apply at once. The old
  "Sharpen" choice carries over as Sharpness Low.

  Vivid Colours and Black Level (Settings > Graphics) adjust the finished
  picture, which was made for old TVs and can look flat on a modern screen.
  Vivid Colours makes colours richer; Black Level makes black truly black
  without losing the shadows above it. Each is Off, Light, Normal or Heavy,
  both start Off, and changes apply at once.

  Ambient Occlusion (Off, Low or High) and Shadow Lift (Off, Light, Normal or
  Heavy), also in Settings > Graphics, are this PC's own: Ambient Occlusion
  shades corners and creases a little, Shadow Lift raises the darkest tones
  so dark rooms are easier to see. Both start Off and leave scopes, night
  vision and the menus alone.

  F12 saves a screenshot to resources\userdata\screenshots.

  The graphics API is chosen automatically: Direct3D 12 on NVIDIA cards,
  Vulkan on others. To pick one yourself, set gpu = "d3d12" or
  gpu = "vulkan" in resources\userdata\perfect_dark.toml.

  Vsync On shows each frame at the screen's next refresh, with no tearing
  and no added input lag; Off shows frames at once (lowest latency, may
  tear). The game itself always runs at its own 60 frames a second.

  High-refresh screens: at 60, 120 or 240 Hz every frame is shown for the
  same time. At 144 or 165 Hz, 60 frames a second cannot be spread evenly
  (some frames stay up one refresh longer), which can look like a slight
  judder. Turn on G-Sync or FreeSync if your screen has it, or set the
  screen to 120 Hz in Windows display settings while you play.

  On a variable-refresh screen (G-Sync, FreeSync) you can try
    present_pace_to_guest_vblank = true
    present_pacing_offset_us = 9000
  in resources\userdata\perfect_dark.toml: frames are then shown exactly
  evenly spaced, at the cost of about half a frame more lag. It is off by
  default.

RAGDOLLS
  A human character who dies (a simulant or a player) goes limp and falls as a
  body, the way the hit pushed it: the knees give in, a blast throws it, it
  slumps against walls and tumbles down stairs, and its head, hat and gun stay
  with it. Skedar and other creatures keep their usual death animations. Each PC
  works the bodies out by itself, so a body may lie a little differently on each
  player's screen; the match itself is not affected.
  In the F8 panel (MOD SETTINGS), under "Ragdolls (each PC its own)": on or off, how
  hard the killing hit pushes the body, the gravity, and how many bodies can
  move at once (beyond it, the oldest stop where they are). Bodies fall on top
  of each other, but nobody bumps into them.

MOD SETTINGS (F8)
  F8 opens a panel with every setting of the custom weapons, the simulants and
  the ragdolls, section by section. Changes take effect at once, in the match
  going on, and are saved when the panel closes.
  Keys: Up/Down choose a row, Left/Right change it, Q/E change the section,
  Backspace puts a row back to its default (Shift+Backspace: the whole
  section), Esc or F8 closes. A controller works too (D-pad, LB/RB, X/Y to
  reset, B to close), and the mouse (click the arrows, scroll the wheel).
  The host's settings count for everyone in a match: when the host changes
  one, every player gets it within a second. When you have joined someone
  else's match, those rows say "host decides"; the look (colours, beam
  widths) stays each player's own.
  A changed clip size takes effect from the next reload.
  These settings are kept in resources\runtime\mod_settings.toml, and every
  new version of this build REPLACES that file with its own values (that is
  how the weapons get rebalanced): after an update, set your own choices
  again. Your other settings (keys, graphics, mouse) are never touched.
  Another key: set
  pd_mod_menu_key = "F8" in resources\userdata\perfect_dark.toml to F1-F12
  (not F4, F7, F9 or F12), a letter or a digit ("" turns it off).

ARENA MODIFIERS (F9)
  F9 opens a panel, in the menus, the lobby or a match, that the host uses
  to set the look of the arena:
    Time         Normal, Dusk or Night (with its own sky)
    Lights       Normal or Blackout (the rooms go dark; gunfire lights them
                 up for a moment)
    Fog          Off or On, and how thick it is (10-100%)
    Stage Looks  Classic (the game's own) or Enhanced (a far haze in the
                 sky's colour, used only with no atmosphere on)
  Time, Lights and Fog can each be Random: a new pick for every match. The
  host's choice counts for everyone in the match.

LEADERBOARDS
  Leaderboards on the main menu shows your own times and scores: an overall
  board, mission totals, and one board per mission and challenge. They are
  kept on this PC in resources\userdata and are never sent anywhere, so the
  only player ranked is you. Change Filter switches between the three views,
  and View Player Info says whose scores these are.

ACHIEVEMENTS
  Achievements on the main menu lists the game's 20 achievements, what each
  one needs, and which you have earned. They unlock as you play and are kept
  in resources\userdata. Nothing is sent anywhere.

MULTIPLAYER
  Play Game > Combat Simulator > Match Type:
    Host Match          opens your lobby for others to join.
    Join Match          opens the Multiplayer screen:
      LAN               lists the games hosted on your network. Select one
                        to see its mode and arena, then "Join this match".
      Direct Connect    type the host's address (an IP address or a
                        hostname) and connect straight to their game.

  How many can play, as in the original game:
    Local split-screen on one PC     up to 4 players
    LAN / Direct Connect             up to 8 players
    Combat Simulator                 up to 12 in a match, players and bots
    Co-Operative / Counter-Operative 2 players

  Nothing touches the network until you host or choose LAN or Direct Connect;
  that is when Windows Firewall asks. Allow it on private and public
  networks - Windows often treats a virtual LAN as a public network.

  LAN works on a home network, and on any virtual LAN the players set up
  themselves (Hamachi, ZeroTier, Radmin VPN and the like): everyone joins the
  same virtual network, one player hosts, the others choose LAN. If a virtual
  network doesn't show the game, use Direct Connect with the host's address
  on it. Direct Connect over the internet needs the host's router to forward
  UDP ports 1000, 1001 and 3076 to the host's PC.

  While you host, the lobby shows Your Address: this PC's addresses, each
  named by its network (LAN, Wi-Fi, Hamachi, ZeroTier...). Open it and pick
  one to copy it to the clipboard, then send it to friends for Direct
  Connect. The same list is in Help & Options > Settings > Online, and
  Invite Friends (X on a controller, R on the keyboard) shows it too.
  Everyone needs the same version of this port.

  Two PCs never keep exactly the same time - one can run the game a fraction
  of a percent faster than the other, which used to add up over a match until
  other players zipped about and got harder to aim at the longer you played.
  Joining PCs now keep their game in step with the host's, so a match plays
  the same at minute ten as at minute one. This relies on everyone running the
  same version: an older one cannot read the timing the newer one sends.

  YOUR NAME AND THE ONLINE PAGE
  Help & Options > Settings > Online shows the name other players see and
  whether online play is on. Select
  Player Name and choose "Change name..." to type a new one: Enter saves it,
  Esc cancels. A new name shows on your own screen at once, but in a network
  lobby the other players keep seeing the old one until they or you leave
  the lobby and join again (the game sends names only when a player joins).
  Switching online play on or off there takes effect the next time you start
  the game.

  Optional settings in resources\userdata\perfect_dark.toml:
    net_player_name    the name other players see (default: your Windows name)
    net_address        the IP address this PC uses (default: automatic)


  CHARACTERS AND SIMULANTS (modded build)
  Any head goes with any body, for you and for simulants, as on the N64. In
  Player Setup > Character, picking a body still resets the head: pick the
  body first, then the head.

  Combat Simulator > Game Setup > Simulants:
    Add Saved Simulant...  adds a simulant you saved, with everything below.
    Add Squad...           adds a saved group of simulants at once.
    Save Squad             saves the simulants now in the match as a squad
                           (you type its name).
  Select a simulant to edit it. Besides the game's rows:
    Name...                its name, seen by everyone in the match.
    Randomize Look         a random body and head.
    Behaviours...          how it plays:
      Retaliate, Sidestep, Retreat, Lose Track, Weapons by Range
                           each on or off for this simulant (the game-wide
                           switches still count: off there is off for all).
      Targeting, Speed, Weapons, Nerve
                           the parts of the game's personalities (PreySim,
                           TurtleSim, KazeSim...), mixed as you like. "As
                           Personality" follows its Type; changing the Type
                           resets them.
      Aim Error, Reaction Time, Run Speed
                           50-200% of what its difficulty gives.
      Favourite Weapon     it prefers that weapon when it has a choice.
      Randomize            random switches and parts.
    Save to Roster         saves it for Add Saved Simulant.
  Simulants run on the host's PC: only the host's settings and saved
  simulants count. Saved simulants and squads are in simulants.toml in
  resources\userdata.

  This copy brings a squad of its own, with the photo faces and the new
  outfits: Add Squad... lists it. The game adds it to your saved squads when
  it starts; the ones you saved are never changed.

  Photo faces: this copy adds faces made from photos. They are the last
  heads in every head carousel, after the game's own, and need the "custom
  gun models" option (MODS page). Everyone in a match needs the same copy,
  or the others see a plain head instead.

  Outfits: new bodies (the Judge and the Navy, Grey and Tan Suits) at the end
  of the body carousel, each with its own first-person hands. They need the
  same option, and everyone in a match needs the same copy.

  Optional settings in resources\userdata\perfect_dark.toml:
    pd_mix_heads               any head with any body (default: true)
    pd_sims_random_look        new simulants get a random look [host]
    pd_sims_random_behaviours  new simulants get random behaviours [host]

THIS IS A DEVELOPMENT PREVIEW
Boot, menus, mission select, briefings and gameplay (movement, mouse look,
weapons, lens flares) have been tested on early missions. The whole campaign
is unlocked, but most missions and multiplayer have not been played through.

Known issues:
  - The IR scanner has not been retested since the dark-room lighting fix.
  - A crash has been seen on one mission briefing screen.
  - Xbox LIVE itself is not available: leaderboards and achievements are
    kept on this PC only. The menus say "online" where the original said
    Xbox LIVE.
  - Network play is new. It has been tested with two PCs and with four
    copies on one PC; matches with five to eight players, Co-Operative and
    Counter-Operative over the network, and a host leaving mid-match have
    not been tested yet.

TROUBLESHOOTING
  - Extract the ZIP first. Do not run Perfect Dark.exe from inside the ZIP.
  - Perfect Dark.exe is not digitally signed, so the first time you open it
    Windows may show "Windows protected your PC". Choose More info, then Run
    anyway.
  - The launcher rejects the package: choose the Perfect Dark game package
    itself, not a title update, save or theme. Only the two package files
    named at the top of this file work. The reason is shown in the window
    and in resources\runtime\logs\setup.log.
  - The launcher says a file in resources\runtime is missing: the download is
    incomplete or something removed a file. Extract the whole ZIP again
    (your resources\assets and resources\userdata are kept).

REPORTING A PROBLEM
  Every time the game runs it writes a log to resources\runtime\logs
  (perfect_dark_001.log and so on; the 20 newest are kept). To report a
  problem with this modded build, send the newest one to whoever sent you
  the build (not to the original project). It starts with your Windows version,
  processor, graphics card, driver, screen and main settings; it holds no
  saves or passwords. If the game crashed, the log ends with a [crash] line,
  and a crash-<date>-<time>.dmp file is written beside it: send that too.

  For stutter, slowdowns, lag in multiplayer, or anything that comes and goes,
  a detailed log helps most:
    1. Close the game and open resources\userdata\perfect_dark.toml in
       Notepad.
    2. Change "diagnostics = false" to "diagnostics = true" (add the line if
       it is not there) and save.
    3. Play until the problem has happened a few times, then close the game.
    4. Attach the newest log from resources\runtime\logs to your Issue.
    5. Set it back to false afterwards.
  The detailed log records every slow frame and what the game was waiting
  on, how the game, the graphics card and the screen kept time, and in
  multiplayer the packet timing to each player.

LEGAL
Perfect Dark, Xbox, Xbox 360 and related names and marks belong to their
respective owners. This project is not affiliated with or endorsed by them.
License notices for the open-source components are in the licenses folder.

After setup, resources\assets contains data from your own package. Do not
share the folder once you have played from it; share the release ZIP instead.

Perfect Dark.exe in the main folder (the launcher and setup) includes a
package reader derived from Velocity and is licensed under the GNU GPL
version 3 (licenses\LICENSE-Extract-STFS.txt); its source is in the project
repository. The game in resources\runtime is a separate program and is not
covered by the GPL.
