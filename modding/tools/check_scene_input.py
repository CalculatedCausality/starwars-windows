"""From repository root: nice -n 10 python3 -IB modding/tools/check_scene_input.py

Use the EU speech image: without it, dialogue uses text timeouts and the
opening ends earlier. All generated saves and screenshots are private.
"""
import argparse
from pathlib import Path
import shutil
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

from PIL import Image, ImageChops

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_menu_load import fingerprint
from check_population import EXE, benchmark_env, sha256, snapshot
from check_story import HEADER_SIZE

LAST = 930
RELEASE = 896
START = 928
ARRIVAL = 947
GATE = (-1241, 7054, -22016)
SLOT = EXE.with_name('menu-test.sav')
OLD = 'c01032009d748b5d2b53de36838c60152ec2f146b48d2d2473216577cccce05f'


def prepare(root, private_exe, expected):
    assets = ['disc/Star Wars - Episode I - The Phantom Menace (Europe).bin',
              'modding/built/FEDSHIP.LVL', 'modding/built/FEDSHIP.MIS',
              'modding/extracted/FEDSHIP.VRJ', 'modding/extracted/FEDSHIP.VRM']
    if private_exe:
        (root / EXE).parent.mkdir(parents=True)
        shutil.copyfile(private_exe, root / EXE)
        assets.extend(['disc/SLES_020.34', 'modding/extracted/FRONT.VRM',
                       'modding/extracted/TPAGE1.BTP', 'modding/extracted/ETITLE.VRM'])
    else:
        snapshot(root)
    digest = sha256(root / EXE)
    if expected and digest != expected:
        raise ValueError(f'Build changed to {digest}; no Windows process started')
    print('FEDSHIP', private_exe or EXE, digest, flush=True)
    for src in assets:
        dst = root / src
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, dst)
    # No steering or Use. The first two samples are neutral in both runs.
    # Two more held samples after arrival prove movement resumes.
    held_route(root, ARRIVAL + 2)
    (root / 'idle.txt').write_text(f'0 0 0 {LAST + 1} I\n')


def held_route(root, last):
    (root / 'run.txt').write_text(f'0 0 0 2 I\n0 0 0 {last-2} WRI\n')


def run(root, *args):
    env = benchmark_env()
    env.update(TPM_DIALOG_TRACE='1', WSLENV='LOCALAPPDATA/w:TPM_DIALOG_TRACE/w')
    proc = subprocess.run([str(root / EXE), *args], cwd=root, env=env, timeout=90,
                          capture_output=True, text=True, errors='replace')
    log = proc.stdout + proc.stderr
    print(*args, 'exit', proc.returncode, flush=True)
    if proc.returncode or 'EU disc image unavailable' in log or 'Speech 543:' not in log:
        raise RuntimeError(log[-1200:])
    return log


def ownership(log, frame, legacy=False):
    # TalkInput samples before dialogue and actors. Script 4 claims priority
    # five on CAMERA_SCENE and releases on CAMERA -1 in the 895th update.
    rows = {}
    for line in log.splitlines():
        if line.startswith('TalkInput '):
            f = line.split()
            rows[int(f[1])] = tuple(int(f[i]) for i in (3, 5, 7, 8, 9, 13, 15, 17))
    if list(rows) != list(range(1, frame + 1)):
        raise ValueError('Incomplete TalkInput trace')
    for t, row in rows.items():
        owner, priority, on, asks, text, mode, camera, taken = row
        held = 2 <= t < RELEASE
        if (owner, priority, taken) != (4 * held, 5 * held, int(held and not legacy)):
            raise ValueError(f'Wrong input ownership at {t}: {row}')
        # Historical controls reached the scripted transfer before release.
        expected_mode = 4 if legacy and t == 672 else 1
        if 640 <= t < RELEASE and (mode != expected_mode or asks or camera != (9 if t < 698 else 10)):
            raise ValueError(f'Wrong player handoff or fixed camera at {t}: {row}')
        if t >= RELEASE and camera != -1:
            raise ValueError(f'Scene override persisted at {t}: {row}')
    for t, expected in ((700, (1, 0, 49)), (830, (0, 0, 49)),
                        (837, (1, 0, 71)), (895, (0, 0, 71))):
        if t <= frame and rows[t][2:5] != expected:
            raise ValueError(f'Wrong dialogue at {t}: {rows[t]}')
    return rows


