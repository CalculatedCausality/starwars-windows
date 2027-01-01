"""From repository root: nice -n 10 python3 -IB modding/tools/check_tripod_play.py

Use --fixtures-only to check the editor copies without starting Windows.
"""
import argparse
from dataclasses import dataclass
from pathlib import Path
import shutil
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_editor_play import BUILT, DISC, EDITED, checksum
from check_population import EXE, benchmark_env, sha256, snapshot
from level import Level
from native_fixture import ASSETS, rebuild_world, world_data
from tripod import MAPS, append_tripod, build_tripod

ROUTE = Path('native/tripod.txt')
STEPS = [(30, ''), (1, 'O'), (59, ''), (10, 'L'), (10, 'W'), (10, ''),
         (1, 'A'), (29, ''), (1, 'O'), (9, ''), (30, 'S')]


@dataclass(frozen=True)
class Case:
    name: str
    edition: str
    actor: int
    position: tuple
    facing: int
    fire: str
    shift: int = 0


def prepare(root):
    for directory in (DISC, BUILT, ROUTE.parent):
        (root / directory).mkdir(parents=True, exist_ok=True)
    for ext in ('LVL', 'VRJ', 'VRM'):
        path = DISC / f'ASSAULT.{ext}'
        shutil.copyfile(path, root / path)
    for name in MAPS:
        for ext in ('LVL', 'VRJ', 'VRM', 'MIS'):
            path = BUILT / f'{name}.{ext}'
            if not (root / path).exists():  # snapshot already copied BATTLE assets
                shutil.copyfile(path, root / path)
    build_tripod(root / DISC, root / BUILT)


def stage_tripod_world(root):
    # The editor reads both supplements from world.tpr. Keep both drill
    # model banks available when replacing the stock archive in this fixture.
    for ext in ('LVL', 'VRM'):
        path = DISC / f'FEDSHIP.{ext}'
        shutil.copyfile(path, root / path)
    rebuild_world(root)

    # Check the deterministic archive against the complete playtest inputs.
    # Missions and writable edits stay loose.
    required = [DISC / name for name in ('FRONT.VRM', 'ETITLE.VRM', 'TPAGE1.BTP',
                                         'FEDSHIP.LVL', 'FEDSHIP.VRM',
                                         'ASSAULT.LVL', 'ASSAULT.VRJ', 'ASSAULT.VRM')]
    required.extend(BUILT / f'{name}.{ext}' for name in MAPS
                    for ext in ('LVL', 'VRJ', 'VRM', 'TPD', 'TRIPOD.VRM'))
    with TemporaryDirectory(dir=root) as tmp:
        expected = Path(tmp) / 'world.tpr'
        world_data.convert({p.as_posix(): root / p for p in required}, expected)
        if sha256(root / ASSETS / 'world.tpr') != sha256(expected):
            raise ValueError('Staged world.tpr differs from the prepared tripod resources')


def custom_level(root, name, original):
    # Match edAddTripod: append the model and idle script, then the complete
    # EU donor record and a new spawn table. Keep the map's existing start.
    donor = (root / DISC / 'ASSAULT.LVL').read_bytes()
    if len(donor) != 884116 or checksum(donor) != '267710e2' or Level(donor).record(120) != 358348:
        raise ValueError('Expected EU ASSAULT actor 120')
    vrm, patch, augmented = ((root / BUILT / f'{name}.{ext}').read_bytes()
                             for ext in ('VRM', 'TPD', 'TRIPOD.VRM'))
    level = Level(append_tripod(original, vrm, patch, augmented))
    x, y, z = struct.unpack_from('<3h', original, 0x2c)
    facing, = struct.unpack_from('<h', original, 0x36)
    if facing != 3072 or z != -24576:
        raise ValueError(f'{name}: check the approach and floor')
    position = (x + 112, y, z)
    model = level.u32(6) - 1
    script = level.u32(8) - 1
    actor = len(level.table)
    record = bytearray(donor[358348:358348+108])
    struct.pack_into('<h', record, 18, facing)
    record[64:66] = bytes((script, model))
    for offset in (68, 100):
        struct.pack_into('<3h', record, offset, *position)
    level.table.append(len(level.g))
    level.g.extend(record)
    edited = Level(level.finish())
    gun = edited.actors[actor]
    if (edited.actors[:-1] != level.actors or gun['name'] != 'tripod'
            or gun['script'] != script or gun['model'] != model
            or not edited.g[gun['at'] + 24] & 4 or gun['pos'] != position
            or edited.waypoints(actor) != [position]):
        raise ValueError(f'{name}: bad imported actor {gun}')
    return edited.g, Case(name, 'Bonus', actor, position, facing, 'm')


