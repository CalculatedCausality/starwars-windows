"""WSL, from repo root: nice -n 10 python3 -IB modding/tools/check_gunga_play.py

Use --frames DIR for PNGs (requires Pillow). No disc audio or campaign save.
Test the EU level's two bubble rides, independently of the Expanded ebb/flood
fan. Observe actual Use dispatch, active geometry and swept doorway collision.
"""
import argparse
from functools import lru_cache
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_editor_play import BUILT, DISC, make_copy
from check_population import EXE, benchmark_env, sha256, snapshot

ROUTE = Path('native/routes/GUNGA.txt')
BMP = EXE.with_suffix('.bmp')
DOWN_USE, UP_USE = 3751, 6411
# Each group probes the deck centre and crosses the two panel planes at
# boarding and landing heights. Locations come from the EU GUNGA.LVL faces.
PROBES = (
    '-7936,-3072,-19800',
    '-7936,-3500,-20000,-7936,-3650,-20000',
    '-7500,-3072,-20000,-7350,-3072,-20000',
    '-7936,-3500,-21000,-7936,-3650,-21000',
    '-7500,-3072,-21000,-7350,-3072,-21000',
    '5120,-7168,-18300',
    '4700,-7168,-20500,4500,-7168,-20500',
    '5120,-6750,-20500,5120,-6600,-20500',
    '4700,-7168,-18450,4500,-7168,-18450',
    '5120,-6750,-18450,5120,-6600,-18450',
)


@lru_cache(maxsize=1)
def campaign_inputs():
    # The direct, speech-free launch has already passed waypoint 7 during
    # the council walk. Keep the rest of the campaign inputs through ride 2.
    lines = ROUTE.read_text(encoding='ascii').splitlines()[:33]
    del lines[6]
    return tuple(lines)


def play(root, edition, tick, frames, *, omit=None, edited=None, view=None):
    lines = list(campaign_inputs())
    if edited:
        # The one-unit start edit needs more time for the jump after ride one.
        lines[14] = '-5376 -8448 90 1050 RK'
    if omit:
        if lines[omit - 1] != '0 0 0 40 E':
            raise ValueError('expected the stationary Use waypoint')
        lines[omit - 1] = '0 0 0 40 -'
    (root / 'route.txt').write_text(''.join(line + 'ITQ\n' for line in lines), encoding='ascii')
    args = [str((root / EXE).resolve()), 'GUNGA']
    if edition == 'Base':
        args.append('--original')
    if edited:
        args.append('--play-edited')
    args.extend(['--route', 'route.txt', '--route-frame', str(tick)])
    if view:
        args.extend(['--route-view', *map(str, view)])
    label = edition.lower() + ('-edited' if edited else '') + (f'-skip{omit}' if omit else '') + f'-{tick}'
    (root / BMP).unlink(missing_ok=True)
    env = benchmark_env()
    env.update(TPM_MOVER_TRACE=f'{DOWN_USE-1}:{tick}:1,18,7,19', TPM_SURFACE_TRACE=';'.join(PROBES))
    env['WSLENV'] += ':TPM_MOVER_TRACE/w:TPM_SURFACE_TRACE/w'
    proc = subprocess.run(args, cwd=root, env=env, timeout=120,
                          capture_output=True, text=True, errors='replace')
    log = proc.stdout + proc.stderr
    # Ordinary launches create the sandbox's empty save directory on startup.
    if proc.returncode or not (root / BMP).is_file() or any((root / 'PhantomMenaceNative').glob('*')):
        raise RuntimeError(f'{label}: exit {proc.returncode}, capture/save check failed\n{log[-800:]}')
    if ('Mission GUNGA:' in log) != (edition == 'Expanded') or 'holding player health' in log:
        raise RuntimeError(f'{label}: unexpected mission or health override')
    if edited and (f'Playing edited {edition} GUNGA' not in log or f' at {edited} angle ' not in log):
        raise RuntimeError(f'{label}: wrong editor copy')
    if frames:
        from PIL import Image
        frames.mkdir(parents=True, exist_ok=True)
        with Image.open(root / BMP) as image:
            image.save(frames / f'{label}.png')

    presses, ground = {}, {}
    trace = {key: {} for key in ('Control', 'Mover', 'Deck', 'Passage')}
    for line in log.splitlines():
        if line.startswith('View '):
            fields = line.split()
            if fields[8] == '1':
                presses.setdefault(int(fields[7]), int(fields[1]))
        elif line.startswith('Ground '):
            fields = line.split()
            ground[int(fields[1])] = tuple(map(int, fields[3:6])) + (int(fields[9]),)
        else:
            key, _, data = line.partition(' ')
            if key in trace:
                t, *values = map(int, data.split())
                if key == 'Control':
                    trace[key][t] = values
                else:
                    trace[key][t, values[0]] = values[1:]
    return label, presses, ground, trace


