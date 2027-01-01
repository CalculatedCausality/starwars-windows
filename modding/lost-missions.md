# Lost missions on the level engine

`modding/tools/build_pack.py` builds CHANNEL (`--stap`) and RIVERBANK
(`--antitank`) alongside the other bonus maps. `web/records.py` includes
both in `world.tpr`. Each level also needs its matching `.MIS` file.

Both levels rely on fixed spawn slots. CHANNEL uses slots 2–15 for riders
and 18–19 for the reunion. RIVERBANK uses slot 3 for the launcher, 4–7
for the patrol and 8 for the tank. The map editor cannot preserve these
roles through arbitrary edits. The save reader accepts bonus IDs below
`customSlots` (8). These levels use IDs 8 and 9, so recording and Save Game
are disabled. Existing replay IDs stay unchanged.

## Across the river

`theed_export.c` builds the square from `native/theed_scenery.h`.
`native/river_dialogue.h` queues speech and tracks who the player has met.
`native/river_level.h` handles the pickup and refills. The mission script
wakes the patrol and tank and ends play after the tank dies.

## Swamp STAP

`swamp_course.c` supplies tree positions and patrols. The LVL holds the
collision deck, shore barriers, roots and actors. `native/swamp_scenery.h`
adds water, banks and canopy at load time. `native/stap.h` draws the bikes.
`native/vehicle_course.h` shares steering and collision with the AAT.
`native/swamp_level.h` handles boarding, guns, dismounts and the reunion.

## Checks

Run `node web/check_lost.mjs PAGES` with a verified export and its adjacent
JSON receipt. Both river briefing orders and both swamp routes exercise the
next-mission choices. The swamp routes use keyboard, touch and controller
input. The original AAT recording must still reach the palace.

The two Node route tests also throw energy balls using temporary
starting ammunition in memory. They check for a living enemy in the engine's
malfunction state. The ordinary missions keep their original inventories.
The STAP test checks for three loose bike parts and one native rider death.
In the browser, hold forward and Boost, blur while moving, then return.
The pause menu must keep the same tick. Resume with both fingers released;
the bike must stop, then reach ordinary speed on forward alone.

Run `node web/lost_frames.mjs PAGES`
for 180 frames after 60 warm-up ticks. Node times CPU work up to submission;
the runner discards GPU commands. Compare the two campaign entrances with
the moving, firing STAP. Phone GPU time and heat require a device.

## Obi-Wan's AAT — plan only

Build the avenue from the existing Theed geometry. Keep the current mission
selectable during comparison. Start on foot beside a real `tank.baf` actor.
Use the shared boarding handoff and check multiple clear exits before
dismounting. Give the avenue its own `TankGround` bounds. In `native/tanks.h`,
separate steering and trigger input from enemy decisions so player and AI
share hull clearance, turret travel, elevation limits and sight checks.
Take the cannon origin from bone 11 and use `fireTankCannon` for reload,
scatter and ownership. Keep the twin guns on the mounted projectile path.

Place solid barricades at 54 and 110 metres. Count each direct player
cannon impact once, including when its blast overlaps several panels.
The first hit damages the centre visibly. The second releases the pieces
through shared breakup and clears collision in the same tick. Infantry
fire, splash, enemy shells and ramming leave both gates closed.

Sweep the moving hull against soldiers and scenery. Ram a hostile rifleman
once per contact through native damage and death. A stationary tank cannot
ram. Slide along stonework and stop short of closed gates. Leave room to
reverse or remount on either side of each gate.

At the palace, require both gates down and the occupied tank across the
161-metre line. Preserve the 32-tick finish and return through bonus victory.
Test both flanks, missed and repeated shots, blocked exits, ramming, death
and restart on keyboard, touch and controller. Recheck the river battery,
moving battlefield tanks and older recordings before offering the preview.
