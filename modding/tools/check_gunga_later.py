"""From repo root: nice -n 10 python3 -IB modding/tools/check_gunga_later.py

EU Base and Expanded, direct launch. Check moving floors and door collision with live
inputs. Passage probes test a horizontal sweep, not the appearance of panels.
"""
import argparse
from collections import defaultdict
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_editor_play import BUILT
from check_gunga_play import BMP, DISC, ROUTE
from check_population import EXE, benchmark_env, sha256, snapshot

PROBES = (
    # Each bubble: deck, departure and arrival passages. For 10, probe
    # the lower east shortcut and the upper north passage.
    '3584,5632,-19500',
    '3584,5320,-19450,3584,4920,-19450',
    '3880,5632,-21500,4280,5632,-21500',
    '6008,9100,-20700',  # 9: off centre to miss the raised centre piece
    '9984,-7424,-21500',
    '10280,-7424,-22000,10700,-7424,-22000',
    '9984,-7220,-21500,9984,-6720,-21500',
    '17408,-11008,-22000',
    '17100,-11008,-22000,16700,-11008,-22000',
    '17408,-10700,-22800,17408,-10300,-22800',
)


def play(root, edition, end, stop, *, omit=False, frames=None):
    lines = ROUTE.read_text(encoding='ascii').splitlines()[:stop]
    # Match check_gunga_play: direct launch passes 7 during the council walk.
    if omit:
        require(lines[-1] in ('0 0 0 40 E', '0 0 0 8 E'), f'expected stationary Use at {stop}')
        lines[-1] = lines[-1][:-1] + '-'
    del lines[6]
    lines.append('0 0 0 1100 -')
    (root / 'route.txt').write_text('\n'.join(lines) + '\n', encoding='ascii')
    env = benchmark_env()
    env.update(TPM_MOVER_TRACE=f'7900:{end}:8,22,9,27,10,11,23,24',
               TPM_SURFACE_TRACE=';'.join(PROBES))
    env['WSLENV'] += ':TPM_MOVER_TRACE/w:TPM_SURFACE_TRACE/w'
    args = [str((root / EXE).resolve()), 'GUNGA']
    if edition == 'Base':
        args.append('--original')
    args.extend(['--route', 'route.txt', '--route-frame', str(end)])
    path = (frames or root) / f'{edition}-{stop}{"-omit" if omit else ""}.log'
    (root / BMP).unlink(missing_ok=True)
    # Keep audio diagnostics on stderr from splitting a trace or mission line.
    with path.open('w') as log, path.with_suffix('.err').open('w') as errors:
        proc = subprocess.run(args, cwd=root, env=env, timeout=180, stdout=log,
                              stderr=errors)
    if proc.returncode or not (root / BMP).is_file() or any((root / 'PhantomMenaceNative').glob('*')):
        raise RuntimeError(f'exit {proc.returncode}, capture/save check failed: {path}')
    if frames:
        shutil.copyfile(root / BMP, path.with_suffix('.bmp'))
    trace = defaultdict(dict)
    mission = False
    with path.open(errors='replace') as log:
        for line in log:
            if 'holding player health' in line:
                raise RuntimeError(f'unexpected health override: {line}')
            mission |= 'Mission GUNGA:' in line
            fields = line.split()
            if fields and fields[0] in ('Control', 'Mover', 'Deck', 'Passage'):
                tick, *values = map(int, fields[1:])
                index = 0 if fields[0] == 'Control' else values.pop(0)
                trace[fields[0], index][tick] = tuple(values)
    require(mission == (edition == 'Expanded'), f'{path}: wrong edition')
    return trace


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def switch(trace, tick, button):
    control = trace['Control', 0]
    require(control[tick-9][3:5] == (1, 1) and control[tick][4:6] == (1, button),
            f'expected Use for {button:#x} at {tick-9}, signal at {tick}')
    for mover in button.to_bytes(4, 'little'):
        if not mover:
            continue
        frames = trace['Mover', mover]
        require(frames[tick-1][:2] == (0, -1) and frames[tick][:2] == (0x4000, -1),
                f'{mover}: missing idle to triggered transition at {tick}')
        for step in (1, 60, 120):
            state, pose, drawn, solid, *_ = frames[tick+step]
            require(state & 0xfff == pose == step and drawn > 0 and (solid or mover == 23),
                    f'mover {mover} at {tick+step}: {frames[tick+step]}')


