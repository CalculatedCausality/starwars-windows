"""Run with python3 -IB check_mission_overrides.py TEMP_PARENT. Uses no game files."""
import contextlib
import io
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import edit_mission


def empty_world():
    # Empty map, with eight material slots and a complete empty row table.
    world = bytearray(768)
    struct.pack_into('<I', world, 0x14, 32)
    struct.pack_into('<4I', world, 40, 8, 32, 96, 608)
    return world


def cli(mission, *args, fails=False):
    cmd = [sys.executable, '-IB', edit_mission.__file__, mission, *args]
    p = subprocess.run(cmd, capture_output=True, text=True)
    assert p.returncode == (2 if fails else 0), p.stderr
    return p.stderr


def check_editors(root):
    built, extracted = root / 'built', root / 'extracted'
    built.mkdir()
    extracted.mkdir()
    names = edit_mission.level_names()
    assert names == ['BATTLE', 'CANYON', 'RELAY']
    world = empty_world()
    (extracted / 'BATTLE.LVL').write_bytes(world)
    (built / 'GARDEN.MIS').write_bytes(b'invalid')
    (built / 'GARDEN.LVL').write_bytes(world)
    assert not edit_mission.BLANK_MAPS and 'BATTLE' in edit_mission.PROMOTED_MAPS
    for name in names:
        (built / (name + '.MIS')).write_bytes(b'floor -123\r\n')
        if name != 'BATTLE':
            (built / (name + '.LVL')).write_bytes(world)
    assert 'missing or unreadable level' in cli(built, '--all', fails=True)
    (built / 'BATTLE.LVL').write_bytes(world + b'built')
    cli(built, '--all')
    assert {p.stem for p in built.glob('*.html')} == set(names)
    assert {p.stem for p in built.glob('*.MIS')} == set(names) | {'GARDEN'}
    assert (built / 'GARDEN.MIS').read_bytes() == b'invalid'
    for name in names:
        html = (built / (name + '.html')).read_text(encoding='utf-8')
        data = json.loads(re.search(r'^const data = (.*);$', html, re.M)[1])
        assert data['name'] == name + '.MIS'
        assert data['source'] == 'floor -123\r\n'
        assert data['level'] == edit_mission.digest(world + (b'built' if name == 'BATTLE' else b''))
    unrelated = built / 'RELAY.html'
    unrelated.write_bytes(b'<html>Handmade</html>')
    assert 'Existing file preserved' in cli(built, '--all', fails=True)
    assert unrelated.read_bytes() == b'<html>Handmade</html>'

    mission, editor = built / 'BATTLE.MIS', built / 'BATTLE.html'
    exported = root / 'BATTLE-edited.MIS'
    saved = root / 'mission-overrides' / 'BATTLE.json'
    exported.write_bytes(mission.read_bytes())
    with edit_mission.pack_lock(built):
        assert 'Cannot lock' in cli(mission, '--keep', editor, exported, fails=True)
        assert 'Cannot lock' in cli(built, '--all', fails=True)
        try:
            with edit_mission.pack_lock(built):
                raise AssertionError('A second builder acquired the pack lock')
        except ValueError as exc:
            assert 'Cannot lock' in str(exc)
    # A matching source alone is not permission to replace a pre-upgrade MIS.
    assert 'Existing script preserved' in cli(mission, '--keep', editor, exported, fails=True)
    assert mission.read_bytes() == exported.read_bytes() and not saved.exists()


