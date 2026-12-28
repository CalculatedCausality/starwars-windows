"""Run with python3 -IB check_mission_overrides.py TEMP_PARENT. Uses no game files."""
import contextlib
import io
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
import edit_mission


def check(root):
    built = root / 'built'
    built.mkdir()
    mission = built / 'TEST.MIS'
    level = built / 'TEST.LVL'
    editor = root / 'editor.html'
    exported = root / 'TEST-edited.MIS'
    saved = root / 'mission-overrides' / 'TEST.json'
    # Empty map, with eight material slots and a complete empty row table.
    world = bytearray(768)
    struct.pack_into('<I', world, 0x14, 32)
    struct.pack_into('<4I', world, 40, 8, 32, 96, 608)
    level.write_bytes(world)
    base = (b'floor -1000\r\npit -128 128 -256 256 -2000\r\ngroup g 1\r\n'
            b'piece gate 0 64 0 64 -1000 -744 1 2 0 0 0\r\n'
            b'piece lift 128 256 0 64 -1000 -744 1 2 0 0 0\r\nshuttle lift 0 0 256 30 10 1\r\n'
            b'when\r\nif start\r\ndo 0 checkpoint3 0 0 -1000 90\r\ndo 15 wake g\r\n'
            b'when\r\nif dead g\r\ndo 20 move gate 0 0 -256 30')
    mission.write_bytes(base)

    def cli(*args, fails=False):
        cmd = [sys.executable, '-IB', edit_mission.__file__, mission, *args]
        p = subprocess.run(cmd, capture_output=True, text=True)
        assert p.returncode == (2 if fails else 0), p.stderr
        return p.stderr

    def skipped():
        original, kept = mission.read_bytes(), saved.read_bytes()
        with contextlib.redirect_stderr(io.StringIO()) as log:
            edit_mission.apply_overrides(built)
        assert 'Skipped' in log.getvalue()
        assert mission.read_bytes() == original and saved.read_bytes() == kept

    cli('--out', editor)
    edit_mission.apply_overrides(built)
    assert not saved.parent.exists()
    first = base.replace(b'-256 30', b'-320 45')
    exported.write_bytes(first)
    cli('--keep', editor, exported)
    assert mission.read_bytes() == base
    pending = saved.read_bytes()
    exported.write_bytes(base.replace(b'-256 30', b'-420 50'))
    assert 'Rebuild' in cli('--keep', editor, exported, fails=True)
    assert saved.read_bytes() == pending and mission.read_bytes() == base
    edit_mission.apply_overrides(built)
    assert mission.read_bytes() == first
    assert 'does not match' in cli('--keep', editor, exported, fails=True)
    cli('--out', editor)
    second = (first.replace(b'-2000', b'-2100').replace(b'0 0 -1000 90', b'0 0 -2100 90')
              .replace(b'1 2 0 0 0', b'1 2 0 1 0', 1)
              + b'\r\nwhen\r\nif enter 0 64 0 64\r\nif stand gate\r\ndo 9 wake g\r\n'
              + b'do 2 fall gate 24\r\ndo 0 checkpoint3 32 32 -2100 3072\r\n')
    exported.write_bytes(second)
    cli('--keep', editor, exported)
    mission.write_bytes(base)
    edit_mission.apply_overrides(built)
    assert mission.read_bytes() == second
    cli('--out', editor)
    kept = saved.read_bytes()
    exported.write_bytes(second.replace(b'move gate', b'move lift'))
    assert 'shuttle path' in cli('--keep', editor, exported, fails=True)
    assert saved.read_bytes() == kept
    checkpoint = b'do 0 checkpoint3 0 0 -2100 90\r\n'
    stand = b'if stand gate\r\n'
    legacy = second.replace(checkpoint, b'do 0 checkpoint 64 0 90\r\n')
    appended = b'when\r\nif stand gate\r\ndo 0 run lift\r\n'
    edit_mission.validate_export(legacy.decode(), (second + appended).decode(), 7)
    edit_mission.validate_export(second.decode(), second.replace(
        b'do 20 move', b'do 0 checkpoint3 0 0 -1500 90\r\ndo 20 move').decode(), 7)
    for bad in (b'', second.replace(b'move gate', b'move missing'),
                second + b'do 0 run gate\r\n',
                (second + appended).replace(b'256 30 10 1', b'256 0 10 1'),
                second.replace(checkpoint, b'').replace(b'do 20 move', checkpoint + b'do 20 move'),
                second.replace(stand, b'').replace(b'if dead g', stand + b'if dead g'),
                second.replace(b'when\r\n', appended + b'when\r\n', 1),
                second.replace(b'stand gate', b'stand missing'),
                second.replace(b'1 2 0 1 0', b'1 2 1 1 0'),
                second.replace(b'fall gate 24', b'fall gate -1'),
                second.replace(b'-2100 3072', b'-32769 3072'),
                second.replace(b'-2100 3072', b'3072'),
                second.replace(b'pit -128', b'pit 128'),
                second.replace(b'-2100\r\n', b'-1000\r\n'),
                second + b'pit 0 1 0 1 -2000\r\n'*128,
                second.replace(b'gate 0 64', b'gate 64 0'), second + b'invalid\n',
                second.replace(b'1 2 0 0 0', b'1 99 0 0 0')):
        exported.write_bytes(bad)
        cli('--keep', editor, exported, fails=True)
        assert saved.read_bytes() == kept

    mission.write_bytes(base + b'\r\n')
    skipped()
    cli('--out', editor)
    assert 'Stale override' in cli('--keep', editor, exported, fails=True)
    mission.write_bytes(base)
    level.write_bytes(world + b'x')
    skipped()
    level.write_bytes(world)
    saved.write_bytes(kept.replace(b'-320 45', b'-321 45'))
    skipped()
    saved.write_bytes(b'{')
    skipped()


if __name__ == '__main__':
    with TemporaryDirectory(dir=sys.argv[1]) as folder:
        check(Path(folder))
    print('Mission overrides: round-trip, repeat edits, stale bases and malformed input passed')
