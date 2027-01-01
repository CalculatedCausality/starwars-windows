# Star Wars: Episode I · The Phantom Menace

**[Play in your browser](https://calculatedcausality.github.io/starwars-windows/)** · [Build for Windows](#windows)

Play all eleven missions of the European game in your browser or on Windows.
Start aboard the Trade Federation ship, race through Mos Espa or join the
Gungans on the plains of Naboo.

Open **[Bonus Games → Lost missions](#lost-missions)** from the title
menu to ride a STAP through the swamp or drive an AAT through Theed.

![Sparks fly as Obi-Wan and Darth Maul duel at the end of a walkway in The Final Battle](docs/images/duel.jpg)

[Controls](#campaign-controls) · [Bonus Games](#bonus-games) · [Tower defence](#defend-the-generator) · [Performance Test](#performance-test) · [Editors](#editors) · [Saves](#saves-and-backups) · [Build](#build-and-play)

## Play in a browser

[Open the game](https://calculatedcausality.github.io/starwars-windows/)
and choose **New Game** to start the campaign or **Bonus Games** to pick
a standalone mission. Levels, speech, music and movies load as you play.
You can start without a disc or an install.

Windows and the browser share one campaign, **Base**. It uses the eleven
missions and original dialogue from the European disc. Watch for two extra
[spider droids](native/README.md#base-campaign-spider-droids), one on the
ship and one in the Gardens of Theed. Old bookmarks ending in `?base` or
`?expanded` open the same game without an edition selector.

At Mos Espa Arena, talk to the porter, Jira and Kreg. Watch for the
Millennium Falcon over Coruscant and listen for Obi-Wan’s last words
in The Final Battle. We reconstructed the placement of these restored
scenes and the quest reward. If you saved in one of these missions
before the change, **Load Game** offers to restart it with the health,
ammunition and items recorded when you entered. Your save stays in place
until you choose to replace it.

On the title screen, **Campaign Levels** lists the story missions
in order. **Bonus Games** opens the battles, Podrace, Theed river run,
Lost missions and the map editor. To switch missions during a ground game,
pause and choose **Main Menu** to return to the title screen.
Choose **Movies** on the title screen to replay a scene.

Use a browser with WebAssembly and hardware acceleration enabled. The game
tries WebGPU, then WebGL 2 or WebGL 1. If a movie starts silently, choose
**Tap for sound**. If the page still asks for WebGPU, reload to get the
current version.

### Phone controls

In portrait, tap a menu choice below the picture. Turn your phone sideways
for a larger view. Drag the left stick to move and turn. Push it all the way
forward to run. Keep moving while you tap **Attack** or hold **Block**.

Tap **Use** at a switch or to talk. Choose a response with the arrows and
tap **Reply**. The buttons change when you board a fighter, race a pod or
take a gun. In the gun view, drag to aim and hold **Fire**.

### Campaign controls

| Action | Keyboard and mouse | XInput controller |
| --- | --- | --- |
| Move and turn | **W/S** to move, **A/D** to turn | Left stick or D-pad |
| Run | Hold **Shift** | Push the left stick fully forward or hold **RB** |
| Sidestep | **Alt + A/D** | Right stick left/right or hold **LB** while turning |
| Jump | **Space** | **A** |
| Attack | Left click or **Ctrl** | **X** |
| Block with the lightsaber | Hold the right mouse button or **B** | Hold the left stick button |
| Force Push | **Q** | **Y** |
| Previous / next weapon | **Z/X** | Left / right trigger |
| Talk or use a switch | **E** | **B** |
| Choose a reply | Click or use **↑/↓**, then **E** or **Enter** | D-pad, then **B** or **A** |
| [Inventory](native/README.md#keycards-and-quest-items) | **I** | **Start**, select **Inventory**, then **A** |
| Pause | **Esc** | **Start** |

**Lightsaber:** Tap to chain strikes or hold for a sustained attack. Face
the attacker to block a blow. Raise your guard just before a bolt arrives to send it
back. Release Block and click to counterattack. During a conversation,
release the button you used to start talking before answering. Wait until
you regain control before attacking.

Change combat settings in the menu. Use the arrows and **Enter** or click
a choice. Press **Esc** to go back. On a controller, move with the D-pad,
select with **A** and go back with **B**.
[Windows focus and free flight](native/README.md#campaign-controls)

## Bonus Games

### Lost missions

Choose **Bonus Games → Lost missions** on Windows or
[in your browser](https://calculatedcausality.github.io/starwars-windows/).
You can play any of the three reconstructed missions as Obi-Wan. To play
them in order, start with **Swamp STAP** and choose the next mission after
each win. Finish each mission in one sitting. Your campaign save stays
where you left it.

Swamp STAP and Across the river use the [campaign controls](#campaign-controls)
on foot. Both maps have fixed encounters and stay out of the map editor.
On a controller, the left and right triggers now select the previous and
next weapon on foot. In the earlier versions they blocked and attacked.
Use the left stick button to block and **X** to attack. The right trigger
still fires the STAP's blasters.

| Action | Keyboard and mouse | Phone | XInput controller |
| --- | --- | --- | --- |
| Move or steer | **WASD** | Left stick | Left stick or D-pad |
| Board, get off or speak | **E** | **Use** or **Exit** | **B** |
| Swing the lightsaber or fire | Left click or **Ctrl** | **Attack** or **Fire** | **X** |
| Deflect blaster bolts | Hold right mouse button or **B** | Hold **Block** | Hold left stick button |
| Jump, boost the STAP or fire the AAT cannon | **Space** | **Jump**, **Boost** or **Cannon** | **A** |
| Pause | **Esc** | **Pause** | **Start** |

[Windows launch options](native/README.md#lost-missions)

#### Swamp STAP

Board the empty speeder. Fire the twin blasters at the scouts or hold
forward and the boost button to pass them. Steer between the trees to the far bank.
Release the stick to slow down. Get off near the middle of the far bank
and walk over to Qui-Gon and Jar Jar.

![Obi-Wan fires the STAP’s twin blasters at a scout between the swamp trees](docs/images/swamp-stap.jpg)

#### Across the river

Walk up to the two Naboo soldiers, then head left to find their captain.
If you met him first, return to him after speaking to the soldiers.
Pick up the proton missile launcher beside him. It aims at the tank across
the river, so step clear of the pillars before you fire. If you run out
of missiles, return to the captain for more.

![Obi-Wan fires a proton missile between the pillars at the tank across the river](docs/images/across-the-river.jpg)

#### Obi-Wan's AAT

Climb into the tank. Left-click or tap **Fire** to use the side guns against
the battle droids. The health bar shows the tank's armour. The main cannon
tracks tanks and barricades ahead. Each barricade takes two hits.
Break through both and drive under the palace arch.

![Obi-Wan’s AAT faces battle droids and an enemy tank on the road to the first barricade in Theed](docs/images/obi-wans-aat.jpg)

<details>
<summary>What survived on the original disc?</summary>

The European PlayStation disc contains the STAP and AAT models and textures.
It also has two unused recordings explaining how to board a STAP. **Swamp
STAP** plays the one that mentions the action key.

The 18 original voice recordings in **Across the river** include different
replies depending on whether you meet the captain or the soldiers first.
The routes, encounters and vehicle controls were built for this version.

</details>

### Theed river run

Choose **Bonus Games → [Theed river run](native/README.md#theed-river-run)**.
Tanks fire as you approach each bridge. Run towards the palace with **WASD**
or the **arrow keys**. Tap **Space** to jump as the paving breaks apart.
On a phone, keep the stick pushed forward and tap **Jump**.

### Podrace and space battle

Choose **Podrace** to go straight to the starting grid. The story mission
is under **Campaign Levels → Mos Espa Arena**. For a dogfight, choose **Space battle** and change
the third row from **Flagship assault** to **Dogfight**.

<table>
<tr><th width="50%">Podrace</th><th width="50%">Space battle</th></tr>
<tr>
<td><img src="docs/images/podrace.jpg" alt="Two pods racing side by side through the canyon"></td>
<td><img src="docs/images/space-dogfight.jpg" alt="Naboo fighters with shields up over the planet"></td>
</tr>
<tr>
<td>Race six rivals over three laps. Steer with <strong>A/D</strong> and hold <strong>W</strong> to speed up.</td>
<td>Steer with the mouse. Left-click to fire. Hold the right button to lock on and fire a missile.</td>
</tr>
</table>

### Board a flagship

In **Flagship assault**, press **W** to launch and fly towards the gold
hangar marker. Your side can win by exhausting the enemy’s reinforcements
or destroying the flagship.

| Approach the hangar | Sabotage the reactor |
| --- | --- |
| ![A Naboo fighter under fire with the Land prompt over the enemy hangar](docs/images/approach.jpg) | ![A pilot runs from the reactor as the charge counts down](docs/images/reactor.jpg) |
| Tap **E** to land, then again to get out. | Follow the red line. Press **E** beside the reactor and get clear. |

Destroy [all three systems](native/README.md#board-a-flagship) and you have
20 seconds to escape. Find your gold pad, press **E** to board and **W** to launch.

Choose either side. Computer pilots fly the other 23 fighters. **Esc** pauses the battle.

### Defend the generator

![View from the left gun across the illuminated walkways and energy columns](docs/images/generator.jpg)

Choose **Bonus Games → Tower defence → Generator catwalks** to fight in
the generator chamber from The Final Battle. The 21 × 15 layout uses the
original walkways, upper galleries and animated columns. Press **R** between
waves to swap the bridges. Watch the gold arrows to see which way the
droids will go. **Lower hangar** has a smaller 13 × 9 deck with two doors.

<table>
<tr><th width="50%">Generator catwalks</th><th width="50%">Hangar guns</th></tr>
<tr>
<td><img src="docs/images/catwalks.jpg" alt="Qui-Gon intercepts Darth Maul on the centre walkway in wave five"></td>
<td><img src="docs/images/hangar-guns.jpg" alt="Two battle droids enter the hangar as seen from the left gun"></td>
</tr>
<tr>
<td>Left-click to build or upgrade. Keep a path open from both doors. <strong>Space</strong> starts the wave.</td>
<td>Press <strong>E</strong> to mount a gun. Aim with the mouse, left-click to fire and press <strong>Tab</strong> to swap guns.</td>
</tr>
</table>

You start with **180 credits**. Press **1** for barricades, **2** for
automatic blasters or **3** for ion cannons. Press **4**, **5**, **6** or
**7** to recruit Obi-Wan, Qui-Gon, Amidala or Panaka. Darth Maul arrives
every fifth wave. He can deflect blaster fire, so put a Jedi in his path.

<details>
<summary>How to hold the left bridge through wave six</summary>

![Both routes converge at the left bridge. The generator is at 100% before wave seven.](docs/images/left-bridge.jpg)

1. Leave the left bridge raised. Put a barricade halfway down each of
   the two outer ramps. Both columns now have to cross the same bridge.
2. At the bottom of the bridge, put a blaster one square to the left of
   the exit. Place Panaka one square down and right of the exit. These
   four purchases cost **155 credits**. Press **Space**.
3. Before wave two, put Obi-Wan just left of the bridge entrance. Save
   your credits in wave three. Before wave four, put Qui-Gon opposite
   Obi-Wan, leaving the square between them open.
4. Put Amidala two squares above Obi-Wan for wave five. For wave six,
   place an ion cannon directly below the bridge exit, next to Panaka.

Right-click a post between waves for a full refund. During a wave, press
**E** to take a gun or return to the deck. [All defence controls](native/README.md#tower-defence)

</details>

For endless waves at the guns, choose **Bonus Games → Hangar guns**.
Hold right click to zoom. The next wave starts automatically while the
generator is still standing.

### Ground battles

![Gungans advance under fire towards the droid carrier](docs/images/gungan-battle.jpg)

**Gungan battle:** Use the gold plates to direct catapult fire at two tanks,
then mark the carrier from between the rocks. The four army sizes range from
271 to 2,048 placements, including reserves inside the carrier.

**Fly the Theed fighter.** Press **E** beside the yellow fighter at Obi-Wan’s
starting position, then **W** to take off. Steer with the mouse or arrow
keys. Hold **W** to speed up, **S** to brake or **Space** to boost. Left-click
to fire. Press **E** to land on clear ground and **E** again to climb out.
On a phone, tap **Use**, then **Take off**. Drag the stick to steer.

**Canyon assault:** Fight alongside six droid escorts. Use the north
switch to lower the gate, find the south switch and cross the lit exit pad.
Continue to **Relay defence** or start it from **Bonus Games**. Hold the
uplink for three waves. Each cleared wave lights another signal bar.

## Performance Test

**Save first.** Adding test droids disables saving for the rest of that
run, even if you clear the droids. Finishing the level leaves your save
unchanged. Restart the level or load a save to record progress again.

1. Pause a ground mission with **Esc** or **Start** and choose **Performance Test**.
2. Tap or click **Batch size** (8 to 4,096) or **Place** to cycle the setting.
   You can also press Left/Right on the keyboard or D-pad. Choose **Ahead
   of me** for a fight nearby or **Across level** for a wider battle.
3. Add battle droids, droidekas, Vultures or **mixed squads** with a tap,
   click, **Enter** or **A**. The menu reports how many fit.
   Choose **Resume** to fight them.
4. Reopen the test to check the frame rate and surviving droids and squads.
   **Clear test droids** removes the extra units.

In **Gungan battle**, the Gungans target droids you add. For the largest
formation, start **Standard (271)**, choose **Across level**, set **Batch size**
to **4096** and choose **Add mixed squads**. Existing troops and patrol
routes can limit how many fit.

In story missions, test droids can shoot ordinary characters.
Key mission characters are protected
from their fire.

The [simulation benchmarks](native/README.md#simulation-and-frame-timing)
measure game logic separately from visible frame rate. Maximum deployment
can drop below 30 frames per second. The Windows camera, lighting, effects
and sound mix approximate the PlayStation presentation.

## Editors

![Canyon assault in the browser’s 3D map editor with Cut at Z enabled and the north gate’s movement and timing fields open](docs/images/editor.jpg)

Choose **Bonus Games → Map editor**, pick a Base mission or bonus map and
select **Open**. On a phone, tap **Properties** for the object list.
Try moving **Player start** by changing a coordinate and choosing **Apply**.

- Under **Mission events**, edit a delay or change the bounds of a trigger.
- Under **Terrain blocks**, search by block number, Z height, `Empty` or `Shared`.
- In 3D, use **Cut at Z** to see below a roof. With the map focused, press
  `[` or `]` to adjust the height, **F** to centre the selection or **T** for overhead.

**F1** opens Help. **F5** saves a copy and starts a playtest in the browser
or the [Windows editor](native/README.md#level-editor). On a phone, tap
**Playtest**. Use **Esc → End playtest** to return. Your campaign save stays intact.

You can also listen to dialogue, change replies, link switches to platforms
and place mounted guns on custom maps.

To use the [offline mission editors](native/README.md#offline-mission-editors),
run `python3 -IB modding/tools/edit_mission.py modding/built --all` from
the repository root. For a portable Windows copy, replace `modding/built`
with the path to that copy's `modding/built` folder. Open `CANYON.html`
in that folder to try one.

## Saves and backups

Choose **Pause → Save Game**. Each platform has one save slot. Loading
replays your inputs from the start of the level. Longer sessions take longer
to restore.

**Old Expanded saves can’t be played in this build.** Your private files and
edited copies stay in place. Back up any save you want to keep before saving
over it.

- **Browser:** The campaign and edited maps stay in this browser's site
  data (IndexedDB). Use the same browser profile and site to resume.
  Clearing site data can erase both. Saves do not sync to another device.
- **Windows:** Copy `game.sav` and `game.sav.rating` together. A
  [portable Windows copy](#windows) keeps them in its own `saves/` folder.
  A disc installation uses `%LOCALAPPDATA%\PhantomMenaceNative\`.
  Keep the matching game version, levels and mission scripts for replay.
  Back up `modding/edited/`, `modding/mission-overrides/` and any separate
  mission exports. Keep `saves/` if you have memory cards from an older build.
- Keep your disc files private. You can regenerate the extracted assets,
  unmodified pack, movies and executable from the same disc and source revision.

## Build and play

The browser and Windows builds share the C gameplay in [`native/`](native/).
Emscripten compiles it to WebAssembly. The [browser code](web/) handles
drawing, audio, input, file access, saves and the editor interface.
Neither build requires an emulator or BIOS.

### Build tools

Both players build without game data. Install Clang 14 and LLVM 14 for
the shared C code. The packaging and conversion tools use Python 3.10
or newer. On Ubuntu:

```bash
sudo apt install python3 clang-14 llvm-14
```

Run the commands from the repository root on Linux or in WSL, with LF
line endings. For Windows, keep the checkout on a Windows drive and
enable Windows executable support in WSL. The optional image comparison
tests also use Pillow (`python3-pil` on Ubuntu).

### Prepare the game files

- **Current `private.tpm` export:** Go straight to [WebAssembly](#webassembly)
  or [Windows](#windows).
- **Windows folder with the five converted files:** [Export its game data](#reuse-a-windows-game-folder)
  to reuse it on either platform.
- **Older export containing `EU.DAT`:** Keep it with its matching player
  and make a fresh export for this version. Your saves stay in place.

For a first conversion from the European **SLES-02034** disc, put these
two files in `disc/`:

- `SLES_020.34` from the disc root.
- `Star Wars - Episode I - The Phantom Menace (Europe).bin`, the raw image
  with 2,352 bytes per sector. Keep this exact name for conversion and leave
  only this one `.bin` in the directory.

```bash
mkdir -p modding/extracted
python3 -IB modding/tools/extract.py \
  disc/*.bin disc/SLES_020.34 \
  modding/extracted
```

### WebAssembly

Install and activate [Emscripten](https://emscripten.org/docs/getting_started/downloads.html)
3.1.74 so that `emcc` is on your path. With the [shared build tools](#build-tools)
installed, build the player:

```bash
bash web/build.sh
```

**With a private data file:** Run the following command, open
`phantom.html` in your browser and choose `private.tpm`.

```bash
python3 -IB web/portable.py program ../phantom.html
```

**With the extracted disc files:** Convert the data and start the local server:

```bash
python3 -IB web/records.py
python3 -IB web/serve.py
```

Open `http://127.0.0.1:8234/`. When you're done, press **Ctrl+C** in the
terminal to stop the server. The converter builds the bonus maps separately
in `native/build/web/pack/` so your Windows edits stay private. Run it again
after changing the pack sources.

The browser and Windows players share [five resource files](native/README.md#game-files-and-saves)
and five bonus mission scripts. During play they read those
files directly. Keep the original disc files for rebuilding and modding.

<details>
<summary>Prepare the twelve movies or export dialogue</summary>

Allow about 4 GB for the native movies. Use FFmpeg with `psxstr` support.
The Pages conversion also needs `ffprobe`, `libx264` and AAC.

```bash
python3 -IB modding/tools/movies.py \
  disc/*.bin modding/movies --native
python3 -IB web/movies.py
```

Windows and the local server use the native movies. The second command
converts them to MP4 for Pages. To export the dialogue separately:

```bash
python3 -IB modding/tools/dialogue.py \
  modding/extracted \
  modding/dialogue.tsv
```

</details>

### Reuse a Windows game folder

To play offline in a browser or move your game data to another Windows PC,
close the game and run this from the repository root:

```bash
python3 -IB web/portable.py data ../private.tpm --from-windows .
```

Replace `.` with the path to your game folder if it's elsewhere. Choose
the folder containing `native/` and `modding/`. The exporter reads the
[five resource files](native/README.md#game-files-and-saves) from
`native/build/assets/` when it contains `game.tpr`. Otherwise it uses
`refs/`, just like the Windows player. It also includes your current
`BATTLE.MIS`, `CANYON.MIS`, `RELAY.MIS`, `CHANNEL.MIS` and `RIVERBANK.MIS`
from `modding/built/`. Keep the export private
because those scripts can include your edits. Add `--movies` to include
the native movies you have in that folder.

Save the file outside the repository and the Windows game folder. Keep a separate
[backup of saves and editor files](#saves-and-backups).
Use the private data file with the [browser player](#webassembly) or
[Windows player](#windows).

<details>
<summary>Export a static site or a private offline player from the browser build</summary>

After building the WebAssembly player and running `web/records.py`, choose
a fresh output directory outside the repository. For a static site with
the converted MP4 movies, run:

```bash
python3 -IB web/pages.py \
  ../phantom-site --movies
```

Serve the contents of `../phantom-site/` together over HTTPS or on localhost.
The site contains the versioned program, a manifest and the required game
assets. It excludes the raw image, console executable, saves and editor
overrides. Omit `--movies` to build without the clips.

For offline play, export the freshly converted data:

```bash
python3 -IB web/portable.py data ../private.tpm
```

Use the [WebAssembly instructions](#webassembly) to create `phantom.html`.
Keep the data file private.
To include prepared native movies, add `--movies` to the `data` command.
Choose new filenames for each export.

</details>

### Windows

Install the [shared build tools](#build-tools) in WSL. Unpack
[LLVM-MinGW for Windows](https://github.com/mstorsjo/llvm-mingw/releases)
into `toolchain/` so `toolchain/bin/i686-w64-mingw32-clang.exe` exists.
Build the player in WSL:

```bash
PATH="/usr/lib/llvm-14/bin:$PATH" \
  bash native/build.sh
```

**With a private data file:** Use the same `.tpm` you exported for the
offline browser player. Choose a new folder outside the repository on a
Windows drive. Only use a file you made from trusted game data.

```bash
python3 -IB web/portable.py windows ../private.tpm ../phantom-windows
```

Open `phantom-windows/native/build/level.exe`. Keep the folder together.
It includes any movies in your export and has its own save slot and editor
copies. The player runs without the disc image or `SLES_020.34`. The
command checks the file list, all five resource files and the player receipt.
It refuses an existing destination.

**Upgrading a Windows installation:** The two new levels need an updated
`world.tpr` and the `CHANNEL.MIS` and `RIVERBANK.MIS` scripts. Back up your
edited maps and scripts first. With the [original disc files](#prepare-the-game-files)
and extracted levels in place, run both commands below.

**First build from the disc:** After [extracting the disc](#prepare-the-game-files),
close the game and run:

```bash
python3 -IB modding/tools/build_pack.py
python3 -IB web/records.py --windows
```

Double-click `native/build/level.exe` in the repository to play. Keep
`native/build/assets/` and your `modding/built/*.MIS` files in place.

## Source and credits

The [shared C gameplay library](native/README.md#shared-c-library) adapts
esp-cpp’s **tpm-decomp** (US Rev 1,
[pinned revision](native/README.md#native-windows-gameplay-port)) under the
[MIT licence](native/LICENSE). Both players build directly from the shared
modules. The European disc supplies the game data. The source branch
excludes the disc files.

Swamp STAP, Across the river and the map editor show the browser build.
The other gameplay screenshots show the Windows player.
You can [record gameplay with sound](native/README.md#record-gameplay-with-sound)
from the [included routes](native/routes).
