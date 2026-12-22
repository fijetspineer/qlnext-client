# qlnext

A Quake Live client written from scratch, mostly for LG duels. You play on the normal servers with your Steam account.

![LG fight on white walls](docs/images/duel.jpg)

- jumps, shots and weapon switches show up right away instead of after your ping
- runs at thousands of fps, and fps doesn't change how you move
- own sensitivity, fov, zoom and crosshair for every weapon
- saves your LG fights: accuracy, damage, who won, where your shots went
- white, dark or plain walls, enemy colours, custom crosshairs and hit sounds
- takes over your Quake Live config and binds

| | |
|---|---|
| ![Dark walls](docs/images/close.jpg) | ![Settings for one weapon](docs/images/weapons.jpg) |
| ![Enemy colours](docs/images/enemies.jpg) | ![Crosshair settings](docs/images/crosshair.jpg) |

## Install

You need 64-bit Windows 10 or 11 and Quake Live installed on Steam. Steam has to be running to play online.

Get the zip from [releases](../../releases), unpack it and start `qlnext.exe`. Settings, demos and stats are saved next to it.
It only reads your Quake Live folder and never changes it.

## Good to know

- Escape opens the menu. The keys for each page are at the bottom.
- Press `W` on a full server and it joins when someone leaves.
- In demos, `N` and `P` jump to the next or last frag.
- `bind x "+weapon 6"` holds the LG only while you press x. `bind x "weapon 6 8 3"` picks the first one with ammo.
- The console knows the Quake Live commands. Type `cvarlist crosshair` to search.

## Fair play

No wallhacks and no aim help. Hitboxes only show in demos, when you watch, and on your own server.

## Missing

- downloading workshop maps (join once with the normal game first)
- voice chat and friends
- wall marks, portals and some game mode extras

## Build

Install CMake, Ninja and [WinLibs](https://winlibs.com) GCC, then:

```powershell
.\build.ps1 -Install
```

Notes on the netcode, movement and hitboxes are in [docs/ANALYSIS.md](docs/ANALYSIS.md).

## Licence

[GPL-2.0-or-later](LICENSE). Not made or approved by id Software, Bethesda or Valve. No game files in here, the pictures are screenshots.
