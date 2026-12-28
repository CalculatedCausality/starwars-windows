# Native Windows object build

`src/`, `include/` and `LICENSE` are unchanged from [tpm-decomp, US Rev 1](https://github.com/esp-cpp/tpm-decomp/tree/5131699afed0a9bb4b8889b2acf4c96c1882534d)
at `5131699afed0a9bb4b8889b2acf4c96c1882534d` (MIT). No disc input is used.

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

First headless target: validate an EU LVL in an owned buffer, adapt the
relocation sequence in `src/load.c` lines 98–108 and inspect `func_80028DA8`.
Initialize the required tables, actors and body list with native storage.
Drive `func_8003289C` and `func_8002AE50` for one deterministic tick.
Link only reachable sections and check indirect calls separately.
