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

```
nice -n 10 native/build/level.exe FEDSHIP
nice -n 10 native/build/level.exe GARDEN --battle
nice -n 10 native/build/level.exe GARDEN --original
```

`GARDEN --battle --capture` checks for fire from both sides over 180 ticks.
`--test-exit` starts within the scripted gate radius on FEDSHIP or GARDEN;
`FEDSHIP --test-return` checks the hangar gate. Teleports skip the fade.
Use `--original` for the original `--fight` scenarios below.

W/S move, A/D turn, Shift runs, Space jumps. Left click or Ctrl attacks.
Tap repeatedly to chain strikes, or hold for a sustained attack. The click
that focuses the window counts. Hold right mouse or B with the saber drawn
to block incoming shots or nearby blows.
E interacts, arrows and Enter select replies. F toggles free flight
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
Level transitions launch another process and reset player inventory and health.
`FEDSHIP --test-audio` checks for non-silent music, dialogue and effects
and buffers returned by Windows. Other encounter checks mix silently.
`--test-menu` exercises title, level selection, pause and saving in
`native/build/menu-test.sav`. Follow with `--test-load` to verify restoration.
Use `GARDEN --battle --test-menu` then `--test-load` for the custom battle.

Status bars use FRONT.VRM and recovered HUD routines. The native menus use
the disc title picture. Projectile sprites, weapon meshes and blade geometry
come from the game. The camera, lighting, reflection mapping, saber trails,
lightning, explosions and audio mix are approximate. Scripted camera cuts,
reverb, missile smoke and some impact particles remain missing. Level startup
checks do not verify full missions, special weapons or branching conversations.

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
