# What is wrong with the original engine, and what this client does instead

Everything here was read out of the retail Steam build (1069, June 2016) or measured in real demos.
Addresses refer to `quakelive_steam.exe` unless marked `cgame`.

## Frame rate, latency and stutter

| Original behaviour | Where | Effect | Here |
|---|---|---|---|
| One movement command per rendered frame | `0x4b5de0` | Frame rate changes what the server receives | Commands tick on their own thread at a fixed rate (`cl_cmdrate`, default 250) |
| Movement has no fixed time step | cgame `0x10006870` | Physics differ slightly between 125 and 250 FPS players | Fixed tick, same feel at any FPS |
| Running straight adds a flat 0.55 u/s per step, not per second | cgame `0x100024bd` | More frames, slightly more speed | Reproduced exactly (the server does it too), but at a constant rate |
| Frame cap clamped to 30-250 | `0x4cc2d5` | No use above 250 Hz | Any cap, or none |
| Cap computed as whole milliseconds, `1000 / maxfps` | `0x4cc833` | 240 gives 250, 144 gives 166 | Nanosecond schedule: 240 gives 4.167 ms |
| Only clock is `timeGetTime` | `0x4ef510` | 1 ms rounding on all motion | QPC, sub-millisecond view interpolation |
| Mouse read once per frame on the render thread | `0x4ed14d` | Aim is up to a frame old | Raw input on its own thread, read last before drawing |
| Fixed-function OpenGL, geometry re-sent every frame, one thread | GL imports | CPU-bound | Everything static lives on the GPU |
| Drops to 60 FPS when unfocused | `0x4cc82e` | | Drops to the monitor refresh rate |
| Textures and models load during play | | Stutter when someone joins | Loaded on a background thread |
| Curves change detail with distance | | Popping, cracks | One fixed, exact subdivision |
| Lights clip to white | | Burnt-out areas | 16-bit float light with a soft shoulder |

The first eight rows come from the retail code or from measurements. The last four are known traits of id Tech 3
engines that were designed around here but not measured in the original.

## Delay between hand, screen and server

The server's side was read from `qagamex86.dll`, the rest was measured.

* **How shots are judged.** `0x10051970` moves everybody back to the shooter's command time before a machine gun, shotgun,
  lightning or rail shot is traced. The time is limited to `g_lagHaxMs` (80), but each player only has `g_lagHaxHistory` (4)
  stored positions, one per server frame, so at 40 frames a second it can really look back 75 ms. A command time newer than the
  last frame means no look back at all.
* **What that means.** Drawing enemies one update behind (25 ms plus jitter) and a ping above about 50 ms together exceed 75 ms.
  Shots are then judged against a newer position than the one on screen. `LiveClient::viewSample` measures the real distance
  from every update and moves the picture forward by what is missing, up to 45 ms, and never past the server's present.
* **Price of drawing ahead.** `test_view` compares the prediction (`predict.h`) with 340,991 recorded player steps: 0.49 units off
  on average 10 ms ahead, 1.23 at 25 ms, 1.57 at 45 ms. The hitbox is 33 wide. 5 ms earlier changes about 0.1% of shots.
* **Commands.** A changed key or button makes a command and a packet at once (0.02 ms) instead of waiting for the next 4 ms tick
  and 8 ms packet slot. The slots then move along, so the packet rate hardly changes.
* **Measured on a local server through a relay**: ping 55, enemies drawn 17 ms behind instead of 29; ping 95, look back 82 ms
  instead of 127.
* **Tried without gain and removed.** NVIDIA Reflex "boost": 0.40 against 0.40 ms per frame at 700 fps on an RTX 4070 SUPER. Its
  queue control is not needed, the renderer already waits for the card before it starts the next frame.

## What a player does is worked out here

The original runs the same movement code as the server, including its events, so your own jump is heard at once. This client
only predicted the position at first; sounds, weapon changes and jump pads came back from the server one ping later. Now:

