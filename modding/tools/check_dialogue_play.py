"""After native/build.sh: nice -n 10 python3 -IB modding/tools/check_dialogue_play.py

Run the Base campaign from the repository root on WSL with native audio.
Use --edited-only to run just the private reply-operand swap.
"""
import argparse
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from save_version import SAVE_VERSION
from check_population import EXE, benchmark_env, sha256, snapshot
from level import Level
from level_names import CAMPAIGN
from native_fixture import rebuild_world, stage_audio

DISC = Path('modding/extracted')
SAVE = Path('native/build/menu-test.sav')
ROUTE = Path('native/routes/ESPA.txt')
# Watto, actor 0, script 33 steps 258 and 322. Values are text IDs, not clips.
OPTIONS = {227: (28, 30, 29), 231: (32, 33, 34)}
# Next spoken line: credits refused, coil offer, follow me; accepted,
# keep the coil, two converters. Only some of these start another question.
RESULT = {28: 229, 30: 231, 29: 245, 32: 233, 33: 230, 34: 232}


def require(ok, message, log):
    if not ok:
        events = [s for s in log.splitlines() if s.startswith(('Dialogue ', 'Speech ', 'Route '))]
        raise RuntimeError(f'{message}\n' + '\n'.join(events[-22:]) + '\n' + log[-600:])


def run(root, *args):
    env = benchmark_env()
    env['TPM_DIALOG_TRACE'] = '1'
    env['WSLENV'] += ':TPM_DIALOG_TRACE/w'
    proc = subprocess.run([str((root / EXE).resolve()), *args], cwd=root, env=env,
                          capture_output=True, text=True, errors='replace', timeout=180)
    log = proc.stdout + proc.stderr
    require(not proc.returncode, f'Base {args}: exit {proc.returncode}', log)
    require(not (root / 'PhantomMenaceNative').exists(), 'ordinary save directory created', log)
    require('Loading modding/extracted/ESPA.LVL' in log and 'Mission ESPA:' not in log, 'wrong mission', log)
    require('audio disabled' not in log, 'missing native audio', log)
    return log


def trace(log):
    return [s for s in log.splitlines() if s.startswith(('Dialogue ', 'Speech '))]


def record(root, lines, tick, replay=False):
    (root / ROUTE).write_text('\n'.join(lines + ['0 0 0 18000 -']) + '\n', encoding='ascii')
    log = run(root, 'ESPA', '--route', ROUTE.as_posix(), '--route-frame',
              str(tick), '--test-route-save')
    require(f'Saved route at tick {tick}' in log.splitlines(), 'route did not finish', log)
    data = (root / SAVE).read_bytes()
    require(struct.unpack_from('<5I', data) == (SAVE_VERSION, CAMPAIGN.index('ESPA'), 1, 0, tick),
            'wrong save version, level, edition or input count', log)
    if replay:
        # A fresh process has no route and must reproduce every input edge.
        loaded = run(root, '--test-load')
        require(f'Restored {tick} ticks:' in loaded and 'Route 1 tick' not in loaded,
                'no successful replay', loaded)
        require(trace(loaded) == trace(log) and (root / SAVE).read_bytes() == data,
                'replay changed the dialogue, speech or save', loaded)
    return log


def ready(log, clips, prompt, at=0, options=OPTIONS):
    replies = ''.join(f' {i}:{clips[i]}' for i in options[prompt])
    pattern = (rf'^Dialogue (\d+) prompt {prompt}:{clips[prompt]} ready 1 at {at} '
               rf'chosen -1 taken 0 replies{replies}$')
    match = re.search(pattern, log, re.M)
    require(match, f'expected unanswered #{prompt} at {at}', log)
    return int(match[1])


def outcome(log, clips, prompt, index, confirm, options=OPTIONS):
    answer = options[prompt][index]
    # Script destinations follow the slot, even after editing its line.
    result = RESULT[OPTIONS[prompt][index]]
    require(re.search(rf'^Dialogue {confirm + 1} prompt {prompt}:\d+ ready \d at {index} '
                      rf'chosen {index} taken [01] replies ', log, re.M),
            f'confirmation did not choose #{answer}', log)
    speech = [int(i) for i in re.findall(r'^Speech (\d+): [1-9]\d* frames', log, re.M)]
    expected = [clips[i] for i in (prompt, answer, result)]
    require(any(speech[i:i+3] == expected for i in range(len(speech) - 2)),
            f'expected spoken #{prompt} -> #{answer} -> #{result} ({expected})', log)
    if result in (229, 230, 231):
        require(f'prompt {result}:{clips[result]} ' in log, f'missing question #{result}', log)
    else:
        require(re.search(r'^Dialogue \d+ ended$', log.split(f'Dialogue {confirm+1} ')[-1], re.M),
                'question did not close', log)
    return answer, result