def ride(result, press, middle, end, start_z, end_z, pair, enabled=True):
    label, presses, ground, trace = result
    button = pair[0] | (pair[1] << 8)
    if presses.get(button) != (press if enabled else None):
        raise RuntimeError(f'{label}: unexpected press trace {presses}')
    x, y, z, _ = ground[press - 1]
    if z != start_z:
        raise RuntimeError(f'{label}: wrong boarding height {z}')
    down = pair[0] == 1
    probe = 0 if down else 5
    dispatch = press + 9
    for t in range(press - 1, end + 1):
        control = trace['Control'][t]
        if t == press and control[3:5] != [int(enabled)] * 2:
            raise RuntimeError(f'{label}: Use/action at {t}: {control}')
        age = t - dispatch if enabled else -1
        if (control[5] == button) != (0 <= age <= 23) or control[6]:
            raise RuntimeError(f'{label}: button/plate at {t}: {control}')
        main, linked = (trace['Mover'][t, i] for i in pair)
        if age <= 0:
            expected = [0x4000 if age == 0 else 0, -1, 0, 0, 0]
            if main[:5] != expected or linked[:5] != expected:
                raise RuntimeError(f'{label}: premature motion at {t}: {main}, {linked}')
        else:
            # Closing adds 64/96 triangles, half with collision. The
            # companion signal is not the surface supporting the player.
            closed = 21 <= age < 497
            counts = ([1490, 626] if closed else [1426, 594]) if down else (
                [1498, 630] if closed else [1402, 582])
            if (main[1:5] != [age, *counts, 1] or linked[1] != age or linked[4]
                    or not main[5] < control[2] < main[6]):
                raise RuntimeError(f'{label}: mover geometry/ride at {t}: {main}, {linked}')
        deck, moving = trace['Deck'][t, probe]
        if moving != (age > 0) or abs(control[2] - deck) > 6 or (not enabled and deck != start_z):
            raise RuntimeError(f'{label}: deck at {t}: {deck}, player {control[2]}')
        # The first shaft keeps its upper entry blocked after departure.
        # The second has temporary barriers at both landings (poses 21–496).
        walls = [trace['Passage'][t, probe+i][0] for i in range(1, 5)]
        expected = ([age >= 21, age < 235, age >= 439, age < 497] if down else
                    [21 <= age < 497, age < 132, age >= 440, 21 <= age < 497])
        if walls != expected:
            raise RuntimeError(f'{label}: doorway sweeps at {t}: {walls}, expected {expected}')
    for t in (middle, end):
        a, b, h, distance = ground[t]
        if abs(a-x) > 32 or abs(b-y) > 32 or abs(distance) > 2:
            raise RuntimeError(f'{label}: lost floor at {t}: {ground[t]}')
        if not enabled:
            valid = h == start_z
        elif t == middle:
            valid = min(start_z, end_z) < h < max(start_z, end_z)
        else:
            valid = h == end_z
        if not valid:
            raise RuntimeError(f'{label}: wrong height {h} at {t}')
    print(f'{label}: {button:#06x} Use {presses.get(button)}, movers {pair}, '
          f'z {z} -> {ground[middle][2]} -> {ground[end][2]}')


def capture_panels(root, frames):
    # Same camera on either side of each visibility change. These are
    # inspection views only; the nine regression runs use the game camera.
    for press, offsets, view in (
        (DOWN_USE, (29, 30), (-7936, -3090, -19970, 180, 0)),
        (DOWN_USE, (505, 506), (-7910, -3072, -20994, 90, 0)),
        (UP_USE, (29, 30), (5090, -7168, -20482, -90, 0)),
        (UP_USE, (505, 506), (5120, -7140, -18434, 0, 0)),
        (DOWN_USE, (-1, 19, 119, 319, 559), None),
        (UP_USE, (-1, 299), None),
    ):
        for offset in offsets:
            play(root, 'Base', press + offset, frames, view=view)


def check(root, frames):
    print('level.exe', sha256(root / EXE))
    for path in (DISC / 'GUNGA.LVL', DISC / 'GUNGA.VRJ', DISC / 'GUNGA.VRM', BUILT / 'GUNGA.MIS'):
        shutil.copyfile(path, root / path)
    for edition, edited in (('Base', False), ('Expanded', False), ('Base', True)):
        start = make_copy(root, edition, 'GUNGA', 'GUNGA') if edited else None
        first = DOWN_USE + (10 if edited else 0)
        second = UP_USE + (50 if edited else 0)
        down = (first, first+319, first+559, -20096, -21120, (1, 18))
        up = (second, second+299, second+599, -20608, -18560, (7, 19))
        result = play(root, edition, second+600, frames, edited=start)
        ride(result, *down)
        ride(result, *up)
        ride(play(root, edition, first+560, frames, omit=12, edited=start), *down, enabled=False)
        ride(play(root, edition, second+600, frames, omit=31, edited=start), *up, enabled=False)
    if frames:
        capture_panels(root, frames)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--frames', type=Path)
    options = parser.parse_args()
    with TemporaryDirectory(dir='native/build', prefix='gunga-play-') as folder:
        snapshot(Path(folder))
        check(Path(folder), options.frames)