| Action | Rule | Check |
|---|---|---|
| Weapon change, firing, ammo | 200 ms to lower, 200 ms to raise, `weapon_reload_*` from configstring 683 | 508 to 751 states per run on a local server: weapon wrong in 1, ammo in 0 |
| Steps, landing, water | 0.4 of a step cycle per ms running, 0.5 crouched, 0.3 walking | step cycle wrong in 1 to 4 of the same states |
| Jump pads | touching the trigger sets the speed to its `origin2` | nine recorded matches: 6 of 6 the same, no false pad in 23,260 updates |
| Own rail beam | traced against the map when fired; the server's copy is then skipped | |
| Own rockets, plasma, grenades | 1000, 2000 and 700 units/s from 14 units in front of the eye, 25 ms along the path | at most 16 units off when the server's version takes over at ping 0, 36 at ping 65; the gap is blended out over 150 ms |
| Small items | the original's rules (0x10001560) and its list: ammunition, weapons, shards, 5 to 50 health. Armour, mega health and power-ups wait for the server, as they do there | gone and heard after 10 ms, once, also when the server says so later |
| Lifts | replayed where the update had them, then you move along with yours to the time that is drawn | 90 units up at most 0.00 units off the lift, no corrections |

Your own projectile starts one ping ahead of the server's version. After the handover it falls back to it over 400 ms, because
enemies are drawn in the past too and it has to meet them there. Enemy projectiles go the other way: a dodge pressed now
reaches the server `rewind` ms after the picture, so that is how much further they are drawn, never past a wall.

The server puts health and armour of *every* player into the updates (`health`, `armor` in the entity state). The team list
uses it for teammates only.

## Sound for headphones

`Audio::Impl::place`: a rigid ball for a head after Brown and Duda (1998). Each ear gets the sound with its own delay and a
one-pole filter for the shadow of the head, five weak echoes stand for the outer ear and change with height, and sounds from
behind lose some treble. `test_audio` measures it without a device: from the right the left ear is 0.67 ms later and 27 dB
duller, from the front both ears are equal, from behind it is 4 dB duller, and turning around a steady tone does not click.

## Where frame time goes

Measured with `test_demo <demo> - 40 bench=1 cfg=<file> profile=<out>`: `tests/sampler.h` looks at the main thread a few thousand
times a second, and the renderer times each pass on the card (`stats.passes`).

| Found | Cost | Now |
|---|---|---|
| Next frame only started after the card had finished the last one | a third of all time idle | Work overlaps. The start is timed so that a frame is handed over just as the card gets free; the measured wait steers it (`Renderer::waitForFrame`) |
| Hitbox outline switched material on every line segment | 1,600 draws a frame instead of 240 | One closed band, two draws per player |
| Same wall state set again for every piece | 20% of our time in the driver | Pieces that need the same become one draw (all of them with white walls) |
| Walls shaded, then covered by nearer walls | 10% of the scene pass, more with mirrors | Depth of the solid world first |
| Settings looked up through lower-case copies of their names | 5% | A hash of the name, no copies |
| Fog material compiled again for every frame, light angles through sin and cos, skin parts by name | 3% | Looked up once |

Overlapping on its own added 0.14 ms of delay, because one late frame made the next ones queue. With the steering the time from
reading the mouse to the finished picture is 0.41 ms either way. Set `QLNEXT_SERIAL=1` to compare without overlap.

Recorded Clan Arena match, 2560x1440, white walls, hitboxes on, RTX 4070 SUPER: 1,563 frames per second before, 2,800 to 3,200 after.
Taking out the ray tracing later gave 2,961 to 3,556 with the same settings.
Pictures before and after are identical except for the hitbox outline. Tried and dropped: a separate lean wall shader (no gain) and
an 11-bit picture format (4%, but visible steps on white walls).

## Network protocol 91

