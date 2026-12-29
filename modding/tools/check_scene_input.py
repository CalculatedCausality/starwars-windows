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
    (root / 'run.txt').write_text(f'0 0 0 2 I\n0 0 0 {LAST-2} WRI\n')
    (root / 'idle.txt').write_text(f'0 0 0 {LAST + 1} I\n')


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


def historical(data):
    # Reproduce the c0103200 route recording without retaining a binary save.
    # Held controls are identical. Early movement reached the transfer at
    # tick 672 instead of 928, changing final Y and the live actor count.
    header = bytearray(data[:HEADER_SIZE])
    frames = bytearray(data[HEADER_SIZE:-4])
    struct.pack_into('<h', header, 26, 10823)
    struct.pack_into('<i', header, 36, 13)
    frames[6::8] = bytes(b & ~16 for b in frames[6::8])
    return header + frames + struct.pack('<I', fingerprint(header) ^ fingerprint(frames))


def replay(root, legacy_exe):
    args = ('FEDSHIP', '--route', 'run.txt', '--route-frame', str(LAST), '--test-route-save')
    recorded = ownership(run(root, *args), LAST)
    slot = root / SLOT
    data = slot.read_bytes()
    if (len(data) != HEADER_SIZE + 8*LAST + 4 or
            struct.unpack_from('<5I', data) != (0x504d0002, 0, 0, 0, LAST)):
        raise ValueError('Unexpected v2 save')
    marked = [t for t, b in enumerate(data[HEADER_SIZE+6:-4:8], 1) if b & 16]
    if marked != list(range(2, RELEASE)):
        raise ValueError('COMBO_TALK_INPUT did not match the owned frames')
    controls = [data[i:i+3] for i in range(HEADER_SIZE, len(data)-4, 8)]
    if controls != [bytes(3)] * 2 + [bytes((0, 1, 16))] * (LAST-2):
        raise ValueError('Expected raw forward and Run throughout the scene and release')
    old = historical(data)
    if legacy_exe:
        with TemporaryDirectory(dir=root, prefix='legacy-') as tmp:
            legacy = Path(tmp)
            prepare(legacy, legacy_exe, OLD)
            run(legacy, *args)
            actual = (legacy / SLOT).read_bytes()
            if actual != old:
                raise ValueError('Reconstructed replay differs from c0103200')
            old = actual
            print('Matched the genuine c0103200 v2 save byte for byte')
    for legacy, raw, y, actors in ((False, data, 12913, 16), (True, old, 10823, 13)):
        if legacy:
            slot.write_bytes(raw)
        log = run(root, '--test-load')
        rows = ownership(log, LAST, legacy)
        if not legacy and rows != recorded:
            raise ValueError('New replay changed input ownership or dialogue')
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
                    held[928][:3] != (3712, 12928, -22016) or
                    held[LAST][:3] != (3712, 12913, -22016)):
                raise ValueError(f'Wrong release: {idle[RELEASE]} {held[RELEASE]} {held[LAST]}')
            for t in (640, 697, 700, 830, 895, 896, 927, 928, LAST):
                print(t, 'idle', idle[t][:3], 'run', held[t][:3], 'camera', held[t][7])
        if a.size != b.size or bool(ImageChops.difference(a, b).getbbox()) != (frame == LAST):
            raise ValueError(f'Unexpected capture comparison at {frame}')
    replay(root, args.legacy_exe)
    print('FEDSHIP: ownership 2..895, movement at 896, captures and both v2 replays passed')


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
