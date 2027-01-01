# Native Windows gameplay port

`src/` and `include/` are based on [tpm-decomp, US Rev 1](https://github.com/esp-cpp/tpm-decomp/tree/5131699afed0a9bb4b8889b2acf4c96c1882534d)
at `5131699afed0a9bb4b8889b2acf4c96c1882534d` (MIT, see `LICENSE`).
The [shared C library](#shared-c-library) runs on Windows and WebAssembly.

Follow the [Windows build steps](../README.md#windows), then double-click
`native/build/level.exe`. Choose **New Game** to start Base, the same
campaign as the WebAssembly player. Both use the eleven original EU disc
missions and dialogue, with two extra [spider droids](#base-campaign-spider-droids).

See the player guide for [title screen navigation and browser play](../README.md#play-in-a-browser)
and [Bonus Games](../README.md#bonus-games).
The widescreen menu uses the EU title painting,
logo, bitmap lettering and blue selection bar. The bar slides between
neighbouring choices and jumps when the selection wraps.

## Campaign controls

See [Campaign controls](../README.md#campaign-controls) for keyboard,
mouse and controller bindings. The click that focuses the window counts as an attack.
Press **F** to toggle free flight (WASD, Q/E, arrows). The game keeps running.

### Vines, ropes and ledges

Jump towards the edge. Your character grabs it automatically when it comes
within reach. Move left or right with **A/D**, the D-pad or the left stick.
Tilt the stick slightly to move slowly. Release it to hang still.
Press **Jump** to climb up where there’s room or **Use** to let go.

### Keycards and quest items

Open **Inventory** from the pause menu or use the
[campaign controls](../README.md#campaign-controls). Use the arrows,
D-pad or mouse to inspect the pictures and descriptions.
Move past the fourth row to see more. Press **Esc** or **B** to go back.
The same controls work during an editor playtest.

You see what the current character carries. Use **E** at a console or
talk to the person who wants the item. The level script decides whether
you keep it. For example, the white Coruscant key is spent when the
console opens the door. The white Theed key is a separate item.
Health, shields and ammunition still go straight to their usual meters.

## Game files and saves

Follow the [Windows setup](../README.md#windows) to prepare the five files.
A portable copy reads them from `refs/` and an installation built from the
disc reads them from `native/build/assets/`. The player, map editor and
recording previews use the same folder for the whole session.

| File | What it contains |
| --- | --- |
| `game.tpr` | Combat settings, effects, text, inventory art references, lighting and terrain settings |
| `world.tpr` | Level sections, dialogue, models, textures, mounted gun parts and title artwork |
| `effects.tpa` | Sound banks, pitches and shared samples |
| `speech.tpa` | The original spoken lines, indexed by recording number |
| `music.tpa` | Stereo tracks and their loop points |

`world_data.h` reconstructs each map before the game checks its save
fingerprint or the editor checks a copy. `audio.h` decodes the recordings
and plays them through Windows waveOut. You can play silently if the sound
device is unavailable. Movies stay in `modding/movies/`.

See [Saves and backups](../README.md#saves-and-backups) for Windows save
locations and what to keep before replacing an older save.

The empty `game.sav.lock` file lets only one copy of the game save at a time.
If another window is saving, try again once it finishes. The lock file can
stay in place and needs no backup.
Loading replays recorded inputs from the start of the current level without
drawing intermediate frames. Long sessions take longer to restore. Keep the
same level files and game version. Changed level data is rejected, and
restoration checks position, health, actor count and kills before resuming.

Keep your [editor copies](#level-editor) and original disc files. You can
[export the converted data](../README.md#reuse-a-windows-game-folder)
for either player. To convert an older installation, follow the
[Windows upgrade instructions](../README.md#windows).
To regenerate the eight bonus maps and mounted gun parts, follow
the [first build instructions](../README.md#windows). Back up any hand-edited
mission scripts before rebuilding. The player reads `BATTLE.MIS`, `CANYON.MIS`
`RELAY.MIS`, `CHANNEL.MIS` and `RIVERBANK.MIS` directly from `modding/built/`, so script-only edits take
effect the next time you open the map.

FEDSHIP keeps commander
script 3: approaching within 1,163 units sets world[3] to 2. Qui-Gon's
script 4 repeats warnings at waypoint 4 until that signal or world[0] = 3.
Using the interact button can shorten the interval.

```
nice -n 10 native/build/level.exe FEDSHIP
nice -n 10 native/build/level.exe BATTLE
nice -n 10 native/build/level.exe GARDEN
```

## Lost missions

See [Lost missions](../README.md#lost-missions) for controls and routes.
To open a mission directly on Windows, use:

| Mission | Command |
| --- | --- |
| Swamp STAP | `level.exe --stap` |
| Across the river | `level.exe --antitank` |
| Obi-Wan's AAT | `level.exe --aat` |

Run `node web/check_lost.mjs PAGES` against a verified browser export for
[route and restart checks](../modding/lost-missions.md). `--test-aat` runs
both tank routes in a hidden Windows game window.

## Theed river run

Choose **Bonus Games → Theed river run**, or launch `level.exe --river`.
Get across three river channels and through the palace arch. At each fork
you can take either bridge. The tanks fire as you approach. Watch the
paving underfoot: each stone can still carry you as it tilts.

Run with **WASD**, the **arrow keys**, the left stick or the D-pad. Tap
**Space** or **A** on a controller to jump. Press **Esc** or **Start** to
pause. After you reach either garden terrace with a square mosaic,
**Retry from terrace** keeps your time and falls. **Start over** clears both.
The run leaves your campaign save alone.

All twelve spans share the two moving pieces from the Gardens of Theed
bridge. The game uses the same animation and checks landings against the
moving paving. `level.exe --test-river` runs both routes in a hidden window
and checks the collapse, a fall, a retry and the menus.

## Tower defence

Choose **Bonus Games → Tower defence**. In **Generator catwalks**, the
new 21 × 15 layout sits inside the generator chamber from The Final Battle.
The room, overhead platforms, columns and walkways come from the `FINAL`
level in `world.tpr`. Press **R** between waves
to raise one crossing and lower the other. The outer paths stay open.
**Lower hangar** has a smaller 13 × 9 deck with two entrances.

Start with 180 credits. The arrows show how droids will reach the generator
after you place a defender. Every placement must leave a path from each
entrance. Keep the moving spans clear.

| Between waves | Controls |
| --- | --- |
| Select a barricade, blaster or ion cannon | **1**, **2** or **3** |
| Recruit Obi-Wan, Qui-Gon, Amidala or Panaka | **4**, **5**, **6** or **7** |
| Place or upgrade | Left click, or move with the arrows and press **Enter** |
| Remove a post for a full refund | Right click or **Delete** |
| Start a wave | **Space**, or **E** to start at a gun |

Blasters shoot automatically. Ion cannons slow groups and strip shields.
Amidala can pierce shields from a distance. Every fifth wave, Darth Maul
can deflect shots and stun nearby defenders. Put a Jedi near a bend to
intercept him. Press **E** during a wave to switch between a gun and the
deck view.

### Hangar guns

Choose **Bonus Games → Hangar guns** for endless waves without building.
Press **E** to mount a gun. Aim with the mouse or arrows, hold right click
to zoom and fire with left click or **Ctrl**. **Tab** switches guns.
Press **Esc** to pause or restart.

`level.exe --test-catwalks`, `--test-defence` and `--test-hangar` exercise
each mode with the [converted game files](#game-files-and-saves). For a
simulation check without graphics, compile `modding/tools/check_defence.c`
as C11 and link with `-lm`.

## Base campaign: spider droids

In **The Trade Federation Ship**, ride the lift down after the hangar.
A spider droid unfolds at the lower junction. In **Gardens of Theed**,
cross the collapsing bridge and turn left into the west courtyard.
Watch for the gun to turn towards you. Break its line of sight, block
with the saber or shoot it before it fires again.

These two guards use the level's own transforming fighter. The hangar
launches, flybys and scripted wreck still follow their original scripts.
The guards appear during campaign play. Editor playtests and the files
on disk keep their original placements. An older Base save plays
back as recorded. A guard can appear once you resume control in range.

`nice -n 10 python3 -IB modding/tools/check_spiders.py` checks both fights
with the disc audio, including the hangar launches, saves and playtests.
Add `--clips DIR` to record both fights in a new folder. To undo this
change, rebuild `6a076ec` and use a save from before these encounters.

## Gungan battle

Choose **Bonus Games → Gungan battle** and select Standard (271), Large
(512), Massive (1,024) or Maximum (2,048). These are placements, including
troops waiting inside the carrier. The four deployments share terrain,
artwork and a mission script. Maximum adds ranks on both flanks and reserves
behind the Gungans. If the front line is crowded, jump over the troops.
Saving and loading keeps the selected size. The command-line names are
`BATTLE`, `BATTLE512`, `BATTLE1024` and `BATTLE2048`.

**Fly the Theed fighter.** The yellow Naboo starfighter is beside Obi-Wan
at the start of all four battles.
The ground battle continues while you fly. You can land, join the Gungans
on foot and return to the same fighter.

| Action | Keyboard and mouse | Controller |
| --- | --- | --- |
| Board, land, or climb out after touchdown | E | B |
| Take off or accelerate | W | Right shoulder |
| Steer and pitch | Mouse or arrow keys | Left stick |
| Brake to a hover | Hold S | Left shoulder |
| Boost or cancel a landing | Space | A |
| Fire both cannons | Left click or Ctrl | Right trigger or X |

The sight turns red when you line up an enemy. The bolts take time to
reach it. If troops are underneath you, the fighter looks for a nearby
clear patch before it descends.

`nice -n 10 python3 -IB modding/tools/check_fighter.py` flies the four
deployments, lands, gets out and boards again. It checks a victory
from the air, a mid-flight save and an older on-foot replay.

**Direct the catapults.** Near the shield line, stand on either gold plate
for 1.2 seconds, then hold the other one. Each marks a different tank.
You can leave as soon as the ring fills. Both orders unlock the plate
between the rocks. Hold it for two seconds to mark the carrier, then fall
back under the shields. The gold arrows track the targets and the bars
show their remaining health. The battle ends once all three are destroyed.

The four catapults take turns aiming at marked enemies. A shot takes
1.2 seconds to reach the point they aimed at. A moving tank can dodge it.
Face a loaded catapult up close and press E to release it early. With no
live targets marked, the crews fire down their own lanes. The wrecks and
loose guns are visual effects. They settle on the grass and don't block you.

`nice -n 10 python3 -IB modding/tools/check_battle_orders.py` plays
`native/routes/BATTLE.txt` through Massive and `native/routes/BATTLE2048.txt`
on Maximum. It checks the plate
times, interrupted and reversed orders, shots, scripted deaths, landed
parts and saved replays. `check_formations.py` also tests old saves, changed
or missing scripts and restarting at the selected size. Both tests use
private folders. Keep `TPM_ROUTE_SAFE` unset.

`--battle` also selects BATTLE. `--battle --capture` checks for fire from
both sides over 180 ticks. With Pillow installed, run `nice -n 10 python3 -IB modding/tools/check_battle.py native/build/level.exe /tmp/opencode/show/phantom`
to run the player into each edge and capture the views in `battle-level.png`.
Rebuild the custom pack after changing `gungans.py`. `BATTLE --test-shields`
checks the two deployed destroyers, two more that roll forward and raise
shields, and infantry spacing each frame. `TPM_SQUAD_TRACE=1` logs positions,
orders, last sightings and shield handles every 30 ticks. In WSL prefix
the command with `env WSLENV="TPM_SQUAD_TRACE:$WSLENV" TPM_SQUAD_TRACE=1`.
`squad.h` steers pack riflemen and free-roaming destroyer patrols. It leaves
weapons, recorded shouts and mission events to the scripts.

BATTLE riflemen try alternate headings before taking a step into a squadmate.
The carrier uses a generated armour detail layer over the disc paint. Tank
rounds and proton missiles use the EU disc model and its vertex colours.
Proton missiles coast for half a second before leaving a trail. The port
uses the disc's smoke frames and softens overlapping highlights. Tanks
keep their muzzle flash and smoke from the barrel. To restore the previous
missile artwork, rebuild `89508eb`. No save or pack changes are needed.
The renderer uses picture 6 and fades actor bubbles with health. Actor
defence handles shot blocks and saber clashes. Player protection uses
the recovered shield timer.

Direct stun shots respect a raised shield. A Gungan energy ball can also
shock nearby opponents through their shield. Each charge lasts five seconds
and makes ten contacts. The game's damage and immunity rules decide which
contacts hurt. A stunned droid can stagger, turn and fire wildly. Multiple
charges keep their own timers and share one set of visible arcs per model.

Version 2 saves record shocks and long-range blast checks in the existing
input frames. An older recording keeps its previous behaviour until you
resume control. Set `TPM_SHOCK_TRACE=1` to log charge starts and contacts.
Run `nice -n 10 python3 -IB modding/tools/check_shocks.py` for shields,
overlapping hits, blast distance, mid-fight saves and mixed old/new inputs.
Before rolling back to `a624f85`, keep your save and its rating together.
Use a pre-shock save with the earlier build; it cannot reproduce new hits.

**Rolling back version 3 saves:** New saves include combat difficulty,
destroyer hits, tank fire and sling shocks. Loading version 1 or 2 leaves
the original files alone until you choose **Save game**. That writes version 3.
Before going back to `b0647d5`, back up both files and restore a matching
older pair. The earlier game disables loading a version 3 slot. Choosing
**Save game** there can replace it without a second confirmation.

Some droids break apart when defeated. The arms, legs, rifle and other
visible parts spin away from the last pose, bounce and come to rest at the
height of the floor where the droid fell. The game plays the explosion
sound from the disc. Droids scripted to fall intact still do so.
The parts are visual only. Saving in mid-air and loading recreates their
motion from the same inputs. `TPM_BREAK_TRACE=1` logs each breakup.

`check_shocks.py` also saves during the firefight in `ASSAULT-crossfire.txt`,
resumes and checks that all 19 parts of each droid land as they did in uninterrupted play.
`nice -n 10 python3 -IB modding/tools/check_model_batch.py` compares the
triangles and textures across redraws. Rebuild `3475129` to remove the
breakup effects. The save format and level pack are unchanged.

## Weapons and gameplay checks

See [Campaign controls](../README.md#campaign-controls) for attacks and blocking.
A successful deflection no longer cuts the next guard short.
Older saves replay their recorded blocks at the old range.

`nice -n 10 python3 -IB modding/tools/check_weapons.py` runs a separate
Windows encounter for each ranged weapon with the EU disc mix. Add
`--pictures DIR` to keep a view of each weapon in hand and in flight.
Slot 4 also captures a second missile after the motor starts.
For one encounter run `native/build/level.exe --test-weapons 4`.
Use slots 2 to 7 and 9 to 11. `modding/tools/check_guard.py` covers the lightsaber.

The follow camera keeps the left/right arrow orbit when you cross into a
room with a different camera. `modding/tools/check_follow_camera.py` tests
clipping and orbit. Run `nice -n 10 python3 -IB modding/tools/check_dispenser.py`
after building to walk to the ship's health dispenser,
press the switch, heal and leave. `I` in a route logs the rendered view
on each simulation tick without pressing another key.

Append `--capture` to run 31 ticks from the level start, or `--walk` for
forward input. `--fight` stages the player near an existing enemy (FEDSHIP
15 or GARDEN 10) and feeds timed actions. Scripts choose enemy behaviour.
It checks shooting, damage, blocks, swings, jump and landing, plus speech
on FEDSHIP (150 ticks) and enemy and player death on GARDEN (330 ticks).
Each test overwrites `native/build/level.bmp`. These are encounter checks;
they do not establish that either mission can be completed.

## Shared C library

Windows and WebAssembly use the same [gameplay library](clones/).
[`gameplay.sh`](gameplay.sh) compiles seven C files and `viewer.c` includes
the shared headers. The implementations follow the MIT-licensed routines
credited above and the port's existing behaviour. Edit these modules directly:

| Module | Responsibility | Integration |
| --- | --- | --- |
| [actor_scripts.c](clones/actor_scripts.c) | Run level scripts and update each actor in turn | `gameplay.sh` |
| [actor_lifecycle.c](clones/actor_lifecycle.c) | Spawn and remove actors, apply damage and respond to contacts | `gameplay.sh` |
| [actor_movement.c](clones/actor_movement.c) | Navigate, select targets, aim weapons and defend | `gameplay.sh` |
| [actor_conditions.c](clones/actor_conditions.c) | Handle script conditions, player contacts, pickups and frame steps | `gameplay.sh` |
| [player_controls.c](clones/player_controls.c) | Read movement and weapon inputs, block attacks and resolve collisions | `gameplay.sh` |
| [player_actions.c](clones/player_actions.c) | Handle player movement, combat, character changes and conversations | `gameplay.sh` |
| [body_physics.c](clones/body_physics.c) | Manage bodies, animation tracks, blast radius, bone bounds and contact pairs | `gameplay.sh` |
| [shot_firing.h](clones/shot_firing.h), [shot_flight.h](clones/shot_flight.h), [shot_actions.h](clones/shot_actions.h) | Fire, move, deflect and remove projectiles and handle impacts | `play.h` |
| [hit_damage.h](clones/hit_damage.h) | Read weapon damage and flags by difficulty | `runtime.h` |
| [crate_physics.h](clones/crate_physics.h) | Register, carry, push, drop and break crates | `crates.h` |
| [movement_effects.h](clones/movement_effects.h), [effect_triggers.h](clones/effect_triggers.h) | Time movement sounds and splashes and trigger effects by distance | `footsteps.h` |
| [level_data.h](clones/level_data.h) | Resolve LVL tables, nested models, scripts and world offsets | `viewer.c`, `drill_models.h` |
| [actor_state.h](clones/actor_state.h) | Buffer Use for three ticks, consume dialogue skips, look up spawns and suspend or resume actors | `runtime.h` |
| [dialogue_answers.h](clones/dialogue_answers.h) | Collect replies, handle confirmation and skips, and advance answer timing | `dialogue_tick.h` |
| [script_effects.h](clones/script_effects.h) | Apply scripted wins, failures, halos, saber effects, enemy health, sounds and item messages | `play.h` |
| [motion_math.h](clones/motion_math.h) | Measure the shortest turn and smooth movement in fixed point | `runtime.h`, `cameras.h`, `ledges.h` |
| [ground.h](clones/ground.h) | Select a supporting face and trace sight lines | `world.h` |
| [ledges.h](clones/ledges.h) | Find the nearest reachable edge and retain its camera face and terrain tag | `holds.h`, `world.h`, `cameras.h` |
| [movers.h](clones/movers.h) | Signal doors and platforms, exchange faces and sample movement keys | `moving.h`, `mission.h` |
| [level_audio.h](clones/level_audio.h) | Schedule emitters, select tracks and handle animation sounds | `audio.h` |
| [particles.h](clones/particles.h) | Emit, age and snapshot particles for redraws | `plumes.h` |
| [player_status.h](clones/player_status.h) | Update health, Force, weapon selection, pickups, ammunition and enemy health | `runtime.h` |
| [status_bars.h](clones/status_bars.h) | Advance meters at 30 Hz and draw the HUD from the same state | `play.h` |
| [animation_tracks.h](clones/animation_tracks.h), [animation_pose.h](clones/animation_pose.h), [animation_matrices.h](clones/animation_matrices.h), [animation_interpolation.h](clones/animation_interpolation.h) | Blend four tracks, sample keys and compose bone transforms | `models.h`, `editor/models.h` |

`src/` remains available for source comparisons and the whole-source inventory.
Neither player builds code from it. The build no longer generates patched
sources or extracts functions by line number. [dispatch.h](clones/dispatch.h)
binds player and shot actions to C functions. [game_data.h](game_data.h)
reads named records from `game.tpr`. The modules call each other
directly using the types in [gameplay.h](include/gameplay.h), `player.h`,
`shot.h` and `talk.h`. Keep the original disc files separately; the contents
of `build/` can be regenerated.

Run individual checks from the repository root on Linux. The level check
uses Emscripten, Node, the eleven extracted EU levels and the six maps
prepared by `web/records.py`. The HUD and particle checks use EU data too.
The actor movement and crate comparisons need Git history through `31b372f`.
The crate and shot tests run small freestanding i386 Linux programs.

```bash
python3 -IB modding/tools/check_clones.py actors script_effects motion
python3 -IB modding/tools/check_actor_turns.py
python3 -IB modding/tools/check_actor_movement.py
python3 -IB modding/tools/check_player_actions.py
python3 -IB modding/tools/check_shot_flight.py
python3 -IB modding/tools/check_crate_physics.py
python3 -IB modding/tools/check_native_footsteps.py
python3 -IB modding/tools/check_bone_spheres.py
python3 -IB modding/tools/check_contacts.py --sanitize
python3 -IB modding/tools/check_contact_tags.py
python3 -IB modding/tools/check_dialogue_tick.py
python3 -IB modding/tools/check_clones.py ground movers audio animation
python3 -IB modding/tools/check_clones.py levels
python3 -IB modding/tools/check_game_data.py --eu
python3 -IB modding/tools/check_combat_data.py
python3 -IB modding/tools/check_scene_data.py
python3 -IB modding/tools/check_effect_data.py
python3 -IB modding/tools/check_world_data.py
python3 -IB modding/tools/check_sound_data.py --eu
python3 -IB modding/tools/check_status_bars.py
python3 -IB modding/tools/check_native_triggers.py
python3 -IB modding/tools/check_switch_sequence.py
python3 -IB modding/tools/check_editor_pose.py --sampler
```

## Gameplay checks

`FEDSHIP --test-mouse` sends three quick clicks through the window procedure.
`GARDEN --test-guard` checks a right-button block under fire,
then the reach and duration of a melee block after a deflection.
`nice -n 10 python3 -IB modding/tools/check_guard.py` also checks both
versions of saved input and the left-button chain.
`FEDSHIP --test-door` checks closed and open collision, then advances movers
alone after leaving the plate to check the return without further triggers.
`FEDSHIP --test-lift` and `GARDEN --test-platform` activate movers directly
and check carrying. `FINAL --test-crate` uses forward and interact to push.
`SWAMP --test-water` checks swimming; `FEDSHIP --test-pickup` checks healing.
`FEDSHIP --test-finish` invokes the win action and checks SWAMP startup.
Level transitions launch another process with per-character health, ammo,
items and campaign flags. Saves from version 2 onwards include the level's starting state.
`FEDSHIP --test-audio` checks for non-silent music, dialogue and effects
and buffers returned by Windows. Other encounter checks mix silently.
`--test-menu` exercises title, resized click targets, level selection,
pause, inventory paging, character changes and saving in
`native/build/menu-test.sav`. Follow with `--test-load` to verify restoration.
Use `BATTLE --test-menu` then `--test-load` for the custom battle.
`nice -n 10 python3 -IB modding/tools/check_items.py` checks the Coruscant
ticket, denied console, white key, red lift key and replay in a private
copy. Add `--pictures DIR` for the inventory at the white key save.
`TPM_ITEM_TRACE=1` prints the active character and item flags on changes.

After death or a failed objective, the campaign keeps moving behind
**Load Game**, **Restart Level** and **Quit**. Quit returns to the title.
Bonus maps offer **Main Menu** instead of Quit. Restart keeps the inventory you brought into the level
or the army size you selected. If a save cannot be replayed, the same
choices stay available. `nice -n 10 python3 -IB modding/tools/check_failure.py`
checks these paths. `python3 -IB modding/tools/check_failure_data.py` checks
every scripted failure against the EU disc messages on the host.

To undo the failure menu and guard changes, keep your current save, rebuild
`3048097` with `bash native/build.sh` and use a save made before the change.
The older executable may miss a block in a newer replay. The pack is unchanged.

Status bars use FRONT.VRM and the shared HUD routines. The native menus use
the disc title picture. Projectile sprites, weapon meshes and blade geometry
come from the game. The camera, lighting, reflection mapping, saber trails,
lightning, explosions and audio mix are approximate. Scripted and dialogue
cameras have been spot-checked in QUEEN and MAUL. Impact sparks and smoke
are native approximations. Set `TPM_REVERB=1` for effects-only reverb
using disc coefficients and estimated room assignments. It defaults to off.

## Podrace

Choose **Bonus Games → Podrace** or run `level.exe --podrace`. Race six
other pods over three laps. The circuit runs under the original Mos Espa
Arena bridge, through a new canyon and back past the pits. The gold dot
on the map is your pod. Green marks the finish line.

Hold W or Up to accelerate, S or Down to brake, and A/D or Left/Right to
steer. Hold Space while accelerating to boost. Release it before the heat
bar fills. If you overheat, boost returns when the bar drops to a quarter.
A hard impact slows the pod while it repairs. On a controller use the left
stick, right trigger for throttle, left trigger for brake and A for boost.
Esc pauses the race. You can restart or leave from the pause menu.

The campaign goes directly from **Mos Espa Arena** to **Encounter in the
Desert**. The standalone race returns to the title. Neither
the race nor a space battle writes to your campaign save.

`check_pod_drive.py` checks keyboard wins, overtaking, heat and contact.
`check_pod_stadium.py` checks the original geometry and the canyon join.
`check_pod_play.py` exercises the Windows controls, finish and missing files.

## Space battle

Choose **Bonus Games → Space battle** for **Flagship assault**. Pick Naboo
or the Trade Federation, then **Naboo orbit** for open space or **Debris
field** for asteroid cover. Computer pilots fly the other 23 fighters. To start
with fighters already in space, change the third row to **Dogfight**.
The command-line equivalents are `level.exe --space --assault` and
`level.exe --space`. Add `--federation` or `--debris` to either.
Both modes use the hangar textures from `FEDSHIP` in `world.tpr`.

### Board a flagship

Naboo flies from a captured Federation battleship. The other hangar
belongs to the droid control ship. Both have twelve pads, two exterior
guns and a flight deck leading to three engineering rooms. This battle
is separate from the story and never uses a campaign save.

1. Press **W** to launch. Climb and turn away from the first wave of
   fighters, then steer back towards the gold hangar marker. Approach
   the open end of the bay and tap **E** when **Land** appears. The
   fighter lines up with a free pad and turns ready for take-off.
2. Press **E** again to get out. Holding **W** or **Space** through
   touchdown or boarding keeps you parked until you release it and press
   again. Follow the coloured lines to engineering.
   Use the parked fighters and the walls inside each room for cover.
3. Shoot a system or stand beside it and press **E** to plant a charge.
   You have three seconds to get clear. A defender can disarm it with
   **E**. To defend your own ship, get out on your home deck.
4. Once all three systems are down, you have **20 seconds** to get out.
   Find your gold pad on the deck map, tap **E** to board and press **W**
   to launch. Click or press Esc, Enter or Space to skip the explosion.

| System | What happens when you destroy it |
| --- | --- |
| Blue: Shields | Enemy fighters lose launch protection on their next sortie. The exterior guns take more damage. |
| Red: Reactor | The guns fall silent. Guard replacements, hangar repairs and boost recharging stop. |
| Gold: Missiles | Enemy fighters cannot launch more missiles. |

Each side fields 12 fighters with 120 reinforcements in Flagship assault
or 60 in Dogfight. Losing a pilot costs one reinforcement. A destroyed
gun costs four and an engineering system costs twelve. The first side
to run out or lose its flagship loses the battle. Simultaneous losses
can end in a draw. You return after three seconds, waiting for a free pad
if the hangar is full. Launch protection lasts two seconds.

| Action | Mouse and keyboard | Controller |
| --- | --- | --- |
| Steer | Mouse or arrows | Left stick |
| Speed up / slow down | W / S | Right / left shoulder |
| Launch / boost | W or Space to launch, Space to boost | A or right shoulder to launch, A to boost |
| Land, get out, board, plant or disarm | Tap E | Tap X |
| Move on foot / sprint | WASD / hold Space | Left stick / hold A |
| Aim on foot / focus | Mouse or arrows / hold right click | Right stick / hold left trigger |
| Fire | Left click or Ctrl | Right trigger |
| Lock on and fire a missile | Keep the target in sight and hold right click or F | Hold left trigger |
| Show scores | Hold Tab | Hold Y |

Press **Esc** to pause, restart or return to the hangar.

`check_space_flight.py` covers separation, weapons and respawns.
`check_space_hulls.py`, `check_space_docking.py` and `check_space_deck.py`
exercise the collision surfaces, flight paths, blasters and sabotage.
`check_space_assault.py` plays both maps, including delayed launches and
the return trip between every pad and system.
`check_space_play.py --pictures DIR` keeps Windows captures from the
menus, flight, boarding, evacuation and results. All checks run locally.

## Movies, credits and campaign rating

Run `nice -n 10 python3 -IB modding/tools/movies.py disc/*.bin modding/movies --native`
from the project root with FFmpeg installed. This prepares all twelve clips
locally. Choose **Movies** on the main menu for the behind-the-scenes reel,
the story scenes or the two studio logos. Click or press Esc, Space or Enter
to skip a clip. `native/build/level.exe --movie 0` opens a visible player
without loading a level or a save. Missing clips do not interrupt play.

**Credits** reads the names, headings and roles from the disc's `FRONT.VRM`.
Space pauses the roll. After the final battle, watch the ending and credits
or press Esc to skip each one. The results show the time for each winning
attempt and your total. Click or press Enter to return to the main menu.
Opening **Credits** from the menu goes straight back there when it finishes.

A full game from the Trade Federation ship earns a rating with the EU
disc's rank names. Skill starts at four and rises by one after each win,
up to nine, until the first death in your campaign record. Successful loads
in that record cost one rank each time you pass 5, 15, 40, 80 and 100 loads.
After three and seven failed attempts in a level, skill drops by one, down
to zero. Dying and losing an objective together count as one attempt.
This affects damage, enemy placement and scripted encounters. Restarting
or loading an earlier save of that level keeps your failed attempts. Loading a
different level restores its saved record. Each successful load counts once.

You can play a compatible Base save without a matching rating file.
The results show just the times recorded from that mission onwards. This
also applies if you start partway through the story from **Campaign Levels**.
The optional `.rating` file is tied to the exact save. If writing it fails,
the game confirms the save and warns you that the rating was left out.
To undo the rating change, rebuild `3fade14` and keep the same pack. Use
a version 2 save from that build. It ignores the companion file.

`nice -n 10 python3 -IB modding/tools/check_cinema.py` compares the twelve
movie headers and audio lengths with the disc, exercises short excerpts,
checks the picture orientation and tests the credits and title controls.
Add `--visible` to play movie 0 with Windows audio.
`nice -n 10 python3 -IB modding/tools/check_rating.py` checks ranks, missing
or mismatched records, old saves, restarts and returning to a fresh title.

## Browser build gameplay checks

Run all eight families on a trusted local export beside its JSON receipt:

```
TMPDIR=/tmp/opencode nice -n 12 node --experimental-wasm-inlining --wasm-tiering-budget=100000 web/check_all.mjs PAGES --parallel
```

With Node 22.15+, `--parallel` uses two processes below load 24. Omit it for
serial execution. For one case use e.g. `node web/check_movers.mjs PAGES vent`.
Each process verifies and caches the export once. The worker
uses private memory for saves. Keep Windows release checks until migration
is complete. Run `python3 -IB modding/tools/check_native_run.py` for the
Windows staging probes alongside the host loading test.
Run `python3 -IB web/bonus_test.py [DATA_ROOT]` for host checks. Windows
drive letters, loose paths and mixed separators have no browser equivalent:
the player resolves names and canonical archive paths. All pictures, physical
input, playback through speakers and storage across tabs require a browser.

| Windows driver in `modding/tools` | Node replacement | Coverage and remaining checks |
| --- | --- | --- |
| `check_failure.py` | `check_play.mjs failure` | Eight FEDSHIP reasons and GARDEN health death after input release, deployment restart and cross-level recovery. Requires a build with delayed staging. On b0647d5 only, SWAMP covers reasons/death and GUNGA loads SWAMP; the opening cases remain unverified. |
| `check_menu_load.py` | `check_play.mjs menu` | Replay confirmation and failed load recovery |
| `check_rating.py` | `check_play.mjs rating` | History, penalties, interruptions and credits. Check screen pixels in browser. |
| `check_scene_input.py` | `check_play.mjs scene` | Opening camera, dialogue, input release and both replays. Check pictures in browser. |
| `check_gate_fade.py` | `check_play.mjs gate` | Fade, handoff, silent routes and old saves. Check rendered brightness in browser. |
| `check_custom_exits.py` | `check_bonus.mjs exits` | Plate, offers, destinations, saves and invalid scripts. Host: strict editor generation and saved override rebuild. |
| `check_formations.py` | `check_bonus.mjs formations` | Four map hashes, old and current saves, missing files, shared script and restart. Host: compare generator output byte for byte. |
| `check_standalone.py` | `check_bonus.mjs standalone` | Isolation, untouched v2 and legacy replay, retired flags, timed lift and script changes. Host: name lists, stale pack exclusions, overlay and material validation. |
| `check_battle.py` | `check_combat.mjs battle` | Formation and four boundaries. Inspect framing in browser. |
| `check_battle_orders.py` | `check_combat.mjs orders` | Four Windows victory streams, interruptions and saved flights including Maximum carrier at 852. Reversed orders need 50 ticks guarding to clear the front line. |
| `check_fighter.py` | `check_combat.mjs fighter` | Windows flight samples, siege, sling, replay. Verify touch, landing and exit in browser. |
| `check_shocks.py` | `check_combat.mjs shocks` | Pulses, casualties, breakup and old recordings. Check visible effects and sound in browser. |
| `check_weapons.py` | `check_combat.mjs weapons` | Weapon slots and scatter replay. All captures need browser inspection: held and firing for slots 2–11, powered missile for slot 4, including missile colours. |
| `check_guard.py` | `check_combat.mjs guard` | Guard reach, mouse test and both save formats. Check physical input in browser. |
| `check_bridge_collapse.py` | `check_movers.mjs bridge` | Both collapses, replay, editor copy and waterfall. Inspect the crossing from the side in browser. |
| `check_gunga_play.py`, `check_gunga_later.py` | `check_movers.mjs gunga` | Six rides, linked controls, passages, omitted Use and two edited starts. Speech disabled for direct launch. Complete traces; check visible seams in browser. |
| `check_ship_lifts.py` | `check_movers.mjs ship` | Four trips, riding height, omitted Use and campaign win. |
| `check_vent_camera.py`, `check_vent_collapse.py` | `check_movers.mjs vent` | Duct clearance, chute samples, grate supports, replay, edited start and landing. Inspect the full projected roof edge in browser. |
| `check_dialogue_play.py` | `check_encounters.mjs dialogue` | Shop choices, wrap, confirmation, speech, unanswered and answered replay. Swapped lines use a private editor row; playtests do not save. |
| `check_dispenser.py` | `check_encounters.mjs dispenser` | Campaign opening avoids a blocked first waypoint. Check framing, switch 5 and healing through tick 1800. |
| `check_items.py` | `check_encounters.mjs items` | Ticket, denied console, both keys, doors, lift and inventory replay. Inspect the inventory picture in browser. |
| `check_spiders.py` | `check_encounters.mjs spiders` | Original map hashes, launches, both fights, breakup, activation and historical replays. Editor isolation uses an in-memory read; test IndexedDB persistence and clips in browser. |
| `check_pod_play.py` | `check_flight.mjs pod` | Four missing assets, three laps, finish, title and both RACE to MAUL handoffs. Add seven distinct rendered views to `touch.test.mjs`. |
| `check_space_play.py` | `check_flight.mjs space` | Six missing assets, both teams and modes through pause, results, title and FEDSHIP tick 1. Keep host flight, docking, hull, assault and deck tests. See open items below. |
| `check_editor_play.py` | `check_maps.mjs editor` | Eight starts, artwork, missions, missing, stale and damaged copies, source integrity and wrong edition/path. Real storage: `editor.test.mjs`. |
| `check_motion_play.py`, `check_tripod_play.py` | `check_maps.mjs motion tripod` | Five deck routes and five gun copies. Uses Python 3 for shared binary fixture generation. Keep host motion rules and tripod tests. |
| `check_population.py` | `check_maps.mjs population` | Live combatants on all four shipped deployments; Windows timing retires. |
| `check_story.py` | `check_story.mjs` | Separate connected campaign and save evidence. |
| `check_cinema.py` | `game.test.mjs`, `touch.test.mjs` | Browser movie playback, focus, sound and skip. Extend to all reels, credits, cast and menu pictures. |
| `benchmark_native.py`, `check_rendering.py`, `record_route.py`, `check_record_route.py` | Windows only | Windows timings, frame pipes and muxing retire. See retirement inventory for host dependencies. |
| `native/lost/checks.h` | `check_lost.mjs` | One main-route launch and win each for Swamp STAP, Across the river and Obi-Wan's AAT, using Windows inputs. |

### Campaign difficulty

Run `node web/check_difficulty.mjs PAGES recorded ARCHIVE` or replace
`recorded` with `rising`. PAGES is the release 3 export with its receipt;
ARCHIVE is `proof-de9ce4a-story`. These diagnostics leave `story.json`,
the shipped routes, the archive and the export unchanged.

`recorded` starts an unrated history (10), which `frameSkill` maps to
skill 4. Each win hands the actual carry and rating to the next route.
Compare the finish tick, health and ordered music and speech. For the
three changed fights, replay identical inputs twice, clearing just mask 0x04
of the block byte on the second play to restore half damage. Compare
breakup events and final state. A changed final state causes the game's
replay check to reject that diagnostic copy. No tank rule bit was set in
these three prefixes.

`rising` starts a normal campaign. Each level tries the original inputs
first. A failed route can retry with a few replacement waypoints from the
same entrance, without recording a death or reducing skill. The first
zero-health frame can precede the end of the death animation. The last
waypoint announcement can precede both.

ASSAULT branches from the connected BIGCITY handoff. Each loss resumes
a pre-failure recording, waits for outcome 10 and selects Restart Level.
The next attempt uses the game's returned carry and rating. Check zero
deaths and skills 9, 9, 8, 8, 8, 8, 7. Win ASSAULT and FINAL from the
third and seventh restarts and from the untouched entrance. A win with
zero deaths increases skill again, up to 9.

`node web/refresh_scenes.mjs PAGES` imports the reviewed RACE, BIGCITY
and FINAL records from integration/release-3 after verifying map and
route hashes, release 2 program identity and reasons. Keep the v2
archive separate from the release 3 combat probes.

After a failed level, the next level uses the hash-checked historical
entrance and prints `Archive restart`. Supplying a starting level after
ARCHIVE does the same. Any restart leaves exit status 1. A connected
win requires the complete rising run to exit 0.

### Windows retirement inventory

**Open before deleting Windows checks, in priority order:**

1. Space counters and respawns. Expose the match tick, deaths, respawns,
   shields, laser/missile counts and tickets to the worker. Check death,
   delay, full-health return and final scores for each team in `check_flight.mjs`.
2. Space assault. Verify the player's ordered boarding, sabotage, countdown,
   evacuation and destruction in `touch.test.mjs`, including the scoreboard,
   visible views and sound. Result music alone cannot distinguish those steps.
3. Editor storage. Exercise a stale publication alongside the real IndexedDB
   copy in `editor.test.mjs` and verify persistence after reload. Node checks
   stale keys, read-only access, mounted source identity and archive bytes.
   The Windows pending-directory marker retires with its file publisher.

Covered in Node: the fresh title starts FEDSHIP at tick 1 with 100 health,
all four deployment spawn tables have valid script, model and actor links,
and the tripod runs take animation 56, mounted 54 and released 15.

**Release 3 review, once the final build and the merged source agree.**
Use two trusted local exports with their receipts; `OLD` is `pages-15140d4`.

```
TMPDIR=/tmp/opencode nice -n 12 node --experimental-wasm-inlining --wasm-tiering-budget=100000 web/check_all.mjs FINAL --parallel --review OLD
```

The command first runs `modding/tools/check_original_rules.mjs` from release 3.
It checks the production retry path (skill 5 to 4 on death 3, then 3 on
death 7), destroyer hits, and cannon scatter (pitch ±56, yaw ±22, both
random draws, reload and shot ownership). Then it runs all eight families.
Differences print as JSON lines with case, level, tick, field, old and new
values and a possible cause. Tick 0 also identifies setup. An incomplete
route leaves dependent checks open. Exit 1 requires investigation.
The command writes no expectations. It reruns affected reference cases
and replays original v2 combat slots on the candidate without retagging.
Allow extra time for the reference runs.

For fresh v3 combat, inspect the first divergence against the production
rule and its host test. Verify projectile paths, grounding and victory order
before accepting sling changes. Record the reviewed digest and specific
reason in `check_combat.mjs` (`reviewed`, keyed by the former trace ID).
An unreviewed trace fails the normal command. Keep Windows comparisons
on historical rules and unchanged replay prefixes. Review campaign records
separately through `check_story.mjs`.

### 6c8853d compared with 15140d4

The following classifications apply to this pair only. `possibleRule`
is a search hint. Treat every difference outside the explained groups
below as unexplained, including later samples from the same run.

* `8efc96b` changes cannon scatter and reload. At tick 31 the deployments
  have two fewer shots. Clearing block bit 8 restores 50 shots in BATTLE
  and 48 in BATTLE512. The same bit alone changes the CANYON lift replay
  result; clearing pad bit 32 leaves the new landing unchanged.
* `1588c53` adds sling lightning. In BATTLE512, disabling both that rule
  and the cannon rule reproduces all 26 fighter samples. Either rule
  alone still differs at tick 166. Save differences confined to block
  bit 8 and pad bit 32 after frame zero identify these two replay rules.
* `bc13446` budgets Space frame waits. Advancing simulated time on each
  positive wait restores the results and return-to-title checks.
* Release 2 changed the three maps listed by `refresh_scenes.mjs`.
  FINAL header byte offset 20 is the map fingerprint. The earlier save
  produces the changed-content prompt and stays intact.
* The reference lacks `2fb19ce`'s delayed failure hook. Its SWAMP/GUNGA
  probes replace GARDEN/FEDSHIP. The new hook inherited forward movement
  for 55 ticks from `viewer.c:1375`. GARDEN takes control at tick 4.
  Starting forward releases the opening at 622; idle releases at 623.
  Both match b0647d5 through 700 ticks of camera, speech, ownership and
  save payload. The v2 walking save restores at -7604,-10419,-24576.

### Battlefield rule comparisons

Run `node web/check_battle_rules.mjs PAGES` on the merged export. Replay
flags mark actual contacts. Removing only the original contact bits
leaves new contacts without their rules. Enable each retained rule on
every eligible frame. Compare before the endpoint check because alternate
rules can produce a different actor count. Keep the save header intact.

* b0647d5, 00df6fd and 7354e72 agree. The first change is 4b578e4
  (cannon and destroyer); 3ac09bf adds sling lightning and malfunction.
  The flight, siege, 2048 approach and idle samples then agree through
  47cd629, 275c796 and 6c8853d.
* At 48, before a sling can land, disabling pad bit 32 leaves actor 219
  in state 4 instead of 15 at the same 19 HP. Disabling it only at the
  first sling impact (56) cuts shock starts from 30 to 16. These two
  mechanisms share a flag, so simultaneous contacts cannot be switched
  independently. Actor 175 reaches -1 HP at 176 and breaks apart at 207.
* The 900-tick test matches all 38,261 shock and 561 breakup events on
  historical rules. Removing lightning alone matches 4b578e4's 35,688
  and 558. For the tripod, mount the same fixture LVL and augmented VRM
  in memory, replay its stick and action bytes without fighter boarding
  and compare Control, Mounted, Barrel, Shock and Break lines. All
  15,948 match edited play, 9,747 match 4b578e4 without lightning and
  10,058 match b0647d5 with all three flags off.
* `fieldApproach` chooses a clear landing patch among live troops.
  The flight first differs at 166 on 4b578e4 and at 297 against the
  original on 3ac09bf. All 66 samples return on historical rules.
  In the siege, disabling either cannon or lightning restores the kill
  on 259 at 334 or 323 respectively. A three-tick turn wins at 540.
* The route guard in `viewer.c:1116` catches a one-tick landing below
  the turf. `resolveLanding` adds `nearest` to z, then the switch to
  standing runs `resolvePlayerGroundAndWater` with the same distance.
  On 4b578e4 the jump lands at -3398,-10212,-24580 on tick 312; from
  3ac09bf at -3574,-10355,-24580 on 327. Live input restores z=-24576
  on 328 and allows retreat. The original jump stays in the live check;
  the winning route walks to the forward plate. The smallest route-check
  fix would allow this four-unit landing only over confirmed turf and
  require recovery on the next tick. Keep horizontal bounds strict.
  Changing the landing simulation itself would affect saved replays.

Keep these files through the last Windows release. This is the cut list for
the 40 Python files in `modding/tools` and the associated player, build and
packaging entry points. The table above gives the replacement for each
gameplay driver. Four of the 40 are helpers or host checks. No Windows
launcher is needed to run the eight Node families.

**Cut dependencies first.**

1. `web/bonus_test.py` imports `benchmark_native` for `ROOT` and `pack_files`.
   Move loose input selection into a retained pack helper and switch this
   host test before retiring the benchmark. Keep the stale-file exclusions.
2. `check_native_run.py` imports `benchmark_native`, `native_fixture` and
   `record_route` inside `legacy_tools`. Keep `web/loading_test.py` and its
   `web/loading.test.c` harness. Move the installed-map assertion for
   `edit_mission.packed_editor_level` there before dropping the callback.
3. `check_native_run.run` is imported by `check_menu_load` and
   `check_standalone`; `record_route` imports `check_story.entry` lazily.
   Remove the 40 together after steps 1–2, or use the batches below, removing
   `legacy_tools` first. Update the Windows commands in both READMEs.

**Delete after those cuts**, in dependency order. Names below are exact
`modding/tools` filenames. Within a batch remove consumers first.

| Batch | Files | Dependency or reason |
| --- | --- | --- |
| 1 | `check_spiders.py`, `check_fighter.py`, `check_rating.py`, `check_failure.py`, `check_guard.py`, `check_weapons.py`, `check_space_play.py` | Consumers of bridge, dialogue, orders, shocks, cinema, replay and recording helpers. |
| 2 | `check_gunga_later.py`, `check_vent_camera.py`, `check_bridge_collapse.py`, `check_tripod_play.py`, `check_motion_play.py`, `check_gunga_play.py`, `check_vent_collapse.py` | Later Gunga uses the early driver; vent camera uses collapse. The bridge imports dialogue. All editor copy imports go here. |
| 3 | `check_battle.py`, `check_battle_orders.py`, `check_cinema.py`, `check_custom_exits.py`, `check_dialogue_play.py`, `check_dispenser.py`, `check_editor_play.py`, `check_formations.py`, `check_gate_fade.py`, `check_items.py`, `check_pod_play.py`, `check_scene_input.py`, `check_ship_lifts.py`, `check_shocks.py`, `check_standalone.py` | Remaining gameplay callers of staging, story and menu helpers. |
| 4 | `check_rendering.py`, `check_record_route.py`, `check_record_modes.py`, `record_route.py`, `check_benchmark_native.py` | Windows rendering clock, raw frames, stereo mux and executable receipts. Skip Python-only CLI mocks, packet splitting, argument rejection and script-hash unit tests in Node. |
| 5 | `check_story.py`, `check_menu_load.py`, `check_native_run.py`, `check_population.py`, `benchmark_native.py`, `native_fixture.py` | Story imports menu helpers. Menu uses the subprocess wrapper. Population provides snapshot/environment helpers and imports benchmark and staging; benchmark imports staging. |

**Windows build and UI.** Retire `Play Base.cmd`, `native/build.sh`
and the Windows target in `native/gameplay.sh` together. `native/compile.sh`
is a separate MinGW object inventory; retire it when Windows compilation
proof ends. Remove `windows`, `windows_index` and the corresponding command
from `web/portable.py` after preserving import tests with synthetic folders.
Remove export-only cases from `web/portable_windows_test.py`.

Remove `native/editor/main.c` with its Windows-only headers in
`native/editor/`: `browser.h`, `conversations.h`, `item_dialog.h`, `links.h`,
`mechanism_dialog.h`, `motion_dialog.h`, `pictures.h`, `properties.h`,
`rules.h`, `scripts.h`, `dialog_checks.h`, `item_checks.h`,
`mechanism_checks.h`, `motion_checks.h`, `property_checks.h`,
`storage_checks.h`, `tripod_checks.h`, `ui_checks.h`. First decouple the
editor entry points in `native/viewer.c`. `native/editor/storage.h` is
still read by `check_editor_mesh.py` and `check_pod_stadium.py`; move their
source extraction to the shared reader before retiring it.
After removing Windows-only test branches and includes from the respective
`play.h` files, retire `native/{crossing,lost,space}/checks.h`.
Remove `native/render_benchmark.h` only with its `viewer.c` dispatch.

**Keep and why.** All files outside the cut list stay. In particular:

| Retained paths | Consumers |
| --- | --- |
| `web/portable.py`, `web/portable_windows_test.py`, `web/records.py` | Browser export and `data --from-windows` import, including both installed layouts. `modding/tools/edit_mission.py` also uses `records.windows_assets`. |
| `native/gameplay.sh`, `viewer.c`, `clones/`, `include/`, shared gameplay and platform headers | `web/build.sh` builds the game objects and viewer. `progression.h` still formats a `level.exe` command for worker handoff. |
| `native/benchmark.h`, `checks.h`, `cinema_checks.h`, `failure_checks.h`, `shock_checks.h`, `weapon_checks.h`, `drill_checks.h`, `pods/checks.h`, `defence/checks.h` | Compiled viewer test modes, including Node population, title, campaign, combat and Podrace. Keep the route, save, audio and tour readers and `native/routes/` inputs. |
| `native/editor/api.h`, `recording.h`, `models.h`, `actor_info.h`, `steps.h` | `web/editor.c`, `web/editor_actions.h`, `native/audio.h`, `web/streams.test.mjs`, viewer model drawing and host actor/pose/step checks. |
| `native/editor/{source,tripod_files,tripod,mesh,pick,guides,viewport,spatial,raster,terrain,records,document,movers,events,validate_mis,dialogue,mechanisms,item_rules,motion_rules,pieces}.h` | Browser editor view, actions, document validation and host editor tests. |
| `modding/tools/{tripod_fixture,tripod,level,models,characters,script_compiler}.py` | `web/check_maps.mjs` constructs the same binary gun copies as Windows. The fixture imports `level` and `tripod`, which use the model, character and script readers. |
| `modding/tools/{build_pack,edit_mission,formations,level_names,mission}.py` and pack sources | Pack generation, host editor and formation comparisons, `web/bonus_test.py`. Keep all remaining extraction, conversion and modding tools. |
| All other `modding/tools/check_*` and their C fixtures | Independent host tests. In particular keep `check_pod_drive.py`, `check_pod_stadium.py`, `check_space_{flight,docking,hulls,deck,assault}.py`, `check_motion_rules.py`, `check_tripod.py`, `check_editor_tripod.py` and `check_world_data.py`. |
| `web/check_*.mjs`, `headless.mjs`, `story_checks.mjs`, `story.json`, `lost_inputs.json`, `lift.MIS` | Combined gameplay, separate connected campaign, Windows input evidence and custom lift fixture. Browser tests remain responsible for the gaps in the replacement table. |

## Campaign completion

Choose **New Game** to carry inventory, character status and story flags
between missions. **Campaign Levels** starts a mission with fresh inventory.
Run `nice -n 10 python3 -IB modding/tools/check_story.py` from the project
root to play through the campaign with the EU audio image. `--entries DIR`
saves the handoffs and logs in a new directory. It also saves `ASSAULT.txt`
with the few input changes needed when Obi-Wan returns with low health.

| Mission | Route |
| --- | --- |
| FEDSHIP | Use the switches, destroy the corridor power unit and ride the lift. |
| SWAMP | Move the crate, cross the vine and escort Jar Jar. |
| GUNGA | Wait for Jar Jar in the bongo bay. |
| GARDEN | Jump the collapsing bridge and push the levers. |
| QUEEN | Open both gates and escort the Queen to the ship. |
| ESPA | Free Jar Jar and complete the trades. |
| RACE | Survive the pit, make the wager and finish the capacitor chase. |
| MAUL | Cover Anakin's escape and leave on the ship. |
| BIGCITY | Rescue the Queen, cross the bridges and reach Palpatine. |
| ASSAULT | Escort Panaka, open the gates and reach the generators. |
| FINAL | Defeat Maul and reach the ending. |

**Swamps of Naboo:** The vine crossing uses the original edges of each
section. `check_contact_tags.py` checks both sides and the joins.
`check_sidestep.py` checks analogue movement and fighter steering in saves.
Older saves replay the recorded approach with the previous collision rules.
To roll back, rebuild `e82e588` and use a save from before the update.

**Otoh Gunga:** Step inside a transport bubble, face the button and press
E. Stay on the deck while the panels close and the bubble moves. Wait for
the exit to reopen before walking out. `check_gunga_play.py` checks the
first two rides, including a changed starting position in the editor.
`check_gunga_later.py` checks three later bubbles and the timed lift.
Both also try the same approaches without pressing the button.

`check_city.py` checks
the skyline geometry, texture selection, haze and the views down the shafts.
For a separate route check, `--route-frame N --test-route-save` writes
`native/build/menu-test.sav` at tick N. It requires normal health and a
bare level name. For custom maps use the uppercase deployment name.
Add `--require-defeat SPAWN SCRIPT LABEL` once per enemy (up to three)
to check that each living actor actually reached its scripted death.
To play through the large battle and verify all three targets:

```
nice -n 10 native/build/level.exe BATTLE512 --route native/routes/BATTLE.txt --require-defeat 17 5 5 --require-defeat 259 15 3 --require-defeat 260 15 3
```

For a single level with fresh inventory, run
`nice -n 10 native/build/level.exe FEDSHIP --route native/routes/FEDSHIP.txt`.
Each route line supplies X, Y, arrival radius, tick budget and keys. A zero
radius holds input for the specified duration. A pass requires the level's
win action from its normal entrance.
`C` targets the actor in column one with normal movement and attacks at
the range in column two. Column three is the remaining enemy health at which
to stop attacking. Use zero for a fight to the end, or a positive value for
a scripted withdrawal. `V` waits for that actor to reach the waypoint in
column two and requires zero in column three. Both respect the tick budget.
Append `--route-frame N` to capture a frame instead of testing completion.
`--test-transition` checks the handoff after a route win, including a
test save, replay and restart in the next level. It uses `native/build/menu-test.sav`.

## Whole-source compile inventory

Run `bash native/compile.sh` from the repository root on Linux with Clang
and GNU nm supporting i386 COFF. `build/` is disposable. It contains the
objects, raw `nm.txt` and grouped `undefined.txt` (one leading C underscore
removed). The inventory covers every object before dead-code elimination.
Address-only SDK identifications follow upstream comments and are provisional.

Like upstream `recomp/rv/names.sh`, this selects `NON_MATCHING` C and
`TPM_PORT` layout checks. `rt_gte.h` supplies declarations only. No psyz,
translated code, BIOS or memory image is linked. `bridge.h` supplies host
pointers and callback bindings for comparisons with the reference code.

## Custom missions

`modding/tools/fronts.py` builds Canyon assault and Relay defence.
`modding/tools/gungans.py` defines the orders for the Gungan battle maps.
When writing character scripts, face the speaker towards the player or
use `GO` to approach first. Both characters must face each other to talk.
Run `SHOOT` every frame during a burst. It sets its own animation, so
starting another animation at the same time can prevent the shot.

Choose **Bonus Games → Canyon assault**. Press **E** at the north switch,
cross the lowered gate and use the south switch. Step onto the lit exit
pad to finish. Accept the offer to play **Relay defence** or start it
directly from **Bonus Games**. Defend the uplink against three waves.
Each cleared wave raises a signal bar. In both missions, six original
`baron` battle droids fight on your side. Keep the matching `.MIS` file
with each map, even when launching by explicit path.

The six deployment IDs are fixed. Use the name after `level.exe` or as
the destination of a custom exit.

| ID | Name | Mission |
| --- | --- | --- |
| 1 | `BATTLE` | Gungan battle, Standard |
| 2 | `CANYON` | Canyon assault |
| 3 | `RELAY` | Relay defence |
| 5 | `BATTLE512` | Gungan battle, Large |
| 6 | `BATTLE1024` | Gungan battle, Massive |
| 7 | `BATTLE2048` | Gungan battle, Maximum |

For normal route checks leave `TPM_ROUTE_SAFE` unset. Setting it to 1
holds health at 100 for mechanics checks only. Add `--tour` to film
any route as raw 1280x720 RGB24 on standard output, bottom row first.

### Record gameplay with sound

From WSL, with the prepared Windows game, bonus maps and FFmpeg:

```
nice -n 10 python3 -IB modding/tools/record_route.py FEDSHIP native/routes/FEDSHIP.txt 1 360 native/build/ship.mp4
nice -n 10 python3 -IB modding/tools/record_route.py --podrace 1 1110 native/build/lap.mp4
nice -n 10 python3 -IB modding/tools/record_route.py --space 1 720 native/build/orbit.mp4
nice -n 10 python3 -IB modding/tools/record_route.py --space --debris --federation 1 720 native/build/field.mp4
nice -n 10 python3 -IB modding/tools/record_route.py --space --assault 1 2400 native/build/boarding.mp4
nice -n 10 python3 -IB modding/tools/record_route.py --catwalks 1 360 native/build/catwalks.mp4
nice -n 10 python3 -IB modding/tools/record_route.py --defence 1 360 native/build/defence.mp4
nice -n 10 python3 -IB modding/tools/record_route.py --hangar 1 360 native/build/guns.mp4
```

The recorder plays from the entrance and keeps both endpoints. The standalone
tours drive, fly, place defenders or aim the guns using the normal game rules.
The MP4 contains the game's 720p view at 30 frames per second and its
stereo mix, lowered by 2.5 dB before AAC encoding to leave headroom.
Allow 84 frames after a flagship explodes to capture the whole sequence.
Recording leaves your save alone.
For the same start as a connected run, add `--entry DIR/ESPA.sav` to an
ESPA recording, replacing `DIR` with the folder holding the Base entry save.
Choose a new output name each time, on a filesystem supporting hard links.
The check is `nice -n 10 python3 -IB modding/tools/check_record_route.py`.

## Level editor

On the title screen, choose **Bonus Games → Map editor**. The
Windows editor opens in its own window. One list contains eleven Base missions and
[six custom deployments](#custom-missions), including all four army sizes.
You can also start it with `native/build/level.exe ESPA --editor`.

1. Select an object in the 3D view or find it in the list. Double-click a
   row to focus. Right-drag to orbit, middle-drag to pan and scroll to zoom.
   Click the view to fly with WASD and Q/E. F focuses and T looks down.
2. Drag an axis arrow or enter coordinates and choose **Apply**. Shift-click
   to place the selection on a surface. To work inside a building, set
   **Cut at Z** and press Enter. Use `[` and `]` in the view to step one
   block at a time. **Through walls** lets you pick obscured objects.
3. For actors, use **Links** for targets and routes, or **Script** for
   actions and conditions. To change terrain, copy an existing block,
   select a cell and paste. **Mission rules** edits a custom map's script.
   Ctrl+Z and Ctrl+Y undo and redo up to 32 edits in the open document.
4. **Save copy** (Ctrl+S) keeps Base copies under `modding/edited/base/`.
   Bonus maps still use `modding/edited/expanded/`. Keep both folders.
   **Playtest** (F5) saves first and runs that
   copy in another window. Esc opens **End playtest**. The test cannot
   save over your campaign or take you into the next level.

**Buttons and movers.** Open **Switches** to find an existing button or
floor plate. Use **Go to block in 3D** or **Go to current mover in 3D** to
inspect either end. For an editable signal, choose **New target** and
**Change link**. Keep the original signals on a bubble if you want both
doors and its deck to stay in sequence.

**Keycards and quest items.** On a custom map, choose **Items**, select an
item and optionally a mission button, then choose **Place on floor** and
click the surface in the 3D view. Esc cancels. Undo removes both parts of
the edit. Move the item from the object list, or edit the declarations in
**Mission rules**. Choose **Lock only** if a script or another placement
already gives the item. Walk over a placed item to collect it once. If
you tried the button without the item, press it again after collection.
These locks keep the item so you can use it on another button.

On any map, select an actor, open **Script** and search for
`Inventory` or an item name. A **Give**, **Take** or **Check** step changes
or tests ownership. A pickup or missing-key message changes only the text
shown in the game. Match the flag numbers when two items look alike.
Before rolling back to `c65065d`, back up `modding/edited/` and keep
copies with `item` or `lock` declarations for the newer build.

**Platforms and collapses.** Select a stationary piece on a custom map
and open **Platforms**. Choose a button and set the travel along each
axis. It can move once or shuttle back and forth. For a breakaway floor,
choose whether it falls as the player approaches or steps onto it.
Set the delay in ticks (30 per second). Use **Mission rules** for existing
actions.

**Mounted guns.** On a custom map, choose **Place mounted gun**, click
the floor and set **Facing** in Properties. Press F5, walk up to the gun
and press E to mount. Aim with WASD, fire with the left mouse button
and press E to leave. `check_tripod_play.py` checks the playtests.
If gun parts or textures are missing, [rebuild the bonus maps and
resources](../README.md#windows). The converter includes the matching
`.TPD` and `.TRIPOD.VRM` files in `world.tpr`.

**Branching dialogue.** In Mos Espa, select actor 0 and open **Dialogue**.
Find prompt #227 in script 33. Select each reply to see its recording and
the steps the game runs when you choose it. **Follow reply** opens a
matching prompt where the script identifies one. Conditions can still
change the outcome during play. Press **Alt+P** to hear the selected prompt
or reply. In the library, **Alt+L** plays the highlighted line. Press the
same shortcut again to stop. Previews use the game's recordings and leave your
draft untouched. Choose **Use as prompt**, **Use as reply** or **Swap replies**. **Apply
dialogue** changes the lines for every actor sharing the script. Each slot
keeps its original branch, and each line keeps its text and voice.

Keep a backup of `modding/edited/`, including `source.txt` with each copy.
Rebuilding the pack can change the source files a copy needs. If a save
is interrupted, keep the level folder and any `.pending` or `.previous`
folder together until you recover a complete, matching copy. The editor
blocks another save while these folders remain. Normal play uses the
unmodified source or pack. To go back to the build before the editor,
rebuild `8db7fd2` and use a save made with that version.

`--test-editor` exercises the Windows controls and records editor views
in `native/build/`. `check_editor_play.py` checks isolated playtests and
`check_dialogue_play.py` follows Watto's six branches and replays private
saves. The latter uses the installed speech recordings.
Set `TPM_DIALOG_TRACE=1` for prompt, reply and recording IDs during play.
`check_editor_pose.py` checks the original starting poses. Add `--sampler`
to check animation interpolation and bounds in the shared editor and
boarding preview code without opening a window.

### Offline mission editors

Generate the offline mission editors from the project root. The four
Gungan battle sizes share one mission script.

```
python3 -IB modding/tools/edit_mission.py modding/built --all
```

For a portable Windows copy, pass its `modding/built` folder in the command
above. The tool creates an HTML editor beside each mission script. It reads
the terrain from `world.tpr` in that game folder. If you're building your
own levels, a `.LVL` beside the script takes priority.

Open `modding/built/CANYON.html` in a browser. Drag a solid or switch,
use the arrow keys for precise placement, or select it by name and choose
**Locate**. Shift-drag to pan. A trigger can move a solid or wake a group.
Select a gate and open **Spawn groups** to lower it after a group is defeated.
Timing is in game ticks (30 per second). Undo and Redo work until you close the tab.
**Locate group** highlights its members. Select a spawn number for its position.
On maps with overlapping floors, set **Near Z** to the height you want before
placing a piece, or use **Set base to ground** afterwards. The editor uses the
entry height if there is no ground. Select a solid, open **Make a lift or
ferry** and choose how it starts: when you step aboard, when you press a
switch, at mission start or with a rule. Edit the shuttle's path to change
its travel.
**Use as a pressure plate** can start a shuttle, trigger a collapse or finish
a custom map. Under **Mission rules**, set **Hold for (ticks)** to 45 for
a 1.5-second wait, or 0 for an immediate response. Try it on the exit in
`CANYON.html`. Once both switches are pressed, a gold ring lights up on the
plate. Stay on it while the ring fills and the timer counts down. Stepping
off or jumping resets the timer. A save keeps the time already spent there.
**Restores** resets a fallen piece when you fall back to the checkpoint.
Use **+ Pit** for a lower floor and **Mark return point** for a checkpoint
at that height. **Export MIS** writes the mission script. It leaves the
original terrain and dialogue alone.

**Try an export in a portable copy:** Close the game and back up the
original script and matching save. Put a copy of your export in
`modding/built/` under the original name, such as `CANYON.MIS`, and start
the mission again. Restore the original script before loading the old save.

**Catapult orders:** Open `modding/built/BATTLE.html` for all four army
sizes. Select `north`, `south` or `forward`. Under **Mission rules**, choose
**Frame both** to see the plate and the vehicle's starting position.
Drag the plate or change **Stand on** to use another piece. **Hold for
(ticks)** controls contact time. **Firing order delay (ticks)** starts
after the hold ends. Objectives and camera shots have their own delays.
The target group and the orders needed to unlock the forward plate stay
with their original rules. Save `BATTLE-edited.MIS` using the steps below.

**Link custom maps:** In `CANYON.html`, pick the last rule and choose
**On victory → Offer BATTLE** to change where the lit pad leads.
Both switches still have to be pressed. **Normal win** restores the offer
to play RELAY. For another way out, select a solid, open **Use as a
pressure plate**, choose a destination and click **Add exit on this plate**.
For an exit that works on every floor, open **Add an exit area**, choose
a destination, click **Place exit area** and tap the map. Export the MIS
and follow the save instructions below.

An exit completes the current mission. Accept the offer to start the next
map with fresh equipment, or decline to finish here. The four army sizes
share one script, so they cannot lead to one another. Campaign maps keep
their original progression. To undo an exit on an earlier build, first
back up your edited script, then restore its matching pre-exit script.

**Preview movement:** Select a rule that moves, drops, starts, shows or hides
a piece. Choose **Preview movement**, then play or drag the slider. Switch
between the two side views and the top view to check travel, clearance and
timing. Dashed outlines mark the starting positions. The preview fires the
selected rule at tick zero. It leaves out the player, enemies and other
rules. Close it with Esc or **Close preview** to resume editing.

**Rocks and effects:** Use **+ Rock** to place a solid with sloping sides
and a faceted top. It can move or trigger a pressure plate. Switches and
crushers need flat blocks. **+ Smoke** and **+ Embers** repeat at the interval
you set. Choose a colour and adjust the height above the ground. For a
single puff, select a rule, choose **Place dust** and click the map. Set
**Dust size** (1 to 512) and **Dust delay (ticks)** for each puff.

**Timed switches:** Select the first switch. Under **When pressed**, choose
**Second switch** and **Time limit (ticks)**. Choose a solid to move or hide,
or start a waiting shuttle. In the new rule, **Locate both switches** shows
their numbers in press order. **Swap switches** reverses the order.
The second switch flashes while the clock runs. Pressing the first switch
again restarts the clock, even after a timeout.

**Camera shots:** Select a rule and choose **Add camera**. Tap the map once
for the eye and again for the target. **Cancel camera** or Esc discards the
first tap. The arrow shows the viewing direction. Use **Locate eye and target**
to find the shot again. The eye starts 384 units above the selected surface
and the target 128 units above it. **Move eye** and **Move target** keep
their existing heights. The six coordinate fields use absolute map units.

A new shot lasts 60 ticks (two seconds). The first starts when the rule
fires. Further shots start after the last shot in that rule. **Camera delay**
counts from the trigger, so change it too if you lengthen an earlier shot.
**Shot length** accepts 1 to 32,767 ticks. The player can move during a shot.
Hand-written shots outside the editor's range are preserved as read-only
actions.

**Keep an edit for the next build:** Run `--keep` in the project where
you built the maps. Keep the builder's `.MIS.sha256` receipt beside its
script. Save a separate export, then use the matching map name (`BATTLE`,
`CANYON` or `RELAY`) in these commands. For example:

```
python3 -IB modding/tools/edit_mission.py modding/built/BATTLE.MIS --keep modding/built/BATTLE.html modding/built/BATTLE-edited.MIS
nice -n 10 python3 -IB modding/tools/build_pack.py
python3 -IB modding/tools/edit_mission.py modding/built --all
```

Back up `modding/mission-overrides/` separately. It holds your local edits
and is excluded from Git. A rebuild skips an edit if either its original
mission or its level changed. Your saved edit stays in place. Move its JSON
file aside to return to the authored level, then rebuild. Generate a fresh
HTML file after rebuilding to edit the current version. A second export cannot
replace an edit still waiting for its first rebuild.

If you already have a standalone mission for BATTLE, the builder stops before overwriting it.
Move your file somewhere safe, rebuild, then open the new editor to
reapply your changes. Use the same Python platform when rebuilding an override:
line endings count towards the saved fingerprint.

**Rolling back Gungan battle orders:** Keep your save, matching pack and
local edits. Move `BATTLE.MIS` and `BATTLE.MIS.sha256` out of `modding/built/`
together. Rebuild the executable and pack from `e30962d`, restore any
earlier standalone script, then regenerate the editors. The earlier game
cannot run catapult orders. In the new game a pre-orders save without a
script replays the original open battle. Restart to play the new mission.

Start a custom map from **Bonus Games** or by name. Keep the matching
script with your save so the game can replay it.

To refresh a single editor, use:

```
python3 -IB modding/tools/edit_mission.py modding/built/CANYON.MIS --out modding/built/CANYON.html
```

Custom maps use Python scripts (`modding/tools/mission.py`; see `fronts.py`
for an example). The builder writes `modding/built/NAME.MIS`, which
`mission.h` runs for the matching map:

- `piece(name, box, z, height, top, side)`: a solid block that can be stood on.
  `hidden`, `restores` (whole again after a fall) and `crushes`.
- `rock(name, box, z, height, top, side)`: the same bounds, with a tapered
  crown. The visible triangles also define the walls and the walking surface.
- `console(name, x, y)`: a switch the player uses with the use key. Set
  `half_depth=32` for a shallow wall control, or leave it at 64.
- `item(flag, x, y, z)` places one collectible at absolute floor coordinates.
  `lock(button, flag)` requires the item at an existing mission button.
  Use flags 51–84, one placement per flag and one lock per button. For
  example, `item 79 -1040 150 -24576` and `lock south 79` before the first
  `when` in CANYON require the red Theed key at the south button.
- `shuttle(piece, x, y, z, period, pause)`: a lift, ferry or crusher.
- `smoke(x, y, z, period, size, colour)` and `embers(x, y, z, period, colour)`:
  local effects in ticks, with colour in `0xBBGGRR`. `dressing.Kit` builds
  scenery from textured blocks and prisms. Its default is visual only, so
  use `flags=WALL` for obstacles that should stop movement and shots.
- `group(name, spawn_ids, keep=box)`: enemies to wake, watch or fence in.
- `pickup(level, source, (x, y, z))` copies a stationary item at absolute
  coordinates without rewriting the level. Add it to a group and call `wake`
  to reveal it. Use an unscripted shield, health pack or ammo pickup with one waypoint. Add up to
  32 items after the last level spawn. The editor shows their positions and
  preserves the pickup records and the first-line `overlay` marker.
- `pit(box, z)` gives a lower room its own fall threshold. `checkpoint3`
  sets a return point there. Use `Mission(..., floor=None)` to keep normal
  fall handling outside any pits.
- `when(*conditions, then=actions)`: `start`, `enter`, `press`, `sequence`, `dead`, `stand`, `hold`
  lead to `say`, `checkpoint`, `checkpoint3`, `move`, `fall`, `show`, `hide`, `run`, `wake`,
  `camera`, `blast`, `dust`, `shake`, `win`, each optionally `after(ticks, ...)`.
- In a BATTLE overlay, `bombard(group)` marks a nonempty group. A rule
  with `marked(group)` can fire from the next tick. For example,
  `after(30, bombard('carrier'))` writes `do 30 bombard carrier`. Use
  `dead('carrier')` to wait for destruction. See `gungans.orders` for
  the three targets shared by the deployments.
- For a custom mission, put `exit_to('RELAY', 'BATTLE2048')` last in a
  conditional rule to offer the largest battle from Relay defence. Use
  `after(30, ...)` for a one-second delay. This writes `do 30 exit BATTLE2048`.
  The exit must be due at or after the rule's other actions.
- `sequence(first, second, ticks)` requires two different switches and a
  limit of 1 to 32,767 ticks. The last tick counts. A completed sequence
  stays satisfied while the rule waits for its other conditions.
- `hold(piece, ticks)` writes `if hold PIECE TICKS`. It counts 1 to 32,767
  consecutive ticks of contact once all other conditions are met. The first
  tick counts. Use one `stand` or `hold` per rule. Action delays start after
  the hold completes. Before rolling back to `a0ac5c5`, back up any edits
  and restore the pre-hold scripts that match your saves. The earlier build
  reads `stand` only. To test, run `check_switch_sequence.py`,
  `check_standalone.py` and `check_custom_exits.py` in `modding/tools/`.

`Mission.draw` saves a top-down map (`modding/built/NAME-map.png`).

## Simulation and frame timing

### Performance Test

See [Performance Test](../README.md#performance-test) for save precautions
and troop placement. The 2,048 and 4,096 mixed batches use
two staggered rows per squad. Each batch starts with 256 Vultures and 512
droidekas, then fills the remaining places with riflemen.

`level.exe --test-drill-2048 BATTLE` and `level.exe --test-drill-4096 BATTLE`
use the pause menu to place a full mixed batch. They check squad spacing
at placement and after 60 ticks. They also check that all three types fire
and the shield flashes leave the player visible, then clear the added troops.
`--test-drill BATTLE` checks smaller batches together.

`level.exe --test-reinforcements BATTLE` checks two batches of riflemen and
clears the droidekas’ shields. `level.exe --test-reinforcements RACE` checks
that spawned droids aim at residents and hit them in Mos Espa Arena.

### Command-line benchmarks

`level.exe BATTLE --benchmark 600` starts the ordinary mission and mixes audio
without drawing or playing sound. After 60 warm-up ticks it times 600 more in
batches of 30. The player stands still. Death, victory or a script error stops
the run. Counts are sampled at batch boundaries. The real-time factor compares
elapsed time with the 30 Hz simulation clock. It doesn't measure graphics
performance or the speed difference between builds.

For three runs per level with file checksums and raw output:

```
nice -n 10 python3 -IB modding/tools/benchmark_native.py BATTLE FEDSHIP --ticks 600 --runs 3 --out native/build/timing.json
```

Use a new output filename each time. Compare the same levels, game settings,
tick counts and disc audio on the same machine.

To measure all four army sizes with a stationary player:

```
nice -n 10 python3 -IB modding/tools/check_population.py
nice -n 10 python3 -IB modding/tools/check_rendering.py
nice -n 10 python3 -IB modding/tools/check_rendering.py --visible
```

Each command checks the Windows build receipt, prepares private levels with
271, 512, 1,024 and 2,048 placements, skips the first 60 ticks and times 300 more.
For comparison with earlier runs these tests omit the mission overlay, disc
audio image and sound playback. Counts include actors outside the camera view.

The first command measures simulation alone. The other two draw one frame per
tick at 1280×720 with the window hidden or visible. They report simulation
time within total frame time, including swaps and a GPU wait every 30 frames.
The visible window ignores gameplay input and leaves focus with your current
app. Closing it early invalidates the run. For a single visible run using the
local pack and audio files, use `level.exe BATTLE1024 --benchmark-visible 300`.
Compare runs with matching window, audio and VSync settings. Interactive play
can draw several frames between ticks or run multiple ticks before drawing.

In Gungan battle, Windows and the browser can skip groups of 32 targets
when none can win the search. Windows also checks four positions at a time
with SSE2. The game uses the ordinary search for teams with fewer than 32
targets or when the level has more than 8,192 actors.

Each actor updates its position after moving. Team changes, arrivals and
removals invalidate the list. The search checks health and eligibility as
it runs and keeps the newest actor on a tie. Run
`nice -n 10 python3 -IB modding/tools/check_targets.py` to compare both
paths with the original search, including changes during a turn and
coordinates at the limits of the map.

Models and personal shields share the camera transform for the frame. Both
players skip shield geometry only when the whole shield falls outside one
view plane. Visible shields share the ring directions and keep their own
size, colour and fade. `nice -n 10 python3 -IB modding/tools/check_halo_view.py`
compares the strips, vertex attributes and final drawing state with `459c7a5`.
On Windows, SSE2 also computes the three axes of each bone transform together.
`check_clones.py animation` compares both implementations with a wide integer
reference, including overflow and in-place updates.

On OpenGL 4.4 or newer, crowded scenes can write triangles directly into
three rotating regions of one 90 MiB buffer. The previous frame's material
counts guide each reservation. Newly visible materials and overflow triangles
draw from ordinary memory in the same order. If the driver lacks support,
the previous batch was too large or the GPU is still using the next region,
the renderer uses ordinary arrays for the frame. Set `TPM_CLIENT_ARRAYS=1`
in Windows to force that path. For a comparison in WSL, add `--client-arrays` to
`check_rendering.py`. `streamed_frames` counts the measured frames that
used the buffer, excluding warm-up. Clear the variable to re-enable streaming.

Collision queries can skip a run of flat triangles when the sweep cannot
reach their plane. Pressure plates retain priority, and moving platforms
and crates are still checked separately. Run `check_surface_sweep.py` and
`check_model_stream.py` from `modding/tools/` with `nice -n 10 python3 -IB`
to check both changes on Linux. Use `check_model_batch.py` to compare
the geometry with the original renderer. To revert direct streaming alone,
restore `native/model_stream.h` and its test from `e30962d`, undo the
streaming changes in `native/models.h` and `check_model_batch.py` (keep
the wreck colour), then rebuild. The level pack and saves stay the same.

When two bodies bump, either can change the list of nearby bodies. After
both reactions the game checks whether the next body still occupies the
expected slot. If so it can keep scanning the array. Otherwise it follows
the live list. `nice -n 10 python3 -IB modding/tools/check_bumps.py --sanitize`
compares hits and movement with the original scan, including reactions
that move the cursor or replace the list. Rebuild `688f6cf` to undo this
change. Saves and level data stay the same.
