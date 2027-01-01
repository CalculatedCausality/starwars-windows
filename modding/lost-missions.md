# Lost missions on the level engine

## Across the river, private level 8

From the worktree, `python3 -IB modding/tools/river_level.py /path/to/modding/extracted native/build/web/river3.tpr`
builds RIVERBANK and an isolated archive using the sibling `built` pack.
Run `node web/river_level_test.mjs ../node-checks/web/headless.mjs /path/to/verified/pages native/build/web/river3.tpr`
after the private web build. The test injects the archive and mission in memory.
Leave the public pack and current Lost selection alone until approval.
From the worktree root run `TMPDIR=/tmp/opencode nice -n 12 python3 -IB web/river_preview.py /path/to/verified/pages`
and open `http://127.0.0.1:8248/`. The preview starts directly in the square.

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

## Swamp STAP — private level 9

From this worktree, with the verified export and extracted files used above:

```
TMPDIR=/tmp/opencode nice -n 12 python3 -IB modding/tools/swamp_level.py /path/to/modding/extracted native/build/web/swamp.tpr
TMPDIR=/tmp/opencode nice -n 12 python3 -IB web/river_preview.py /path/to/verified/pages --swamp
```

The second command needs the private web build. It opens CHANNEL on
`http://127.0.0.1:8249/`. Ctrl+C closes it. No campaign slot is recorded.
Use E or Space to board, WASD to steer, Space to boost while moving forward,
and Ctrl or left click to fire. Release movement to brake. Use E near the
middle of the far bank to step off and walk forward to the companions.

Run `TMPDIR=/tmp/opencode nice -n 12 node web/swamp_level_test.mjs ../node-checks/web/headless.mjs /path/to/verified/pages native/build/web/swamp.tpr`
to compare the original and private crossings. The tests inject the private
files into memory and use the worker's keyboard, touch and pad inputs.

**Route.** Begin on foot with the STAP visible at the water. Use boards it.
Follow the bends, pass either side of the wooded islands, fight the scout
patrols, then slow down at the far bank. Use dismounts onto solid ground.
Walk to Qui-Gon and Jar Jar to finish. Keep the existing voice cues and the
two approaches through the trees. The landing and reunion should be legible
from the scenery and companions alone.

**Level.** The LVL stores the collision deck, shore barriers, root panels
and actors. `swamp_course.c` reads the same trees and patrol offsets as
`lostStart`. The engine adds the coloured water, banks and canopy at load
time from `lostSwampBuild`, preserving the original UVs and vertex shading.
This differs from the proposed fully baked terrain. Keep the original
scenery builder while CHANNEL depends on it.

**Riding.** Extract the shared boarding and exit checks from `fieldPilot`
and `fieldExit` in `native/field_fighter.h`. Carry over the Use edge, player
body handoff, input reset, camera target, engine loop and restoration of
ground contact. The STAP needs a low hover height, bank and trunk sweeps,
steering, braking, boost and a visible rider pose. It can turn and stop
over water. Require dry, unoccupied ground within stepping distance before
letting the rider off. Keep fighter takeoff and landing exclusive to aircraft.

**Guns and damage.** Inspect the STAP rig for seat and barrel bones. Reuse
the mounted gun's seat alignment, animation timing and twin muzzle firing
from `native/clones/player_actions.c`. Resolve the moving muzzle positions
each tick and fire through `fireShot`. Keep steering available during fire.
Use the normal projectile, collision, damage, HUD and framed failure paths.
Verify which body receives each hit so the rider takes damage only once.

**What changes.** Shots can strike roots and miss a turning scout. A blocked
exit leaves the rider aboard. Compare steering response, travel time, hits
and remaining health against both current routes before settling speeds.
Test boarding from either side, boost release, a collision, a refused exit,
remount, death, restart and both finishes using keyboard, touch and controller.
Recheck the fighter and tripod gun after extraction. Keep the selectable
Swamp STAP and Obi-Wan's AAT intact until each replacement is approved.
