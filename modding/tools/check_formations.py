"""From the project root after building the pack and native Windows executable:
nice -n 10 python3 -IB modding/tools/check_formations.py [--pictures DIR]
"""
import argparse
from pathlib import Path
from shutil import copyfile
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from save_version import SAVE_VERSION
from check_menu_load import fingerprint
from check_population import EXE, MAP, benchmark_env, snapshot
from formations import population
from native_fixture import rebuild_world


def check(root, pictures):
    snapshot(root)
    exe = (root / EXE).resolve()
    save = exe.with_name('menu-test.sav')
    env = benchmark_env()

    def run(*args, expected=0):
        proc = subprocess.run([str(exe), *args], cwd=root, env=env, timeout=120,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True, errors='replace')
        print(*args, 'exit', proc.returncode, flush=True)
        if proc.returncode != expected:
            raise RuntimeError(proc.stdout[-2000:])
        return proc.stdout

    raw = (root / MAP).read_bytes()
    overlay = MAP.with_suffix('.MIS').read_bytes()
    assert overlay.startswith((b'overlay\n', b'overlay\r\n')), 'Expected marked BATTLE.MIS'
    mission = root / MAP.with_suffix('.MIS')
    cases = ((271, 1, MAP), (512, 5, MAP.with_name('BATTLE512.LVL')),
             (1024, 6, MAP.with_name('BATTLE1024.LVL')),
             (2048, 7, MAP.with_name('BATTLE2048.LVL')))
    for count, _, path in cases:
        if path != MAP:
            copyfile(path, root / path)
        if (root / path).read_bytes() != population(raw, count):
            raise ValueError(f'{path} differs from the {count}-spawn formation')

    for _, battle, path in cases:
        name = path.stem
        level = (root / path).read_bytes()
        level_hash = fingerprint(level)
        combined = fingerprint(level + overlay)
        if combined == level_hash:
            combined ^= 0xffffffff  # missionOpen reserves the plain LVL fingerprint.
        # The standard path, mixed separators and normalised relative paths
        # must all reopen the same deployment through the saved ID.
        launch = {1: name, 5: rf'modding/built\{name}', 6: f'./modding/built/{name}', 7: name}[battle]
        restart = f'Campaign child passed: {name} --capture'
        for legacy in (True, False):
            save.unlink(missing_ok=True)
            if legacy:
                mission.unlink(missing_ok=True)
            menu = run(launch, '--test-menu')
            if battle == 7:
                assert 'Maximum (2,048) menu launch: BATTLE2048 deployment 7; Escape and Back passed' in menu
            assert ('Mission BATTLE:' in menu) == (not legacy), menu[-2000:]
            good = save.read_bytes()
            header = struct.unpack_from('<6I', good)
            expected_hash = level_hash if legacy else combined
            assert header == (SAVE_VERSION, 3, 0, battle, 100, expected_hash), header

            if legacy:
                # The restart child need not inherit stdout. An invalid marked
                # script must be skipped during replay but fail in the child.
                mission.write_bytes(overlay + b'\ninvalid_command\n')
                log = run('--test-load', expected=1)
                replay, restored, child = log.partition('Restored 100 ticks:')
                assert restored and 'Mission BATTLE:' not in replay, log[-2000:]
                assert 'GetExitCodeProcess' in child and restart not in child, log[-2000:]
                assert save.read_bytes() == good
                mission.write_bytes(overlay)

            log = run('--test-load')
            replay, restored, child = log.partition('Restored 100 ticks:')
            assert restored and restart in child, log[-2000:]
            assert ('Mission BATTLE:' in replay) == (not legacy), log[-2000:]
            assert save.read_bytes() == good

        for changed in (overlay + b'\n', None):
            if changed is None:
                mission.unlink()
            else:
                mission.write_bytes(changed)
            log = run('--test-load', expected=1)
            assert 'mission script has changed' in log and 'Restored ' not in log, log[-2000:]
            assert save.read_bytes() == good
        mission.write_bytes(overlay)

        for missing in (root / path, root / MAP.with_suffix('.VRM')):
            held = missing.rename(missing.with_suffix('.held'))
            try:
                rebuild_world(root)
                log = run('--test-load', expected=1)
                assert 'Restored ' not in log and save.read_bytes() == good, missing
            finally:
                held.rename(missing)
                rebuild_world(root)
        log = run(name, '--original', '--capture', expected=1)
        assert 'original' in log.lower(), log[-2000:]

    if pictures:
        from PIL import Image
        pictures.mkdir(parents=True, exist_ok=True)
        for stem in ('army', 'select'):
            with Image.open(exe.with_name(stem + '.bmp')) as image:
                image.save(pictures / (stem + '.png'))

    (root / 'route.txt').write_bytes(b'0 0 0 20 -\n')
    mission.write_bytes(b'floor -30000\n')
    # A second floor is invalid: opening the variant's script must fail the test.
    for name in ('BATTLE512', 'BATTLE2048'):
        (root / MAP.with_name(f'{name}.MIS')).write_bytes(b'floor -30000\nfloor -30000\n')
        for launch in (name, rf'modding/built\{name}', f'modding/built/{name}', f'./modding/built/{name}'):
            log = run(launch, '--route', 'route.txt', '--route-frame', '10')
            assert f'Loading modding/built/{name}.LVL' in log, log[-2000:]
            assert 'Mission BATTLE: 0 pieces, 0 switches, 0 rules' in log, log[-2000:]


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pictures', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(dir='native/build', prefix='formations-') as folder:
        check(Path(folder), args.pictures)