* Classic id Tech 3 framing: 32-bit sequence, 16-bit qport, 1300-byte fragments, static Huffman code
  trained from the table at file offset `0x140f90`, XOR scrambling keyed on the challenge.
* Field tables: 58 entity fields and 58 player fields at `0x542220`.
* Handshake: `getchallenge ` + 8-byte SteamID + Steam auth ticket, then `connect "<userinfo>"`.
* User commands add `weaponPrimary` and `fov` bytes to the Quake 3 layout.
* Pure reply is `cp <serverid> <module pack> @ <packs...> <check>`; Quake 3 sent the module twice.
* **Self-check byte.** Each client packet carries one byte after the acknowledgements: a status mask
  (`0x565948`) starting at 128, with bits added when function pointers were hooked or the view angles were
  changed behind the engine's back. The 1069 server reads and discards it (`0x4e05fe`). This client sends 0, a
  value the original never reports, so it does not pass itself off as the untouched original.

## Player hitbox

Shots are not tested against the 30-unit box that movement uses. `g_playerCylinders` (default 1) makes the game module use
capsule traces, and the engine turns every player into two shapes (`0x4c6bd0`):

* a vertical cylinder over the full height of the box (-24 to 32, 16 when crouched) with radius 15 x `sv_cylinderScale`,
  1.1 by default, so 16.5. Its flat top and bottom count as well, which only shows when you shoot steeply up or down;
* a sphere of radius 15 x 0.7 = 10.5 centred on the top of the box. A hit there is marked separately (`contents | 0x400`).

Both settings live on the server and are not sent to clients, so a server that changes them cannot be recognised.

Checked with 774 lightning shots on a local server through a relay (49 ms ping), each compared with the server's own count: 754
agree. Without the flat ends it is 745, with a width of 15 it is 746 and with 18 it is 744.

## Lightning gun: what you see and when

* The server rewinds other players in a straight line between two snapshots when it checks a hit, so that is
  exactly how they are drawn. Smoother-looking curves would show enemies where they cannot be hit.
* A strafe reversal shows first in the legs, because the pressed direction arrives before the body has turned round.
  The body itself starts moving the new way after about 41 ms. Turning, steps, leaning and the twitch on a hit follow
  the original's rules to the number (`cgamex86.dll`, pose at `0x1003f350`), and no setting changes them.
* Your own beam and firing sound start on the frame the button goes down instead of a round trip later. Only the server
  decides hits; nothing here changes that.
* Strafe and aim analysis is shown after a fight, never during it, and uses only what was on screen.
* How late your aim answers the opponent (`AimRecorder::answerTime`): the line between both players turns because of either one's
  movement, and your own you know beforehand. The speed of the aim is explained as a mix of the two parts, each with its own delay.
  On a recorded duel that gives 104 to 136 ms for every part of 13 s or more; counting reversals of the line, whoever caused them,
  gave 72 to 140.
* Damage taken is the larger of the health that is gone and `damageCount`. Where hits heal, health alone hides a sixth of it at 40
  updates a second.

## Recordings: two clocks

An update holds the recorded player as of their last command (`commandTime`), but everybody else as of now, about one ping and
one drawn update later. Played back as it is, a beam that hit is seen passing behind its target. Shots are judged against what
stood there at the command time, so that is when the others are drawn (`ClientGame::findLate`). `test_demo <demo> - 53 truth=1`
compares picture and hits on a recorded LG match: the beam is on the target in 97% of 283 hits and 2% of 423 misses, without
the second clock in 59% and 10%.

Seen through the opponent's eyes (`Eyes`), nothing says how late their picture was. `LateFinder` tries every delay up to 160 ms
and takes the one that puts their beam on the target when it hit. The aim of a hit is only in the update after its damage.
Checked with `truth=2`: on the target in 96% of 270 hits. Their health is never shown.

## Bugs found and fixed in this client