def play(root, name, frame):
    log = run(root, 'FEDSHIP', '--route', f'{name}.txt', '--route-frame', str(frame))
    if f'Frame {frame} scripted ' not in log:
        raise RuntimeError(log[-800:])
    ownership(log, frame)
    views = {}
    for line in log.splitlines():
        if line.startswith('View '):
            f = line.split()
            views[int(f[1])] = tuple(map(int, f[3:11])) + tuple(map(float, f[11:16]))
    if list(views) != list(range(1, frame + 1)):
        raise ValueError('Incomplete View trace')
    bmp = root / 'native/build/level.bmp'
    with Image.open(bmp) as image:
        rgb = image.convert('RGB')
    bmp.unlink()
    if not rgb.getbbox():
        raise ValueError('Blank capture')
    return views, rgb


def historical(data, legacy=True):
    # Both pre-fade recordings transferred instantly. Before talk owned
    # the pad (c0103200), held input reached the gate at 672 instead of 928.
    header = bytearray(data[:HEADER_SIZE])
    frames = bytearray(data[HEADER_SIZE:-4])
    struct.pack_into('<3h', header, 24, 3712, 10823 if legacy else 12913, -22016)
    struct.pack_into('<i', header, 36, 13 if legacy else 16)
    # Both old versions also predate the Expanded starting ammo grant.
    clear = 4 | 8 | (16 if legacy else 0)
    frames[6::8] = bytes(b & ~clear for b in frames[6::8])
    return header + frames + struct.pack('<I', fingerprint(header) ^ fingerprint(frames))


def transfer(log, rows, start, timed):
    # TalkInput sees the incoming mode; Fade sees the end of the same tick.
    trace = [line.split() for line in log.splitlines() if line.startswith('Fade ')]
    if [int(f[1]) for f in trace] != list(range(1, len(rows) + 1)):
        raise ValueError('Incomplete Fade trace')
    arrival = ARRIVAL if timed else start
    if rows[start][5] != 4 or log.count('PLAYER_ACT arrived') != int(len(rows) >= arrival):
        raise ValueError(f'Wrong transfer at {start}')
    for t, f in enumerate(trace, 1):
        mode, direction, light, hold, x, y, z = (int(f[i]) for i in (3, 5, 7, 9, 11, 12, 13))
        if timed and t >= start:
            outgoing = t < arrival
            i = t - (start if outgoing else arrival)
            dark = max(0, 30 - 2*i)
            sign = int(i < 18)
            expected = (3, -sign, dark) if outgoing else (1, sign, 32-dark)
            if ((mode, direction, light) != expected or hold != max(0, i-15)
                    or (outgoing and (x, y, z) != GATE)):
                raise ValueError(f'Wrong fade at {t}: {f}')
        elif (direction, light, hold) != (0, 32, 0):
            raise ValueError(f'Unexpected dimming at {t}: {f}')
        if t == arrival and (mode, x, y, z) != (1, 3712, 12928, -22016):
            raise ValueError(f'Wrong arrival at {t}: {f}')
        if t < len(rows) and rows[t+1][5] != mode:
            raise ValueError(f'Player mode changed between ticks {t} and {t+1}')
    return trace


def timed_replay(root, last):
    args = ('FEDSHIP', '--route', 'run.txt', '--route-frame', str(last), '--test-route-save')
    log = run(root, *args)
    recorded = ownership(log, last)
    fades = transfer(log, recorded, START, True)
    slot = root / SLOT
    data = slot.read_bytes()
    if (len(data) != HEADER_SIZE + 8*last + 4 or
            struct.unpack_from('<5I', data) != (0x504d0002, 0, 0, 0, last)):
        raise ValueError('Unexpected v2 save')
    combo = data[HEADER_SIZE+6:-4:8]
    if [t for t, b in enumerate(combo, 1) if b & 4] != [1]:
        raise ValueError('Expected starting scatter ammo only on the first frame')
    if [t for t, b in enumerate(combo, 1) if b & 8] != [START]:
        raise ValueError('COMBO_FADE must mark only the transition at 928')
    marked = [t for t, b in enumerate(combo, 1) if b & 16]
    if marked != list(range(2, RELEASE)):
        raise ValueError('COMBO_TALK_INPUT did not match the owned frames')
    controls = [data[i:i+3] for i in range(HEADER_SIZE, len(data)-4, 8)]
    if controls != [bytes(3)] * 2 + [bytes((0, 1, 16))] * (last-2):
        raise ValueError('Expected raw forward and Run throughout the scene and release')
    log = run(root, '--test-load')
    rows = ownership(log, last)
    if rows != recorded or transfer(log, rows, START, True) != fades:
        raise ValueError('New replay changed input ownership, dialogue or fade')
    message = f'Restored {last} ticks:'
    if last == LAST:
        message += f' {GATE[0]},{GATE[1]},{GATE[2]} health 100 actors 10'
    if message not in log or slot.read_bytes() != data:
        raise ValueError(f'Replay mismatch: {log[-500:]}')
    print(message, 'timed fade matched')
    return data, recorded