def bubble(trace, tick, button, mover, probe, start, finish, duration):
    switch(trace, tick, button)
    control = trace['Control', 0]
    deck = trace['Deck', probe]
    x, y, z = control[tick][:3]
    require(z == start and deck[tick] == (start, 0), f'{mover}: wrong boarding floor')
    end = tick + duration
    mid = tick + duration // 2
    for t in (mid, end):
        a, b, h = control[t][:3]
        floor, moving = deck[t]
        frame = trace['Mover', mover][t]
        require(frame[1] == t-tick and frame[4] and moving and abs(h-floor) <= 5
                and abs(a-x) <= 32 and abs(b-y) <= 32,
                f'{mover}: lost ride at {t}: {control[t]}, {deck[t]}, {frame}')
    require(min(start, finish) < deck[mid][0] < max(start, finish)
            and deck[end][0] == control[end+1][2] == finish, f'{mover}: wrong travel')
    entry = trace['Passage', probe+1]
    exit_door = trace['Passage', probe+2]
    require(entry[tick+1] == (0,) and entry[mid] == (1,)
            and exit_door[mid] == (1,) and exit_door[end] == (0,),
            f'{mover}: expected entry to close and exit to clear')
    print(f'{button:#x} at {tick}: ride {mover} {start} -> {deck[mid][0]} -> {finish}, '
          'departure closed, arrival cleared')


def lift(trace, tick):
    switch(trace, tick, 9)
    deck = trace['Deck', 3]
    frames = trace['Mover', 9]
    require(deck[tick] == deck[tick+1020] == (-21592, 0) and deck[tick+220] == (-20824, 1)
            and frames[tick+820][1] < frames[tick+225][1] == 225
            and frames[tick+1020][:2] == (0, -1),
            'timed lift did not rise 768 and return')
    # The player jumps onto the already rising platform.
    for t in (tick+126, tick+220):
        require(frames[t][4] and abs(trace['Control', 0][t][2]-deck[t][0]) <= 5,
                f'lift 9 lost rider at {t}')
    require(-21592 < deck[tick+126][0] < -20824, 'missing partial lift')
    print(f'9 at {tick}: deck -21592 -> -20824 -> -21592, rider aboard during ascent')


def missing(trace, positive, tick, end, button, probe):
    control = trace['Control', 0]
    require(control[tick-10] == positive['Control', 0][tick-10],
            f'{button:#x}: approach changed before omitted Use')
    movers = [i for i in button.to_bytes(4, 'little') if i]
    start = positive['Deck', probe][tick-10]
    for t in range(tick-9, end+1):
        require(control[t][3:6] == (0, 0, 0) and trace['Deck', probe][t] == start
                and all(trace['Mover', i][t][:2] == (0, -1) for i in movers),
                f'{button:#x}: unexpected press or movement without Use at {t}')
    print(f'{button:#x}: omitted Use, movers {movers} idle through {end}')


def check(root, edition, frames=None):
    print(edition)
    # Release controls after Use: the normal route walks off 8 and 10 early.
    for stop, tick, button, mover, probe, start, finish, duration in (
        (44, 8480, 0x1608, 8, 0, -19584, -21632, 900),
        (74, 12100, 0x0A1B, 10, 4, -22144, -21632, 600),
        (108, 16230, 0x18170B, 11, 7, -22144, -22912, 450),
    ):
        end = tick + duration + 1
        result = play(root, edition, end, stop, frames=frames)
        bubble(result, tick, button, mover, probe, start, finish, duration)
        missing(play(root, edition, end, stop, omit=True, frames=frames), result, tick, end, button, probe)
        if mover == 11:
            # The run to 11 includes the jump onto timed lift 9 and its return.
            lift(result, 9910)
            missing(play(root, edition, 10930, 52, omit=True, frames=frames), result, 9910, 10930, 9, 3)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--frames', type=Path, help='keep ride images and logs in a new directory')
    frames = parser.parse_args().frames
    if frames:
        frames.mkdir(parents=True)
    with TemporaryDirectory(dir='native/build', prefix='gunga-later-') as folder:
        root = Path(folder)
        snapshot(root)
        print('level.exe', sha256(root / EXE))
        for ext in ('LVL', 'VRJ', 'VRM'):
            path = DISC / f'GUNGA.{ext}'
            shutil.copyfile(path, root / path)
        mission = BUILT / 'GUNGA.MIS'
        shutil.copyfile(mission, root / mission)
        for edition in ('Base', 'Expanded'):
            check(root, edition, frames)
