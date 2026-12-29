"""From the repo root after native/build.sh: nice -n 10 python3 -IB modding/tools/check_pod_play.py

Silent standalone checks and campaign checks with disc speech. Each case owns
its executable, captures and save slot. Never stage editor maps or overrides.
"""
from pathlib import Path
import re
from shutil import copyfile
from struct import pack, unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
import campaign_missions
from check_population import EXE, benchmark_env, sha256, snapshot
from check_story import entry, rating_entry
from level import Level
from level_names import CAMPAIGN

EXTRACTED = Path('modding/extracted')
ROUTE = Path('native/routes/RACE.txt')
IMAGE = Path('disc/Star Wars - Episode I - The Phantom Menace (Europe).bin')
TRANSITION = ('RACE', '--route', str(ROUTE), '--test-transition')
FRAMES = ('grid', 'pause', 'straight', 'bend', 'canyon', 'return', 'result')
MAUL = CAMPAIGN.index('MAUL')


def stage(root):
    snapshot(root)
    (root / ROUTE.parent).mkdir()
    copyfile(ROUTE, root / ROUTE)
    for name in ('FEDSHIP', 'RACE', 'MAUL'):
        for ext in ('LVL', 'VRM', 'VRJ'):
            src = EXTRACTED / f'{name}.{ext}'
            copyfile(src, root / src)
        # Expanded uses the extracted arena and desert plus standalone MIS
        # scripts. Generate the pack defaults; Base must ignore both scripts.
        if name != 'FEDSHIP':
            level = Level((root / EXTRACTED / f'{name}.LVL').read_bytes())
            script = campaign_missions.build(name, level)
            (root / 'modding/built' / f'{name}.MIS').write_text(script, encoding='ascii')


def run(root, *args, refusal=None):
    proc = subprocess.run([str(root / EXE), *args], cwd=root, env=benchmark_env(),
                          timeout=240, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          text=True, errors='replace')
    log = proc.stdout
    print(args[:2], 'exit', proc.returncode, flush=True)
    if (proc.returncode != int(refusal is not None) or
            (refusal and (refusal not in log or 'Loading ' in log or 'Podrace:' in log)) or
            (not refusal and 'Failed line ' in log)):
        raise RuntimeError(f'Expected {refusal or "success"}\n{log[-2200:]}')
    return log


def check_frames(root, log):
    if ('Podrace: 7 pods, 3 laps,' not in log or
            not re.search(r'^Podrace keys: [1-9]\d* boost, [1-9]\d* hot, [1-9]\d* behind, '
                          r'6 rivals, place 1$', log, re.M) or
            log.count('Podrace controls, pause, restart, finish and exit passed') != 1):
        raise RuntimeError(log[-2200:])
    hashes = set()
    for name in FRAMES:
        path = root / EXE.with_name(f'pod-{name}.bmp')
        data = path.read_bytes()
        if (len(data) != 54 + 1280*720*3 or data[:2] != b'BM' or
                unpack_from('<4I2H', data, 10) != (54, 40, 1280, 720, 1, 24) or
                len(set(data[54::303])) < 8):
            raise ValueError(f'Invalid or blank capture: {path.name}')
        hashes.add(sha256(path))
    if len(hashes) != len(FRAMES):
        raise ValueError('Repeated race frames')


def standalone(root):
    for name in ('RACE.LVL', 'RACE.VRM', 'RACE.VRJ', 'FRONT.VRM'):
        path = root / EXTRACTED / name
        held = path.rename(path.with_suffix('.missing'))
        try:
            run(root, '--test-podrace', refusal='Missing original arena files')
        finally:
            held.rename(path)
    run(root, *TRANSITION, '--original', '--test-race-detour', refusal='!testRaceDetour')
    if list(root.rglob('*.bmp')):
        raise ValueError('Rejected request produced a frame')
    log = run(root, '--test-podrace')
    check_frames(root, log)
    if ('Fresh FEDSHIP title and first tick passed' not in log or
            'Campaign child passed:  --title --test-cinema' not in log or
            'Campaign entry 7 ' in log or list(root.rglob('*.sav*'))):
        raise RuntimeError(log[-2200:])