def check_packed_editors(root):
    """Exercise a script-only game folder, including a stale second layout."""
    from unittest import TestCase
    import world_data

    built = root / 'modding/built'
    built.mkdir(parents=True)
    assets, refs = root / 'native/build/assets', root / 'refs'
    assets.mkdir(parents=True)
    refs.mkdir()
    mission = built / 'BATTLE.MIS'
    html = built / 'BATTLE.html'
    edited = root / 'export.MIS'
    source = b'piece gate 0 64 0 64 0 256 1 2 0 0 0\nwhen\nif start\ndo 0 hide gate\n'
    edit_mission.write_pack_script(mission, source)
    edited.write_bytes(source.replace(b'do 0', b'do 1'))

    level = bytes(empty_world())
    offset = world_data.HEADER.size + world_data.ENTRY.size + world_data.REF.size
    table = (world_data.ENTRY.pack(b'modding/built/BATTLE.LVL', len(level), world_data.crc32(level), 0, 1)
             + world_data.REF.pack(b'HEAD', offset, len(level)))
    raw = world_data.HEADER.pack(b'TPRW', 1, offset + len(level), 1, 1, world_data.crc32(table)) + table + level
    (refs / 'game.tpr').touch()
    (refs / 'world.tpr').write_bytes(raw)
    with patch.dict(edit_mission.records.RECORDS, {'world.tpr': edit_mission.digest(raw)}):
        edit_mission.generate(mission, html, strict=True)
        original = html.read_bytes()
        assert edit_mission.digest(level).encode() in original
        assert not mission.with_suffix('.LVL').exists()
        (assets / 'game.tpr').touch()
        archive = assets / 'world.tpr'
        for damage in (None, raw[:-1], raw + b'x'):
            if damage is not None:
                archive.write_bytes(damage)
            with TestCase().assertRaises(ValueError):
                edit_mission.generate(mission, html)
            with TestCase().assertRaises(ValueError):
                edit_mission.keep(mission, html, edited)
            assert html.read_bytes() == original
        archive.write_bytes(raw)
        edit_mission.generate(mission, html)
        assert html.read_bytes() == original
        receipt = mission.with_suffix('.MIS.sha256')
        receipt.unlink()
        with TestCase().assertRaisesRegex(ValueError, 'Existing script preserved'):
            edit_mission.keep(mission, html, edited)
        receipt.write_bytes((edit_mission.digest(source) + '\n').encode())
        edit_mission.keep(mission, html, edited)
        saved = edit_mission.load_saved(root / 'modding/mission-overrides/BATTLE.json')
        assert saved['level'] == edit_mission.digest(level) and saved['text'] == edited.read_text()
        # The builder must continue to check its own output, even with a
        # matching archive in the game directory.
        with contextlib.redirect_stderr(io.StringIO()) as error:
            edit_mission.apply_overrides(built)
        assert 'Skipped' in error.getvalue() and mission.read_bytes() == source
        mission.with_suffix('.lvl').write_bytes(level + b'authoring')
        edit_mission.generate(mission, html, strict=True)
        assert edit_mission.digest(level + b'authoring').encode() in html.read_bytes()
        with TestCase().assertRaisesRegex(ValueError, 'Stale override'):
            edit_mission.keep(mission, html, edited)
        assert archive.read_bytes() == raw and mission.read_bytes() == source


def check_blank(root):
    # A newly registered map can still be opened before its first script.
    built = root / 'built'
    built.mkdir()
    mission, editor = built / 'TEST.MIS', built / 'TEST.html'
    level, exported = built / 'TEST.LVL', root / 'TEST-edited.MIS'
    saved = root / 'mission-overrides' / 'TEST.json'
    current = empty_world()
    level.write_bytes(current)
    first = b'piece solid1 0 64 0 64 -1000 -744 1 2 0 0 0\n'
    second = first.replace(b'-744', b'-700')

    def rebuild():
        with edit_mission.pack_lock(built):
            edit_mission.apply_overrides(built)

    def reject_keep():
        try:
            edit_mission.keep(mission, editor, exported)
        except ValueError as exc:
            assert 'your own script' in str(exc)
        else:
            raise AssertionError('Accepted a pending edit for a standalone script')

    edit_mission.generate(mission, editor, strict=True)
    assert '"source":""' in editor.read_text() and not mission.exists()
    exported.write_bytes(first)
    reject_keep()
    mission.write_bytes(first)
    edit_mission.generate(mission, editor)
    assert json.dumps(first.decode()) in editor.read_text()
    exported.write_bytes(second)
    reject_keep()
    saved.parent.mkdir()
    saved.write_text(json.dumps(dict(base=edit_mission.digest(first), level=edit_mission.digest(current),
                                     edited=edit_mission.digest(second), text=second.decode())))
    kept = saved.read_bytes()
    rebuild()
    assert mission.read_bytes() == first and saved.read_bytes() == kept
    mission.write_bytes(b'')
    rebuild()
    assert mission.read_bytes() == b'' and level.read_bytes() == current
    mission.rename(root / 'aside.MIS')
    rebuild()
    assert not mission.exists() and saved.read_bytes() == kept


