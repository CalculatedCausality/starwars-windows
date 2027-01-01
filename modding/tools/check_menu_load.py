"""Check pause-menu recovery after a failed replay using a private Windows slot."""
from pathlib import Path
from shutil import copyfile
import struct
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from save_version import SAVE_VERSION
from check_native_run import run
from check_population import EXE, MAP, snapshot


def fingerprint(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


def check(folder):
    snapshot(folder)
    for ext in ('LVL', 'VRJ', 'VRM', 'MIS'):
        src = MAP.with_name(f'CANYON.{ext}')
        copyfile(src, folder / src)
    exe = folder / EXE
    save = exe.with_name('menu-test.sav')
    run(exe, 'CANYON', '--test-menu')
    good = save.read_bytes()
    assert struct.unpack_from('<5I', good) == (SAVE_VERSION, 3, 0, 2, 100)
    assert len(good) == 1612 + 100*8 + 4
    assert 'Menu received replay confirmation' in run(exe, 'CANYON', '--test-menu-load')
    assert save.read_bytes() == good
    # Keep the header valid but request a different final position. Only the
    # child doing the replay can see the mismatch.
    header = bytearray(good[:1612])
    header[24] ^= 1
    inputs = good[1612:-4]
    changed = header + inputs + struct.pack('<I', fingerprint(header) ^ fingerprint(inputs))
    save.write_bytes(changed)
    assert 'Could not reproduce' in run(exe, '--test-load', expected=1)
    assert 'Failed load: paused game resumed' in run(exe, 'CANYON', '--test-menu-load')
    assert save.read_bytes() == changed
    print('Menu accepted the successful replay, resumed after failure and left the slot untouched.')


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='menu-check-') as folder:
        check(Path(folder))
