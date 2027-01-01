"""After native/build.sh: nice -n 10 python3 -IB modding/tools/check_vent_collapse.py"""
from pathlib import Path
import shutil
from struct import unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from save_version import SAVE_VERSION
from check_editor_play import DISC, make_copy
from check_population import EXE, benchmark_env, sha256, snapshot

# Allow at least 150 ticks after the approach, including edited starts.
END = 2800


def prepare(root, trace_view=False):
    print('level.exe', sha256(root / EXE), flush=True)
    for ext in ('LVL', 'VRJ', 'VRM'):
        source = DISC / f'FEDSHIP.{ext}'
        shutil.copyfile(source, root / source)
    write_route(root, trace_view)


def write_route(root, trace_view):
    # Release movement over the grate. I only reports the gameplay camera.
    steps = Path('native/routes/FEDSHIP.txt').read_text().splitlines()[:32]
    steps.append('0 0 0 500 -')
    if trace_view:
        steps = [s.rstrip('-') + 'I' for s in steps]
    (root / 'route.txt').write_text('\n'.join(steps) + '\n')


def play(root, *args):
    env = benchmark_env()
    env.update(TPM_MOVER_TRACE=f'2300:{END}:41',
               TPM_SURFACE_TRACE='6272,11900,-21970;6528,11900,-21970;6784,11900,-21970;7040,11900,-21970',
               WSLENV=env['WSLENV'] + ':TPM_MOVER_TRACE/w:TPM_SURFACE_TRACE/w')
    proc = subprocess.run([str((root / EXE).resolve()), *args], cwd=root, env=env,
                          capture_output=True, text=True, errors='replace', timeout=90)
    log = proc.stdout + proc.stderr
    if (proc.returncode or 'Mechanics test:' in log or 'Mission FEDSHIP:' in log
            or (root / 'PhantomMenaceNative').exists()):
        raise RuntimeError(f'{args}: exit {proc.returncode}\n{log[-1000:]}')
    trace = [s for s in log.splitlines() if s.startswith(('Control ', 'Mover ', 'Deck '))]
    return log, trace


def verify(trace, end):
    controls, movers, deck = {}, {}, {}
    for line in trace:
        kind, tick, *values = line.split()
        t, row = int(tick), tuple(map(int, values))
        if kind == 'Deck':
            deck[t, row[0]] = row[1:]
        elif kind == 'Mover':
            movers[t] = row
        else:
            controls[t] = row
    ticks = range(2300, end + 1)
    if len(trace) != 6 * len(ticks) or list(movers) != list(ticks):
        raise ValueError('Incomplete vent trace')
    start = next((t for t in ticks if movers[t][1]), None)
    if not start or not 2302 <= start <= end - 150:
        raise ValueError('Expected inactive approach, collapse and settled landing')
    x, y, z, use, pressing, _, plate, _ = controls[start]
    if (not 6144 <= x < 6400 or not 11776 <= y < 12032 or z != -22016 or
            plate != 41 or use or pressing or controls[start-2][0] >= 6144):
        raise ValueError('Expected #41 from walking onto the approach')
    for t in ticks:
        signal, state, pose, drawn, solid, ride, low, high = movers[t]
        age = t - start
        if signal != 41 or any(deck[t, i] != (-22016, 0) for i in (0, 3)):
            raise ValueError(f'Adjacent floor changed at {t}')
        if 0 < age < 112:
            if (pose, drawn, solid) != (age, 8, 8) or low >= high:
                raise ValueError(f'Missing animated geometry at {t}')
        elif pose != -1 or drawn or solid or ride or (age >= 112 and state != 112):
            raise ValueError(f'Unexpected platform state at {t}')
        for i in (1, 2):
            if ((age <= 0 and deck[t, i] != (-22016, 0)) or
                    (age == 10 and not deck[t, i][1]) or
                    (age >= 72 and deck[t, i] != (-22148, 0))):
                raise ValueError(f'Incorrect vent support at {t}, probe {i}')
    if (not all(movers[start+i][5] for i in (10, 72)) or
            movers[start+72][6] >= movers[start+10][6] - 800 or
            controls[start+72][2] > -22600 or
            any(not (6400 <= controls[t][0] < 6912 and 10624 <= controls[t][1] < 11008
                     and controls[t][2] == -23296) for t in range(end-20, end+1))):
        raise ValueError('Expected rider to descend and settle in the lower passage')
    # The edited spawn can change arrival time. Compare every pose and
    # surface relative to the trigger, independently of player contacts.
    geometry = [(movers[t][2:5], movers[t][6:], deck[t, 1], deck[t, 2])
                for t in range(start, start+113)]
    return start, geometry


def check(root):
    prepare(root)
    route = ['--route', 'route.txt', '--route-frame', str(END)]
    log, trace = play(root, 'FEDSHIP', '--original', *route, '--test-route-save')
    start, geometry = verify(trace, END)
    saved = (root / EXE.with_name('menu-test.sav')).read_bytes()
    if unpack_from('<5I', saved) != (SAVE_VERSION, 0, 1, 0, END):
        raise ValueError('Expected Base FEDSHIP save')
    replay, restored = play(root, '--test-load')
    if (f'Saved route at tick {END}' not in log or f'Restored {END} ticks:' not in replay
            or restored != trace):
        raise ValueError('Base: private replay differed')
    origin = make_copy(root, 'Base', 'FEDSHIP', 'FEDSHIP')
    edited, changed = play(root, 'FEDSHIP', '--original', '--play-edited', *route)
    edited_start, edited_geometry = verify(changed, END)
    if ('Playing edited Base FEDSHIP' not in edited or f'at {origin} angle' not in edited
            or edited_geometry != geometry):
        raise ValueError('Base: edited start or collapse differed')
    print(f'Base: #41 tick {start}, edited {edited_start}, geometry matched, '
          f'landed at -23296; private Base replay matched to {END}', flush=True)


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='vents-') as folder:
        snapshot(Path(folder))
        check(Path(folder))