def check_paths(root):
    built = root / 'built'
    built.mkdir()
    mission, level = built / 'RELAY.MIS', built / 'RELAY.LVL'
    saved = root / 'mission-overrides' / 'RELAY.json'
    saved.parent.mkdir()
    world = empty_world()
    level.write_bytes(world)
    base = ('piece lift 0 64 0 64 -1000 -984 1 2 0 0 0\nshuttle lift 0 0 256 60 15 0\n'
            'when\nif stand lift\ndo 0 run lift\n')
    legacy = base.replace('256 60', '0 60') + 'do 0 fall lift 12\n'

    def replay(text):
        edit_mission.write_pack_script(mission, base.encode())
        saved.write_text(json.dumps(dict(base=edit_mission.digest(base.encode()), level=edit_mission.digest(world),
                                         edited=edit_mission.digest(text.encode()), text=text)))
        with contextlib.redirect_stderr(io.StringIO()) as log:
            edit_mission.apply_overrides(built)
        return log.getvalue()

    # Simulate a saved override from the editor that allowed these edits.
    assert not replay(legacy)
    assert mission.read_bytes() == legacy.encode()
    editor, exported = root / 'RELAY.html', root / 'RELAY-edited.MIS'
    cli(mission, '--out', editor)
    revised = legacy.replace('60 15', '75 15')
    exported.write_bytes(revised.encode())
    cli(mission, '--keep', editor, exported)
    edit_mission.write_pack_script(mission, base.encode())
    edit_mission.apply_overrides(built)
    assert mission.read_bytes() == revised.encode()

    def add(travel):
        return base.replace('when\n', 'piece deck -100 100 -100 100 -100 100 1 2 0 0 0\n'
                            f'shuttle deck {travel} 60 15 1\nwhen\n')

    for axis in range(3):
        for sign in (-1, 1):
            delta = [0, 0, 0]
            delta[axis] = 32667 if sign == 1 else -32668
            edit_mission.validate_export(base, add(' '.join(map(str, delta))), 7)
            delta[axis] += sign
            bad = add(' '.join(map(str, delta)))
            try:
                edit_mission.validate_export(base, bad, 7)
            except ValueError as exc:
                assert f'destination of deck within -32768 to 32767 on {"XYZ"[axis]}' in str(exc)
            else:
                raise AssertionError(f'Accepted out-of-range destination: {delta}')
    for invalid in (bad, add('0 0 0'), add('0 0 256') + 'do 0 fall deck 12\n',
                    add('0 0 256').replace('when\n', 'button deck\nwhen\n')):
        assert 'Skipped' in replay(invalid)
        assert mission.read_bytes() == base.encode()


def check_sequence():
    from mission import sequence
    switches = ''.join(f'piece {name} {x} {x+128} 0 128 -1000 -840 1 2 0 0 0\nbutton {name}\n'
                       for name, x in [('one', 0), ('two', 512)])
    base = switches + 'piece gate 1024 1088 0 256 -1000 -744 1 2 0 0 0\n'

    def puzzle(pair):
        return base + f'when\nif {pair}\ndo 0 move gate 0 0 -256 30\n'

    original = puzzle(sequence('one', 'two', 150))
    edit_mission.validate_export(base, original, 7)
    for duration in (1, 32767):
        edit_mission.validate_export(original, puzzle(sequence('two', 'one', duration)), 7)
    for bad in ('one one 30', 'gate two 30', 'two gone 30', 'one two 0', 'one two -1',
                'one two 32768', 'one two 2.5', 'one two', 'one two 25 extra'):
        try:
            edit_mission.validate_export(base, puzzle('sequence ' + bad), 7)
        except ValueError as exc:
            assert 'Invalid mission export' in str(exc)
        else:
            raise AssertionError(f'Accepted invalid timed switches: {bad}')


def check_hold():
    from mission import GROUND, Mission, hold, stand, win

    m = Mission({('cap', GROUND): 1})
    pad = m.piece('pad', (0, 128, 0, 128), 0, 12, 'cap')
    base = m.text()
    m.when(hold(pad, 45), then=[win()])
    timed = m.text()
    direct = timed.replace('hold pad 45', 'stand pad')
    assert timed == base + 'when\nif hold pad 45\ndo 0 win\n'

    def validate(old, new):
        edit_mission.validate_export(old, new, 7, source_map='BATTLE')

    validate(direct, timed)
    validate(timed, direct)
    validate(base, timed.replace('win', 'exit RELAY'))
    validate(timed, timed.replace('if hold pad 45', '\tif\thold pad\t0001').replace('\n', '\r\n'))
    validate(timed, timed.replace('hold pad 45', 'hold pad 32767'))
    validate(timed, timed.replace('if hold pad 45', 'if hold pad 1'.ljust(509)))
    for bad in ('hold pad', 'hold missing 1', 'hold pad -1', 'hold pad +2', 'hold pad 0',
                'hold pad 32768', 'hold pad 10.5', 'hold pad 1e2', 'hold pad 1 extra',
                'hold pad\u00a01', 'hold pad 1'.ljust(507), 'hold pad 1\nif stand pad',
                'stand pad\nif hold pad 2', 'hold pad 1\nif hold pad 2'):
        try:
            validate(timed, timed.replace('hold pad 45', bad))
        except ValueError:
            continue
        raise AssertionError(f'Accepted invalid plate: {bad!r}')
    for second in ('hold pad 3', 'stand pad'):
        try:
            validate(timed, timed + f'when\nif {second}\ndo 0 exit RELAY\n')
        except ValueError:
            continue
        raise AssertionError('Accepted a second ending on the same plate')
    for ticks in (True, '30', 0, -1, 1.5, 32768):
        try:
            hold(pad, ticks)
        except ValueError:
            continue
        raise AssertionError(f'Accepted invalid hold length: {ticks!r}')
    for conditions in ((stand(pad), hold(pad, 1)), (hold('missing', 10),), ('hold',), ('stand pad 3',)):
        try:
            m.when(*conditions, then=[win()])
        except ValueError:
            continue
        raise AssertionError(f'Accepted invalid plate conditions: {conditions}')


