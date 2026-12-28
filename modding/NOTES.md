# Phantom Menace mods: owner's wishes and findings (27 Dec 2026)

## Direction: a true Windows port (owner, 28 Dec 2026)

Owner: "it shouldn't even be a simulated PS1", "removing the PS1 element completely", at least 200 times faster. No emulator, BIOS, console memory or limits; only the disc's content is read, as ordinary files. REA is the tool for the EU executable. The recompiled build stays as the playable copy until the port can replace it; no more console speed tuning (`idle_wait.c` dropped, in Git history).

**Do not launch the recompiled (PlayStation BIOS) build again**, hidden or visible (owner, 28 Dec 2026, after a visible test run). Test on the native port only.

- Source: tpm-decomp (MIT) has all 869 game functions as non-matching C; its desktop build is still a recompiler, so drawing, sound, input, saves and movies are ours to write. EU matches on 4 sampled functions (heap alloc 80011D00, level load 800129F8, body collisions 8002AE80, actor script 800328CC); 571 data symbols need mapping.
- Intended shortcut (untested): build first as 32-bit x86, so the game's 32-bit pointers and file offsets work unchanged.
- First proof: a Windows program that loads an EU level and runs the recovered actor scripts and collisions with no translated instructions.

- 28 Dec 2026: the game moved to `game/` inside the project (ignored by Git). A folder move breaks the relative disc path: `game/game.toml` now gives it in full (do the same for a build-test run with `--disc`). Pack 0.7.0 (bigger battle, new pool) runs in the test build; playable copy stays on 0.6.0 until the field colours are fixed and build-play is rebuilt.

**The old recompiled build was deleted (owner, 28 Dec 2026: "fully delete ... the old builds").** Gone: `port/`, the playable `game/`, its test scripts, framework patches, plugins and desktop shortcut (Git history has the tracked ones; earlier sections below describe it and are findings only). Kept: `saves/`, `disc/`, `toolchain/`. Clean-up list: `build_pack.py` still writes an old-style mod pack; the native port must apply the droid, Gungan, field and exit changes itself, then remove it.

Wishes: new levels, a longer game, better dialogue, improved cutscenes, better enemy and companion AI, a bigger game overall ("bigger app"), "everything".
Order: unmodified game running on Windows; one tiny mod; decode level/script formats; extend one level; new level.
Added 28 Dec 2026: (1) many more droids and droidekas that talk, work as a team, have more moves and behave less "on rails", on every level (in progress); (2) then a full overhaul of the lightsaber mechanics; (3) mods that can keep growing: extend the levels and make wholly new ones. Needs the map geometry format (*.MAP and the undecoded parts of *.LVL), then an editor.
(4) A custom level reached through a custom exit. Stage 1: our own exit and level using existing rooms, with our characters and quest. Stage 2: our own rooms. Leads for the format: tpm-decomp `src/load.c` (world loading), `include/faces.h`, `src/game_5D970.c` (cells and faces used for collision).
(5) Owner: instruction patches are not a good way to do this; decompile and patch properly. Direction: replace whole functions with our own C. tpm-decomp (MIT) has all 869 game functions as C, non-matching, US Rev1 only, so each one used must be matched to its EU address. PSXRecomp can swap a function for native C (`port/psxrecomp/runtime/include/func_override.h`, `psx_mod_register_function_override`): no size limit. Not yet tried here. It should retire the `[[patch]]` instruction edits in `build_pack.py`.
(6) Owner: a public repository once further along. Publishing needs their yes. Before it: no game files or anything derived from the disc (extracted data, script text, built levels, generated code, game build); check the whole Git history, including the author email; PSXRecomp is PolyForm Noncommercial, so say non-commercial and keep its notices.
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

## Playable copy in C:\Users\mauco\Documents\GitHub\starwars-windows\game (27 Dec 2026)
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
- Seen working in the game: subtitles. The first-level dialogue rewrite was removed at the owner's request (original script restored, pack 0.4.1). Level choice and character swaps: not confirmed yet.
- Level choice confirmed (New Game to Coruscant; Load Game still loads the saved level). The menu result is stored in 0x80030be0, so the patch goes there, not in the main loop.
- Memory: the 8 MB feature (`psx.enhancement.8mb-ram`) runs with this game. 0x80200000-0x807fffff is separate, writable and unused by the original. Stock RAM is full: largest empty block seen is 12 KB. The game does not use the extra memory by itself; level buffers and limits must be moved or raised. 8 MB is the framework's ceiling for console memory; native C plugins can use ordinary PC memory.
- Mods are on in the playable copy through `default_enabled`; level choice is off there.

