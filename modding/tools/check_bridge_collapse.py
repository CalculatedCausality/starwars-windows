"""WSL: nice -n 10 python3 -IB modding/tools/check_bridge_collapse.py [--frames DIR]

Use native audio for dialogue timing. Run the campaign approach, replay
the recorded inputs and compare with an unmodified private editor copy.
"""
import argparse
from pathlib import Path
from shutil import copyfile
from struct import unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from save_version import SAVE_VERSION
from check_dialogue_play import SAVE
from check_editor_play import DISC, EDITED, checksum
from check_population import EXE, benchmark_env, sha256, snapshot
from level import Level
from native_fixture import stage_audio

ROUTE = Path('native/routes/GARDEN.txt')
LAST = 860
# Stable approach, near ramp, centre and companion section.
PROBES = '-7520,-9500,-24148;-7520,-9350,-24148;-7520,-9120,-24148;-7370,-8660,-24148'
SIDE = ['--route-view', '-6200', '-9410', '-23920', '-68', '-30']


def require(ok, reason):
    if not ok:
        raise RuntimeError(reason)


def prepare(root):
    stage_audio(root)
    for path in (ROUTE, DISC/'GARDEN.LVL', DISC/'GARDEN.VRJ', DISC/'GARDEN.VRM'):
        (root/path.parent).mkdir(parents=True, exist_ok=True)
        copyfile(path, root/path)


def controller(folder):
    level = Level((folder/'GARDEN.LVL').read_bytes())
    actor = level.actors[2]
    require(actor['name'] == 'inviso' and actor['script'] == 4, 'missing invisible bridge actor')
    table = level.u32(9)//4
    start, end = level.u32(table+4), level.u32(table+5)
    require(start < end <= len(level.g), 'invalid bridge script bounds')
    return actor, level.g[start:end]


def editor_copy(root, edition, name='GARDEN'):
    require(edition == 'Base', 'expected Base campaign')
    folder = root/EDITED/'base'/name
    folder.mkdir(parents=True, exist_ok=True)
    level = root/DISC/f'{name}.LVL'
    copyfile(level, folder/level.name)
    pair = checksum(level.read_bytes()) + ' ' + checksum(b'')
    # The editor compares the exact receipt bytes, including LF on Windows.
    (folder/'source.txt').write_bytes(
        f'{edition} {name}\nSource {pair}\nEdited {pair}\n'.encode('ascii'))
    return folder


def run(root, tick, mode, view=(), route=ROUTE):
    env = benchmark_env()
    env.update(TPM_MOVER_TRACE=f'1:{tick}:1,2,4', TPM_SURFACE_TRACE=PROBES, TPM_DIALOG_TRACE='1')
    env['WSLENV'] += ':TPM_MOVER_TRACE/w:TPM_SURFACE_TRACE/w:TPM_DIALOG_TRACE/w'
    args = ['GARDEN', '--original']
    args += ['--route', route.as_posix(), '--route-frame', str(tick), *view]
    if mode in ('replay', 'waterfall'):
        args = ['--test-load' if mode == 'replay' else '--test-waterfall']
    elif mode == 'save':
        args.append('--test-route-save')
    else:
        args.append('--play-edited')
    proc = subprocess.run([str((root/EXE).resolve()), *args], cwd=root, env=env,
                          capture_output=True, text=True, errors='replace', timeout=120)
    log = proc.stdout + proc.stderr
    require(proc.returncode == 0, f'Base {args}: exit {proc.returncode}\n{log[-900:]}')
    require(not (root/'PhantomMenaceNative').exists(), 'unexpected ordinary save directory')
    require('Mission GARDEN:' not in log, 'unexpected mission')
    marker = {'save': f'Saved route at tick {tick}', 'replay': f'Restored {tick} ticks:',
              'waterfall': 'Waterfall: fall ',
              'editor': 'Playing edited Base GARDEN'}[mode]
    require(marker in log and 'audio disabled' not in log, f'{marker} or speech missing')
    if mode == 'waterfall':
        require(f'Restored {tick} ticks:' in log, 'wrong river save')
        print(next(s for s in log.splitlines() if s.startswith(marker)), flush=True)
    return [s for s in log.splitlines() if s.startswith(('Control ', 'Mover ', 'Deck ', 'Speech '))]