def check_orders():
    from mission import Mission, after, bombard, dead, marked, start, win

    m = Mission({}, floor=None)
    m.group('a', [1])
    m.group('b', [2])
    m.group('empty', [])
    m.when(start(), then=[after(2, bombard('a'))])
    m.when(marked('a'), dead('a'), then=[win()])
    source = m.text()
    assert source.startswith('overlay\ngroup a 1\n') and 'do 2 bombard a\n' in source

    def validate(text, name='BATTLE'):
        edit_mission.validate_export(source, text, 7, source_map=name)

    def reject(fn, *args, **kwargs):
        try:
            fn(*args, **kwargs)
        except ValueError:
            return
        raise AssertionError(f'Accepted invalid catapult order: {args}, {kwargs}')

    validate(source.replace('do 2 bombard', 'do\t000 bombard').replace('\n', '\r\n'))
    validate(source.replace('do 2 bombard', 'do 2147483647 bombard'))
    for bad in ('-0', '-1', '+1', '2147483648', '1.2', '1e2', '0\u00a0'):
        reject(validate, source.replace('do 2 bombard', f'do {bad} bombard'))
    for bad in ('empty', 'missing', 'a b', 'a\u00a0', 'b', ''):
        reject(validate, source.replace('bombard a', 'bombard ' + bad))
        reject(validate, source.replace('marked a', 'marked ' + bad))
    reject(validate, source.removeprefix('overlay\n'))
    reject(validate, source.replace('do 2 bombard a', 'do 0 say fired'))
    reject(validate, source.replace('do 2 bombard a', 'do 2 bombard b\ndo 2 bombard a'))
    reject(validate, source, 'GARDEN')
    reject(validate, source, 'RELAY')
    for group in ('missing', 'empty'):
        reject(m.when, start(), then=[bombard(group)])
        reject(m.when, marked(group), then=[win()])
    for delay in (-1, 2147483648, 1.5):
        reject(m.when, start(), then=[after(delay, bombard('a'))])
    m.when(marked('b'), then=[win()])
    reject(m.text)


def check_excluded_overrides(root):
    from level_names import CAMPAIGN, BATTLE_VARIANTS
    built = root / 'built'
    built.mkdir()
    overrides = root / 'mission-overrides'
    overrides.mkdir()
    world = empty_world()
    script = 'piece door 0 64 0 64 0 256 1 2 0 0 0\nwhen\nif start\ndo 0 hide door\n'
    original = script.replace('\n', '\r\n').encode()
    editor, export = root / 'excluded.html', root / 'edited.MIS'
    edited = original.replace(b'do 0 hide', b'do 20 hide')
    export.write_bytes(edited)
    record = json.dumps(dict(base=edit_mission.digest(original), level=edit_mission.digest(world),
                             edited=edit_mission.digest(edited), text=edited.decode())).encode()
    for name in CAMPAIGN + BATTLE_VARIANTS:
        (built / f'{name}.LVL').write_bytes(world)
        (built / f'{name}.MIS').write_bytes(original)
        (overrides / f'{name}.json').write_bytes(record)
    for name in ('GARDEN', 'BATTLE512'):
        mission = built / f'{name}.MIS'
        assert 'bonus mission' in cli(mission, '--out', editor, fails=True)
        assert 'bonus mission' in cli(mission, '--keep', editor, export, fails=True)
    assert not editor.exists()
    with patch.object(edit_mission, 'load_saved', side_effect=AssertionError('Read excluded override')):
        edit_mission.apply_overrides(built)
    for name in CAMPAIGN + BATTLE_VARIANTS:
        assert (built / f'{name}.MIS').read_bytes() == original
        assert (overrides / f'{name}.json').read_bytes() == record


def check_items():
    from mission import GROUND, Mission, say, start
    from unittest import TestCase
    reject = TestCase().assertRaises
    mission = Mission({('pad', GROUND): 1, ('lamp', GROUND): 2}, floor=None)
    with reject(ValueError):
        mission.lock('gate', 51)
    mission.console('gate', 0, 0)
    mission.console('second', 400, 0)
    for flag in (50, 85, 51.0, '51'):
        with reject(ValueError):
            mission.item(flag, 0, 0, 0)
        with reject(ValueError):
            mission.lock('gate', flag)
    mission.lock('gate', mission.item(51, -32768, 0, 32767))
    mission.lock('second', 84)  # Script-granted.
    mission.when(start(), then=[say('Find the keycard')])
    source = mission.text()
    assert 'item 51 -32768 0 32767\nlock gate 51\nlock second 84\nwhen\n' in source
    assert 'overlay' not in source
    for args in ((51, 0, 0, 0), (84, -32769, 0, 0), (84, 0, 32768, 0), (84, 0, 0, True)):
        with reject(ValueError):
            mission.item(*args)
    with reject(ValueError):
        mission.lock('gate', 84)

    validate = edit_mission.validate_export
    edited = source.replace('do 0', 'do 5').replace('\n', '\r\n')
    validate(source, edited, 7)
    validate(source, edited, 7, replay=True)
    for change in ('lock gate 52', 'lock second 51', ''):
        with reject(ValueError):
            validate(source, source.replace('lock gate 51', change), 7)
    with reject(ValueError):
        validate(source, source.replace('-32768', '42'), 7, replay=True)
    for bad in ('item 051 1 2 3', 'item 50 1 2 3', 'item 84 1 2 32768', 'item 84 1 2',
                'lock gate 84', 'lock missing 51'):
        invalid = source.replace('when', bad + '\nwhen')
        with reject(ValueError):
            validate(invalid, invalid, 7)
    for invalid in (source.replace('button gate\n', ''), source.replace('lock gate 51', 'lock gate 85'),
                    source.replace('button gate\n', '').replace('when', 'button gate\nwhen'),
                    source + 'item 84 1 2 3\n', source.replace('lock gate 51\n', '') + 'lock gate 51\n'):
        with reject(ValueError):
            validate(invalid, invalid, 7)


