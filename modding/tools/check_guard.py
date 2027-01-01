"""Exercise live guard input and both saved block encodings in a private Windows slot."""
from pathlib import Path
from shutil import copyfile
from struct import pack, unpack_from
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from save_version import SAVE_VERSION
from check_cinema import run
from check_menu_load import fingerprint
from check_population import EXE, snapshot


def check(root):
    snapshot(root)
    for name in ('GARDEN', 'FEDSHIP'):
        for suffix in ('LVL', 'VRJ', 'VRM'):
            src = Path('modding/extracted') / f'{name}.{suffix}'
            copyfile(src, root / src)
    log = run(root, 'GARDEN', '--original', '--test-guard')
    assert 'Melee guard after shot: reach 64' in log
    print(next(line for line in log.splitlines() if line.startswith('Melee guard')))
    run(root, 'FEDSHIP', '--original', '--test-mouse')

    # A quiet opening gives identical final state with either block radius.
    (root / 'guard.txt').write_bytes(b'0 0 0 12 A\n0 0 0 60 B\n')
    run(root, 'FEDSHIP', '--route', 'guard.txt', '--route-frame', '72', '--test-route-save')
    slot = root / EXE.with_name('menu-test.sav')
    data = slot.read_bytes()
    assert unpack_from('<5I', data) == (SAVE_VERSION, 0, 1, 0, 72)
    v2 = pack('<I', 0x504d0002) + data[4:1612]
    frames = bytearray(data[len(v2):-4])
    assert frames[3::8] == bytes(12) + bytes([2])*60
    assert 'Restored 72 ticks' in run(root, '--test-load')
    assert slot.read_bytes() == data
    frames[3::8] = bytes(12) + bytes([1])*60
    for header in (v2, pack('<I', 0x504d0001) + v2[4:52]):
        old = header + frames + pack('<I', fingerprint(header) ^ fingerprint(frames))
        slot.write_bytes(old)
        assert 'Restored 72 ticks' in run(root, '--test-load')
        assert slot.read_bytes() == old
    print('Mouse chain, shot deflection, melee guard and native/legacy block replay passed')


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='guard-') as tmp:
        check(Path(tmp).resolve())
