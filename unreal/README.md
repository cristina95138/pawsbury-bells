# Paws Before Dawn: Unreal Engine version

A port of the web game to Unreal Engine 5.8, built alongside it. The web version (`index.html`
and the GitHub Pages copy in `docs/`) is untouched by anything in this folder and keeps working.

## One map for both versions

The village is not drawn by hand in Unreal. `tools/export-level.js` reads the map, villagers,
items and physics numbers straight out of `index.html` and writes
`PawsBeforeDawn/Content/Data/level.json`. At startup the game builds the whole village from that
file. So after changing the map in the web game, run this from the repo root:

    node tools/export-level.js

The project is plain text (C++ and config files) with no Unreal asset files, so everything in it
can be read and diffed in git.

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
| Use / pull up | F | / |
| Turn camera | Q / E | , / . |

A gamepad also works for each cat (left stick, A to jump, X or B to use, right stick for the camera).
Online, each player can use either set of keys. Esc goes back to the title screen.

## What is ported so far

- The whole village, from all six chapters, built from the shared map.
- Both cats: running, jumping, standing on each other's backs, pulling each other up onto
  ledges and roofs, and Sunshine squeezing through cat-flaps that Daydream can't fit through.
- Falling into a pit or an alley puts the cat back where it last stood safely.
- Split screen with a camera for each cat, and area names as you enter them.
- Online play between two computers, and saving. For now the save holds where the cats are;
  the story's progress will be added to it as the chapters are ported.

Still to come: the villagers and their quests, collectibles, pressure stones and gates, crates,
the night chapter, and the later chapters' machines. Until the story is ported, the gates stand
open so the whole village can be explored.

## Test hooks

For checking the game from the command line: `-pbdat=X,Y` starts the cats on a tile,
`-pbdyaw=DEG` and `-pbdpitch=DEG` aim the cameras, `-pbdwalk=SEC` walks Sunshine forward, and
`-pbdshot=FILE` saves a screenshot after 8 seconds and quits. `-pbdlocal` skips the title screen,
`-pbdscript=0.5:w0;0.6:j0` runs timed actions (walk, stop, jump, use), and `-pbdquit=SEC` logs both
cats twice a second and quits. To test online play on one PC, start one copy with the map URL
`/Engine/Maps/Entry?listen?pbdmode=host` and a second with `127.0.0.1`.