def check_bonus_overlay(world):
    from level import Level
    from mission import Mission, ship_log, start, wake
    from unittest import TestCase

    level = Level(world)
    mission = Mission({}, floor=None)
    at = (512, 256, -24576)
    mission.group('medicine', [mission.pickup(level, 0, at)])
    mission.when(start(), then=[wake('medicine'), ship_log('Relay 314', 'Station 314 online.', 'Return.')])
    source = mission.text()
    assert edit_mission.spawn_points(level.g, source)[1] == at
    edited = source.replace('do 0 wake', 'do 5 wake').replace('\n', '\r\n')
    for replay in (False, True):
        def validate(text):
            edit_mission.validate_export(source, text, 7, replay=replay, source_map='RELAY')

        validate(edited)
        for bad in (source.replace('314', '315', 1), source.replace('do 0 log', 'do 1 log'),
                    source.replace('pickup 1 0', 'pickup 1 1'), source.replace('wake medicine', 'wake missing')):
            with TestCase().assertRaises(ValueError):
                validate(bad)
        for directive in ('cityEscort', 'retain', 'endretain', 'retain\nendretain'):
            bad = source.replace('overlay\n', f'overlay\n{directive}\n')
            with TestCase().assertRaisesRegex(ValueError, 'Invalid mission export at line 2'):
                validate(bad)
            with TestCase().assertRaisesRegex(ValueError, 'Invalid mission export at line 2'):
                edit_mission.validate_export(bad, bad, 7, replay=replay, source_map='RELAY')


def check_pickups():
    from level import Level
    from mission import Mission
    world = empty_world()
    struct.pack_into('<4I', world, 6 * 4, 1, 576, 1, 580)
    struct.pack_into('<II', world, 576, 584, 704)
    struct.pack_into('<II', world, 83 * 4, 1, 440)
    struct.pack_into('<I', world, 440, 448)
    world[448 + 0x18] = 10
    world[448 + 0x62] = 1
    check_bonus_overlay(world)
    level = Level(world)
    mission = Mission({}, floor=None)
    at = (-32768, 0, 32767)
    assert mission.pickup(level, 0, at) == 1
    mission.group('items', [0, 1])
    source = mission.text()
    assert source == 'overlay\npickup 1 0 -32768 0 32767\ngroup items 0 1\n'
    assert edit_mission.spawn_points(world, source) == {0: (0, 0, 0), 1: at}
    edit_mission.validate_export(source, source, 7)
    for changed in (source.replace('32767', '123'), '\n' + source, source.removeprefix('overlay\n'),
                    source.replace('pickup', 'when\nif start\ndo 0 win\npickup')):
        try:
            edit_mission.validate_export(source, changed, 7)
        except ValueError:
            continue
        raise AssertionError('Edited a fixed pickup or displaced its overlay marker')

    def reject(src=0, xyz=at):
        try:
            mission.pickup(level, src, xyz)
        except ValueError:
            return
        raise AssertionError('Accepted invalid pickup')

    reject(-1)
    reject(1)
    reject(xyz=(0, -32769, 0))
    reject(xyz=(0, 0, 32768))
    for offset, value in ((0x18, 9), (0x18, 11), (0x18, 12), (0x18, 16), (0x18, 28),
                          (0x40, 1), (0x41, 1), (0x62, 0), (0x62, 2)):
        level.g[448 + offset] = value
        reject()
        level.g[448 + offset] = world[448 + offset]
    level.g[32] = 0
    reject()
    level.g[32] = world[32]
    for index in range(2, 33):
        assert mission.pickup(level, 0, at) == index
    reject()
    assert level.g == world and level.table == [448]
    mission = Mission({})
    level.table *= 32767
    assert mission.pickup(level, 0, at) == 32767
    reject()
    level.table.pop()
    try:
        mission.text()
    except ValueError as exc:
        assert 'base level spawns' in str(exc)
    else:
        raise AssertionError('Base table changed after pickup placement')


