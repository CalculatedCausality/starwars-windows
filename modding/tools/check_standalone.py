"""Check campaign isolation, bonus mission replay and both generations of saves."""
from pathlib import Path
import re
from shutil import copyfile
from struct import pack, unpack_from
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
import benchmark_native
from check_native_run import run
from check_menu_load import fingerprint
from edit_mission import level_names, material_limit, validate_export
from level_names import CAMPAIGN, CUSTOM


def stage(root):
    exe = Path('native/build/level.exe')
    ext = Path('modding/extracted')
    for source in (exe, Path('disc/SLES_020.34'), ext / 'FRONT.VRM', ext / 'TPAGE1.BTP',
                   ext / 'ETITLE.VRM', *(ext / f'{name}.{suffix}'
                   for name in CAMPAIGN for suffix in ('LVL', 'VRM', 'VRJ')),
                   *(Path('modding/built') / f'CANYON.{suffix}' for suffix in ('LVL', 'VRM', 'VRJ'))):
        dest = root / source
        dest.parent.mkdir(exist_ok=True, parents=True)
        copyfile(source, dest)
    assert benchmark_native.sha256(root / exe) == exe.with_suffix('.exe.sha256').read_text().split()[0]
    return root / exe


def check(root):
    exe = stage(root)
    built, ext = root / 'modding/built', root / 'modding/extracted'
    benchmark_native.ROOT = root
    assert len(set(CAMPAIGN)) == 11
    assert level_names() == CUSTOM and set(CAMPAIGN).isdisjoint(CUSTOM)
    save = exe.with_name('menu-test.sav')
    assert 'Mission ' not in run(exe, 'GUNGA', '--test-menu')
    plain = save.read_bytes()
    level = (ext / 'GUNGA.LVL').read_bytes()
    assert unpack_from('<I', plain, 20)[0] == fingerprint(level)

    for name in CAMPAIGN:
        # Neither stale maps nor lone scripts can replace the original files.
        (built / f'{name}.MIS').write_bytes(b'invalid\n')
        for suffix in ('LVL', 'VRJ', 'VRM'):
            (built / f'{name}.{suffix}').write_bytes(b'invalid')
        expected = {ext / f'{name}.{suffix}' for suffix in ('LVL', 'VRJ', 'VRM')}
        assert set(benchmark_native.pack_files(name)) == expected
        log = run(exe, name, '--capture')
        assert 'Mission ' not in log
        for path in expected:
            assert f'Loading {path.relative_to(root).as_posix()}' in log

    (built / 'GUNGA.LVL').unlink()
    assert 'Mission ' not in run(exe, 'GUNGA', '--capture')
    assert 'Mission ' not in run(exe, 'modding/extracted/GUNGA', '--capture')
    assert 'Loading modding/extracted/FINAL.LVL' in run(exe, 'modding/built/FINAL', '--capture')
    for arg in ('--expanded', '--plains', '--control-ship', '--return-ship'):
        assert f'Unexpected argument: {arg}' in run(exe, arg, expected=2)
    header = pack('<I', 0x504d0001) + plain[4:52]
    inputs = plain[1612:-4]
    version1 = header + inputs + pack('<I', fingerprint(header) ^ fingerprint(inputs))
    for slot in (version1, plain):
        save.write_bytes(slot)
        log = run(exe, '--test-load')
        assert 'Restored 100 ticks' in log and 'Mission ' not in log and save.read_bytes() == slot
        # An old edition flag must block restoration even if the level
        # fingerprint happens to be the same. Leave the slot untouched.
        header = slot[:8] + pack('<I', 0) + slot[12:-len(inputs)-4]
        retired = header + inputs + pack('<I', fingerprint(header) ^ fingerprint(inputs))
        save.write_bytes(retired)
        log = run(exe, '--test-load', expected=1)
        assert 'This version cannot load Expanded saves.' in log and 'Restored' not in log
        assert save.read_bytes() == retired

    # Exercise a private bonus overlay on the flat approach to the first gate.
    script = built / 'CANYON.MIS'
    level = script.with_suffix('.LVL').read_bytes()
    original = (b'overlay\r\npiece solid1 -3968 -3328 -256 256 -24576 -24560 1 1 0 0 0\r\n'
                b'when\r\nif stand solid1\r\ndo 0 move solid1 0 0 96 12\r\n')
    timed = original.replace(b'if stand solid1', b'if hold solid1 60')
    validate_export(original.decode(), timed.decode(), material_limit(level), source_map='CANYON')
    script.write_bytes(original)
    route = root / 'route.txt'
    route.write_text('-3648 0 80 100 -\n0 0 0 180 -\n')
    cmd = ('CANYON', '--route', 'route.txt', '--route-frame')
    log = run(exe, *cmd, '130')
    assert re.search(r'Battle position -?\d+ -?\d+ -24464 ground', log), log
    script.write_bytes(timed)
    route.write_text('-2600 0 80 160 R\n0 0 0 180 -\n')
    interrupted = run(exe, *cmd, '100')
    assert 'Plate solid1 started' in interrupted and 'Plate solid1 released' in interrupted, interrupted
    assert 'Plate solid1 completed' not in interrupted
    route.write_text('-3648 0 80 100 -\n0 0 0 180 -\n')
    partial = run(exe, *cmd, '60', '--test-route-save')
    start = int(re.search(r'Plate solid1 started at (\d+) for 60 ticks', partial)[1])
    assert 0 < start < 60 and 'completed' not in partial and 'released' not in partial, partial
    expected = f'Plate solid1 completed at {start+59}'
    complete = run(exe, *cmd, '160')
    position = re.search(r'Battle position (-?\d+) (-?\d+) (-24464) ground', complete)
    assert expected in complete and position, complete
    resume = run(exe, '--test-resume')
    assert expected in resume and 'Resaved 160 ticks' in resume, resume
    saved = save.read_bytes()
    replay = run(exe, '--test-load')
    assert expected in replay and 'Restored 160 ticks: ' + ','.join(position.groups()) + ' ' in replay, replay
    assert save.read_bytes() == saved
    print('Timed lift: mid-hold save, uninterrupted ride, resume and replay agree.')
    script.write_bytes(original)
    assert 'Mission CANYON:' in run(exe, 'CANYON', '--test-menu')
    edited = save.read_bytes()
    assert unpack_from('<I', edited)[0] == 0x504d0002
    assert unpack_from('<I', edited, 20)[0] == fingerprint(level + original)
    log = run(exe, '--test-load')
    assert 'Restored 100 ticks' in log and 'Mission CANYON:' in log
    # A harmless edit would pass the final player-position test by itself.
    for data in (b'', original + b'\n'):
        script.write_bytes(data)
        log = run(exe, '--test-load', expected=1)
        assert 'mission script has changed' in log and 'Restored' not in log
        assert save.read_bytes() == edited
    assert 'Failed load: paused game resumed' in run(exe, 'CANYON', '--test-menu-load')
    assert save.read_bytes() == edited
    print('Campaign isolation, bonus lift, old saves, replay and recovery passed.')


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='standalone-') as folder:
        check(Path(folder).resolve())
