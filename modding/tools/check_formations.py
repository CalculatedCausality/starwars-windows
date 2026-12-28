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
from check_menu_load import fingerprint
from check_population import EXE, MAP, benchmark_env, snapshot
from formations import population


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
    mission = MAP.with_suffix('.MIS')
    if mission.exists():
        copyfile(mission, root / mission)
    cases = ((271, 1, MAP), (512, 5, MAP.with_name('BATTLE512.LVL')),
             (1024, 6, MAP.with_name('BATTLE1024.LVL')))
    for count, _, path in cases:
        if path != MAP:
            copyfile(path, root / path)
        if (root / path).read_bytes() != population(raw, count):
            raise ValueError(f'{path} differs from the {count}-spawn formation')

    for _, battle, path in cases:
        name = path.stem
        save.unlink(missing_ok=True)
        # The standard path, mixed separators and normalised relative paths
        # must all reopen the same deployment through the saved ID.
        launch = {1: name, 5: rf'modding/built\{name}', 6: f'./modding/built/{name}'}[battle]
        run(launch, '--test-menu')
        good = save.read_bytes()
        header = struct.unpack_from('<6I', good)
        level_hash = fingerprint((root / path).read_bytes())
        assert header == (0x504d0002, 3, 0, battle, 100, level_hash), header
        log = run('--test-load')
        assert 'Restored 100 ticks:' in log and f'Campaign child passed: {name} --capture' in log, log[-2000:]
        assert save.read_bytes() == good

        for missing in (root / path, root / MAP.with_suffix('.VRM')):
            held = missing.rename(missing.with_suffix('.held'))
            try:
                log = run('--test-load', expected=1)
                assert 'Restored ' not in log and save.read_bytes() == good, missing
            finally:
                held.rename(missing)
        log = run(name, '--original', '--capture', expected=1)
        assert 'original' in log.lower(), log[-2000:]

    if pictures:
        from PIL import Image
        pictures.mkdir(parents=True, exist_ok=True)
        for stem in ('army', 'select'):
            with Image.open(exe.with_name(stem + '.bmp')) as image:
                image.save(pictures / (stem + '.png'))

    (root / 'route.txt').write_bytes(b'0 0 0 20 -\n')
    (root / mission).write_bytes(b'floor -30000\n')
    # A second floor is invalid: opening the variant's script must fail the test.
    (root / MAP.with_name('BATTLE512.MIS')).write_bytes(b'floor -30000\nfloor -30000\n')
    for launch in ('BATTLE512', r'modding/built\BATTLE512', 'modding/built/BATTLE512'):
        log = run(launch, '--route', 'route.txt', '--route-frame', '10')
        assert 'Loading modding/built/BATTLE512.LVL' in log
        assert 'Mission BATTLE: 0 pieces, 0 switches, 0 rules' in log, log[-2000:]


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pictures', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(dir='native/build', prefix='formations-') as folder:
        check(Path(folder), args.pictures)
