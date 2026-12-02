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

Play (split screen on one computer):

    "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "<repo>\unreal\PawsBeforeDawn\PawsBeforeDawn.uproject" -game -windowed -ResX=1600 -ResY=900

Or open `PawsBeforeDawn.uproject` to work on it in the Unreal Editor.

| | Sunshine | Daydream |
|---|---|---|
| Move | W A S D | arrow keys |
| Jump | Space | Enter |
| Use / pull up | F | / |
| Turn camera | Q / E | , / . |

A gamepad also works for each cat (left stick, A to jump, X or B to use, right stick for the camera).
Esc quits.

## What is ported so far

- The whole village, from all six chapters, built from the shared map.
- Both cats: running, jumping, standing on each other's backs, pulling each other up onto
  ledges and roofs, and Sunshine squeezing through cat-flaps that Daydream can't fit through.
- Falling into a pit or an alley puts the cat back where it last stood safely.
- Split screen with a camera for each cat, and area names as you enter them.

Still to come: the villagers and their quests, collectibles, pressure stones and gates, crates,
the night chapter, the later chapters' machines, saving, and online play. Until the story is
ported, the gates stand open so the whole village can be explored.

## Test hooks

For checking the game from the command line: `-pbdat=X,Y` starts the cats on a tile,
`-pbdyaw=DEG` and `-pbdpitch=DEG` aim the cameras, `-pbdwalk=SEC` walks Sunshine forward, and
`-pbdshot=FILE` saves a screenshot after 8 seconds and quits.
