"""Run from the repository root: python -IB modding/tools/check_items.py [--pictures DIR]."""
import argparse
from pathlib import Path
import re
from shutil import copyfile
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_population import EXE, benchmark_env
from check_story import snapshot

SAVE_FRAME = 15600
ROUTE = ('BIGCITY', '--route', 'route.txt')


def detour(original):
    lines = original.splitlines()
    approach = lines.index('10000 -14080 100 190 R')
    if lines[approach-2:approach] != ['8876 -14052 125 210 RE', '0 0 0 130 E']:
        raise ValueError('BIGCITY approach changed; check the console detour')
    # Visit the console before collecting the white key. Return immediately:
    # waiting here for the denial timer traps Panaka behind the closing door.
    lines[approach:approach] = [
        '9450 -14100 115 230 RT',
        '9450 -12500 135 230 RT',
        '9062 -12019 130 180 RT',
        '0 0 0 1 T',
        '9450 -12500 135 230 RT',
        '9450 -14100 115 230 RT',
    ]
    end = lines.index('0 0 0 440 E', approach)
    for i in range(approach-2, end+1):
        lines[i] += ''.join(key for key in 'TG' if key not in lines[i])
    # Align the crossing with the shared route's six-tick jump cycle.
    pause = lines.index('0 0 0 280 -', end)
    lines[pause] = '0 0 0 284 -'
    # Dialogue stops movement sooner on this approach.
    talk = lines.index('9165 -20864 250 185 R', pause)
    lines[talk] = '9165 -20864 350 185 R'
    return '\n'.join(lines) + '\n'


def run(root, *args):
    env = benchmark_env()
    env['TPM_ITEM_TRACE'] = '1'
    env['WSLENV'] += ':TPM_ITEM_TRACE'
    result = subprocess.run([str(root / EXE), *args], cwd=root, env=env, timeout=240,
                            text=True, errors='replace', stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT)
    log = result.stdout
    if result.returncode or any(s in log for s in ('Mechanics test:', 'EU disc image unavailable',
                                                   'Failed line ', 'back to the checkpoint')):
        raise RuntimeError(f'{args} exit {result.returncode}\n{log[-2000:]}')
    return log


def inventory(log):
    events = []
    for line in log.splitlines():
        if line.startswith('Inventory '):
            m = re.fullmatch(r'Inventory (\d+) player (\d+) flags((?: \d+)*)', line)
            if not m:
                raise ValueError(f'Bad inventory trace: {line}')
            events.append((int(m[1]), int(m[2]), tuple(map(int, m[3].split()))))
    if not events or events[0][0] > 1 or any(b[0] < a[0] for a, b in zip(events, events[1:])):
        raise ValueError(f'Missing initial tick or out-of-order inventory: {events}')
    return events


def check_route(log, events):
    win = re.search(r'^Route won BIGCITY at tick (\d+) health ([1-9]\d*)$', log, re.M)
    if (not win or 'Loading modding/extracted/BIGCITY.LVL' not in log[:win.start()]
            or 'Mission BIGCITY:' in log or 'modding/built/' in log):
        raise ValueError('Expected a Base BIGCITY win with the extracted level only')

    def held_interval(flag):
        held = False
        changes = []
        for frame, _, flags in events:
            if (flag in flags) != held:
                held = flag in flags
                changes.append(frame)
        if len(changes) != 2 or changes[0] <= events[0][0]:
            raise ValueError(f'Expected one pickup and removal of {flag}: {events}')
        return changes

    ticket, used = held_interval(57)
    white, opened = held_interval(80)
    red, lift = held_interval(84)
    # Actor lines belong to the preceding 30-tick sample. The route logger
    # numbers movers from one; script 47's parts 4 and 67 print as 5 and 68.
    denied = granted = None
    door = {5, 68}
    for block in log.split('\nTrace ')[1:]:
        header, _, actors = block.partition('\n')
        tick = int(header.split()[0])
        movers = {int(n) for n in re.findall(r' (\d+):[0-9a-f]+', header)}
        if re.search(r'^Actor 87 .* label 1 ', actors, re.M):
            if tick >= white or movers & door:
                raise ValueError(f'Expected denial without key or moving doors: {header}')
            if denied is None:
                denied = tick
        if denied is not None and movers & door:
            if tick < opened:
                raise ValueError(f'Door moved before key consumption: {header}')
            if granted is None and door <= movers:
                granted = tick

    if not (denied and granted and ticket < used < denied < white <= SAVE_FRAME
            < opened <= granted < red < lift < int(win[1])):
        raise ValueError(f'Unexpected inventory or door order: {events}, denied={denied}, granted={granted}')
    print(f'Ticket 57: {ticket} -> {used}; console denied {denied}; white 80: {white} -> {opened}; '
          f'door movers 5 and 68 active {granted}; red 84: {red} -> {lift}', flush=True)
    print(win[0], flush=True)


def check(root, pictures):
    snapshot(root, ['BIGCITY'])
    original = (root / 'native/routes/BIGCITY.txt').read_text()
    (root / 'route.txt').write_bytes(detour(original).encode('ascii'))
    full = run(root, *ROUTE)
    events = inventory(full)
    check_route(full, events)
    expected = [event for event in events if event[0] <= SAVE_FRAME]
    saved = run(root, *ROUTE, '--test-route-save', '--route-frame', str(SAVE_FRAME))
    recorded = inventory(saved)
    if f'Saved route at tick {SAVE_FRAME}' not in saved.splitlines() or recorded != expected:
        raise ValueError(f'Save at {SAVE_FRAME} failed: expected {expected}, got {recorded}')
    slot = root / EXE.with_name('menu-test.sav')
    before = slot.read_bytes()
    image = root / EXE.with_name('inventory.bmp')
    with image.open('rb') as bmp:
        if bmp.read(2) != b'BM' or image.stat().st_size <= 54:
            raise ValueError('Missing inventory picture at save')
    if pictures is not None:
        pictures.mkdir(parents=True, exist_ok=True)
        copyfile(image, pictures / image.name)
    replay = run(root, '--test-load')
    restored = inventory(replay)
    if f'Restored {SAVE_FRAME} ticks:' not in replay or restored != expected:
        raise ValueError(f'Reload at {SAVE_FRAME} failed: expected {expected}, got {restored}')
    if not before or slot.read_bytes() != before:
        raise ValueError('Reload changed the test save')
    print(f'Frame {SAVE_FRAME}: white key held, {len(expected)} inventory records matched, save unchanged')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pictures', type=Path, help='Keep inventory.bmp from the white key save')
    args = parser.parse_args()
    with TemporaryDirectory(dir=EXE.parent, prefix='private-items-') as folder:
        check(Path(folder).resolve(), args.pictures)
