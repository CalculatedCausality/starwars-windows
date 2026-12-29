"""From the repo: nice -n 10 python3 -IB modding/tools/check_ship_lifts.py [frame-directory]

Run FEDSHIP from spawn. The route uses only player inputs. Optional PNGs
are independent replays stopped on the observed ticks using the game camera.
"""
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_population import EXE, benchmark_env, sha256, snapshot


def prepare(root):
    for folder, extensions in [('extracted', ('LVL', 'VRM', 'VRJ')), ('built', ('LVL', 'MIS'))]:
        for ext in extensions:
            source = Path('modding', folder, 'FEDSHIP.' + ext)
            shutil.copyfile(source, root / source)
            if sha256(source) != sha256(root / source):
                raise ValueError(f'copy mismatch: {source}')


def play(root, original, route, stop=None):
    (root / 'ship.txt').write_text('\n'.join(route) + '\n', encoding='ascii')
    env = benchmark_env()
    env.update(TPM_MOVER_TRACE='4500:10000:38,20,21',
               TPM_SURFACE_TRACE='1850,7150,-23000;1600,-3150,-22400;-384,-6272,-23800')
    env['WSLENV'] += ':TPM_MOVER_TRACE/w:TPM_SURFACE_TRACE/w'
    args = [str((root / EXE).resolve()), 'FEDSHIP', '--route', 'ship.txt']
    if original:
        args.append('--original')
    if stop:
        args.extend(['--route-frame', str(stop)])
    result = subprocess.run(args, cwd=root, env=env, capture_output=True, timeout=120,
                            text=True, errors='replace')
    if result.returncode or (not stop and 'Route won FEDSHIP' not in result.stdout):
        raise RuntimeError(f'exit {result.returncode}: {result.stdout[-500:]} {result.stderr}')
    controls, movers, decks, starts = {}, {}, {}, {}
    for line in result.stdout.splitlines():
        fields = line.split()
        if line.startswith('Route ') and fields[1].isdigit():
            starts[int(fields[1])] = int(fields[3])
        elif line.startswith('Control '):
            tick, *data = map(int, fields[1:])
            controls[tick] = data
        elif line.startswith(('Mover ', 'Deck ')):
            tick, index, *data = map(int, fields[1:])
            (movers if fields[0] == 'Mover' else decks)[tick, index] = data
    assert max(controls) == (stop or int(result.stdout.split('Route won FEDSHIP at tick ')[1].split()[0]))
    return controls, movers, decks, starts


def check(root, original, output):
    name = 'original' if original else 'expanded'
    route = Path('native/routes/FEDSHIP.txt').read_text(encoding='ascii').splitlines()
    c, m, d, starts = play(root, original, route)

    def button(signal, first, after):
        tick = next(t for t in range(starts[first], starts[after]) if c[t][5] == signal)
        # Use initiates the button animation; dispatch comes later.
        assert any(c[t][3:5] == [1, 1] for t in range(tick - 12, tick))
        assert c[tick][4:7] == [1, signal, 0]
        return tick

    def travel(signal, probe, start, poses, delta):
        initial = d[start, probe][0]
        assert initial != -65536
        for t, pose in enumerate(poses, start + 1):
            _, actual, drawn, solid, ride, low, high = m[t, signal]
            assert actual == pose and drawn >= solid > 0 and low < high
            assert d[t, probe][1] == 1
        assert d[t, probe][0] - initial == delta

    up = button(38, 74, 76)
    call = button(20, 84, 86)
    down = button(20, 95, 97)
    plate = next(t for t in range(starts[98], starts[99] + 1) if c[t][6] == 21)
    assert all(c[t][3:6] == [0, 0, 0] for t in range(plate - 20, plate + 1))
    assert m[plate - 1, 21][0] == 0
    travel(38, 0, up, range(1, 125), 512)
    travel(20, 1, call, range(1, 361), 768)
    travel(20, 1, down, range(359, -1, -1), -768)
    travel(21, 2, plate, range(1, 361), 2816)
    # Probe 1 sees the roof, 768 above the cab floor.
    for signal, probe, start, duration, offset in [(38, 0, up, 80, 0), (20, 1, down, 210, 768)]:
        for t in range(start + 2, start + duration):
            assert m[t, signal][4] and abs(c[t][2] + offset - d[t, probe][0]) <= 12
        assert abs(c[start + duration][2] - c[start][2]) > 300

    for waypoint, signal, probe, tick in [(74, 38, 0, up), (85, 20, 1, call), (95, 20, 1, down)]:
        # Same approach, omit Use and stand still at the button.
        target, keys = route[waypoint - 1].rsplit(' ', 1)
        no_use = keys.replace('E', '') or '-'
        negative = route[:waypoint - 1] + [f'{target} {no_use}', '0 0 0 300 -']
        stop = tick + 140
        nc, nm, nd, _ = play(root, original, negative, stop)
        assert nc[tick][:3] == c[tick][:3]
        for t in range(tick - 10, stop + 1):
            assert nc[t][3:7] == [0, 0, 0, 0]
            assert nm[t, signal][1] == m[tick, signal][1] and nd[t, probe] == d[tick, probe]
    print(f'{name}: #38 +512 @{up}, #20 +768 @{call} / -768 @{down}, '
          f'#21 +2816 @{plate}; rides, three no-Use controls and win passed', flush=True)
    if output:
        from PIL import Image
        output.mkdir(parents=True, exist_ok=True)
        for label, tick in [('38-up', up + 70), ('20-down', down + 180), ('21-plate', plate)]:
            bmp = root / 'native/build/level.bmp'
            bmp.unlink(missing_ok=True)
            replay = play(root, original, route, tick)
            assert replay[0][tick] == c[tick]
            with Image.open(bmp) as image:
                image.save(output / f'{name}-{label}-{tick}.png')


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='ship-lifts-') as folder:
        root = Path(folder)
        snapshot(root)
        print('level.exe', sha256(root / EXE))
        prepare(root)
        for original in (True, False):
            check(root, original, Path(sys.argv[1]) if len(sys.argv) > 1 else None)