def replay(root, legacy_exe):
    data, recorded = timed_replay(root, LAST)
    slot = root / SLOT
    old = historical(data)
    if legacy_exe:
        with TemporaryDirectory(dir=root, prefix='legacy-') as tmp:
            legacy = Path(tmp)
            prepare(legacy, legacy_exe, OLD)
            run(legacy, 'FEDSHIP', '--route', 'run.txt', '--route-frame', str(LAST), '--test-route-save')
            actual = (legacy / SLOT).read_bytes()
            if actual != old:
                raise ValueError('Reconstructed replay differs from c0103200')
            old = actual
            print('Matched the genuine c0103200 v2 save byte for byte')
    for start, raw, y, actors in ((START, historical(data, legacy=False), 12913, 16),
                                  (672, old, 10823, 13)):
        slot.write_bytes(raw)
        log = run(root, '--test-load')
        weapon = next(line for line in log.splitlines() if line.startswith('Weapon '))
        if int(weapon.split()[10]) != 0:
            raise ValueError('An older save gained scatter ammo on load')
        rows = ownership(log, LAST, legacy=start == 672)
        transfer(log, rows, start, False)
        if start == START and any(rows[t] != recorded[t] for t in range(1, start+1)):
            raise ValueError('Talk-owned replay diverged before the gate')
        message = f'Restored {LAST} ticks: 3712,{y},-22016 health 100 actors {actors}'
        if message not in log or slot.read_bytes() != raw:
            raise ValueError(f'Replay mismatch: {log[-500:]}')
        print(message, 'taken at 700:', rows[700][-1])


def check(root, args):
    prepare(root, args.private_exe, args.expected_sha256)
    for frame in (LAST, 700, 895):
        idle, a = play(root, 'idle', frame)
        held, b = play(root, 'run', frame)
        for t in range(1, min(frame + 1, RELEASE)):
            if idle[t] != held[t]:
                raise ValueError(f'Scene diverged at {t}: {idle[t]} vs {held[t]}')
            if t >= 640 and held[t][:3] != (-1215, 6226, -22016):
                raise ValueError(f'Player moved while owned at {t}: {held[t]}')
        if frame == LAST:
            if (idle[RELEASE][:3] != (-1215, 6226, -22016) or
                    held[RELEASE][:3] != (-1215, 6231, -22016) or
                    any(held[t][:3] != GATE for t in range(927, LAST+1))):
                raise ValueError(f'Wrong release: {idle[RELEASE]} {held[RELEASE]} {held[LAST]}')
            for t in (640, 697, 700, 830, 895, 896, 927, 928, LAST):
                print(t, 'idle', idle[t][:3], 'run', held[t][:3], 'camera', held[t][7])
        if a.size != b.size or bool(ImageChops.difference(a, b).getbbox()) != (frame == LAST):
            raise ValueError(f'Unexpected capture comparison at {frame}')
    held, _ = play(root, 'run', ARRIVAL + 2)
    if (any(held[t][:3] != GATE for t in range(927, ARRIVAL)) or
            [held[t][:3] for t in range(ARRIVAL, ARRIVAL+3)] !=
            [(3712, y, -22016) for y in (12928, 12923, 12913)]):
        raise ValueError('Wrong gate wait, arrival or resumed movement')
    replay(root, args.legacy_exe)
    print('FEDSHIP: ownership 2..895, movement at 896, arrival 947, captures and three v2 replays passed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--expected-sha256')
    parser.add_argument('--private-exe', type=Path, help='use a pinned experimental build')
    parser.add_argument('--legacy-exe', type=Path, help='verify fixture against c0103200')
    options = parser.parse_args()
    if options.private_exe and not options.expected_sha256:
        parser.error('--private-exe requires --expected-sha256')
    with TemporaryDirectory(dir='native/build', prefix='scene-input-') as folder:
        check(Path(folder).resolve(), options)