def transition(root, *, original=False, detour=False):
    options = ('--original',) if original else ('--test-race-detour',) if detour else ()
    log = run(root, *TRANSITION, *options)
    # The route process closes audio after all its campaign children.
    audio = re.findall(r'^Audio starts music/speech/fx .*$', log, re.M)
    if ('EU disc image unavailable' in log or not audio or
            not re.match(r'Audio starts music/speech/fx \d+/[1-9]\d*/\d+, '
                         r'non-silent blocks \d+/[1-9]\d*/\d+,', audio[-1])):
        raise RuntimeError(f'Missing Arena speech\n{log[-2200:]}')
    print(audio[-1], flush=True)
    win = re.search(r'^Route won RACE at tick ([1-9]\d*) health ([1-9]\d*)$', log, re.M)
    if not win or 'Loading modding/extracted/RACE.LVL' not in log[:win.start()]:
        raise RuntimeError(log[-2200:])
    before, after = log[:win.start()], log[win.end():]
    for message in ('Campaign child passed: MAUL --test-menu', 'Campaign entry 7 ',
                    'Restored 100 ticks:', 'Restart matched saved campaign entry',
                    'Campaign transition, save and replay passed'):
        if message not in after:
            raise RuntimeError(f'Missing {message}\n{after[-2200:]}')
    if (('Mission RACE:' in before) == original or ('Mission MAUL:' in after) == original or
            'Fresh FEDSHIP title' in log or 'Podrace' in before):
        raise RuntimeError(f'Wrong campaign path\n{after[-2200:]}')
    if detour:
        check_frames(root, after)
        if ('Campaign child passed: MAUL --test-podrace' not in after or
                after.index('Podrace controls') > after.index('Campaign entry 7 ')):
            raise RuntimeError(after[-2200:])
    elif 'Podrace' in log or '--test-podrace' in log or list(root.rglob('pod-*.bmp')):
        raise ValueError('Unexpected race on direct transition')
    slot = root / EXE.with_name('menu-test.sav')
    if unpack_from('<5I', slot.read_bytes()) != (0x504d0002, MAUL, int(original), 0, 100):
        raise ValueError('Wrong MAUL save header')
    print('Base' if original else 'Detour' if detour else 'Expanded', win[0], flush=True)
    if original:
        return
    carry, history = entry(slot, MAUL), rating_entry(slot, MAUL)
    if (unpack_from('<2I', history) != (MAUL-1, MAUL) or
            unpack_from('<I', history, 20+4*(MAUL-1))[0] != int(win[1])//30):
        raise ValueError('MAUL history does not record the RACE win')
    if not detour:
        wrong = pack('<I', MAUL-1) + carry[4:]
        run(root, 'MAUL', '--test-podrace', '--carry='+wrong.hex(), '--rating='+history.hex(),
            refusal='validCarry(&initialCarry,afterArena)')
    return win.groups(), carry, history


def check(folder):
    digest = None
    for case in ('standalone', 'direct', 'detour', 'base'):
        with TemporaryDirectory(dir=folder, prefix=case) as case_dir:
            root = Path(case_dir).resolve()
            stage(root)
            current = sha256(root / EXE)
            if digest is None:
                digest = current
                print('Native build:', digest, flush=True)
            elif current != digest:
                raise ValueError('Native build changed during checks')
            if case == 'standalone':
                standalone(root)
                continue
            # Move one private image between otherwise independent fixtures.
            image = folder / IMAGE.name
            if case == 'direct':
                copyfile(IMAGE, image)
            image.rename(root / IMAGE)
            if case == 'direct':
                direct = transition(root)
            elif case == 'detour':
                if transition(root, detour=True) != direct:
                    raise ValueError('Detour changed the win, MAUL carry or rating history')
            else:
                transition(root, original=True)
            (root / IMAGE).rename(image)
    print('Podrace inputs, title, refusals, Expanded handoff and Base bypass passed')


def main():
    with TemporaryDirectory(dir=EXE.parent, prefix='pod-') as folder:
        check(Path(folder).resolve())


if __name__ == '__main__':
    main()