* Invisibility: whoever had it was drawn like everybody else. Now it is the original's glimmer, without outline, material or hitbox.
* Lifts: they were traced at the time of each command, but the server moves them once per update. You were shaken on every ride.
* Kill feed: nailgun, chaingun, prox mines and the hook showed each other's icons. The list of reasons is at 0x100199b4.
* Loading a map: textures still on their way from before were finished by one core, and those of the new map were then not waited
  for. All cores help now, and the picture is complete from the first frame (1,711 ms became 23 ms in `test_extras`).
* Somebody joining with a new model made the whole map be laid out again, a hitch in the middle of a fight.
* A screenshot was packed between two frames. Now the card copies the picture and another thread writes it.
* A hit sound was left out when all 128 voices were taken. The quietest sound of the world makes room now.
* Flood protection: commands over the server's limit were dropped. They wait their turn now.
* Flicker online: once 128 snapshots were stored, each new one dropped the player state for a frame and the view snapped.
* Lightning gun: own shots ran on a separate clock that got ahead by 21 ms after every pause. Hit sound and crosshair were
  decided between two real shots, and hits missed that way came a round trip late. Shots now come from the movement code, 0 to
  3 ms from the server's.
* Restarting after an update: Windows did not always tell the new window that it was in front. Menus took clicks, the game
  got no keys.
* Stairs: a step was counted in the unsent part of a tick and again in the tick itself, so the view dipped 8 units.
* Pushing against a player: collision used the drawn position, not the server's latest one, which pulled the view back
  3-8 units on every update.
* Curved walls: collision followed the drawn curve, but the server's is coarser and up to 6 units further in. Pressed against a
  pillar you started inside ours, which stops nobody, and the view went up to 13 units into the wall. `curve_hull.cpp` builds the
  same solid as the game.
* Lightning gun: every tick that hit something drew a bullet impact and played a ricochet. The server sends wall hits
  without a weapon number, which means lightning.
* Clan Arena scoreboard: rows were read with the wrong length and showed players several times.
* Chat and names: every letter outside of English went to the server as a dot. The original sends text as it is (0x4d4e60) and only
  the key for the scrambling treats such letters as dots (0x4bcebe, 0x4bcf53).
* Letters on the screen: trying a long server name in many sizes filled the letter cache, and starting it over costs 10 ms and one
  garbled picture. It makes room while a map loads.
* A server that restarts answers its old players with `disconnect`; the client now knocks until it is let in again. A refusal is
  final once it comes twice.

## Verification

* Local retail server, six game types with bots: no view snaps outside spawns and match end, no camera jumps, and the
  scoreboard lists every player.
* `test_ui` renders every page offscreen, clicks through all of them, and checks config import, undo, automatic saving (`core/settings.h`) and fight
  statistics.

* 56,800 messages from nine real demos decode without error.
* Movement replayed against real server results: median error 0.003 units on Campgrounds (9,988 steps).
* Joined and played on an unmodified local retail server with `sv_pure 1`.
* `a51` servers identify as `Q3 1.32e`: a Quake 3 engine speaking protocol 91. They round velocity every step,
  which is detected and matched; positions there differ by about a third of a unit.

## Read from the original's cgame for 0.14

* **Announcer and match messages** (`announcer.cpp`): `CG_CheckLocalSounds` 0x100435b0, countdown 0x1000eb30, events 0x10019eb0. Lines wait 1.5 s for each other.
* **Zoom sensitivity**, 0x1004d88a: at 0 the factor is `fovY / 75` with the 4:3 height, above 0 `value * fovY / fovY(cg_fov)` with the height of the real screen.
* **Colours**, 0x10075fe0: 26 of them, 25 is white and 26 grey.
* **Sound**, 0x4d9ef0 in the exe: gain `1 - distance * 0.0008`, left and right `0.5 * (1 -+ dot)`. Voices of one player overlap and move with them.
* **Keys** are named by their place on the keyboard, not by the letter on them.