def verify(trace):
    control, mover, deck, speech = {}, {}, {}, []
    for line in trace:
        kind, frame, *values = line.split()
        if kind == 'Speech':
            speech.append(int(frame.rstrip(':')))
            continue
        t = int(frame)
        row = tuple(map(int, values))
        if kind == 'Control':
            control[t] = row
        else:
            (mover if kind == 'Mover' else deck)[t, row[0]] = row[1:]
    require(speech[:5] == [545, 546, 1261, 547, 1260], f'unexpected dialogue {speech}')
    require(control[1][1] < -15000 and control[614][1] < -9500 and control[LAST][1] > -7800,
            'did not approach and cross the bridge')
    require(all(mover[t, 4][0] == 0 for t in range(1, LAST+1)), 'unrelated slide triggered')
    for signal, start, length, drawn, solid in ((1, 614, 225, 204, 192), (2, 669, 120, 28, 23)):
        end = start + length
        require(all(mover[t, signal][:2] == (0, -1) for t in range(1, start))
                and mover[start, signal][:2] == (16384, -1), f'wrong trigger #{signal}')
        active = [mover[t, signal] for t in range(start+1, end)]
        require([row[1] for row in active] == list(range(1, length))
                and active[0][2:4] == (drawn, solid)
                and control[start][-1] - control[start+1][-1] == drawn
                and active[-1][-1] < active[0][-1] - 1000, f'geometry #{signal}')
        require(any(row[4] for row in active), f'player never supported by #{signal}')
        require(all(mover[t, signal][:4] == (length, -1, 0, 0) for t in range(end, LAST+1)),
                f'geometry or collision remained on #{signal}')
    require(all(deck[t, 0] == (-24576, 0) for t in range(1, LAST+1)), 'approach moved')
    for i in range(1, 4):
        before, after = deck[1, i], deck[LAST, i]
        require(before[1] == after[1] == 0 and -65536 < after[0] <= before[0]-600
                and deck[723, i][1], f'probe {i}: missing deck transition {before} -> {after}')
    return [(deck[1, i][0], deck[LAST, i][0]) for i in range(1, 4)]


def check(root, frames=None):
    print('level.exe SHA256:', sha256(root/EXE), flush=True)
    folder = editor_copy(root, 'Base')
    require(controller(root/DISC) == controller(folder), 'editor changed bridge controller')
    trace = run(root, LAST, 'save')
    drops = verify(trace)
    saved = (root/SAVE).read_bytes()
    require(unpack_from('<5I', saved) == (SAVE_VERSION, 3, 1, 0, LAST), 'expected Base GARDEN save')
    require(run(root, LAST, 'replay') == trace and (root/SAVE).read_bytes() == saved,
            'Base: replay differs')
    require(run(root, LAST, 'editor') == trace, 'Base: editor differs')
    print(f'Base: #1 614–839, #2 669–789; ground {drops}; replay and editor match', flush=True)
    if frames:
        from PIL import Image
        frames.mkdir(parents=True, exist_ok=True)
        for tick, view in ((610, ()), (650, SIDE), (700, SIDE), (760, SIDE), (850, SIDE), (690, ())):
            part = run(root, tick, 'editor', view)
            require(part == trace[:len(part)] and any(s.startswith(f'Control {tick} ') for s in part),
                    f'capture diverged at {tick}')
            with Image.open(root/'native/build/level.bmp') as image:
                image.save(frames/f'Base-{tick}.png')
    # Stop before the jump. The bridge drops us safely into the river.
    river = Path('river.txt')
    approach = (root/ROUTE).read_text().splitlines()[:4]
    (root/river).write_text('\n'.join(approach + ['0 0 0 360 -']) + '\n')
    run(root, 765, 'save', route=river)
    swim = (root/SAVE).read_bytes()
    run(root, 765, 'waterfall')
    require((root/SAVE).read_bytes() == swim, 'fall changed river save')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--frames', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(dir='native/build', prefix='bridge-') as tmp:
        root = Path(tmp)
        snapshot(root)
        prepare(root)
        check(root, args.frames)
