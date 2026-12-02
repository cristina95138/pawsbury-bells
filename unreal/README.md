# Paws Before Dawn: Unreal Engine version

A port of the web game to Unreal Engine 5.8, built alongside it. The web version (`index.html`
and the GitHub Pages copy in `docs/`) is untouched by anything in this folder and keeps working.

## One map for both versions

The village is not drawn by hand in Unreal. `tools/export-level.js` reads the map, villagers,
items and physics numbers straight out of `index.html` and writes
`PawsBeforeDawn/Content/Data/level.json`. At startup the game builds the whole village from that
file. So after changing the map in the web game, run this from the repo root:

    node tools/export-level.js

The project is plain text (C++ and config files) apart from one generated material, so nearly
everything in it can be read and diffed in git.

## Building and playing

You need Unreal Engine 5.8 (from the Epic Games Launcher) and the Visual Studio 2022 Build Tools
with the C++ desktop workload, the Windows 11 SDK and the .NET Framework 4.8 SDK.

Build:

    "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" PawsBeforeDawnEditor Win64 Development -Project="<repo>\unreal\PawsBeforeDawn\PawsBeforeDawn.uproject"

Play: double-click **Play Paws Before Dawn.bat** in this folder, or from PowerShell:

    & "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "<repo>\unreal\PawsBeforeDawn\PawsBeforeDawn.uproject" -game -windowed -ResX=1600 -ResY=900

Or open `PawsBeforeDawn.uproject` to work on it in the Unreal Editor.

The title screen offers:

1. **Play on this computer**: split screen, two players.
2. **Host an online game**: you play Sunshine, and your address appears on screen for your friend.
3. **Join a friend's game**: type the host's address and press Enter. You play Daydream.

## Releasing to itch.io

The game is published at https://cristina95138.itch.io/paws-before-dawn (channel `windows`).
Players with the itch.io app get each new version automatically. Online, both players need the
same version, so every release raises `ProjectVersion` in `Config/DefaultGame.ini` (a mismatch
shows "You and your friend have different versions of the game").

1. Raise `ProjectVersion` (for example 0.2.0 to 0.3.0), and close the Unreal Editor and the game.
2. Package a standalone copy (about 10 minutes):

       "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="<repo>\unreal\PawsBeforeDawn\PawsBeforeDawn.uproject" -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -archive -archivedirectory="<repo>\unreal\PawsBeforeDawn\Saved\Package" -unattended -nodebuginfo