## Read from the original for 0.24

* **Mouse** (exe, 0x4b5800): sensitivity + (accel * (speed - offset)) ^ (power - 1), at most `cl_mouseSensCap`, all of it times the zoom factor. Speed is what moved in one frame over its length; here it is the last 4 ms, because reports come far more often than frames.
* **Weapons** (0x10005e60): haste takes 0.76923 of the pause, scout 0.8, a chaingun below full speed (`stats[8]` under 1000) twice as long. The use key counts once per press.
* **Marks** (`decals.cpp`): 64 units for explosions, 8 for bullets, 24 for rails, 16 for plasma, gone after 10 s with the last one fading. The lightning gun would leave one, too; it is left out on purpose. A shadow is the same thing below a player, 24 units, darker the closer they are to the floor.
* **What players wear** (`signs.cpp`): bits of `powerups` 0 spawn protection, 1 to 3 flags, 4 quad, 5 battle suit, 6 haste, 7 invisibility, 8 regeneration, 9 flight, 15 frozen. Signs over heads are bits of `eFlags`.
* **Dead**: seen from 80 units behind, half the pitch, never through a wall.
* **Watching**: fire goes on to the next player. Jump lets go, but the server does not look at the movement: it waits for button
  `0x800` (qagame 0x10033f82), which the original adds while jump is held (exe 0x4b542f). In team rounds that only works with
  `g_teamSpecFreeCam`.
* **Handicap**: `hc` in a player's string is the health it leaves them, so 200 without one on a server with 200. Shown for people
  only, not for bots (cgame 0x100262d9).
* **Next map**: configstrings 705 to 707, `vote 1` to `vote 3`.
* **Workshop**: configstring 715 lists what a server uses. Steam fetches it (`ISteamUGC`, version 007) before you go in, so nothing is downloaded during a fight. Packs that come in later only fill gaps.
* **Players** (0x1003e6da): `cn` is the clan, shown before the name, `rp` says who is ready, `pq` the place in the queue. Configstrings
  659 and 660 are the first and the second. Many servers write their own text into 3, where the map's title belongs.
* **Scores**: `scores_race` has four fields a row (player, time in ms or -1, ping, minutes), `scores_rr` the round's points where team
  modes have the team, and `scores_ad` no players at all.
* **`cg_autoAction`**: 1 a demo, 2 a screenshot 4 s after the end. The server says when.

`test_extras` plays all of this in a made-up match and checks lifts, pickups, marks and the vote.

## How fast frames can be shown (0.22.0)

Only fullscreen at the screen's own resolution counts; a small window is composed by Windows and shows numbers about twice as high. `qlnext --bench 10 +demo <file>` measures that way, `--window` is for quick looks only.

- After each picture it shows, the graphics driver takes no new work for about 50 to 65 us (its interrupt work on one processor core). That puts the limit near 12,000 to 13,000 fps on an RTX 4070 SUPER with Windows 11, whatever is drawn. Direct3D 12, OpenGL and exclusive fullscreen were not faster.
- A frame that has reached the card before that pause keeps it busy during it. So `renderView` only works things out, `submitView` sends the map first with as few calls as possible, and `sendOff` has the driver's own thread pass it on.
- Upload buffers start over without asking the driver for a new one (`Lap`); that allocation was a hitch of about 80 us in 1 to 2 % of frames.
- With a material on walls, floors and ceilings, colour, shine and relief sit in one texture (`Scenery::packed`), and `PsLaid` needs 75 steps per pixel instead of 192.
- The sky is one pass over everything the map leaves open, so holes never show earlier pictures.
- Async reprojection is not worth it here: it helps a game that runs slower than the screen, moves neither enemies nor clicks sooner, and each warped picture has to be shown too, at the same fixed cost.

## The interface (0.25)

