# qlnext

A Quake Live client written from scratch, mostly for LG duels. You play on the normal servers with your Steam account.

![LG fight on white walls](docs/images/duel.jpg)

- jumps, shots and weapon switches show up right away instead of after your ping
- runs at thousands of fps, and fps doesn't change how you move
- own sensitivity, fov, zoom and crosshair for every weapon
- saves your LG fights: accuracy of both sides, damage, who won, how you aimed and dodged
- keeps a match as a demo afterwards, even if you weren't recording
- during a fight you can hear only your opponent
- white, dark or plain walls, enemy colours, custom crosshairs and hit sounds
- 25 ready-made looks without beams, and one click back to your own
- a health bar that shows what you won and lost over the last second
- announcer, votes, countdowns and medals like in Quake Live, with your own settings for them
- outlines on players and map corners, maps that fade into the distance, every player model
- takes over your Quake Live config and binds

| | |
|---|---|
| ![Dark walls](docs/images/close.jpg) | ![Settings for one weapon](docs/images/weapons.jpg) |
| ![Enemy colours](docs/images/enemies.jpg) | ![Crosshair settings](docs/images/crosshair.jpg) |

![Some of the looks](docs/images/looks.jpg)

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
