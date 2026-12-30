# Native Windows gameplay port

`src/` and `include/` are based on [tpm-decomp, US Rev 1](https://github.com/esp-cpp/tpm-decomp/tree/5131699afed0a9bb4b8889b2acf4c96c1882534d)
at `5131699afed0a9bb4b8889b2acf4c96c1882534d` (MIT, see `LICENSE`).
The local code uses descriptive names for the recovered functions.

Build from the repository root in WSL with `bash native/build.sh`. This requires
Clang and LLVM 14 in WSL and `toolchain/bin/i686-w64-mingw32-clang.exe`.
Double-click `Play Base.cmd` in the project folder for the Base campaign
or `native/build/level.exe` for Expanded. The game locates the repository
from the executable. Click a menu item or use arrows and Enter. On the title
and pause menus, **Campaign Levels** lists all eleven missions in story order.
**Bonus Games** has Gungan battle, Canyon assault, Relay defence, Podrace,
Space battle, Tower defence, Hangar guns and the 3D map editor. Esc pauses or
returns to the choice that opened a submenu. The widescreen menu uses the EU title painting,
logo, bitmap lettering and blue selection bar. The bar slides between
neighbouring choices and jumps when the selection wraps.

For the web version, see [Play in a browser](../README.md#play-in-a-browser).

## Campaign controls

| Action | Keyboard and mouse | XInput controller |
| --- | --- | --- |
| Move forward or back, turn left or right | W/S, A/D | Left stick or D-pad |
| Run | Hold Shift | Push the left stick fully forward or hold RB |
| Sidestep | Alt + A/D | Right stick left/right or hold LB while turning |
| Jump | Space | A |
| Attack | Left click or Ctrl | X |
| Block with the lightsaber | Hold right mouse button or B | Hold the left stick button |
| Force Push | Q | Y |
| Previous / next weapon | Z / X | Left / right trigger |
| Use a switch or talk | E | B |
| Choose and confirm a reply | Up/Down, then E or Enter | D-pad, then B or A |
| Pause | Esc | Start |

The click that focuses the window counts as an attack. Tap repeatedly to
chain strikes or hold for a sustained attack. Face a melee attacker to block
the blow. Release the button you used to start a conversation before answering.
In menus, move with the D-pad, select with **A** and go back with **B**.
Press **F** to toggle free flight (WASD, Q/E, arrows). The game keeps running.

### Keycards and quest items

Press **I** during play or choose **Inventory** from the pause menu. On
a controller press **Start**, select **Inventory** and press **A**. Use
the arrows, D-pad or mouse to inspect the pictures and descriptions.
Move past the fourth row to see more. Press **Esc** or **B** to go back.
The same controls work during an editor playtest.

You see what the current character carries. Use **E** at a console or
talk to the person who wants the item. The level script decides whether
you keep it. For example, the white Coruscant key is spent when the
console opens the door. The white Theed key is a separate item.
Health, shields and ammunition still go straight to their usual meters.

## Game files and saves

Use only trusted, unmodified EU files: `disc/SLES_020.34` for game data tables and the
`.LVL`, `.VRJ` and `.VRM` files in `modding/extracted/` for each level.
Keep `FRONT.VRM`, `ETITLE.VRM` and `TPAGE1.BTP` in that directory too.
For sound, keep `Star Wars - Episode I - The Phantom Menace (Europe).bin`
in `disc/`. `audio.h` reads effects, speech and music from FILE.000–002,
decodes ADPCM to stereo PCM and plays it with Windows waveOut. Missing audio
hardware or a missing image allows silent play.

**Save game** in the pause menu writes one slot at
`%LOCALAPPDATA%\PhantomMenaceNative\game.sav`. Back it up together with
`game.sav.rating` in the same folder to keep your campaign record.
The empty `game.sav.lock` file lets only one copy of the game save at a time.
If another window is saving, try again once it finishes. The lock file can
stay in place and needs no backup.
Loading replays recorded inputs from the start of the current level without
drawing intermediate frames. Long sessions take longer to restore. Keep the
same level files and game version. Changed level data is rejected, and
restoration checks position, health, actor count and kills before resuming.

Run `nice -n 10 python3 -IB modding/tools/build_pack.py` to regenerate
six changed campaign LVLs, all eleven campaign mission scripts, the original
GARDEN.VRM, the standalone maps and their mounted gun files under `modding/built/`.
Keep the scripts, original files
and any of your own edits (see **Level editor**). Bare level names
prefer built data and use extracted files for unchanged assets.
`--original` forces extracted data. Explicit paths select files directly.
Both editions use the same save slot. Loading a save restores its edition.
Rebuild the pack for the shared disc shouts 2274–2276. Squad shouts share
a three-second cooldown and yield to dialogue. FEDSHIP keeps commander
script 3: approaching within 1,163 units sets world[3] to 2. Qui-Gon's
script 4 repeats warnings at waypoint 4 until that signal or world[0] = 3.
Using the interact button can shorten the interval.

```
nice -n 10 native/build/level.exe FEDSHIP
nice -n 10 native/build/level.exe BATTLE
nice -n 10 native/build/level.exe GARDEN --original
```

## Optional battles in Expanded

After **Mos Espa Arena**, you can [race a pod](#podrace) before heading
into the desert. After **Coruscant**, choose **Join the Gungans** to fight
on the plains or **Go to Theed** to continue the campaign. After **The
Final Battle**, choose **Attack the control ship** to fly in Naboo orbit
or **Watch the ending** to skip the flight. These detours leave your
campaign save alone. Base takes the direct route.

## Expanded: freight and flight control

On **The Trade Federation Ship**, look south at the bend in the steam
duct. Press **E** at the lit hand to extend the bridge. Cross to the
loader and use the scanner between the crates. The bridge folds away
behind you. Collect the bacta and drop through the open grate to rejoin
the main route.

After the lower lift, follow the eastern catwalk north to the berth
recorder. Use the transmitter to send the firing order to Theed. If you
also corrected the cargo manifest, the infirmary shuttle gets clearance
and extra rockets appear on your way back. You can skip either detour.

When the transmitter slides down, step up to the second lit hand and
press **E** again to take control of the [hangar guns](#hangar-guns).
Choose **Esc → Return to ship** to continue at the recorder. Your
campaign stays paused while you play. The waves have their own score
and don't go into the campaign save.

Press **J** or open **Inventory** and select **Ship log** to read the
records you've found. The west security office and power relay have
their own clues. The log opens at the latest discovery.

The mission editors preserve the original locker and relay rules inside
`retain` sections of `FEDSHIP.MIS`. Older saves that identify only the
LVL replay those sections. Saves from the first freight mission (`1cdbd94`)
keep the original recorder and log when loaded or saved again. Start a
fresh ship mission to use the new gun console. New saves check the complete
script and rebuild the log from your actions. Back up the matching
script with your save before editing. To undo the expansion, rebuild the
pack and executable from `ec5c85f` and use a pre-expansion save.

Run `python -IB modding/tools/check_ship_saves.py` from the repository
root on Windows to check all four routes, supplies, the log, the gun
room and save compatibility in a private folder.

## Tower defence

Choose **Bonus Games → Tower defence**. In **Generator catwalks**, the
new 21 × 15 layout sits inside the generator chamber from The Final Battle.
The room, overhead platforms, columns and walkway sections come from
`modding/extracted/FINAL.LVL` and `FINAL.VRJ`. Press **R** between waves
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
Press **Esc** to pause or restart. If you came from the berth recorder,
**Return to ship** takes you back to the console.

`level.exe --test-catwalks`, `--test-defence` and `--test-hangar` exercise
each mode with the extracted game files. For a simulation check without
graphics, compile `modding/tools/check_defence.c` as C11 and link with `-lm`.
To remove the defence modes and keep the original freight investigation,
rebuild the executable and pack from `1cdbd94`. Use a save made before
the gun console was added.

## Base campaign: spider droids

In **The Trade Federation Ship**, ride the lift down after the hangar.
A spider droid unfolds at the lower junction. In **Gardens of Theed**,
cross the collapsing bridge and turn left into the west courtyard.
Watch for the gun to turn towards you. Break its line of sight, block
with the saber or shoot it before it fires again.

These two guards use the level's own transforming fighter. The hangar
launches, flybys and scripted wreck still follow their original scripts.
The guards are added when you play Base. Expanded, editor playtests and
the files on disk keep their existing placements. An older save plays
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
at the start of all four battles and the campaign detour after Coruscant.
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
deployments, lands, gets out and boards again. It checks both victories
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
weapons, recorded shouts and mission events to the scripts. Set the Windows
environment variable `TPM_CLASSIC_SQUADS=1` for the previous campaign
movement. Keep the same setting when replaying saves.

Campaign riflemen can finish a burst as you run beyond their sight radius.
The shot still needs a clear line and must stay within the weapon script's
range. Hitting a droid can still make it withdraw. An older save replays
with the original steering up to the point where you resume control.
When you finish a level with the pack, the next squad starts with both
firing turns available. Restart and load keep the turns recorded on entry.
`--original` carries all flags unchanged. To restore the earlier handoff
behaviour, revert the firing-turn change and rebuild. This only affects
future transitions; it does not rewrite saves.
`nice -n 10 python3 -IB modding/tools/check_rifle_retreat.py` checks both
versions in the ship corridor. Back up your save and its rating together
before rolling back to `0227396`; that version may miss the extra shots
in a newer replay.

BATTLE riflemen try alternate headings before taking a step into a squadmate.
The carrier uses a generated armour detail layer over the disc paint. Tank
rounds and proton missiles use the EU disc model and its vertex colours.
Proton missiles coast for half a second before leaving a trail. The port
uses the disc's smoke frames and softens overlapping highlights. Tanks
keep their muzzle flash and smoke from the barrel. To restore the previous
missile artwork, rebuild `89508eb`. No save or pack changes are needed.
`FEDSHIP --test-shields` stages the added patrol
and calls the player pickup handler with item 10. Both capture `native/build/level.bmp`.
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

`--test-exit` starts within the scripted gate radius on FEDSHIP;
`FEDSHIP --test-return` checks the hangar gate. Teleports skip the fade.
Use `--original` for the original `--fight` scenarios below.

## Weapons and gameplay checks

See [Campaign controls](#campaign-controls) for attacks and blocking.
A successful deflection no longer cuts the next guard short.
Older saves replay their recorded blocks at the old range.

**Scatter blaster (Expanded).** Press **8** or click the right stick to
equip it. Left click or press X on the controller to fire five short-range
bolts in a fan. Each shot uses one charge. Press **X/Z** on the keyboard
or use the triggers to return to the original weapon cycle.

Each character starts a new campaign or ground battle with 12 charges.
Blaster and repeating blaster pickups add six charges along with their
usual ammunition. You keep your remaining charges between missions.
An older save keeps its recorded loadout. After resuming, pick up either
blaster to get charges. Base keeps the original weapons.

`nice -n 10 python3 -IB modding/tools/check_weapons.py` runs a separate
Windows encounter for each ranged weapon with the EU disc mix. Add
`--pictures DIR` to keep a view of each weapon in hand and in flight.
Slot 4 also captures a second missile after the motor starts.
For one encounter run `native/build/level.exe --test-weapons 8` with the
Expanded pack installed, or use slots 2 to 7 and 9 to 11 for Base.
`modding/tools/check_guard.py` covers the lightsaber. Back up your save
and rating together before rolling back to `468e829`. Use a pre-scatter
save with that version, which cannot replay scatter shots.

The follow camera keeps the left/right arrow orbit when you cross into a
room with a different camera. `modding/tools/check_follow_camera.py` tests
clipping and orbit. Run `nice -n 10 python3 -IB modding/tools/check_dispenser.py`
after building to walk to the ship's health dispenser in both campaigns,
press the switch, heal and leave. `I` in a route logs the rendered view
on each simulation tick without pressing another key.

Append `--capture` to run 31 ticks from the level start, or `--walk` for
forward input. `--fight` stages the player near an existing enemy (FEDSHIP
15 or GARDEN 10) and feeds timed actions. Scripts choose enemy behaviour.
It checks shooting, damage, blocks, swings, jump and landing, plus speech
on FEDSHIP (150 ticks) and enemy and player death on GARDEN (330 ticks).
Each test overwrites `native/build/level.bmp`. These are encounter checks;
they do not establish that either mission can be completed.

`recovered.sh` compiles the complete actor units including `runActorScript`,
links the player state callbacks and removes unreachable code. `runtime.h`
maps EU records onto native objects and functions. `play.h` advances those
processes at 30 Hz. `models.h` renders live skeletons and advances all four
animation tracks. `world.h` indexes static triangles for ground and sight
queries. Recheck source ranges and generated adaptations when changing
upstream. Build output is disposable; keep original disc files separately.

`FEDSHIP --test-mouse` sends three quick clicks through the window procedure.
`GARDEN --original --test-guard` checks a right-button block under fire,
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
items and campaign flags. Version 2 saves include the level's starting state.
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

After death or a failed objective, choose **Load game**, **Restart level**
or **Main menu**. Restart keeps the inventory you brought into the level
or the army size you selected. If a save cannot be replayed, the same
choices stay available. `nice -n 10 python3 -IB modding/tools/check_failure.py`
checks these paths, including the eight failure messages from the EU disc.

To undo the failure menu and guard changes, keep your current save, rebuild
`3048097` with `bash native/build.sh` and use a save made before the change.
The older executable may miss a block in a newer replay. The pack is unchanged.

Status bars use FRONT.VRM and recovered HUD routines. The native menus use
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

**Mos Espa Arena** still plays the scripted mission. In Expanded, after
winning that mission, choose **Yes** to race or **No** to go straight to
Encounter in the Desert. Choose **Continue story** from the race to take
your inventory and rating into the desert, whatever your finishing place.
Base continues directly. A standalone race returns to the title. Neither
the race nor a space battle writes to your campaign save.

`check_pod_drive.py` checks keyboard wins, overtaking, heat and contact.
`check_pod_stadium.py` checks the original geometry and the canyon join.
`check_pod_play.py` exercises the Windows controls, finish, missing files
and both story paths with the original speech.

## Space battle

Choose **Bonus Games → Space battle** for **Flagship assault**. Pick Naboo
or the Trade Federation, then **Naboo orbit** for open space or **Debris
field** for asteroid cover. Computer pilots fly the other 23 fighters. To start
with fighters already in space, change the third row to **Dogfight**.
The command-line equivalents are `level.exe --space --assault` and
`level.exe --space`. Add `--federation` or `--debris` to either.
Both modes load the hangar textures from `modding/extracted/FEDSHIP.VRJ`.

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
Restart keeps your record. Loading restores it from the save, then counts
that load. Scoring leaves combat damage and enemy placement unchanged.

You can still play a version 1 or 2 save without a matching rating file.
The results show just the times recorded from that mission onwards. This
also applies if you start partway through the story from **Campaign Levels**.
The optional `.rating` file is tied to the exact save. If writing it fails,
the game confirms the save and warns you that the rating was left out.
To undo the rating change, rebuild `3fade14` and keep the same pack. That
version reads the same version 2 inputs and ignores the companion file.

`nice -n 10 python3 -IB modding/tools/check_cinema.py` compares the twelve
movie headers and audio lengths with the disc, exercises short excerpts,
checks the picture orientation and tests the credits and title controls.
Add `--visible` to play movie 0 with Windows audio.
`nice -n 10 python3 -IB modding/tools/check_rating.py` checks ranks, missing
or mismatched records, old saves, restarts and returning to a fresh title.

## Campaign completion

For the connected Windows campaign, run this from the repository root with
the built pack and the EU disc image available:

```
nice -n 10 python3 -IB modding/tools/check_story.py
```

This starts on the ship, plays each route on normal health and carries the
actual inventory, character status and story flags into the next mission.
Each of the ten handoffs checks a save, a 100-tick replay and a restart in a
private folder. The final check totals the mission times, verifies the
rating after the credits and starts a fresh game from the title. The route
checks skip intermediate rendering.
Use `--through ESPA` to stop after the cage mission. `--entries DIR` keeps
each route log, the verified transition saves and rating files in a new
directory for recording, plus `rating.bmp` when the campaign ends.

| Mission | Win tick | Health left | Route |
| --- | ---: | ---: | --- |
| FEDSHIP | 9,297 | 85 | Use the switches, destroy the corridor power unit and ride the lift. |
| SWAMP | 13,259 | 65 | Move the crate, cross the vine and escort Jar Jar. |
| GUNGA | 17,519 | 65 | Wait for Jar Jar in the bongo bay. |
| GARDEN | 2,219 | 100 | Jump the collapsing bridge and push the levers. |
| QUEEN | 24,904 | 65 | Open both gates and escort the Queen to the ship. |
| ESPA | 19,819 | 99 | Ride the freight lift, defeat the cage creature, escape, free Jar Jar and complete the trades. |
| RACE | 16,362 | 83 | Survive the pit, make the wager and finish the capacitor chase. |
| MAUL | 3,610 | 50 | Cover Anakin's escape and leave on the ship. |
| BIGCITY | 28,893 | 70 | Rescue the Queen, cross the bridges and reach Palpatine. |
| ASSAULT | 21,460 | 68 | Escort Panaka, open the gates and reach the generators. |
| FINAL | 30,357 | 33 | Solve the generator puzzle, defeat Maul and reach the ending. |

The connected run on `28181d0` used default squad steering, including
stun damage. The results screen gave a rating of 9 and a time of 1:44:10.
Ticks start at each level entrance. Switching characters can change health
at a handoff. The checker saw the power unit, cage creature, pit creature
and Maul alive, then confirmed their health, death flags and script labels
at ticks 5,057, 7,067, 5,385 and 29,978 respectively. The cage is optional.

With carried inventory the checker uses `ASSAULT_story.txt` and
`FINAL_story.txt`. It also plays `FINAL-bypass_story.txt` from the same
entrance save. That route left the generator alone, defeated Maul at tick
30,099 and finished at tick 30,477 with 22 health. Only the first win
counts towards the campaign time and rating. For a fresh start from
**Campaign Levels**, use the corresponding route without `_story`.

**Otoh Gunga:** Step inside a transport bubble, face the button and press
E. Stay on the deck while the panels close and the bubble moves. Wait for
the exit to reopen before walking out. `check_gunga_play.py` checks the
first two rides, including a changed starting position in the editor.
`check_gunga_later.py` checks three later bubbles and the timed lift.
Both also try the same approaches without pressing the button.

After the opening conversation, look along the south wall
of the first bubble. Press E at the eastern switch, run up the rising steps
and press the flashing western switch within 5.5 seconds. The steps level
out and a shell fan opens. If time runs out, use the eastern switch again.

**Mos Espa:** Step onto the metal grate at the top of the market ramp. Wait
until the sliding section reaches the lift, then cross west and turn south
off the far end of the walkway. The lift keeps cycling if you miss a ride.
In the cage, jump and use Force Push against the guard on the ledge. The
health pickup is behind him. Break the power unit below to open the gate.

**Mos Espa Arena:** After escaping the pit, head down the service trench
beyond the east exit. The three grates buckle underfoot. Pick up the health
kit at the far end, turn back and step onto the sled. Stay aboard as it
climbs over the grates and carries you north.

**Encounter in the Desert:** Keep to the middle of the pass as the sandstone
stacks break apart on either side. You can climb the fallen rocks.

**Coruscant:** From the landing pad, climb the short flight of steps to the
west. Ride the tram, press E at the far console and collect five grenades
from the locker. The tram returns to the ship. Later, if you turn east
early during the rescue, the Queen can use her original waypoint to get
around the raised edge. She checks for walls and solid ground on both legs.

**Assault on Theed:** Before joining the escort, head left from the opening
aisle. Step onto the rising platform and press E at the wall control.
Cross the three rising sections and step on the plate to uncover five
rockets. The hoist retracts as you leave the room so the guards can follow.

**Final Battle:** Go north from the opening corridor. Press E at the first
generator control, move past the pistons and use the second control within
six seconds. If the timer expires, press the first one again. The shutters
slide down to reveal a thermal detonator. You can also head straight to the
fight and leave the generator alone.

`nice -n 10 python3 -IB modding/tools/check_campaign_missions.py` exercises
the detours in a private pack. It checks a timeout and retry in Otoh Gunga,
replays saves after the cage escape and the rocket pickup, and checks the
guards' progress both with and without the hoist detour. Append any of
`RACE MAUL BIGCITY FINAL` to test just those encounters. The Coruscant check
also runs ahead of the Queen and replays the rescue. `check_city.py` checks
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
translated code, BIOS or memory image is linked. `bridge.h` replaces upstream
pointer and callback macros for the gameplay build.

## Custom missions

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

From WSL, with the disc image, built pack, Windows executable and FFmpeg:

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

The recorder plays from the entrance and keeps both endpoints. Add
`--original` for a fresh Base campaign route. The standalone
tours drive, fly, place defenders or aim the guns using the normal game rules.
The MP4 contains the game's 720p view at 30 frames per second and its
stereo mix, lowered by 2.5 dB before AAC encoding to leave headroom.
Allow 84 frames after a flagship explodes to capture the whole sequence.
Recording leaves your save alone.
For the same start as a connected run, add `--entry DIR/ESPA.sav` to an
ESPA recording, replacing `DIR` with the directory from `--entries`.
Choose a new output name each time, on a filesystem supporting hard links.
The check is `nice -n 10 python3 -IB modding/tools/check_record_route.py`.

## Level editor

Choose **Bonus Games → Map editor**, including from a paused game. The
Windows editor opens in its own window with 28 entries. **Base** has eleven
campaign levels. **Expanded** has the eleven campaign levels and the
[six custom deployments](#custom-missions), including all four army sizes.
You can also start it with `native/build/level.exe ESPA --editor --original`.

1. Select an object in the 3D view or find it in the list. Double-click a
   row to focus. Right-drag to orbit, middle-drag to pan and scroll to zoom.
   Click the view to fly with WASD and Q/E. F focuses and T looks down.
2. Drag an axis arrow or enter coordinates and choose **Apply**. Shift-click
   to place the selection on a surface. To work inside a building, set
   **Cut at Z** and press Enter. Use `[` and `]` in the view to step one
   block at a time. **Through walls** lets you pick obscured objects.
3. For actors, use **Links** for targets and routes, or **Script** for
   actions and conditions. To change terrain, copy an existing block,
   select a cell and paste. **Mission rules** edits the Expanded script.
   Ctrl+Z and Ctrl+Y undo and redo up to 32 edits in the open document.
4. **Save copy** (Ctrl+S) keeps each level under `modding/edited/base/` or
   `modding/edited/expanded/`. **Playtest** (F5) saves first and runs that
   copy in another window. Esc opens **End playtest**. The test cannot
   save over your campaign or take you into the next level.

**Buttons and movers.** Open **Switches** to find an existing button or
floor plate. Use **Go to block in 3D** or **Go to current mover in 3D** to
inspect either end. For an editable signal, choose **New target** and
**Change link**. Keep the original signals on a bubble if you want both
doors and its deck to stay in sequence.

**Keycards and quest items.** In Expanded, choose **Items**, select an
item and optionally a mission button, then choose **Place on floor** and
click the surface in the 3D view. Esc cancels. Undo removes both parts of
the edit. Move the item from the object list, or edit the declarations in
**Mission rules**. Choose **Lock only** if a script or another placement
already gives the item. Walk over a placed item to collect it once. If
you tried the button without the item, press it again after collection.
These locks keep the item so you can use it on another button.

In either edition, select an actor, open **Script** and search for
`Inventory` or an item name. A **Give**, **Take** or **Check** step changes
or tests ownership. A pickup or missing-key message changes only the text
shown in the game. Match the flag numbers when two items look alike.
Before rolling back to `c65065d`, back up `modding/edited/` and keep
copies with `item` or `lock` declarations for the newer build.

**Platforms and collapses.** Select a stationary Expanded mission piece
and open **Platforms**. Choose a button and set the travel along each
axis. It can move once or shuttle back and forth. For a breakaway floor,
choose whether it falls as the player approaches or steps onto it.
Set the delay in ticks (30 per second). Use **Mission rules** for existing
actions. `check_motion_play.py`, `check_vent_collapse.py`, `check_vent_camera.py`,
`check_bridge_collapse.py` and `check_ship_lifts.py` check movement,
collision and camera behaviour in the game.

**Mounted guns.** On a custom map, choose **Place mounted gun**, click
the floor and set **Facing** in Properties. Press F5, walk up to the gun
and press E to mount. Aim with WASD, fire with the left mouse button
and press E to leave. `check_tripod_play.py` checks the playtests.
Rebuild the pack if the matching `.TPD` and `.TRIPOD.VRM` files are
missing. They supply the original gun and its textures to edited maps.

**Branching dialogue.** In Mos Espa, select actor 0 and open **Dialogue**.
Find prompt #227 in script 33. Select each reply to see its recording and
the steps the game runs when you choose it. **Follow reply** opens a
matching prompt where the script identifies one. Conditions can still
change the outcome during play. Press **Alt+P** to hear the selected prompt
or reply. In the library, **Alt+L** plays the highlighted line. Press the
same shortcut again to stop. Previews use the EU disc image and leave your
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
saves in both editions. The latter needs the EU disc image for speech.
Set `TPM_DIALOG_TRACE=1` for prompt, reply and recording IDs during play.
`check_editor_pose.py` checks the original starting poses. Add `--sampler`
to check animation interpolation and bounds in the shared editor and
boarding preview code without opening a window.

### Offline mission editors

After building the pack, generate the eleven campaign editors and three custom
editors from the project root. Each HTML file works offline.

```
python3 -IB modding/tools/edit_mission.py modding/built --all
```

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
In `QUEEN.html`, try the balcony rule: press east and then north within
150 ticks (5 seconds). The second switch flashes while the clock runs.
Pressing east again restarts the clock, even after a timeout.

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
actions. In `QUEEN.html`, the balcony rule shows the open locker for 55 ticks.

**Keep an edit for the next build:** All eleven campaign maps and all three
custom maps have pack scripts. Save a separate export, then use the matching
map name in these commands. For example:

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

If you already have a standalone mission for GUNGA, QUEEN, ESPA, RACE, MAUL,
BIGCITY, ASSAULT, FINAL or BATTLE, the builder stops before overwriting it.
Move your file somewhere safe, rebuild, then open the new editor to
reapply your changes. Keep each
generated `.MIS.sha256` beside its `.MIS` so the builder can recognise
its own output. Use the same Python platform when rebuilding an override:
line endings count towards the saved fingerprint.

**Rolling back the Otoh Gunga puzzle and Theed hoist fix (`26734d6`):**
Back up your edits and the two current scripts if you need to replay their
saves. Before rebuilding on the earlier revision, move `modding/built/GUNGA.MIS`
and its `GUNGA.MIS.sha256` out of `built/` together. The previous builder
would leave that script active as a standalone edit. Rebuild the pack,
restore any pre-puzzle standalone GUNGA script you kept, then regenerate
the editors.

**Rolling back the trench, desert, tram and generator:** Back up your saves
and matching pack first. Move the `RACE`, `MAUL`, `BIGCITY` and `FINAL`
`.MIS` and `.MIS.sha256` files out of `modding/built/` in pairs. Rebuild
both the executable and pack from `f4324f6`. Restore any standalone scripts
you had before these additions, then regenerate the editors. Earlier builds
cannot read the new rock, dust or escort directives.

**Rolling back Gungan battle orders:** Keep your save, matching pack and
local edits. Move `BATTLE.MIS` and `BATTLE.MIS.sha256` out of `modding/built/`
together. Rebuild the executable and pack from `e30962d`, restore any
earlier standalone script, then regenerate the editors. The earlier game
cannot run catapult orders. In the new game a pre-orders save without a
script replays the original open battle. Restart to play the new mission.

Start the level from **Campaign Levels** or by name. GUNGA, ESPA, RACE, MAUL
and BIGCITY use the extracted level and artwork with the script.
`--original` and explicit paths to these extracted levels skip the script.
Saves made on these five maps before a script was added still load without
it. This also applies to packed levels with `overlay` on the first line,
including ASSAULT and FINAL. On these maps, a save made with a script needs the exact
same file to replay. Restore the copy you used when saving if the game
reports a change.

To refresh a single editor, use:

```
python3 -IB modding/tools/edit_mission.py modding/built/GUNGA.MIS --out modding/built/GUNGA.html
```

A level is scripted in Python (`modding/tools/mission.py`; `fronts.py` is the
example). It writes `modding/built/NAME.MIS`, which `mission.h` runs for any
level of that name, including a built campaign level:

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
  preserves the pickup records, the first-line `overlay` marker and the
  `cityEscort` directive specific to BIGCITY.
- `pit(box, z)` gives a lower room its own fall threshold. `checkpoint3`
  sets a return point there. Use `Mission(..., floor=None)` to keep campaign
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

**Save before adding droids.** Once you add a test droid, saving stays
disabled even if you clear the droids. Restart the level or load a game
to save again. Finishing the test level leaves your saved game unchanged.

1. Pause with **Esc** or **Start** and choose **Performance Test**.
2. Use Left/Right on the keyboard or D-pad to change **Batch size** and
   **Place**. Clicking either row also cycles the setting. Choose **Ahead
   of me** for a local fight or **Across level** to spread the squads out.
3. Select battle droids, droidekas, Vultures or mixed squads with **Enter**,
   **A** or a click. Check how many fit. You can add up to 4,096 test droids.
4. Choose **Resume** to play. Reopen **Performance Test** to see the live
   droid and squad counts and the frame rate. **Clear test droids** removes
   the added units.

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

During Gungan battle turns, the Windows build checks four target positions
at a time with SSE2. Each actor publishes its position after moving. Changes
to team membership, arrivals and removals invalidate the list. The game
checks health and eligibility at the instant of the search and keeps the
newest actor on a tie. Teams outside the optimised range (32–2,048 targets)
use the ordinary search. `nice -n 10 python3 -IB modding/tools/check_targets.py`
compares both search paths with the original list traversal, including
changes during a turn and coordinates at the limits of the map.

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
