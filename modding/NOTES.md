# Phantom Menace mods: owner's wishes and findings (27 Dec 2026)
Wishes: new levels, a longer game, better dialogue, improved cutscenes, better enemy and companion AI, a bigger game overall ("bigger app"), "everything".
Order: unmodified game running on Windows; one tiny mod; decode level/script formats; extend one level; new level.
- Never write to /mnt/dev/starwars (originals). Tools here only read the image.
- File table at 0x800715e4 in SLES_020.34, 106 files in FILE.000 (tools/extract.py). Dialogue is plain text inside *.LVL (dialogue.tsv).
- Text table decoded: see tools/dialogue.py header. All 11 levels parse. First byte of each entry is still unknown.
- FILE.003 = 12 movies, MDEC 15 fps with 37.8 kHz stereo XA sound (tools/movies.py).
- Not decoded yet: level geometry, scripts, in-engine scenes, FILE.001 and FILE.002 streams.

## First Windows test (27 Dec 2026): works on the free BIOS
Port commit 6c9283a, test build. Intro movies, title screen, new game, first level (Trade Federation ship), dialogue scene, walking and lightsaber all worked.
- Hidden OpenGL run in the first level: 474 frames in about 10 s (PAL target is 50 a second).
- `tools/play-test/drive.py` drives the test build one step at a time (replaces play.py).
- Not tested: sound, real controller or keyboard, saving and loading, later levels, long play.

## Playable copy in C:\PhantomMenace (27 Dec 2026)
- `build.ps1 -Dir build-play -Debug OFF`, then copy the exe, its .execution.json, bios, assets and mods to the game folder.
- Movies ran at about 37 frames a second until the disc-loaded movie player was converted: `overlays.ps1` fills `cache/`. Now about 50, the PAL rate.
- The framework's `overlay_toolchain/python` lacks its standard library; it was replaced from `tc/python`, and `psxrecomp-game.exe` needs libc++.dll and libunwind.dll beside it.
- The test driver needs a build with `-Debug ON`; the playable copy has no debug server.

## Tests and first mod pack (27 Dec 2026)
- All 11 levels load and draw (levels.py). Memory card save then load after a full restart: passed. Sound output is present; nobody has listened to it.
- Speed in the playable copy, levels 2, 5 and 8: steady 50 on the fast cores, 63-84% busy. Hidden runs land on the slow cores and read 27-46: set affinity before measuring.
- Current level: u32 at 0x800b6b30; state at +4 (2 = playing, 3 = finished, moves to the next level). Level list at 0x800792d0.
- Subtitles setting: byte at 0x80077b6c.
- Level file: [6]/[7] character models (count, pointer table, 0x74-byte records), [8]/[9] scripts, last table = placed SOUNDS, not characters. The sounds table maps through 347 global ids.
- First pack: `tools/build_pack.py extracted packs/first-pack OUT`; install under `mods/installed/phantom.first-pack/0.1.0`.
- Seen working in the game: subtitles, new dialogue. Level choice and character swaps: not confirmed yet.
- Level choice confirmed (New Game to Coruscant; Load Game still loads the saved level). The menu result is stored in 0x80030be0, so the patch goes there, not in the main loop.
- Memory: the 8 MB feature (`psx.enhancement.8mb-ram`) runs with this game. 0x80200000-0x807fffff is separate, writable and unused by the original. Stock RAM is full: largest empty block seen is 12 KB. The game does not use the extra memory by itself; level buffers and limits must be moved or raised. 8 MB is the framework's ceiling for console memory; native C plugins can use ordinary PC memory.
- Mods are on in the playable copy through `default_enabled`; level choice is off there.

## Characters and scripts decoded (28 Dec 2026)
- Level header u32 [83]/[84] = placed characters and objects (count, pointer table). Record layout in `tools/characters.py`; flag bit 0 = present from the start. All 11 levels parse: 2,249 records. No level has more than 255.
- Live characters: array at 0x8008afec, 0x130 bytes each; +0x04 placement record, +0x0c id, +0x10 script, +0x80 position (`tools/actors.py`).
- Scripts: interpreter at 0x800328cc, command table 0x800802d0. Instruction = u8, u8 command, u16 argument (index into the script's value pool, or the value itself when command bit 7 is set). 987 scripts, about 60 commands; meanings not worked out yet.
- Moving, waking and strengthening existing characters works. Adding NEW ones needs a longer level file, so the level must move into the extra memory first.
- Not checked: fights with the tougher guards.