def approach():
    source = ROUTE.read_text(encoding='ascii').splitlines()
    # Follow the campaign through the shop greeting. Choose each reply
    # separately once Watto's answers appear.
    marker = source.index('5243 -4256 100 190 RE')
    prefix = source[:marker + 4]
    if prefix[-3:] != ['0 0 0 850 E', '0 0 0 23 L', '0 0 0 45 E']:
        raise ValueError('ESPA shop approach changed; check the route before branching')
    return prefix


def swap_replies(path):
    data = bytearray(path.read_bytes())
    table, = struct.unpack_from('<I', data, 36)
    script, = struct.unpack_from('<I', data, table + 4 * 33)
    first = script + 12
    for step, old, new in ((259, 28, 30), (262, 30, 28)):
        pos = first + 4 * step
        jump, opcode, line = struct.unpack_from('<BBH', data, pos)
        if (jump, opcode & 127, line) != (3, 57, old):
            raise ValueError(f'unexpected Watto reply at step {step}')
        struct.pack_into('<H', data, pos + 2, new)
    path.write_bytes(data)


def check(root, clips, edited=False):
    options = {227: (30, 28, 29)} if edited else OPTIONS
    prefix = approach()
    probe = record(root, prefix, 16500)
    start = re.search(rf'^Route {len(prefix)+1} tick (\d+) ', probe, re.M)
    require(start, 'did not reach Watto', probe)
    tick = int(start[1])
    for prompt in options:
        # Route ticks are zero-based;
        # dialogue frames count ticks already executed.
        when = max(tick, ready(probe, clips, prompt, options=options)) + 5
        prefix = prefix + [f'0 0 0 {when-tick} -']
        for index, key in enumerate(('-', 'D') if edited else ('-', 'D', 'U')):
            # Up wraps from the first reply to the last. Hold briefly to
            # test that a held direction doesn't repeatedly advance.
            branch = prefix + [f'0 0 0 3 {key}', '0 0 0 3 -']
            confirm = when + 6
            if prompt == 231 and index == 1:
                mid = record(root, branch, confirm, replay=True)
                ready(mid, clips, prompt, index)
                require(trace(mid)[-1].startswith('Dialogue ') and
                        'ready 1 at 1 chosen -1 taken 0' in trace(mid)[-1],
                        'save did not stop on the second unanswered reply', mid)
                print(f'Base: v2 replay at #{prompt}, second reply, tick {confirm}', flush=True)
            branch.append('0 0 0 1 ' + ('N' if index == 2 else 'O'))
            log = record(root, branch, confirm + 600, replay=prompt == 231)
            ready(log, clips, prompt, index, options)
            answer, result = outcome(log, clips, prompt, index, confirm, options)
            spoken = [clips[i] for i in (prompt, answer, result)]
            print(f'Base tick {confirm}: #{prompt} -> #{answer} -> #{result}, clips {spoken}', flush=True)
            if edited:
                continue
            if answer == 30:
                coil = branch, confirm + 1, log
        if prompt == 227 and not edited:
            prefix, tick, probe = coil


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--edition', choices=('Base',), default='Base')
    parser.add_argument('--edited-only', action='store_true')
    args = parser.parse_args()
    with TemporaryDirectory(dir='native/build', prefix='dialogue-') as folder:
        root = Path(folder)
        snapshot(root)
        print('level.exe SHA256:', sha256(root / EXE), flush=True)
        (root / ROUTE.parent).mkdir(parents=True)
        for ext in ('LVL', 'VRJ', 'VRM'):
            path = DISC / f'ESPA.{ext}'
            shutil.copyfile(path, root / path)
        stage_audio(root)
        level = root / DISC / 'ESPA.LVL'
        clips = [i for i, _ in Level(level.read_bytes()).texts()]
        if args.edited_only:
            swap_replies(level)
            rebuild_world(root)
            print('Private ESPA script 33: swapped replies at steps 259 and 262', flush=True)
        check(root, clips, args.edited_only)


if __name__ == '__main__':
    main()
