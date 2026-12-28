# Star Wars: The Phantom Menace for Windows

Turning the European PlayStation disc (SLES-02034) into a Windows program, then modding it.

| Where | What | Can it be rebuilt? |
|---|---|---|
| `/mnt/dev/starwars/` | **Original disc image. Never write here or link to it.** | No: keep a backup |
| `port/` | Windows port source, branch `openbios-windows` (uses the free BIOS) | Our changes are commits; `generated/` and `disc/` can be remade |
| `modding/` | Our tools and `NOTES.md` (wishes, findings, order of work) | Tools and notes: no |
| `modding/extracted/`, `movies/`, `dialogue.tsv` | Files taken from the disc | Yes, with `modding/tools/` |
| `logs/` | Translation log and list of disc files | Yes |
| `tc/` | Build helpers for Linux; compiler download | Yes |
| `C:\Users\mauco\Documents\GitHub\starwars-windows\game\build-tools\` | Windows compiler (`tc`), copy of `port` (`src`), build output | Yes |

Edit `port/`, never the copy on C:. Game files stay out of Git and are never published.

## Remaking the disc files (run in `modding/`)
    python3 -I tools/extract.py IMAGE.bin ../port/disc/SLES_020.34 extracted
    python3 -I tools/dialogue.py extracted dialogue.tsv
    python3 -I tools/movies.py IMAGE.bin movies
`characters.tsv` lists every placed character; `tools/characters.py extracted LEVEL` prints one level.
`tools/build_pack.py extracted packs/first-pack OUT` builds the mod pack.
`tools/disc.py IMAGE.bin OUTDIR` lists the disc and saves the main program.
