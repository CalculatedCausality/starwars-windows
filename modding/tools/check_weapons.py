"""Exercise the nine original ranged weapons and Bonus scatter blaster.

From the repository root: python -IB modding/tools/check_weapons.py [--pictures DIR]
The native checks run in a private folder and mix the EU effects without a device.
"""
import argparse
import os
from pathlib import Path
from shutil import copyfile
from struct import iter_unpack, unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_cinema import run
from check_population import EXE, benchmark_env, sha256
from check_story import HEADER_SIZE


def prepare(root, exe):
    files = [Path('disc/SLES_020.34'), Path('disc/Star Wars - Episode I - The Phantom Menace (Europe).bin')]
    files += [Path('modding/extracted') / n for n in ('FRONT.VRM', 'TPAGE1.BTP', 'ETITLE.VRM')]
    files += [Path('modding/extracted') / f'{name}.{ext}'
              for name in ('GARDEN', 'FINAL') for ext in ('LVL', 'VRJ', 'VRM')]
    (root / EXE.parent).mkdir(parents=True)
    copyfile(exe, root / EXE)
    digest = sha256(root / EXE)
    if exe.with_suffix('.exe.sha256').read_text().split() != [digest, 'build/level.exe']:
        raise ValueError('Native executable differs from its build receipt')
    print('Native build:', digest, flush=True)
    for path in files:
        (root / path.parent).mkdir(parents=True, exist_ok=True)
        copyfile(path, root / path)


def check_missile_picture(image, moment):
    if moment == 'powered':
        # The trail crosses the first droid. Missing sprites leave a tan
        # wall here; unbounded additive blending turns the area white.
        pixels = list(image.crop((490, 300, 650, 430)).convert('RGB').getdata())
        trail = sum(r >= 210 and b >= 190 and r > g + 5 and b >= g - 5 for r, g, b in pixels)
        white = sum(min(p) > 248 for p in pixels)
        if trail < 1000 or white > 1000:
            raise ValueError(f'Unexpected missile exhaust: {trail} tinted pixels, {white} white')
        return
    # Fixed GARDEN camera, five ticks into the shot. The dark body must
    # be visible against the wall, with no red stripes or red fin tips.
    pixels = list(image.crop((714, 250, 808, 312)).convert('RGB').getdata())
    grey = sum(max(p) < 72 and max(p) - min(p) < 6 for p in pixels)
    red = sum(r > 145 and r > g + 60 for r, g, b in pixels)
    if grey < 600 or red > 30:
        raise ValueError(f'Unexpected proton missile: {grey} dark grey pixels, {red} red')


def check(root, pictures, slots):
    env = benchmark_env()
    if pictures:
        pictures.mkdir(parents=True, exist_ok=True)
    failed = []
    for slot in slots:
        p = subprocess.run([str(root / EXE), '--test-weapons', str(slot)],
                           cwd=root, env=env, timeout=60, capture_output=True,
                           creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS if os.name == 'nt' else 0)
        log = (p.stdout + p.stderr).decode('ascii', 'replace').replace('\r', '')
        if pictures:
            (pictures / f'weapon-{slot}.log').write_text(log, encoding='utf-8')
        if p.returncode or f'Weapon {slot} passed' not in log.splitlines():
            print(f'{slot}: exit {p.returncode}\n{log[-930:]}', flush=True)
            failed.append(slot)
            continue
        for line in log.splitlines():
            if line.startswith(('Held ', 'Weapon ', 'Scatter:')):
                print(line, flush=True)
        moments = ('held', 'fire', 'powered') if slot == 4 else ('held', 'fire')
        for moment in moments:
            path = root / EXE.with_name(f'weapon-{slot}-{moment}.bmp')
            with Image.open(path) as im:
                low, high = im.convert('L').getextrema()
                if im.size != (1280, 720) or low == high:
                    raise ValueError(f'Invalid capture: {path}')
                if slot == 4 and moment != 'held':
                    check_missile_picture(im, moment)
                if pictures:
                    im.save(pictures / (path.stem + '.png'))
    if any(root.rglob('*.sav')) or (root / 'PhantomMenaceNative').exists():
        raise RuntimeError('Unexpected save activity in weapon check')
    if failed:
        raise RuntimeError(f'Weapon checks failed: {failed}')


