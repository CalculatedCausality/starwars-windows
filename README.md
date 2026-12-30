# Star Wars: The Phantom Menace for Windows

A native Windows port of the European PlayStation game (SLES-02034), built from decompiled code, then modded. No emulator, BIOS or recompiled code.

| Where | What | Can it be rebuilt? |
|---|---|---|
| `native/` | The Windows port (tpm-decomp's C, MIT, plus our code) | Tracked |
| `modding/` | Level, model and script tools, our content, and `NOTES.md` (wishes, findings) | Tracked |
| `disc/` | Your disc image and its program `SLES_020.34` (not tracked) | From your own disc |
| `saves/` | Memory card files from the old build (not tracked) | **No: keep** |
| `toolchain/` | Windows compiler (not tracked) | Download again |
| `tc/`, `modding/extracted/` | Python helpers and files taken from the disc (not tracked) | Yes |

Game files are never committed or published.

## Play on Windows

Double-click `Play Base.cmd` for the Base campaign with spider droids, or
open `native/build/level.exe` for Expanded. Choose **Level select** for **Podrace**,
**Space battle**, **Gungan battle** or the **Map editor**. **Mos Espa Arena**
still opens the story mission. See the [Windows guide](native/README.md) for
build instructions, controls, local multiplayer and backing up saves and edits.

## Remaking the disc files (run in `modding/`)
    python3 -I tools/extract.py IMAGE.bin ../disc/SLES_020.34 extracted
    python3 -I tools/dialogue.py extracted dialogue.tsv
    python3 -I tools/movies.py IMAGE.bin movies --native
