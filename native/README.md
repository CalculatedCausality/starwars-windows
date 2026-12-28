# Native Windows gameplay port

`src/`, `include/` and `LICENSE` are unchanged from [tpm-decomp, US Rev 1](https://github.com/esp-cpp/tpm-decomp/tree/5131699afed0a9bb4b8889b2acf4c96c1882534d)
at `5131699afed0a9bb4b8889b2acf4c96c1882534d` (MIT).

Build from the repository root in WSL with `bash native/build.sh`. This requires
Clang and LLVM 14 in WSL and `toolchain/bin/i686-w64-mingw32-clang.exe`.
Double-click `native/build/level.exe` to start. The game locates the repository
from the executable. Click a menu item or use arrows and Enter. Level select
includes all eleven levels and the custom Gungan battle. Esc pauses or goes back.

Use only trusted,
unmodified EU files: `disc/SLES_020.34` for game data tables and the
`.LVL`, `.VRJ` and `.VRM` files in `modding/extracted/` for each level.
Keep `FRONT.VRM`, `ETITLE.VRM` and `TPAGE1.BTP` in that directory too.
For sound, keep `Star Wars - Episode I - The Phantom Menace (Europe).bin`
in `disc/`. `audio.h` reads effects, speech and music from FILE.000–002,
decodes ADPCM to stereo PCM and plays it with Windows waveOut. Missing audio
hardware or a missing image allows silent play.

**Save game** in the pause menu writes one slot at
`%LOCALAPPDATA%\PhantomMenaceNative\game.sav`. Back it up separately.
Loading replays recorded inputs from the start of the current level without
drawing intermediate frames. Long sessions take longer to restore. Keep the
same level files and game version. Changed level data is rejected, and
restoration checks position, health, actor count and kills before resuming.

Run `nice -n 10 python3 -IB modding/tools/build_pack.py` to regenerate
six changed LVLs and GARDEN.VRM under `modding/built/`. Keep the scripts
and original files; the ignored output is disposable. Bare level names
prefer built data and use extracted files for unchanged assets.
`--original` forces extracted data. Explicit paths select files directly.
Rebuild the pack for the shared disc shouts 2274–2276. Squad shouts share
a three-second cooldown and yield to dialogue. FEDSHIP keeps commander
script 3: approaching within 1,163 units sets world[3] to 2. Qui-Gon's
script 4 repeats warnings at waypoint 4 until that signal or world[0] = 3.
Using the interact button can shorten the interval.

```
nice -n 10 native/build/level.exe FEDSHIP
nice -n 10 native/build/level.exe GARDEN --battle
nice -n 10 native/build/level.exe GARDEN --original
```

`GARDEN --battle --capture` checks for fire from both sides over 180 ticks.
Rebuild the custom pack after changing `gungans.py`. `GARDEN --battle --test-shields`
checks the two deployed destroyers and tests infantry spacing each frame.
Custom GARDEN riflemen try alternate headings before taking a step into a squadmate.
The carrier uses a generated armour detail layer over the disc paint. The tank
round and missiles use a new finned mesh with the disc model's +Y axis and
100-unit length; the original has 16 untextured body triangles and four fins.
`FEDSHIP --test-shields` stages the added patrol
and calls the player pickup handler with item 10. Both capture `native/build/level.bmp`.
The renderer uses picture 6 and fades actor bubbles with health. The recovered
shot handler skips the shock effect for halos (the shock effect itself is still
stubbed). Actor defense handles shot blocks and saber clashes. Player protection
uses the recovered shield timer.
`--test-exit` starts within the scripted gate radius on FEDSHIP or GARDEN;
`FEDSHIP --test-return` checks the hangar gate. Teleports skip the fade.
Use `--original` for the original `--fight` scenarios below.

W/S move, A/D turn, Shift runs, Space jumps. Left click or Ctrl attacks.
Tap repeatedly to chain strikes, or hold for a sustained attack. The click
that focuses the window counts. Hold right mouse or B with the saber drawn
to block incoming shots or nearby blows.
Q uses Force Push. X/Z cycle weapons. E interacts, arrows and Enter select replies. F toggles free flight
(WASD, Q/E, arrows). Free flight leaves the game running. Use Esc then Quit to exit.

Append `--capture` to run 31 ticks from the level start, or `--walk` for
forward input. `--fight` stages the player near an existing enemy (FEDSHIP
15 or GARDEN 10) and feeds timed actions. Scripts choose enemy behaviour.
It checks shooting, damage, blocks, swings, jump and landing, plus speech
on FEDSHIP (150 ticks) and enemy and player death on GARDEN (330 ticks).
Each test overwrites `native/build/level.bmp`. These are encounter checks;
they do not establish that either mission can be completed.

`recovered.sh` compiles the complete actor units including `func_8003289C`,
links the player state callbacks and removes unreachable code. `runtime.h`
maps EU records onto native objects and functions. `play.h` advances those
processes at 30 Hz. `models.h` renders live skeletons and advances all four
animation tracks. `world.h` indexes static triangles for ground and sight
queries. Recheck source ranges and generated adaptations when changing
upstream. Build output is disposable; keep original disc files separately.

`FEDSHIP --test-mouse` sends three quick clicks through the window procedure.
`GARDEN --original --test-guard` checks a right-button block under fire.
`FEDSHIP --test-door` checks closed and open collision, then advances movers
alone after leaving the plate to check the return without further triggers.
`FEDSHIP --test-lift` and `GARDEN --test-platform` activate movers directly
and check carrying. `FINAL --test-crate` uses forward and interact to push.
`SWAMP --test-water` checks swimming; `FEDSHIP --test-pickup` checks healing.
`FEDSHIP --test-finish` invokes the win action and checks SWAMP startup.
Level transitions launch another process with per-character health, ammo,
items and campaign flags. Version 2 saves include the level's starting state.
`FEDSHIP --test-audio` checks for non-silent music, dialogue and effects
and buffers returned by Windows. Other encounter checks mix silently.
`--test-menu` exercises title, level selection, pause and saving in
`native/build/menu-test.sav`. Follow with `--test-load` to verify restoration.
Use `GARDEN --battle --test-menu` then `--test-load` for the custom battle.

Status bars use FRONT.VRM and recovered HUD routines. The native menus use
the disc title picture. Projectile sprites, weapon meshes and blade geometry
come from the game. The camera, lighting, reflection mapping, saber trails,
lightning, explosions and audio mix are approximate. Scripted and dialogue
cameras have been spot-checked in QUEEN and MAUL. Impact sparks and smoke
are native approximations. Set `TPM_REVERB=1` for effects-only reverb
using disc coefficients and estimated room assignments. It defaults to off.
Optional movie files from `modding/tools/movies.py disc/*.bin modding/movies --native`
play locally; use `--movie 0` to check the first clip. Level startup
checks do not verify full missions, special weapons or branching conversations.

## Campaign completion

Run `nice -n 10 native/build/level.exe FEDSHIP --route native/routes/FEDSHIP.txt`
from the repository root. Each line supplies X, Y, arrival radius, tick budget
and keys. A zero radius holds input for the specified duration. A pass requires
the level's win action from its normal entrance. Runs use the default level
files and fresh starting inventory. They test simulation without rendering
intermediate frames. A continuous campaign with carried inventory is a separate check.
`C` targets the actor in column one with normal movement and attacks at
the range in column two. `V` waits for that actor to reach the specified
waypoint. Both use zero radius and respect the tick budget.
Append `--route-frame N` to capture a frame instead of testing completion.
`--test-transition` checks the handoff after a route win, including a
test save, replay and restart in the next level. It uses `native/build/menu-test.sav`.

| Mission | Finish verified? | Evidence or missing check |
| --- | --- | --- |
| FEDSHIP | Yes | Won at tick 8,581 with 65 health, using switches 18–20 and the lift. |
| SWAMP | Yes | Won at tick 11,039 with 36 health after moving the crate, crossing the vine and escorting Jar Jar to Qui-Gon. |
| GUNGA | Yes | Won at tick 16,563 with 100 health. Waiting nearby lets Jar Jar reach waypoint 15 in the bongo bay. |
| GARDEN | Yes | Won at tick 1,568 with 70 health via the custom battlefield and jumping Force pushes on levers 123 and 122. |
| QUEEN | Yes | Won at tick 21,444 with 9 health after opening both gates, escorting the Queen to Qui-Gon and boarding the ship. |
| ESPA | Pending | Entrance-to-win run. |
| RACE | Yes | Won at tick 15,874 with 3 health after the arena, Watto's wager, the capacitor chase and race commentary. |
| MAUL | Yes | Won at tick 2,689 with 76 health after the encounter, Anakin's escape and ship departure. |
| BIGCITY | Yes | Won at tick 27,985 with 55 health after rescuing the Queen, crossing the rotating bridges, defeating the mercenary and reaching Palpatine. |
| ASSAULT | Pending | Entrance-to-win run. |
| FINAL | Pending | Final fight and ending. |

## Whole-source compile inventory

Run `bash native/compile.sh` from the repository root on Linux with Clang
and GNU nm supporting i386 COFF. `build/` is disposable. It contains the
objects, raw `nm.txt` and grouped `undefined.txt` (one leading C underscore
removed). The inventory covers every object before dead-code elimination.
Address-only SDK identifications follow upstream comments and are provisional.

Like upstream `recomp/rv/names.sh`, this selects `NON_MATCHING` C and
`TPM_PORT` layout checks. `rt_gte.h` supplies declarations only. No psyz,
translated code, BIOS or memory image is linked. `bridge.h` replaces upstream
pointer and callback macros for the gameplay build.