def assault_level(original, shift):
    level = Level(original)
    gun = level.actors[120]
    q = gun['at']
    if (gun['name'] != 'tripod' or not level.g[q + 0x18] & 4
            or struct.unpack_from('<h', level.g, q + 0x12)[0] != 1024
            or level.waypoints(120) != [gun['pos']]):
        raise ValueError(f'Unexpected ASSAULT gun: {gun}')
    x, y, z = gun['pos']
    y += shift
    if shift:
        for offset in (0x44, 0x64):  # spawn and its single waypoint
            struct.pack_into('<h', level.g, q + offset + 2, y)
    struct.pack_into('<3h', level.g, 0x2c, x + 112, y, z)
    struct.pack_into('<h', level.g, 0x36, 1024)
    return level.g, Case('ASSAULT', 'Base', 120, (x, y, z), 1024, 'm' if shift else 'A', shift)


def fixture(root, name, shift):
    # Bonus copies retain the legacy storage path and receipt label.
    receipt_label = 'Expanded' if name in MAPS else 'Base'
    folder = root / EDITED / receipt_label.lower() / name
    folder.mkdir(parents=True, exist_ok=True)
    source = BUILT if name in MAPS else DISC
    original = (root / source / f'{name}.LVL').read_bytes()
    if name == 'ASSAULT':
        data, case = assault_level(original, shift)
    else:
        data, case = custom_level(root, name, original)
    (folder / f'{name}.LVL').write_bytes(data)
    mission = b''
    if name in MAPS:
        mission = (root / BUILT / f'{name}.MIS').read_bytes()
        if any(line.split()[:1] == [b'pickup'] for line in mission.splitlines()):
            raise ValueError(f'{name}: mission pickup IDs need advancing after insertion')
        (folder / f'{name}.MIS').write_bytes(mission)
    # edReadCopy compares the receipt byte for byte, including LF on Windows.
    (folder / 'source.txt').write_text(
        f'{receipt_label} {name}\nSource {checksum(original)} {checksum(mission)}\n'
        f'Edited {checksum(data)} {checksum(mission)}\n', encoding='ascii', newline='\n')
    (root / ROUTE).write_text(''.join(
        f'0 0 0 {ticks} TIP{case.fire if key == "A" else key}\n' for ticks, key in STEPS),
        encoding='ascii')
    return case


def play(root, case, frame=190, *, frames=None):
    args = [str((root / EXE).resolve()), case.name]
    if case.edition == 'Base':
        args.append('--original')
    args += ['--play-edited', '--route', ROUTE.as_posix(), '--route-frame', str(frame)]
    tag = f'{case.name}-{case.edition}-{case.shift}-{frame}'
    env = benchmark_env()
    env['TPM_MOVER_TRACE'] = f'1:{frame}'
    env['WSLENV'] += ':TPM_MOVER_TRACE/w'
    proc = subprocess.run(args, cwd=root, env=env, timeout=90,
                          text=True, errors='replace', capture_output=True)
    log = proc.stdout + proc.stderr
    if frames:
        (frames / f'{tag}.log').write_text(log)
    if (proc.returncode or (root / 'PhantomMenaceNative').exists()
            or f'Playing edited {case.edition} {case.name}' not in log.splitlines()
            or (f'Mission {case.name}:' in log) != (case.edition == 'Bonus')
            or f'Frame {frame} scripted ' not in log):
        raise RuntimeError(f'{tag}: exit {proc.returncode}\n{log[-800:]}')
    image = root / 'native/build/level.bmp'
    if frames:
        shutil.move(image, frames / f'{tag}.bmp')
    else:
        image.unlink()
    return log


