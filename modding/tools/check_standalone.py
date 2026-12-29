"""Play editor scripts on unmodified campaign LVLs and check both generations of saves."""
from pathlib import Path
from shutil import copyfile
from struct import pack, unpack_from
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
import benchmark_native
from check_geonosis import run
from check_menu_load import fingerprint
from edit_mission import BLANK_MAPS, PROMOTED_MAPS, material_limit, validate_export
from level_names import CAMPAIGN, EXTRACTED_CAMPAIGN, PACKED_CAMPAIGN


def stage(root):
    exe = Path('native/build/level.exe')
    ext = Path('modding/extracted')
    for source in (exe, Path('disc/SLES_020.34'), ext / 'FRONT.VRM', ext / 'TPAGE1.BTP',
                   ext / 'ETITLE.VRM', *(ext / f'{name}.{suffix}'
                   for name in EXTRACTED_CAMPAIGN | {'FEDSHIP'} for suffix in ('LVL', 'VRM', 'VRJ'))):
        dest = root / source
        dest.parent.mkdir(exist_ok=True, parents=True)
        copyfile(source, dest)
    assert benchmark_native.sha256(root / exe) == exe.with_suffix('.exe.sha256').read_text().split()[0]
    (root / 'modding/built').mkdir(parents=True)
    return root / exe


def check(root):
    exe = stage(root)
    built, ext = root / 'modding/built', root / 'modding/extracted'
    benchmark_native.ROOT = root
    assert len(set(PACKED_CAMPAIGN)) == len(PACKED_CAMPAIGN) == 6
    assert set(PACKED_CAMPAIGN) < set(CAMPAIGN)
    assert EXTRACTED_CAMPAIGN == {'GUNGA', 'BIGCITY', 'RACE', 'ESPA', 'MAUL'}
    assert EXTRACTED_CAMPAIGN.isdisjoint(BLANK_MAPS)
    assert EXTRACTED_CAMPAIGN <= PROMOTED_MAPS
    save = exe.with_name('menu-test.sav')
    assert 'Mission ' not in run(exe, 'GUNGA', '--test-menu')
    plain = save.read_bytes()
    level = (ext / 'GUNGA.LVL').read_bytes()
    assert unpack_from('<I', plain, 20)[0] == fingerprint(level)

    for name in sorted(EXTRACTED_CAMPAIGN):
        mission = built / f'{name}.MIS'
        source = (ext / f'{name}.LVL').read_bytes()
        # A plate just above the entrance to Otoh Gunga, at the first bend.
        text = ('piece solid1 -14336 -13568 -6144 -5632 -20160 -20080 1553 1553 0 0 0\r\n'
                'when\r\nif stand solid1\r\ndo 0 move solid1 0 0 96 12\r\n' if name == 'GUNGA'
                else 'piece solid1 0 128 0 128 -22000 -21872 1 1 0 0 0\nbutton solid1\n')
        validate_export('', text, material_limit(source))
        mission.write_bytes(text.encode())
        # A script must never select stale built textures or models.
        for suffix in ('VRJ', 'VRM'):
            (built / f'{name}.{suffix}').write_bytes(b'')
        expected = {ext / f'{name}.{suffix}' for suffix in ('LVL', 'VRJ', 'VRM')}
        assert set(benchmark_native.pack_files(name)) == expected | {mission}
        log = run(exe, name, '--capture')
        assert f'Mission {name}: 1 pieces,' in log
        for path in expected:
            assert f'Loading {path.relative_to(root).as_posix()}' in log

    script = built / 'GUNGA.MIS'
    original = script.read_bytes()
    # Exercise the stand trigger and moving floor through normal controls.
    (root / 'route.txt').write_text('-14170 -5824 80 200 RET\n0 0 0 180 T\n')
    log = run(exe, 'GUNGA', '--route', 'route.txt', '--route-frame', '130')
    for tick in (60, 90, 120):
        assert f'Trace {tick} -14226 -5818 -19984 ' in log  # -20080 + 96
    assert 'Frame 130 ' in log and 'hp 100' in log
    for args in [('GUNGA', '--original'), ('modding/extracted/GUNGA',)]:
        assert 'Mission ' not in run(exe, *args, '--capture')
    script.write_bytes(b'')
    assert 'Mission ' not in run(exe, 'GUNGA', '--capture')
    # A missing pack LVL must never pair authored spawn IDs with the disc level.
    orphan = built / 'FEDSHIP.MIS'
    orphan.write_bytes(b'group extra 164\n')
    assert 'Mission ' not in run(exe, 'FEDSHIP', '--capture')
    assert orphan not in set(benchmark_native.pack_files('FEDSHIP'))

    # Restore with a script that the old builds never saw, even if unreadable.
    script.write_bytes(b'invalid\n')
    header = pack('<I', 0x504d0001) + plain[4:52]
    inputs = plain[1612:-4]
    version1 = header + inputs + pack('<I', fingerprint(header) ^ fingerprint(inputs))
    for slot in (version1, plain):
        save.write_bytes(slot)
        log = run(exe, '--test-load')
        assert 'Restored 100 ticks' in log and 'Mission ' not in log and save.read_bytes() == slot

    script.write_bytes(original)
    assert 'Mission GUNGA:' in run(exe, 'GUNGA', '--test-menu')
    edited = save.read_bytes()
    assert unpack_from('<I', edited)[0] == 0x504d0002
    assert unpack_from('<I', edited, 20)[0] == fingerprint(level + original)
    log = run(exe, '--test-load')
    assert 'Restored 100 ticks' in log and 'Mission GUNGA:' in log
    # A harmless edit would pass the final player-position test by itself.
    for data in (original + b'\n', b'', None):
        if data is None:
            script.unlink()
        else:
            script.write_bytes(data)
        log = run(exe, '--test-load', expected=1)
        assert 'mission script has changed' in log and 'Restored' not in log
        assert save.read_bytes() == edited
    assert 'Failed load: paused game resumed' in run(exe, 'GUNGA', '--test-menu-load')
    assert save.read_bytes() == edited
    print('Five scripts, moving lift, empty script, fallback assets, original mode, old saves, replay and recovery passed.')


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='standalone-') as folder:
        check(Path(folder).resolve())
