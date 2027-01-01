"""Verify the Windows rating screen, campaign history and save recovery in a private slot."""
import argparse
from pathlib import Path
from shutil import copyfile
from struct import pack, pack_into, unpack_from
import sys
from tempfile import TemporaryDirectory

from PIL import Image, ImageStat

sys.path.insert(0, str(Path(__file__).resolve().parent))
from save_version import SAVE_VERSION
from benchmark_native import pack_files
from check_cinema import run
from check_menu_load import fingerprint
from check_population import EXE, snapshot
from check_story import rating_entry


def check(root, pictures):
    snapshot(root)
    for name in ('FEDSHIP', 'SWAMP'):
        for src in pack_files(name):
            dest = root / src.relative_to(Path.cwd())
            dest.parent.mkdir(parents=True, exist_ok=True)
            copyfile(src, dest)
    if pictures:
        pictures.mkdir(mode=0o700)
    save = root / EXE.with_name('menu-test.sav')
    check_replays(root, save)
    check_transitions(root, save)
    check_results(root, pictures)


def check_replays(root, save):
    score = save.with_suffix('.sav.rating')
    (root / 'idle.txt').write_text('0 0 0 10 -\n')
    one = ('FEDSHIP', '--route', 'idle.txt', '--route-frame', '1', '--test-route-save')
    assert 'Saved route at tick 1' in run(root, *one)
    first = save.read_bytes()
    assert len(first) == 1612 + 8 + 4 and unpack_from('<I', first)[0] == SAVE_VERSION
    assert rating_entry(save, 0) == pack('<27I', 0, 0, 4, *([0]*24))
    original = score.read_bytes()
    log = run(root, '--test-load')
    assert 'Restored 1 ticks:' in log and 'Rating entry 0: skill 4 deaths 0 loads 1' in log
    assert save.read_bytes() == first and score.read_bytes() == original

    # An interrupted writer can leave the empty lock file and partial staging
    # files behind. A failed open must preserve both committed files.
    guard = save.with_suffix('.sav.lock')
    assert guard.read_bytes() == b''
    staged = save.with_suffix('.sav.tmp')
    staged.mkdir()
    assert 'Failed line ' in run(root, *one, expected=1)
    assert save.read_bytes() == first and score.read_bytes() == original
    staged.rmdir()
    staged.write_bytes(b'partial replay')
    partial = score.with_suffix('.rating.tmp')
    partial.write_bytes(b'partial rating')
    log = run(root, 'FEDSHIP', '--test-menu')
    assert 'Competing save refused before writing' in log
    assert not staged.exists() and not partial.exists()
    assert rating_entry(save, 0) == pack('<27I', 0, 0, 4, *([0]*24))
    assert 'Restored 100 ticks:' in run(root, '--test-load')
    save.write_bytes(first)
    score.write_bytes(original)
    print('Exclusive writer, failed save and interrupted temporary files passed', flush=True)

    # Keep the replay identical, but block replacement of the companion.
    # The earlier history must not be attributed to this new save.
    blocked = score.with_suffix('.rating.tmp')
    blocked.mkdir()
    log = run(root, *one)
    assert 'Saved route at tick 1' in log and 'Campaign rating not saved' in log
    assert score.read_bytes() == original and save.read_bytes()[1619] != first[1619]
    assert 'Rating entry 0: skill 10 deaths 0 loads 1' in run(root, '--test-load')
    blocked.rmdir()
    save.write_bytes(first)

    def changed(offset, value):
        damaged = bytearray(original[:-4])
        pack_into('<I', damaged, offset, value)
        return damaged+pack('<I', fingerprint(damaged))

    for bad in (original[:-1], original+b'x', original[:40]+bytes([original[40]^1])+original[41:],
                changed(8, 0), changed(16, 1), changed(20, 9), changed(32, 100), None):
        if bad is None:
            score.unlink()
        else:
            score.write_bytes(bad)
        log = run(root, '--test-load')
        assert 'Restored 1 ticks:' in log and 'Rating entry 0: skill 10 deaths 0 loads 1' in log
        assert save.read_bytes() == first
    score.write_bytes(original)
    frames = first[1612:-5]+b'\0'
    for prefix in (first[:1612], pack('<I', 0x504d0002)+first[4:1612], pack('<I', 0x504d0001)+first[4:52]):
        data = prefix+frames+pack('<I', fingerprint(prefix)^fingerprint(frames))
        save.write_bytes(data)
        assert 'Rating entry 0: skill 10 deaths 0 loads 1' in run(root, '--test-load')
        assert save.read_bytes() == data and score.read_bytes() == original
    print('One-tick save, load, legacy, missing, stale, damaged and unwritable history passed', flush=True)