def verify(log, case):
    # T and P sample before input, I after. Fire at tick 120 first appears in P at 121.
    views, animations, states, shots = {}, {}, {}, {}
    controls, mounted, barrels = {}, {}, {}
    for line in log.splitlines():
        fields = line.split()
        if line.startswith('View '):
            views[int(fields[1])] = tuple(map(int, fields[3:11]))
        elif line.startswith('Trace '):
            tick = int(fields[1])
            animations[tick] = int(fields[6])
        elif line.startswith(f'Actor {case.actor} '):
            states[tick] = tuple(map(int, fields[2:5])) + (int(fields[8]), int(fields[6]))
        elif line.startswith('Shot '):
            shots.setdefault(int(fields[1]), []).append(tuple(map(int, fields[2:5])))
        elif line.startswith('Control '):
            controls[int(fields[1])] = int(fields[5])
        elif line.startswith('Mounted '):
            mounted[int(fields[1])] = tuple(map(int, fields[2:]))
        elif line.startswith('Barrel '):
            barrels.setdefault(int(fields[1]), []).append(tuple(map(int, fields[2:])))

    def require(condition, message):
        if not condition:
            raise RuntimeError(f'{case}: {message}')

    x, y, z = case.position
    direction = 1 if case.facing == 3072 else -1
    require(views[1][:4] == (x - 112 * direction, y, z, case.facing), 'wrong approach')
    require(any(s.startswith('Route 7 tick 120 ') and s.endswith(f' TIP{case.fire}')
                for s in log.splitlines()), 'wrong attack input')
    if case.name in MAPS:
        require(f'Loading {BUILT.as_posix()}/{case.name}.TRIPOD.VRM' in log.splitlines(),
                'augmented gun textures were not loaded')
    # interactionTrace runs after the tick. Require uninterrupted coverage
    # after release so missing trace output cannot count as dismounting.
    require(list(controls) == list(range(1, 191)), 'incomplete TPM_MOVER_TRACE')
    require([t for t, use in controls.items() if use] == [31, 151], 'unexpected Use frames')
    require(list(mounted) == list(range(31, 151)), 'unexpected mount or dismount frame')
    require(all(actor == case.actor and camera == 13
                for actor, _, _, _, _, camera in mounted.values()), 'wrong mount or camera')
    require(mounted[31][3] > 0 and mounted[150][3] <= 0, 'release delay did not expire')
    aim = [mounted[t][1:3] for t in (90, 100, 110, 121)]
    require(aim == [(0, 0), (90, 0), (90, -90), (90, -90)], f'wrong L/W aim: {aim}')
    # Sustained attack would reset the shot timer after the first salvo.
    resets = [t for t in range(32, 151) if mounted[t][4] > mounted[t-1][4]]
    require(resets == [121] and mounted[150][4] <= 0, f'unexpected firing frames: {resets}')
    require(any(s.startswith('tick 31 ') and ' anim 56 ' in s for s in log.splitlines()),
            'no take animation on Use')
    require(all(animations[t] == 54 for t in (60, 90, 120, 150)), 'mount lost')
    # RELAY's gun can already be in ACTOR_HIT at the first sample.
    state, health = states[30][3:]
    require(states[30][:3] == case.position and
            (state == 1 or (case.name == 'RELAY' and state == 4 and 0 < health < 100)),
            'wrong gun position or state before Use')
    require(all(states[t][:4] == (x, y, z, 3) for t in (60, 90, 120, 150)),
            'wrong gun position or suspension')
    # Enemies can hit the released gun before T samples it.
    state, health = states[180][3:]
    require(state == 1 or (state == 5 and 0 < health < states[150][4]), 'gun still suspended')
    cameras = [views[t][-1] for t in (30, 120, 160)]
    require(cameras[0] != 13 and cameras[1:] == [13, cameras[0]], 'camera override')
    backwards = direction * (views[160][0] - views[190][0])
    require(animations[180] == 15 and backwards > 200,
            'no backwards movement after release')

    # P includes allied fire on custom maps. Barrel filters that same side
    # to kind 22 and includes the launch point. Match both traces per shot.
    require(min(barrels, default=None) == 121 and all(len(barrels.get(t, ())) == 2
            for t in (121, 122)), 'expected two simultaneous tripod projectiles at 121')
    first, second = (sorted((row[3:] for row in barrels[t]), key=lambda point: point[1])
                     for t in (121, 122))
    origins = {row[:3] for row in barrels[121]}
    require(len(origins) == 2 and all(row[:3] in origins for rows in barrels.values()
                                       for row in rows), 'expected two distinct muzzle origins')
    for t, points in ((121, first), (122, second)):
        require({row[:3] for row in barrels[t]} == origins and
                all(shots.get(t, ()).count(point) == 1 for point in points),
                f'missing muzzle or unmatched tripod projectile at {t}')
        if case.name not in MAPS:
            require(min(shots) == 121 and len(shots[t]) == 2, 'unexpected ASSAULT fire')
    # Left is -Y for ASSAULT, +Y for custom maps.
    require(first[0][1] < y < first[1][1], 'barrels do not straddle the gun')
    for a, b in zip(first, second):
        delta = tuple(end - start for start, end in zip(a, b))
        require(direction * delta[0] > 70 and direction * delta[1] > 8 and delta[2] < -8,
                f'expected forward, left and down; got {delta}')
    print(f'{case.edition} {case.name} {case.actor} Y={y}: T/I/P Use 30 anim 56 -> 54, camera {cameras}, '
          f'Mounted 31-150 L/W aim {aim}, {case.fire} 120 Barrel {sorted(origins)}, '
          f'shots {first} -> {second}, Use 150 dismounted 151 anim 15, '
          f'backed up {backwards}', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--fixtures-only', action='store_true')
    parser.add_argument('--frames', type=Path, help='keep playtest images and logs in a new directory')
    options = parser.parse_args()
    with TemporaryDirectory(dir='native/build', prefix='tripod-') as folder:
        root = Path(folder)
        if not options.fixtures_only:
            snapshot(root)
            print('level.exe SHA256:', sha256(root / EXE), flush=True)
            if options.frames:
                options.frames.mkdir(parents=True)
        prepare(root)
        if not options.fixtures_only:
            stage_tripod_world(root)
        cases = [('ASSAULT', 0), ('ASSAULT', -128)]
        cases.extend((name, 0) for name in MAPS)
        for spec in cases:
            case = fixture(root, *spec)
            if options.fixtures_only:
                print(case, flush=True)
            else:
                verify(play(root, case, frames=options.frames), case)