def check_legacy(root, name):
    import build_pack
    import fronts
    from unittest import TestCase

    built = root / 'built'
    built.mkdir()
    mission = built / f'{name}.MIS'
    receipt = mission.with_suffix('.MIS.sha256')
    world = empty_world()
    # Cover the highest material index used by the generated pieces.
    world.extend(bytes(448))
    struct.pack_into('<2I', world, 48, 544, 1056)
    mission.with_suffix('.LVL').write_bytes(world)
    relay = name == 'RELAY'
    script = fronts.Mission(fronts.terrain.palette(relay).ids)
    (fronts.relay_mission if relay else fronts.canyon_mission)(script)
    source = script.text().encode('ascii')
    mission.write_bytes(source)
    assert edit_mission.check_pack_script(mission) == receipt and not receipt.exists()
    editor, export = root / 'editor.html', root / 'edited.MIS'
    saved = root / 'mission-overrides' / f'{name}.json'
    first = source.replace(b'do 0 say', b'do 1 say', 1)
    assert first != source
    export.write_bytes(first)
    edit_mission.generate(mission, editor)
    edit_mission.keep(mission, editor, export)
    # Simulate an old build that applied the edit without issuing a receipt.
    mission.write_bytes(first)
    assert not receipt.exists()
    edit_mission.check_pack_script(mission)
    mission.write_bytes(first + b'\n')
    with TestCase().assertRaisesRegex(ValueError, 'Existing script preserved'):
        edit_mission.check_pack_script(mission)
    mission.write_bytes(first)
    edit_mission.generate(mission, editor)
    second = first.replace(b'do 1 say', b'do 2 say', 1)
    export.write_bytes(second)
    edit_mission.keep(mission, editor, export)
    assert receipt.read_text().strip() == edit_mission.digest(first)
    assert mission.read_bytes() == first
    edit_mission.write_pack_script(mission, source)
    edit_mission.apply_overrides(built)
    assert mission.read_bytes() == second
    for path in (mission, receipt, saved):
        target = root / path.name
        path.rename(target)
        path.hardlink_to(target)
        with patch.object(build_pack, 'out', built), patch.object(build_pack, 'build_levels') as levels:
            with TestCase().assertRaisesRegex(ValueError, 'Existing link preserved'):
                build_pack.build()
            levels.assert_not_called()
        assert path.samefile(target)
        path.unlink()
        target.rename(path)


def check_promotion(root, name):
    import build_pack

    mission = root / 'built' / f'{name}.MIS'
    mission.parent.mkdir()
    level = mission.with_suffix('.LVL')
    level.write_bytes(empty_world())
    source = b'piece door 0 64 0 64 0 256 1 2 0 0 0\nwhen\nif start\ndo 0 hide door\n'
    receipt = mission.with_suffix('.MIS.sha256')

    def rebuild():
        edit_mission.write_pack_script(mission, source)
        edit_mission.apply_overrides(mission.parent)

    for prior in (source, b'', b'when\nif start\ndo 42 win\n'):
        mission.write_bytes(prior)
        try:
            with patch.object(build_pack, 'out', mission.parent), patch.object(
                    build_pack, 'build_levels', side_effect=AssertionError('Started a partial rebuild')):
                build_pack.build()
        except ValueError as exc:
            assert 'Existing script preserved' in str(exc) and mission.read_bytes() == prior
        else:
            raise AssertionError('Overwrote a standalone script')
        assert not receipt.exists() and not (mission.parent / '.pack.lock').exists()
    mission.unlink()
    receipt.write_bytes(b'my notes\n')
    try:
        rebuild()
    except ValueError as exc:
        assert 'Existing file preserved' in str(exc) and receipt.read_bytes() == b'my notes\n'
        assert not mission.exists()
    else:
        raise AssertionError('Overwrote an unrelated receipt')
    receipt.unlink()
    rebuild()
    rebuild()
    assert mission.read_bytes() == source
    editor, export = root / f'{name}.html', root / f'{name}-edited.MIS'
    saved = root / 'mission-overrides' / f'{name}.json'
    for n in (10, 20):
        cli(mission, '--out', editor)
        edited = source.replace(b'do 0 hide', f'do {n} hide'.encode())
        export.write_bytes(edited)
        cli(mission, '--keep', editor, export)
        rebuild()
        assert mission.read_bytes() == edited and receipt.read_text().strip() == edit_mission.digest(edited)
        assert edit_mission.level_path(mission) == level
    saved.rename(root / 'aside.json')
    rebuild()
    assert mission.read_bytes() == source
    # A hand edit after the first build still belongs to the player.
    mission.write_bytes(prior)
    try:
        rebuild()
    except ValueError as exc:
        assert 'Existing script preserved' in str(exc) and mission.read_bytes() == prior
    else:
        raise AssertionError('Overwrote a manual edit')