The first version of this rework was tidy flat panels. It read like a tool, not like a game, so it was thrown away. Now every page
stands in front of a scene, and the rules below decide what lies on it.

**The scene** (`src/render/showroom.*`, `src/ui/scene.cpp`)

- Behind everything is the 1920x1080 picture the game has of nearly every map, out of focus where writing lies on it and sharp
  where it is the subject. Pictures melt into each other in 0.4 s.
- Your fighter is the model from the game. It has some 800 triangles, so each is bent along its normals (PN triangles) and split
  on the card until its sides are about 7 pixels long. Its 256x256 pictures are enlarged four times and used as relief as well.
  Corners that lie on each other get one normal first, or the bent triangles gape there.
- Light: one key lamp with a soft shadow, two lamps behind, the lightning gun itself, and the picture of the map from all sides. One
  lamp behind takes the colour of the map, so the fighter belongs into every arena.
- Glass shows the finished picture without the interface, halved five times and enlarged again.
- None of it runs during a match. The only exceptions are the menu and the scoreboard, and only while they are open.

**The controls** (`src/render/plates.hlsl`, `Ui::lit`)

One material at three temperatures: cold steel for what can be pressed, white hot for what is chosen, forged and glowing for the one
main action. Each control is a single plate with all its light: brushed grain, a cut edge that is bright where it faces the lamp,
light and shadow on what is around it. It has a shader of its own that only menus use, so a match does not pay for it.

- Under the mouse the light follows the mouse and a second line closes in around the plate. A press flashes with the click itself
  and cools down in 0.1 s. What is not possible now is the same plate, gone out.
- Looked at for this, none of it copied: the [button layers of Cyberpunk 2077](https://www.behance.net/gallery/133185623/Cyberpunk-2077User-Interface-%28Part-2%29)
  by their artist (edge 30%, 100% under the mouse, a flash for the click), Black Ops 6 (a hot core and light on the surroundings),
  DOOM: The Dark Ages (marks for which one of how many), Halo Infinite (keys as solid little plates), Diablo IV and Battlefield 6.

**The rules**

| Rule | Where from |
|---|---|
| Writing at least 18 units high at 1080 lines, contrast at least 4.5 to 1 | Xbox Accessibility Guidelines [101](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101), [102](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/102) |
| What is selected is a white block, never a faint glow. Back is always one step | [112](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/112), [113](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/113), [114](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/114) |
| Switches count at once, sliders have a number to type into | NN/g on [toggles](https://www.nngroup.com/articles/toggle-switch-guidelines/) and [sliders](https://www.nngroup.com/articles/gui-slider-controls/) |
| Two levels, Easy and Advanced, and nothing folded away inside them | [Progressive disclosure](https://www.nngroup.com/articles/progressive-disclosure/) |
| An answer within 0.1 s, pages in place within 0.3 s, and nothing waits for them | [Response times](https://www.nngroup.com/articles/response-times-3-important-limits/), [animation](https://www.nngroup.com/articles/animation-duration/) |
| Few places, always the same ones, saved without asking | [Menus](https://kotaku.com/the-ten-commandments-of-video-game-menus-5955855), [options](https://gamedeveloper.com/design/create-better-game-settings-options-handy-checklist-) |
| One clear main action, simple shapes, decoration only where it does something | [VALORANT's interface](https://playvalorant.com/en-us/news/game-updates/preview-the-future-of-valorant-s-interface/) |
| In the HUD only what can change your next decision within two seconds | [id Software's UI artist](https://vsquad.art/blog/expert-interviews/doom-ui-daniel-gagne/) |
| Bars and brightness for the corner of the eye, large numbers for reading | [Peripheral vision](https://gamedeveloper.com/design/perceiving-without-looking-designing-huds-for-peripheral-vision), [study](https://www.yorku.ca/mack/ec2018.html) |

Words are only where a name alone does not say it. Orange is the main action or your own numbers, nothing else.