def scatter_replay(root):
    # Use ordinary inputs on a quiet stretch of the custom map, including a
    # quick mouse tap. T traces the completed switch before the next input.
    built = Path('modding/built')
    (root / built).mkdir(parents=True, exist_ok=True)
    for ext in ('LVL', 'MIS', 'VRJ', 'VRM'):
        src = built / f'CANYON.{ext}'
        copyfile(src, root / src)
    route = root / 'switch.txt'
    lines = ['0 0 0 5 -']
    for key in '8mX8Z':
        lines.extend((f'0 0 0 1 {key}', '0 0 0 29 T'))
    route.write_bytes(('\n'.join(lines) + '\n').encode('ascii'))
    log = run(root, 'CANYON', '--route', route.name, '--route-frame', '155', '--test-route-save')
    trace = [line.split() for line in log.splitlines() if line.startswith('Weapon ')]
    expected = [(8, 12), (8, 11), (0, 11), (8, 11), (1, 11), (1, 11)]
    if [(int(row[1]), int(row[10])) for row in trace] != expected:
        raise ValueError(f'Scatter switch or ammo mismatch: {trace}')
    slot = root / EXE.with_name('menu-test.sav')
    raw = slot.read_bytes()
    frames = list(iter_unpack('<bbBBHBB', raw[HEADER_SIZE:-4]))
    if (unpack_from('<5I', raw) != (0x504d0002, 3, 0, 2, 155)
            or len(frames) != 155 or [i for i, f in enumerate(frames) if f[5] & 4] != [0]
            or [i for i, f in enumerate(frames) if f[4] & 2] != [5, 95]
            or [(i, f[2]) for i, f in enumerate(frames) if f[2]] != [(35, 1), (65, 128), (125, 64)]):
        raise ValueError('Scatter shortcut changed the original action byte or grant timing')
    restored = run(root, '--test-load')
    if ('Restored 155 ticks:' not in restored or ' '.join(trace[-1]) not in restored.splitlines()
            or slot.read_bytes() != raw):
        raise ValueError('Reload changed the weapon, ammunition or save')
    print('Scatter shortcut, mouse shot, bidirectional cycling and replay passed')

    # The same shortcut reaches the input recorder in Base but must never
    # grant ammunition or change the current weapon.
    route.write_bytes(b'0 0 0 5 -\n0 0 0 1 8\n0 0 0 29 T\n')
    for flags in ((), ('--original',)):
        slot.unlink()
        log = run(root, 'GARDEN', *flags, '--route', route.name, '--route-frame', '35', '--test-route-save')
        raw = slot.read_bytes()
        trace = [line.split() for line in log.splitlines() if line.startswith('Weapon ')]
        frames = list(iter_unpack('<bbBBHBB', raw[HEADER_SIZE:-4]))
        if ('Mission GARDEN:' in log or unpack_from('<5I', raw) != (0x504d0002, 3, 1, 0, 35)
                or len(frames) != 35 or [i for i, f in enumerate(frames) if f[4] & 2] != [5]
                or any(f[5] & 4 for f in frames)
                or [(int(row[1]), int(row[10])) for row in trace] != [(0, 0), (0, 0)]):
            raise ValueError(f'Base {flags} scatter shortcut or ammo mismatch: {trace}')
    print('Base (default and --original) ignored the scatter shortcut and kept the original loadout')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe', type=Path, default=EXE)
    parser.add_argument('--pictures', type=Path)
    parser.add_argument('--slots', type=int, nargs='+', choices=range(2, 12), default=range(2, 12))
    options = parser.parse_args()
    with TemporaryDirectory(dir=EXE.parent, prefix='weapons-') as tmp:
        folder = Path(tmp).resolve()
        prepare(folder, options.exe)
        check(folder, options.pictures, options.slots)
        if 8 in options.slots:
            scatter_replay(folder)