def check(root):
    built = root / 'built'
    built.mkdir()
    mission = built / 'CANYON.MIS'
    level = built / 'CANYON.LVL'
    editor = root / 'editor.html'
    exported = root / 'CANYON-edited.MIS'
    saved = root / 'mission-overrides' / 'CANYON.json'
    world = empty_world()
    level.write_bytes(world)
    base = (b'floor -1000\r\npit -128 128 -256 256 -2000\r\ngroup g 1\r\n'
            b'piece gate 0 64 0 64 -1000 -744 1 2 0 0 0\r\n'
            b'piece lift 128 256 0 64 -1000 -744 1 2 0 0 0\r\nshuttle lift 0 0 256 30 10 1\r\n'
            b'when\r\nif start\r\ndo 0 checkpoint3 0 0 -1000 90\r\ndo 15 wake g\r\n'
            b'when\r\nif dead g\r\ndo 20 move gate 0 0 -256 30')
    edit_mission.write_pack_script(mission, base)

    def run(*args, fails=False):
        return cli(mission, *args, fails=fails)

    def skipped():
        original, kept = mission.read_bytes(), saved.read_bytes()
        with contextlib.redirect_stderr(io.StringIO()) as log:
            edit_mission.apply_overrides(built)
        assert 'Skipped' in log.getvalue()
        assert mission.read_bytes() == original and saved.read_bytes() == kept

    run('--out', editor)
    edit_mission.apply_overrides(built)
    assert not saved.parent.exists()
    deck = b'piece deck 256 512 0 256 -1000 -984 1 2 0 0 0\r\n'
    path = b'shuttle deck 512 0 0 60 15 0\r\n'
    switch = b'piece lever 512 640 0 128 -1000 -840 1 2 0 0 0\r\nbutton lever\r\n'
    camera = b'do 0 camera -5320 20110 -21260 -5368 20572 -21685 55\r\n'
    first = (base.replace(b'-256 30', b'-320 45').replace(b'do 15 wake g\r\n', b'do 15 wake g\r\n' + camera)
             .replace(b'when\r\n', deck + path + switch + b'when\r\n', 1)
             + b'\r\nwhen\r\nif press lever\r\ndo 0 run deck')
    for invalid in (first.replace(path, path * 2), first.replace(path, b''),
                    first.replace(path, b'shuttle deck 0 0 0 60 15 0\r\n'),
                    first.replace(path, b'button deck\r\n' + path),
                    first.replace(path, path + b'shuttle gate 0 0 256 60 15 1\r\n'),
                    first + b'\r\ndo 0 fall deck 12', first + b'\r\ndo 0 move deck 0 0 256 30',
                    first.replace(b'shuttle lift 0 0 256 30 10 1\r\n', b'')):
        exported.write_bytes(invalid)
        run('--keep', editor, exported, fails=True)
        assert not saved.exists()
    # Even a stationary authored solid must remain free of new path definitions.
    exported.write_bytes(first.replace(b'move gate 0 0 -320 45', b'move deck2 0 0 -320 45')
                         .replace(path, path + deck.replace(b'deck', b'deck2') +
                                  b'shuttle gate 0 0 256 60 15 1\r\n'))
    assert 'outside the editor' in run('--keep', editor, exported, fails=True)
    exported.write_bytes(first)
    run('--keep', editor, exported)
    assert mission.read_bytes() == base
    pending = saved.read_bytes()
    exported.write_bytes(base.replace(b'-256 30', b'-420 50'))
    assert 'Rebuild' in run('--keep', editor, exported, fails=True)
    assert saved.read_bytes() == pending and mission.read_bytes() == base
    edit_mission.apply_overrides(built)
    assert mission.read_bytes() == first
    assert 'does not match' in run('--keep', editor, exported, fails=True)
    run('--out', editor)
    edited_camera = b'do 9 camera -32768 0 32767 1 0 -32768 1\r\n'
    second = (first.replace(camera, edited_camera).replace(b'-2000', b'-2100').replace(b'0 0 -1000 90', b'0 0 -2100 90')
              .replace(path, b'shuttle deck 640 0 0 72 12 0\r\n')
              .replace(b'1 2 0 0 0', b'1 2 0 1 0', 1)
              + b'\r\nwhen\r\nif enter 0 64 0 64\r\nif hold gate 45\r\ndo 9 wake g\r\n'
              + b'do 2 fall gate 24\r\ndo 0 checkpoint3 32 32 -2100 3072\r\n')
    exported.write_bytes(second)
    run('--keep', editor, exported)
    edit_mission.write_pack_script(mission, base)
    edit_mission.apply_overrides(built)
    assert mission.read_bytes() == second
    run('--out', editor)
    kept = saved.read_bytes()
    edit_mission.validate_export(second.decode(), second.replace(edited_camera,
                                 b'do 2147483647 camera 0 0 1 0 1 1 32767\r\n').decode(), 7)
    custom = second.replace(edited_camera, b'do 9 camera 0.5 0 10 1 0 0 90\r\n').decode()
    edit_mission.validate_export(custom, custom.replace('do 9 wake', 'do 8 wake'), 7)
    try:
        edit_mission.validate_export(custom, custom.replace('0.5 ', '0.75 '), 7)
    except ValueError:
        pass
    else:
        raise AssertionError('Changed a read-only camera')
    for args in (b'0 0 1 0 0 2 30', b'-32769 0 1 1 0 2 30', b'0 0 1 1 0 32768 30',
                 b'0 0 1 1 0 2.5 30', b'0 0 1 1 0 2', b'0 0 1 1 0 2 0',
                 b'0 0 1 1 0 2 32768', b'0 0 1 1 0 2 30 extra'):
        exported.write_bytes(second.replace(edited_camera, b'do 0 camera ' + args + b'\r\n'))
        run('--keep', editor, exported, fails=True)
        assert saved.read_bytes() == kept
    exported.write_bytes(second.replace(b'move gate', b'move lift'))
    assert 'shuttle path' in run('--keep', editor, exported, fails=True)
    assert saved.read_bytes() == kept
    checkpoint = b'do 0 checkpoint3 0 0 -2100 90\r\n'
    stand = b'if hold gate 45\r\n'
    legacy = second.replace(checkpoint, b'do 0 checkpoint 64 0 90\r\n')
    appended = b'when\r\nif stand gate\r\ndo 0 run lift\r\n'
    edit_mission.validate_export(legacy.decode(), (second + appended).decode(), 7)
    edit_mission.validate_export(second.decode(), second.replace(
        b'do 20 move', b'do 0 checkpoint3 0 0 -1500 90\r\ndo 20 move').decode(), 7)
    for bad in (b'', second.replace(b'move gate', b'move missing'),
                second.replace(edited_camera, b'') + edited_camera,
                second + b'do 0 shake 12\r\n', second.replace(edited_camera, b'do 0 future 12\r\n'),
                second + b'do 0 run gate\r\n',
                (second + appended).replace(b'256 30 10 1', b'256 0 10 1'),
                second.replace(checkpoint, b'').replace(b'do 20 move', checkpoint + b'do 20 move'),
                second.replace(stand, b'').replace(b'if dead g', stand + b'if dead g'),
                second.replace(b'when\r\n', appended + b'when\r\n', 1),
                 second.replace(b'hold gate', b'hold missing'),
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
        run('--keep', editor, exported, fails=True)
        assert saved.read_bytes() == kept

    edit_mission.write_pack_script(mission, base)
    mission.write_bytes(base + b'\r\n')
    skipped()
    run('--out', editor)
    assert 'Existing script preserved' in run('--keep', editor, exported, fails=True)
    mission.write_bytes(base)
    level.write_bytes(world + b'x')
    skipped()
    run('--out', editor)
    assert 'Stale override' in run('--keep', editor, exported, fails=True)
    level.write_bytes(world)
    saved.write_bytes(kept.replace(b'-320 45', b'-321 45'))
    skipped()
    saved.write_bytes(b'{')
    skipped()


if __name__ == '__main__':
    check_items()
    check_pickups()
    print('Mission pickups: fixed coordinates, donor checks and spawn limits passed')
    check_sequence()
    print('Timed switches: creation, reversal, limits and invalid pairs passed')
    check_hold()
    print('Timed plates: conversions, limits, duplicate exits and invalid records passed')
    check_orders()
    print('Catapult orders: timing, target and prerequisite preservation passed')
    with TemporaryDirectory(dir=sys.argv[1]) as folder:
        check_excluded_overrides(Path(folder))
    print('Campaign and shared army overrides ignored and preserved')
    for name in sorted(edit_mission.PROMOTED_MAPS):
        if name in edit_mission.LEGACY_SCRIPTS:
            with TemporaryDirectory(dir=sys.argv[1]) as folder:
                check_legacy(Path(folder), name)
        with TemporaryDirectory(dir=sys.argv[1]) as folder:
            check_promotion(Path(folder), name)
        print(f'Standalone {name} exports preserved when upgrading the pack')
    with TemporaryDirectory(dir=sys.argv[1]) as folder:
        check_paths(Path(folder))
    print('Legacy shuttle replay, repeat edits and new path limits passed')
    with TemporaryDirectory(dir=sys.argv[1]) as folder:
        check_editors(Path(folder))
    with TemporaryDirectory(dir=sys.argv[1]) as folder:
        check_packed_editors(Path(folder))
    with (TemporaryDirectory(dir=sys.argv[1]) as folder, patch.object(edit_mission, 'BLANK_MAPS', {'TEST'}),
          patch.object(edit_mission, 'CUSTOM', [*edit_mission.CUSTOM, 'TEST'])):
        check_blank(Path(folder))
    print('Bonus editors, competing builders and standalone script preservation passed')
    with TemporaryDirectory(dir=sys.argv[1]) as folder:
        check(Path(folder))
    print('Mission overrides: round-trip, repeat edits, stale bases and malformed input passed')