## Characters and scripts decoded (28 Dec 2026)
- Level header u32 [83]/[84] = placed characters and objects (count, pointer table). Record layout in `tools/characters.py`; flag bit 0 = present from the start. All 11 levels parse: 2,249 records. No level has more than 255.
- Live characters: array at 0x8008afec, 0x130 bytes each; +0x04 placement record, +0x0c id, +0x10 script, +0x80 position (`tools/actors.py`).
- Scripts: interpreter at 0x800328cc, command table 0x800802d0. Instruction = u8, u8 command, u16 argument (index into the script's value pool, or the value itself when command bit 7 is set). 987 scripts, about 60 commands; meanings not worked out yet.
- Moving, waking and strengthening existing characters works. Adding NEW ones needs a longer level file, so the level must move into the extra memory first.
- Not checked: fights with the tougher guards.

## Levels in the bigger memory (28 Dec 2026)
- Level loader 0x800129f8: loads the LVL to one base address (was 0x800bbd40), stores it at 0x8009a9fc, then relocates every pointer from it. Drawing buffers follow the level, up to a limit set at 0x80012bc8.
- `big-memory` feature: three patches put the level at 0x80200000 and the limit at 0x807ff800. All 11 levels loaded and drew this way in the test build; the largest (RACE) ends at 0x803100bc.
- Framework change (port/psxrecomp branch `big-memory`, copy in `patches/`): trusted mod memory raised from 1 MB to one 464 MB data block at 0x81000000, reserved by plugin `psx.data-ram`. CPU data only: disc and graphics DMA, and code, cannot use it. 512 MB is impossible as one block because console hardware owns the top of that range.
- `bigger-ship` feature: a longer FEDSHIP.LVL in ZANZIBAR.000 (28 MB of zeros, sector 272687) with two added characters; the file table entry is patched to point there. Tested: both added characters (131, 132) are live and drawn; all other levels still load. Some start positions are refused without a message, so check with `play-test/act.py`.
- 464 MB block tested at its first, middle and last bytes. Quick saves hold only the used part (2-4 MB files).
- Quick load used to write the stock-format file table entry back over the converted one; fixed in the framework (`main_write_still_ours`) and tested by reloading the level after a quick load.
- Playable copy: pack 0.2.0 with bigger memory and the longer first level on. The version before it is in `C:\Users\mauco\Documents\GitHub\starwars-windows\game\build-tools\previous`.
- Quick saves made before 28 Dec cannot load with the bigger memory on; memory card saves are unaffected.

## Character scripts solved; first side quest (28 Dec 2026)
- Meanings of the script commands come from github.com/esp-cpp/tpm-decomp (MIT; `src/actor1.c`, `runActorScript`, US Rev 1). European addresses are about 0x30 higher. All 987 scripts decode (`tools/scripts.py`; full text in `script-text/`, not in Git). 2 jump targets in the originals are out of range.
- A script runs from step 1 every frame, then from its current state. A question that fails goes to its `else` step or ends the frame.
- `tools/script_compiler.py` compiles our own; `packs/first-pack/stranded-droid.script` is the first. build_pack appends script, texts and characters to the longer level. New lines borrow recording 223, the shortest, so they are silent.
- A talk starts only when the player and the character face each other: give a new character the right `facing` or make it GO to the player first.
- DONE flags 50-998 are used by the game; 999 is ours. `others[16]` in a placement record names the characters a script can MAKE; MAKE script -1 = its own.
- Test helpers (test build only): `play-test/warp.py`, `nav.py`, `who.py`. A character's state is at actor +0x4a, variables at +0x34.
- Seen working: ask, choose "Then show me", health pack appears and can be picked up, thank-you line. NOT tested: "Not now", walking away, and the quest after saving and loading.
- Installed in the playable copy as pack 0.3.0 (previous pack in `build-tools\previous`).

## Folders (28 Dec 2026)

- Project (this repository): `C:\Users\mauco\Documents\GitHub\starwars-windows`. Game and build tools: `...\GitHub\starwars-windows\game` (never publish it).
- The old `/mnt/dev/starwars-windows` was emptied; delete the bare folder once nothing has it open.

## Playable copy now runs pack 0.4.1 (28 Dec 2026)

- Squad droids and extra droids on six levels, 72-character limit, bigger pool. All 11 levels loaded in the test build; 50 fps at start-up in the playable copy (not measured in a fight).
- Roll back: `PhantomMenace\build-tools\previous\pack-0.3.0` and `saves-before-0.4.0`.

## Next new mission: the Gungan battle (owner, 28 Dec 2026)

Gungans against the Federation army on the open ground at Theed (owner: not the swamp), which the game lacks. Gungan soldiers (`gunggrd`) are only in GUNGA, so their models must be brought to a Theed level or a new field built with `tools/map.py`. Voices: designed, never cloned from the game's performers; ElevenLabs costs need the owner's yes, and no lines without their ask.

### Gungan battle plan (static research, untested)

- Base level GARDEN (has tanks, MTTs, STAPs). No level has a broad green field: build one by repeating floor blocks. Green floor textures 18 (5x27 strip at 13824,1536,-24576), 97, 555.
- Import `gunggrd` (GUNGA model kind 2) as GARDEN kind 35: kind table LVL +0x18/+0x1C (116-byte record at 235656; 19 parts at 69232; 20 bones at 69688; record pointers +0x44/+0x50), point/face pools +0/+4 (rebase each part's 16-bit indices), animation data [91044,99836) (kind +0x3C, descriptors +0x1C/+0x20), placement record model byte +0x41.
- Hard part: 17 VRM textures (16-32) must be repacked into free video memory with face bits 16-25 rewritten. Sounds (+0x160/+0x164, +0x1AC, PCV) off at first. A playable Gungan would also need hero table, animation and weapon mapping.
- First experiment: one silent standing guard with a borrowed GARDEN texture.
- Sources: tpm-decomp `load.c:134-279`, `include/game.h:154-374`, `draw.c:267-337`, `actor4.c:1001-1018`.

### Proven in the test build (28 Dec 2026)

- Room edits work: zeroing 38 floor blocks near the ship start made the player fall through. `map.py` reads the right data.
- `models.py` puts a Gungan soldier into Theed Gardens in its real colours (idle, silent); drawn, alive on the floor. Place it slightly above the floor, or it falls through and dies. In the playable copy since 0.6.0.

## Squad droid findings (28 Dec 2026)

- `SHOOT kind width target anim` must run every frame and sets that animation itself: playing another animation in the same spell resets it and the droid never fires. Animation 9 in the game's scripts is the aim-while-blocked pose.
- Droids fire in bursts (half of each thinking spell): firing without pause drained a passive player in about a minute.
- The test build (`PSX_DEBUG_TOOLS=ON`) runs about 24 frames a second even with no mods. Measure speed only in the playable build with `PCORES=1` (`test/clean.ps1`), which held 50.
- The drawing-buffer table at 0x80077a84 must stay at the game's size (0x60000 garbled the screen).
- Walking test route from the start: (-1420,7500) → (-1420,8100) → (-1400,8700); `nav.py` often gets stuck in the meeting room. Warping leaves the camera behind.

- Owner (28 Dec 2026): "I don't really want you to be adding custom dialogue in random ways". Add no invented lines; droids use the game's own shouts.

## Room geometry (28 Dec 2026, static reading only, nothing tried in game)

- Every `.MAP` equals its `.LVL` from the offset at LVL+0x14 (all 11); the game loads the copy inside the LVL. FEDSHIP: 0x41904, 375,924 bytes. Renderer (`hand1.c`) and collision (`game_5D970.c`) read the same data.
- World header, offsets from its start: 04 first Y row (byte), 08 near/far texture pairs, 0C face kinds, 10 row ranges, 14 colours/lights, 18 moving objects, 1C cell base; the table offsets are relative to +0x1C.
- Cells 256 units, 256 columns a row, 8 bytes (coords +128): word 0 colour, bottom Z bits 18-24, top Z bits 25-31; word 1 low 17 bits = column of block words (4-byte units). Block bits 11-28 point to shared geometry, 29-31 mirror/swap. Geometry: extra points (X/Y in 2s, Z down from the top in 4s) plus faces (four 5-bit point numbers, 12-bit face kind; repeated last = triangle). Face kind 8 bytes: collision flags, drawing attributes, texture.
- LVL: cameras 16 × 16 bytes at +0x4C (and +0x2C.. +0x44); triggers count/offset +0x158/+0x15C, six s16: x,y,z,state,action,radius.
- First experiment: near the ship's start, swap one column's block word for another existing one (same file size); check look and collision. Then move a vertex (copy the shared geometry first), then copy a section, then a new room.
- Sources: tpm-decomp `load.c:94-158,268-308`, `hand1.c:144-157,468-502,824-852`, `game_5D970.c:290-439`, `include/game.h:143-182`. Unknown: growth limits, lighting and moving parts, any visibility data.

## Limits (owner, 28 Dec 2026: "you shouldn't be limited by the same kind of things that the original version of them")

- Do not set `[timing] guest_cycle_scale`: any value tried (2, 3, 8) left the game stuck on the start-up screen, which shows a steady 60 fps. A boot is proven by `bios phase: end=game_entry` in the log, never by frame rate.
- Next ceilings: the memory pool (16-bit block sizes, so 128 KB at most: replace the allocator with our own code), then characters (72) and bodies (112), then the drawing buffer (0x1b800; raising it by patching garbled the screen).
- Native code: `modding/plugins/*.c` is copied to the build's `src/plugins/` by `build.ps1`; `port/CMakeLists.txt` compiles whatever is there. `battle_pool.c` (pack 0.7.0) replaces the pool patches: 1.9 MB pool, 320 characters, 512 bodies. Not yet run in game. Still limiting: script references to characters are one byte (ids above 255), saves truncate at 16 KiB.


## Wish: Clone Wars levels (owner, 29 Dec 2026)

After the lightsaber, squad AI and missions work. Separate levels like BATTLE. Use what the disc has (Jedi, battle droids, droidekas, tanks, desert and palace textures). The disc has no clone troopers: our soldiers must be an original design, not a copy of the films' characters. No invented or cloned dialogue.

## Owner on levels (29 Dec 2026)

"Not a proper diverse level": wants levels you travel through, with puzzles, switches and buttons, doors, dynamic walkways, things breaking when you get close, fully scripted events. "You should be making a level editor for yourself. The base game could be a lot richer." "Be creative." Build levels with `tools/mission.py` (see `native/README.md`); next candidates are extra events in the campaign levels.
