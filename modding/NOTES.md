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
- `tools/play-test/`: build script and hidden test driver. Buttons use `press`; `set_input` holds a button for ever.
- Not tested: sound, real controller or keyboard, saving and loading, later levels, long play.

## Playable copy in C:\PhantomMenace (27 Dec 2026)
- `build.ps1 -Dir build-play -Debug OFF`, then copy the exe, its .execution.json, bios, assets and mods to the game folder.
- Movies ran at about 37 frames a second until the disc-loaded movie player was converted: `overlays.ps1` fills `cache/`. Now about 50, the PAL rate.
- The framework's `overlay_toolchain/python` lacks its standard library; it was replaced from `tc/python`, and `psxrecomp-game.exe` needs libc++.dll and libunwind.dll beside it.
- The test driver needs a build with `-Debug ON`; the playable copy has no debug server.
