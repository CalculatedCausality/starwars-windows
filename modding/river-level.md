# Across the river, private level 8

From the worktree, `python3 -IB modding/tools/river_level.py /path/to/modding/extracted native/build/web/river.tpr`
builds RIVERBANK and an isolated archive using the sibling `built` pack.
Run `node web/river_level_test.mjs ../node-checks/web/headless.mjs /path/to/verified/pages native/build/web/river.tpr`
after the private web build. The test injects the archive and mission in memory.
Leave the public pack and current Lost selection alone until approval.

## After the shared death work lands

Move `lostTalk`, `lostSay`, `lostByTroops` and `lostBriefing` to
`native/river_dialogue.h` with the soldier, captain and launcher coordinates
and a small conversation state (`met`, `briefed`, `rocket`, `dialogue`, `line`).
Move the tank victory speech from `lostObjectives` there too. Keep other
missions' triggers in `native/lost/encounters.h`. Both entry points should
pass player position and Use. Return the handover event to the caller:
only the old caller sets swing and guard and plays `spaceCue`; the real
pickup already plays its own sound. `native/river_level.h` can then drop
the `LostMission` adapter and use the mission death rule directly.

After approval retire `LM_RIVER` input, damage, firing, enemies, HUD,
menu dispatch and checks from `native/lost`. Keep `theedSquare` and its
GARDEN helpers for `theed_export.c`; move the shared masonry and shadow
helpers together before retiring the last Lost renderer.