def check_transitions(root, save):
    # SWAMP is already playable when the test delivers damage on tick 31.
    # The ship's opening scene still has script control at that point.
    carry = bytearray(1560)
    pack_into('<I', carry, 0, 1)
    for who in range(4):
        pack_into('<4I', carry, 4+76*who, 81, 100, 0, 1)
    entrance = '--carry='+carry.hex()
    history = pack('<27I', 0, 1, 5, 0, 6, 298, *([0]*10), 4, *([0]*10))
    start = ('SWAMP', '--test-menu', entrance, '--rating='+history.hex())
    assert 'Competing save refused before writing' in run(root, *start)
    assert rating_entry(save, 1) == history
    log = run(root, '--test-load')
    assert 'Restart matched saved campaign entry' in log
    assert log.count('Rating entry 1: skill 5 deaths 0 loads 7') == 2
    assert rating_entry(save, 1) == history
    log = run(root, 'SWAMP', '--test-failure', '5', *start[2:])
    assert 'Rating entry 1: skill 5 deaths 1 loads 6' in log
    log = run(root, 'SWAMP', '--test-failure', '12', *start[2:])
    assert log.count('Rating entry 1: skill 5 deaths 0 loads 6') == 2
    run(root, 'SWAMP', '--test-menu')
    assert rating_entry(save, 1) == pack('<27I', 1, 1, 10, *([0]*24))
    for args, reason in [(('FEDSHIP', '--test-menu'), 'rating.next'), (('SWAMP', '--test-load'), '!history'),
                         (('BATTLE', '--test-menu'), 'campaignMap'), (('--title', '--test-cinema'), '!history'),
                         (('SWAMP', '--test-menu'), 'initialCarry.level'), (start, '!history')]:
        log = run(root, *args, '--rating='+history.hex(), expected=1)
        assert 'Failed line ' in log and reason in log.split('Failed line ')[1], log[-500:]
    print('Death, failed escort, restart, successful replay and level select passed', flush=True)


def check_results(root, pictures):
    def ending(first, skill, loads, expect, name, deaths=0):
        times = [0]*first+[299, 439, 565, 73, 802, 660, 541, 89, 932, 672, 934][first:]
        skills = [min(4+i, skill) for i in range(11)] if skill != 10 else [0]*11
        data = pack('<27I', first, 11, skill, deaths, loads, *times, *skills)
        log = run(root, '--credits', '--test-cinema', '--rating='+data.hex())
        assert f'Campaign rating {expect} seconds {sum(times)}' in log
        assert 'Credits returned to a fresh FEDSHIP title' in log
        with Image.open((root / EXE).with_name('rating.bmp')) as image:
            assert max(ImageStat.Stat(image.crop((260, 126, 1010, 610))).stddev) > 12
            if pictures and name:
                image.save(pictures / f'{name}.png')
    ending(0, 9, 5, 9, 'full')
    ending(0, 9, 101, 4, 'loads')
    ending(9, 10, 0, -1, 'partial')
    ending(0, 10, 1, -1, 'legacy')
    ending(0, 4, 101, 0, 'floor', deaths=1)
    for n, rank in ((6, 8), (15, 8), (16, 7), (40, 7), (41, 6), (80, 6), (81, 5), (100, 5)):
        ending(0, 9, n, rank, None)
    incomplete = pack('<27I', 0, 1, 5, 0, 0, 298, *([0]*10), 4, *([0]*10)).hex()
    for argument in ('', incomplete, incomplete[:-2], incomplete+'00', 'z'*216,
                     'ff'*108, pack('<27I', 0, 11, 11, *([0]*24)).hex(),
                     pack('<27I', 11, 11, 10, *([0]*24)).hex()):
        log = run(root, '--credits', '--test-cinema', '--rating='+argument, expected=1)
        assert 'Failed line ' in log and ('decodeState(' in log or 'validRating(' in log), log[-500:]
    print('Full and partial results, rank penalties, invalid history and new game passed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pictures', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(dir='native/build', prefix='rating-') as tmp:
        check(Path(tmp).resolve(), args.pictures)
