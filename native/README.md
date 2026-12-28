# Native Windows level proof

`src/`, `include/` and `LICENSE` are unchanged from [tpm-decomp, US Rev 1](https://github.com/esp-cpp/tpm-decomp/tree/5131699afed0a9bb4b8889b2acf4c96c1882534d)
at `5131699afed0a9bb4b8889b2acf4c96c1882534d` (MIT).

From the repository root in WSL, run `bash native/build.sh` (uses
`toolchain/bin/i686-w64-mingw32-clang.exe`), then
`nice -n 10 native/build/level.exe`. Keep the repository root as the working
directory. WASD walks, arrows orbit, Shift accelerates and F switches between
the follow camera and free flight (Q/E lowers/raises). Esc closes.
The Win32 window uses OpenGL compatibility calls.

The tested input is the original EU `modding/extracted/GARDEN`
(`.LVL`, `.VRJ` and `.VRM`). Use trusted, unmodified files only. For a bounded test use
`nice -n 10 native/build/level.exe modding/extracted/GARDEN --capture`;
it writes `native/build/level.bmp` and exits after 31 frames. Replace
`--capture` with `--walk` to follow the hero up the first steps.

`models.h` uses recovered animation timing, interpolation and skeleton
transforms with native model pointers. Every placement starts on clip 0,
including normally inactive spawns. `walk.h` controls GARDEN spawn 126
using clip 8 and collision against static level triangles. The controller
does not handle other actors, moving platforms, jumps or camera obstructions.
Other levels are unverified and reflective model parts are unsupported.

`build.sh` selects C ranges from the pinned source. Recheck ranges when
updating upstream. The loader runs the nine relocation functions using
native pointers. The renderer reads cell faces and near texture palettes;
it skips sprites and lighting. `ticks.h` runs the recovered
script loop with a subset of cases for spawn 7, script 9, through its
first countdown. A moving test cylinder crosses the actor's body and the
recovered collision code calls a contact counter. This separate test stops
after 31 ticks; walking and animations continue. Unsupported operations
abort. No full AI, sound, skeleton contacts or projectiles yet.

## Whole-source compile inventory

Run `bash native/compile.sh` from the repository root on Linux with Clang
and GNU nm supporting i386 COFF. `build/` is disposable. It contains the
objects, raw `nm.txt` and grouped `undefined.txt` (one leading C underscore
removed). The inventory covers every object before dead-code elimination.
Address-only SDK identifications follow upstream comments and are provisional.

Like upstream `recomp/rv/names.sh`, this selects `NON_MATCHING` C and
`TPM_PORT` layout checks. `rt_gte.h` supplies declarations only. No psyz,
translated code, BIOS or memory image is linked. Upstream's `FN`, `OR_RAM`,
`ADDR24`, `SCRATCH` and `WAITS` still assume its runtime; replace those
uses with native callbacks, checked pointers, local storage and host timing.
