"""Check the Windows failure menu using only private saves and hidden windows."""
import argparse
from pathlib import Path
import re
from shutil import copyfile
from struct import pack, pack_into, unpack_from
import sys
from tempfile import TemporaryDirectory

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from save_version import SAVE_VERSION
from benchmark_native import pack_files
from check_cinema import run
from check_menu_load import fingerprint
from check_population import EXE, snapshot


def check(root, pictures):
    snapshot(root)
    for name in ('FEDSHIP', 'SWAMP', 'GARDEN', 'BATTLE1024', 'BATTLE2048'):
        for path in pack_files(name):
            dest = root / path.relative_to(Path.cwd())
            dest.parent.mkdir(parents=True, exist_ok=True)
            if not dest.exists():
                copyfile(path, dest)
    exe = root / EXE
    save = exe.with_name('menu-test.sav')
    labels = (Path(__file__).resolve().parents[2] / 'disc/SLES_020.34').read_bytes()
    if pictures:
        pictures.mkdir(mode=0o700)

    def lose(level, why, *extra):
        log = run(root, level, '--test-failure', str(why), *extra)
        result = re.search(rf'^Failure menu: outcome {why} tick (\d+) reason(.*)$', log, re.M)
        assert result and 'Failed line ' not in log, log[-1500:]
        if level in ('FEDSHIP', 'SWAMP', 'GARDEN'):
            assert 'Live failure: neutral frames, rating and entrance preserved' in log
        start = 31
        if level in ('FEDSHIP', 'GARDEN'):
            start = int(re.search(r'Opening released: (\d+)', log)[1])
            assert start >= (895 if level == 'FEDSHIP' else 623)
        if why == 5:
            assert int(result[1]) > start and not result[2].strip()
        else:
            offset = unpack_from('<I', labels, 0x68844 + (22+why-6)*4)[0] - 0x8000f800
            reason = labels[offset:labels.index(b'\0', offset)]
            assert int(result[1]) == start and reason == bytes(int(c, 16) for c in result[2].split())
        if pictures and not (pictures / f'failure-{why}.png').exists():
            with Image.open(exe.with_name('failure.bmp')) as image:
                image.save(pictures / f'failure-{why}.png')
        print(level, 'outcome', why, 'tick', result[1], 'exit 0', flush=True)
        return log

    # No slot yet. A real health death must restart the same deployment.
    log = lose('BATTLE1024', 5)
    assert 'Restart point: Gungan battle: Massive (1,024)' in log
    assert 'Campaign child passed: BATTLE1024 --capture' in log
    log = lose('BATTLE2048', 5)
    assert 'Restart point: Gungan battle: Maximum (2,048)' in log
    assert 'Campaign child passed: BATTLE2048 --capture' in log
    for why in range(6, 14):
        assert 'Fresh FEDSHIP title and first tick passed' in lose('FEDSHIP', why)
    assert not save.exists()
    assert 'Campaign child passed: GARDEN --capture' in lose('GARDEN', 5)

    # The failure menu must send back the level entrance, even if it probes
    # the save before restarting. The child compares all 1,560 bytes.
    carry = bytearray(1560)
    pack_into('<I', carry, 0, 1)
    for who in range(4):
        pack_into('<4I', carry, 4 + 76*who, 73+who, 50, 0, 1)
    carry[-3] = 0x52
    option = '--carry=' + carry.hex()
    run(root, 'SWAMP', '--test-menu', option)
    good = save.read_bytes()
    assert unpack_from('<5I', good) == (SAVE_VERSION, 1, 1, 0, 100)
    assert good[52:1612] == carry
    assert 'Restart matched saved campaign entry' in lose('SWAMP', 12, option)
    assert 'Menu received replay confirmation' in lose('FEDSHIP', 12)
    assert save.read_bytes() == good
    # A valid envelope with the wrong final position fails only in the child.
    header, inputs = bytearray(good[:1612]), good[1612:-4]
    header[24] ^= 1
    damaged = header + inputs + pack('<I', fingerprint(header) ^ fingerprint(inputs))
    save.write_bytes(damaged)
    assert 'Failed load: failure menu still available' in lose('FEDSHIP', 12)
    assert save.read_bytes() == damaged
    print('Death, eight EU failure messages, restart, title, load and failed replay passed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pictures', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(dir='native/build', prefix='failure-') as temp:
        check(Path(temp).resolve(), args.pictures)
