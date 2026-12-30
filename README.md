# qlnext

A Quake Live client written from scratch, mostly for LG duels. You play on the normal servers with your Steam account.

![The first screen: your fighter in front of the gate to the server you would join](docs/images/home.jpg)

- jumps, shots and weapon switches show up right away instead of after your ping
- runs at thousands of fps, and fps doesn't change how you move. On a slower graphics card your mouse is read just before the card gets free, so nothing waits in a queue
- own sensitivity, fov, zoom and crosshair for every weapon
- saves your LG fights: accuracy of both sides, damage, who won, how you aimed and dodged
- keeps a match as a demo afterwards, even if you weren't recording
- during a fight you can hear only your opponent
- a plain HUD with just your health, or a full one with bars, accuracy and a kill feed. Drag every part to where you want it
- opens on the best server for you right now: its arena is behind the gate, Enter takes you through
- Easy settings with a handful of choices per page, Advanced with everything
- white, dark or plain walls, enemy colours, hit sounds, and sharp crosshairs or a picture of your own
- 13 painted skies that cost no fps, or your own panorama
- brick, marble, steel, ice and 18 more materials for the map, 22 for enemies
- 35 ready-made looks without beams, and one click back to your own
- audio presets, for example only footsteps, pain and your hit sound
- Steam pictures in the scoreboard, profiles of the people you play with, and your friends' servers
- the names somebody has used before, and your own alias for them
- announcer, votes, countdowns and medals like in Quake Live, with your own settings for them
- gets the maps a server needs from the Steam Workshop before you join, and gets you back in after a server restart
- flags, power-ups, wall marks, race times and the vote for the next map like in Quake Live
- outlines on players and map corners, fog from light to very thick over map and players, every player model
- own colours for head, body, arms, hands, legs and feet
- a Fun page: hold a key to pee on whoever you beat, in third person. Only you see it
- takes over your Quake Live config and binds
- updates itself from here when you press the button

| | |
|---|---|
| ![Server list](docs/images/play.jpg) | ![The full HUD](docs/images/hud.jpg) |
| ![Sound settings](docs/images/sound.jpg) | ![Crosshair settings](docs/images/crosshair.jpg) |

![LG fight on white walls](docs/images/duel.jpg)

![Some of the looks](docs/images/looks.jpg)

![Materials and skies](docs/images/materials.jpg)

![The skies](docs/images/skies.jpg)

![Dark walls](docs/images/close.jpg)

## Install

You need 64-bit Windows 10 or 11 and Quake Live installed on Steam. Steam has to be running to play online.

Get the zip from [releases](../../releases), unpack it and start `qlnext.exe`. Every change is saved right away. Settings, demos and stats are in `Saved Games\qlnext` in your user folder, so you can start the exe from anywhere.
It only reads your Quake Live folder and never changes it.

## Build

Install CMake, Ninja and [WinLibs](https://winlibs.com) GCC, then:

```powershell
.\build.ps1 -Install
```

Notes on the netcode, movement and hitboxes are in [docs/ANALYSIS.md](docs/ANALYSIS.md).

## Licence

[GPL-2.0-or-later](LICENSE). Not made or approved by id Software, Bethesda or Valve. No game files in here, the pictures are screenshots.
