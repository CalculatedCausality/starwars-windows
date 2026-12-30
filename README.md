# Star Wars: The Phantom Menace for Windows

Play all eleven missions of the European PlayStation game natively on Windows.
Follow the original story, investigate a missing shipment or defend the
generator on Naboo. You need your own **SLES-02034** disc. No emulator or BIOS is required.

![Sparks fly as Obi-Wan and Darth Maul duel at the end of a walkway in The Final Battle](docs/images/duel.jpg)

[Build and play](#build-and-play) · [Controls](#campaign-controls) · [Bonus Games](#bonus-games) · [Tower defence](#defend-the-generator) · [Editors](#editors) · [Saves](#saves-and-backups)

## Build and play

<details>
<summary><strong>First time here?</strong> Build the Windows game from your disc</summary>

Clone the repository to a Windows drive. Keep LF line endings for the shell
scripts and C sources. Open the repository root in WSL with Windows executable
support enabled.

1. In WSL, install Python 3.10 or newer with Pillow, Clang 14 and LLVM 14. On Ubuntu:
   `sudo apt install python3 python3-pil clang-14 llvm-14`
2. Unpack the **Windows LLVM-MinGW** distribution into `toolchain/` so
   `toolchain/bin/i686-w64-mingw32-clang.exe` exists.
3. Create `disc/` and put these two unmodified files from your European disc there:
   - `SLES_020.34`, the program from the root of the disc.
   - `Star Wars - Episode I - The Phantom Menace (Europe).bin`, the raw disc image
     with 2,352 bytes per sector. Keep this filename for music, speech and effects.
4. From the repository root in WSL, extract the assets, build the Expanded pack
   and compile the Windows executable:

```bash
mkdir -p modding/extracted
image='disc/Star Wars - Episode I - The Phantom Menace (Europe).bin'
python3 -IB modding/tools/extract.py "$image" disc/SLES_020.34 modding/extracted
python3 -IB modding/tools/build_pack.py
PATH="/usr/lib/llvm-14/bin:$PATH" bash native/build.sh
```

Keep the executable in place. Both editions use the level files (`.LVL`, `.VRJ`,
`.VRM`) and menu artwork (`FRONT.VRM`, `ETITLE.VRM`, `TPAGE1.BTP`) in
`modding/extracted/`. Expanded also reads `modding/built/`.

</details>

<details>
<summary>Optional: prepare the movies or export the dialogue</summary>

The movies need about 4 GB and FFmpeg with `psxstr` support in WSL.
Run either command from the repository root:

```bash
python3 -IB modding/tools/movies.py "disc/Star Wars - Episode I - The Phantom Menace (Europe).bin" modding/movies --native
python3 -IB modding/tools/dialogue.py modding/extracted modding/dialogue.tsv
```

</details>

Once built, double-click one of these files in Windows:

- **Base** · `Play Base.cmd` loads the disc levels with extra spider droids
  on the ship and in the Gardens of Theed.
- **Expanded** · `native/build/level.exe` adds squad tactics, a scatter
  blaster and optional routes through the campaign.

Choose **New Game** to start aboard the Trade Federation ship. On the title
and pause menus, **Campaign Levels** lists the eleven story missions in order.
**Bonus Games** has the extra battles, race and editors. Click a choice or
use the arrow keys and Enter. **Esc** takes you back one menu.

### Optional routes in Expanded

| Trade Federation ship | Coruscant |
| --- | --- |
| ![A glowing hand marks the scanner between two cargo crates](docs/images/fedship.jpg) | ![The tram approaches a station above Coruscant’s traffic lanes](docs/images/coruscant.jpg) |
| Press **E** at the scanner between the crates. | Ride the tram west for flash grenades. |

**Follow the freight trail.** At the bend in the steam duct, use the lit
hand to extend the bridge. Cross it, correct the manifest at the scanner
and drop through the grate to rejoin the escape route.

After the lower lift, head north along the eastern catwalk to the berth
recorder. Send the firing order to Theed. If you corrected the manifest,
the infirmary shuttle gets clearance and you can pick up extra rockets
on the way back.

When the transmitter slides down, press **E** at the second hand to take the
hangar guns. **Esc → Return to ship** puts you back at the recorder.
You can [skip either detour](native/README.md#expanded-freight-and-flight-control).

### Campaign controls

| Action | Keyboard and mouse |
| --- | --- |
| Move and turn | **W/S** to move, **A/D** to turn |
| Run or jump | Hold **Shift** to run, **Space** to jump |
| Attack | Left click or **Ctrl** |
| Block with the saber | Hold right click or **B** |
| Force Push | **Q** |
| Change weapons | **X** or **Z** to cycle, **8** for the Expanded scatter blaster |
| Talk or use a switch | **E**. Release it, choose a reply with **↑/↓**, then press **E** or **Enter**. |
| Check items and records | **I** for [Inventory](native/README.md#keycards-and-quest-items), **J** for the Expanded ship log |
| Pause, save or go back | **Esc** |

## Bonus Games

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

<details>
<summary>Host or join a space battle on a private LAN</summary>

Up to eight people, including the host, can play
on the same private IPv4 subnet with matching builds. Choose **Host on LAN**
and share the displayed address. Other pilots choose **Join on LAN**, enter
the address and select **Connect**. The host selects **Launch**. Computer pilots
fill empty seats. The battle continues while menus are open. Use a trusted
network: TCP port `37642` has no password check.

</details>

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
<td><img src="docs/images/hangar-guns.jpg" alt="The left gun fires two blue bolts at a droid in the hangar doorway"></td>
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

### Gungan battle and Clone Wars missions

![Gungans advance under fire towards the droid carrier](docs/images/gungan-battle.jpg)

**Gungan battle:** Use the gold plates to direct catapult fire at two tanks,
then mark the carrier from between the rocks. The four army sizes range from
271 to 2,048 placements, including reserves inside the carrier.

| Geonosis: foundry gate | Geonosis: arena |
| --- | --- |
| ![Two shielded destroyer droids flank Obi-Wan at the foundry gate](docs/images/foundry.jpg) | ![Obi-Wan closes in on the AT-AT’s feet in the arena](docs/images/walker.jpg) |

In **Geonosis**, fight through the ambush, dodge the crushers and take the lift
from the holding pens to the AT-AT. The other [Clone Wars missions](native/README.md#custom-missions)
are **Canyon assault**, where you must open both gates, and **Relay defence**,
where you hold out for three waves.

### How NPCs and battles work

The game runs actor scripts at 30 ticks per second. Scripts control dialogue,
escorts and weapon fire. Expanded riflemen share last sightings, but only a
fresh sighting updates the report. A droid can finish a burst as you move
out of sight range if the shot still has a clear path and enough range.

The [simulation benchmarks](native/README.md#simulation-and-frame-timing)
measure game logic separately from visible frame rate. Maximum deployment
can drop below 30 frames per second. The Windows camera, lighting, effects
and sound mix approximate the PlayStation presentation.

## Editors

![The 3D map editor with the player start selected aboard the Trade Federation ship](docs/images/editor.jpg)

**Bonus Games → Map editor:** Select **Player start**, drag an axis and press
**F5** to save and playtest a copy. Playtests leave your campaign save alone.
You can also change dialogue and link switches to platforms. On custom maps
you can place mounted guns.
Open **Model viewer** from **Bonus Games** to inspect units and animations.

For the [offline mission editors](native/README.md#offline-mission-editors),
run `python3 -IB modding/tools/edit_mission.py modding/built --all` after
building the pack. Open `modding/built/GEONOSIS.html` to try one.

## Saves and backups

**Both editions share one save slot.** Choose **Esc → Save Game**. Loading
restores the edition and replays your inputs from the start of the level.
Longer sessions take longer to restore.

- Copy `game.sav` and `game.sav.rating` together from `%LOCALAPPDATA%\PhantomMenaceNative\`.
  Keep the matching game version, levels and mission scripts for replay.
- Back up `modding/edited/`, `modding/mission-overrides/` and any separate
  mission exports. Keep `saves/` if you have memory cards from an older build.
- Keep your disc files private. You can regenerate the extracted assets,
  unmodified pack, movies and executable from the same disc and source revision.

## Source and credits

The [Windows port](native/README.md) uses recovered C from esp-cpp’s
**tpm-decomp** (US Rev 1, [pinned revision](native/README.md#native-windows-gameplay-port))
under the [MIT licence](native/LICENSE). The European disc supplies the game
data. Disc files are excluded from this repository.

The screenshots show the installed Windows game and its 3D editor.
The arena screenshot shows the updated walker in the next Windows build.
You can [record gameplay with sound](native/README.md#record-gameplay-with-sound)
from the [included routes](native/routes).