3. Upload it with butler (itch.io's uploader, in `%LOCALAPPDATA%\butler`). Only the changed
   parts are uploaded:

       butler push "<repo>\unreal\PawsBeforeDawn\Saved\Package\Windows" cristina95138/paws-before-dawn:windows --userversion 0.3.0

The packaged folder holds `.itch.toml`, which tells the itch app to launch `PawsBeforeDawn.exe`.
A packaged copy keeps its save in `%LOCALAPPDATA%\PawsBeforeDawn\Saved\SaveGames`.

## Online play

Both computers need Unreal Engine 5.8 and a built copy of this project. On the same home network,
the joining player types the address shown on the host's screen (like 192.168.1.20). Over the
internet, the host forwards UDP port 7777 on their router to their computer and gives their friend
their public address. If the friend drops out, they can join again with the same address.

## Saving

The game saves every few seconds, and when you leave (Esc goes back to the title screen). Next time,
whether you play here, host or join, it carries on where you left off. Press N twice on the title
screen to start a new game instead. In an online game both computers keep a copy of the save, so
either of you can host next time. The save is `PawsBeforeDawn/Saved/SaveGames/PawsBeforeDawn.sav`.

| | Sunshine | Daydream |
|---|---|---|
| Move | W A S D | arrow keys |
| Jump | Space | Enter |
| Use: talk, pull a lever, pull up | F | / |
| Turn camera | Q / E | , / . |

Jump also moves a conversation along. R puts the crates in your area back where they started.

A gamepad also works for each cat (left stick, A to jump, X or B to use, right stick for the camera).
Online, each player can use either set of keys. Esc goes back to the title screen.

## What is ported so far

- The whole village, from all six chapters, built from the shared map.
- Both cats: running, jumping, standing on each other's backs, pulling each other up onto
  ledges and roofs, and Sunshine squeezing through cat-flaps that Daydream can't fit through.
- Falling into a pit or an alley puts the cat back where it last stood safely.
- Split screen with a camera for each cat, and area names as you enter them.
- Online play between two computers, and saving.
- **Chapter 1, The Bell of Pawsbury**: Barley's quest for the three bell pieces, all the
  villagers with their lines (read from the web game, so they stay in step), fish treats, the
  pressure stones and their gates, crates for Daydream to push (and to sink into the brook as a
  bridge; R puts this area's crates back), the two levers and the portcullis, the tower key and
  door, Mother Pip's basket, and ringing the bell together. A marker shows the next goal.
- **Chapter 2, The Night of the Magpie**: the bell's magic lifts the cats as night falls and
  the keep gate opens. The night watch patrols the Old Keep with lanterns (being seen sends you
  back to the gate; hide in tall grass or behind barrels). Rafts cross the flooded cellar to the
  island (miss one and you climb back onto the stones). Both giant keys turned together open the
  magpie's padlock, and Magnolia gives Pawsbury's treasures back.

- **Chapter 3, the Moonlight Festival**: the south gate opens into the Whispering Wood. A timer
  stone holds the hedge gate open for a moment; a seesaw launches the other cat onto the mossy
  rocks; both treadwheels at once turn the windmill; a second seesaw reaches the Moon Lantern on
  the gallery; carrying it to the hilltop beacon together starts the festival.
- Chapter 1's side challenges Pepper's rooftop race and Bertram's granary hoist.
- The mouse turns and tilts the camera (the wheel zooms).

Still to come: the bunting carry, sound, the map, and chapters 4 to 6. The gates to later chapters stand open, so
the whole village can be explored.

## How it looks

Everything is built from the engine's basic shapes, painted with one material,
`Content/Materials/M_PBD.uasset`, that adds gentle colour variation (so grass, stone and cobbles
aren't flat), stones with mortar lines on cobbles, walls and roofs, gloss and glow. It is made by `tools/make-materials.py`; run that again only if the
material changes:

    "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<repo>\unreal\PawsBeforeDawn\PawsBeforeDawn.uproject" -run=pythonscript -script="<repo>/tools/make-materials.py" -unattended

(Use forward slashes in the script path.) The sky has volumetric clouds, lamp posts give warm
light, and a post-process pass adds bloom, soft shading in corners and a slight vignette. The
cats' cameras use a gentle depth of field. On screen, text uses the engine's Roboto font on dark
cards with a gold accent.

## Full-run tests

The autopilot plays a chapter from start to finish, walking real routes (no teleporting), to
prove it can be completed. Scripts are in `unreal/Tests` (see `PBDAutopilot.cpp` for the
commands); each prints PASS or FAIL with the reason to `Saved/Logs/PawsBeforeDawn.log`:

| Script | Start with | What it plays |
|---|---|---|
| `ch1.txt` | `-pbdlocal` | chapter 1 from a new game to ringing the bell |
| `side.txt` | `-pbdat=2,21,3,21` | the rooftop race and the granary hoist |
| `ch2.txt` | `-pbdnight -pbdat=5,5,6,6` | chapter 2 from the dais to the magpie |
| `ch3.txt` | `-pbdch3 -pbdat=45,25,44,23` | chapter 3 from the treasure room to the festival |

Add `-pbdnosave -pbdauto=<script>` to the game's command line.

## Test hooks

For checking the game from the command line: `-pbdat=X,Y` starts the cats on a tile,
`-pbdyaw=DEG` and `-pbdpitch=DEG` aim the cameras, `-pbdwalk=SEC` walks Sunshine forward, and
`-pbdshot=FILE` saves a screenshot after 8 seconds and quits. `-pbdnosave` leaves your saved game
alone, `-pbdpieces=N` starts with N bell pieces, `-pbdnight` starts after the bell has rung, `-pbdcarry=KIND` gives both cats an item, `-pbdlocal` skips the title screen,
`-pbdscript=0.5:w0;0.6:j0` runs timed actions (walk, stop, jump, use), and `-pbdquit=SEC` logs both
cats twice a second and quits. To test online play on one PC, start one copy with the map URL
`-pbdhost` and a second with `-pbdjoin=127.0.0.1` (these go through the title menu's own choices;
`-pbdplay` starts split screen the same way).
