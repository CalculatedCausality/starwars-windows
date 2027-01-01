"""Build offline mission editors for standalone bonus maps."""
import argparse
from collections import Counter
from contextlib import contextmanager
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import stat
import struct
import sys
from tempfile import NamedTemporaryFile

# -I excludes this script's directory from the module search path.
if __name__ == '__main__':
    sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'web'))
import records
from map import World
from level_names import CUSTOM
from mission import exit_targets


def terrain(data, level_name):
    world = World(data)
    city = level_name.upper() == 'BIGCITY'
    surfaces = []
    for x, y, z, _, block in world.blocks():
        # native/viewer.c cells(): split the mirrored city by block origin.
        if city:
            if z >= -0x4000:
                y -= 0x4600
                z += 0xa00
            else:
                z -= 0xa00
        for kind, flags, _, points in world.faces(x, y, z, block):
            # Ground search excludes flags 1 and 8. Also skip decoration,
            # fall-through faces and vertical walls. Ground material varies.
            if flags & 0x8000000b:
                continue
            a, b, c = points[:3]
            if (b[0]-a[0])*(c[1]-a[1]) == (b[1]-a[1])*(c[0]-a[0]):
                continue
            # LVL quads are triangle strips. Walk the perimeter for canvas.
            if len(points) == 4:
                points[2], points[3] = points[3], points[2]
            surfaces.append([max(p[2] for p in points), kind, *points])
    surfaces.sort(key=lambda face: face[0])
    return surfaces, (world.rows - world.kinds) // 8 - 1


def spawn_points(level, source):
    """Read only the spawn IDs actually referenced by the mission."""
    count, table = struct.unpack_from('<II', level, 83 * 4)
    points = {}
    pickups = {}
    for line in source.splitlines():
        fields = line.split()
        if fields[:1] == ['pickup'] and len(fields) == 6:
            try:
                index, donor, *xyz = map(int, fields[1:])
            except ValueError:
                continue
            if (index == count + len(pickups) <= 32767 and len(pickups) < 32
                    and 0 <= donor < count and all(-32768 <= n <= 32767 for n in xyz)):
                pickups[index] = tuple(xyz)
        if fields[:1] != ['group']:
            continue
        for token in fields[2:]:
            if not token.isdecimal():
                continue
            index = int(token)
            if index in pickups:
                points[index] = pickups[index]
            elif index < count and table + 4*count <= len(level):
                record, = struct.unpack_from('<I', level, table + 4*index)
                if record and record + 0x4a <= len(level):
                    points[index] = struct.unpack_from('<3h', level, record + 0x44)
    return points


def digest(data):
    return sha256(data).hexdigest()


def level_names():
    return CUSTOM.copy()


# No builder owns a sidecar on these maps. Treat even an empty one as
# the author's file. Never generate, replace or remove it during a rebuild.
BLANK_MAPS = set(CUSTOM).difference({'BATTLE', 'CANYON', 'RELAY'})
# Exact output of fronts.py from 42a563d through 997c143, before receipts.
# BATTLE accepted standalone exports and always requires a receipt.
LEGACY_SCRIPTS = {
    'CANYON': 'c67d3e8dac28105427cfcc53b05adbd0c475dc4fb326fb53d5affcdb97f82852',
    'RELAY': 'c834e259bff28bf6c146f44f13e505d0bf8c6964c082e5fc939b7335d181e4a3',
}
PROMOTED_MAPS = {'BATTLE', *LEGACY_SCRIPTS}


def require_bonus(name):
    if name not in CUSTOM:
        raise ValueError(f'Expected a bonus mission: {", ".join(CUSTOM)}. Army sizes share BATTLE.MIS.')


def level_path(mission):
    require_bonus(mission.stem.upper())
    for ext in ('.LVL', '.lvl'):
        path = mission.with_suffix(ext)
        if path.exists():
            return path
    raise FileNotFoundError(mission.with_suffix('.LVL'))


def packed_editor_level(mission):
    """Use the game's terrain when a Windows folder has only its editable scripts."""
    built = mission.parent.absolute()
    if built.name != 'built' or built.parent.name != 'modding':
        return None
    # A loose map can be an author's work in progress. Keep it paired with
    # its script, and never borrow a missing level during a pack rebuild.
    if any(os.path.lexists(mission.with_suffix(ext)) for ext in ('.LVL', '.lvl')):
        return None
    try:
        assets = records.windows_assets(built.parent.parent.resolve(strict=True))
    except FileNotFoundError:
        return None
    return records.installed_level(assets / 'world.tpr', mission.stem.upper(), bonus=True)


def mission_source(mission):
    require_bonus(mission.stem.upper())
    try:
        return mission.read_bytes()
    except FileNotFoundError:
        if mission.parent.name != 'built' or mission.is_symlink() or mission.stem not in BLANK_MAPS:
            raise
        return b''


def material_limit(level):
    world = World(level)
    return (world.rows - world.kinds) // 8 - 1


def validate_export(original, edited, limit, *, replay=False, source_map=None):
    """Allow the editor's changes only. Leave all other authored records intact."""
    if source_map is not None:
        require_bonus(source_map)
    if original.startswith(('overlay\n', 'overlay\r\n')) and not edited.startswith(('overlay\n', 'overlay\r\n')):
        raise ValueError('Keep the overlay marker on the first line')
    prior = {}
    # Old scripts can contain a win followed by other actions or one timed
    # before them. Only inherit those exceptions from an existing win. A
    # reopened exit can become a win, but must still survive a base rebuild.
    win_delays, win_tails = {}, Counter()
    targets = exit_targets(source_map)

    def scan(text, authored=None, authored_rules=None):
        fixed, pieces, buttons, groups = [], set(), set(), set()
        overlay = text.startswith(('overlay\n', 'overlay\r\n'))
        battery = source_map == 'BATTLE' and overlay
        populated, ordered, required = set(), set(), set()
        bounds, shuttles, falls = {}, {}, Counter()
        rocks, crushers = set(), set()
        items, locks = set(), set()
        # The editor appends rules. Within a rule it can add conditions/actions
        # and edit their arguments, but cannot transfer them to another rule.
        membership = Counter()
        effects = Counter()
        rules = actions = conditions = 0
        pits = []
        plate = None
        visible = set()
        plates = set()
        floor = None
        in_actions = False
        routes = set()
        lines = text.split('\n')
        for i, line in enumerate(lines, 1):
            line = line.removesuffix('\r')
            t = line.split()
            if not t:
                continue

            def check(ok):
                if not ok:
                    raise ValueError(f'Invalid mission export at line {i}: {t[0]}')

            def numbers(args, count, low=-32768, high=32767):
                check(len(args) == count and all(re.fullmatch(r'-?[0-9]+', s)
                      and low <= int(s) <= high for s in args))
                return list(map(int, args))

            check(len(line.encode()) <= 509 and not re.search(r'[\x00-\x08\x0a-\x1f]', line))
            op = t[0]
            # Reject obsolete directives even when the saved base includes them.
            check(op not in ('cityEscort', 'retain', 'endretain'))
            if op in ('piece', 'button') and len(t) >= 2:
                membership[op, t[1]] += 1
            if op == 'floor':
                check(floor is None)
                floor, = numbers(t[1:], 1)
                fixed.append(line)
            elif op == 'pit':
                x, X, y, Y, z = numbers(t[1:], 5)
                pits.append(z)
                check(x < X and y < Y and len(pits) <= 128)
            elif op in ('smoke', 'embers'):
                effects[op] += 1
                check(sum(effects.values()) <= 64)
                try:
                    # Python splits at Unicode spaces that the native reader
                    # cannot consume. Keep any such original line read-only.
                    check(not re.search(r'[^\S \t]', line))
                    numbers(t[1:4], 3)
                    numbers(t[4:5], 1, 1)
                    if op == 'smoke':
                        numbers(t[5:6], 1, 1)
                    else:
                        numbers(t[5:6], 1, 0, 0)
                    check(len(t) == 7 and re.fullmatch(r'(?:0[xX])?[0-9a-fA-F]{1,6}', t[6]))
                except ValueError:
                    # Keep previously opaque hand-written directives read-only.
                    fixed.append((rules, line))
            elif op == 'piece':
                check(not rules and len(t) == 13 and len(t[1].encode()) <= 23 and t[1] not in pieces)
                x, X, y, Y, z, Z = numbers(t[2:8], 6)
                check(x < X and y < Y and z < Z)
                bounds[t[1]] = ((x, X), (y, Y), (z, Z))
                numbers(t[8:10], 2, 1, limit)
                hidden, _, crushes = numbers(t[10:], 3, 0, 1)
                if crushes:
                    crushers.add(t[1])
                if not hidden:
                    visible.add(t[1])
                pieces.add(t[1])
            elif op == 'button':
                check(not rules and len(t) == 2 and t[1] in pieces and t[1] not in buttons)
                check(t[1] not in rocks)
                buttons.add(t[1])
            elif op in ('item', 'lock'):
                # The offline editor preserves these lines verbatim. Recheck
                # references even when replaying a saved edit after a rebuild.
                check(not rules and not re.search(r'[^\S \t]', line))
                if op == 'item':
                    flag, = numbers(t[1:2], 1, 51, 84)
                    numbers(t[2:], 3)
                    check(flag not in items)
                    items.add(flag)
                else:
                    check(len(t) == 3 and t[1] in buttons and t[1] not in locks)
                    numbers(t[2:], 1, 51, 84)
                    locks.add(t[1])
                fixed.append(line)
            elif op == 'rock':
                check(not rules and len(t) == 2 and t[1] in pieces and t[1] not in rocks)
                check(not re.search(r'[^\S \t]', line))
                check(t[1] not in buttons and t[1] not in crushers)
                rocks.add(t[1])
                # Existing pieces keep their shape. New pieces may be rocks.
                if authored is None or t[1] in authored:
                    fixed.append(line)
            elif op == 'shuttle':
                check(not rules and len(t) == 8 and t[1] in pieces and t[1] not in shuttles)
                shuttles[t[1]] = numbers(t[2:5], 3)
                numbers(t[5:6], 1, 1)
                numbers(t[6:7], 1, 0)
                numbers(t[7:], 1, 0, 1)
                # Only new pieces may gain a path. Keep authored path identities
                # and order fixed while allowing edits to travel and timing.
                if authored is None or t[1] in authored:
                    fixed.append(tuple(t[:2]))
            elif op == 'when':
                check(len(t) == 1 and (not rules or in_actions))
                rules += 1
                new_rule = authored_rules is not None and rules > authored_rules
                ending = None
                latest = 0
                tail = 0
                triggers = []
                plate = None
                conditions = 0
                in_actions = False
            elif op == 'if':
                check(rules and not in_actions and len(t) >= 2)
                conditions += 1
                check(conditions <= 4)
                # A timed plate is the same contact condition with a duration.
                membership[rules, op, 'stand' if t[1] == 'hold' else t[1]] += 1
                triggers.append(tuple(t[1:]))
                if t[1] == 'enter':
                    x, X, y, Y = numbers(t[2:], 4)
                    check(x < X and y < Y)
                    triggers[-1] = ('enter', x, X, y, Y)
                elif t[1] in ('stand', 'hold'):
                    timed = t[1] == 'hold'
                    check(len(t) == (4 if timed else 3) and t[2] in pieces and plate is None)
                    if timed:
                        check(not re.search(r'[^\S \t]', line))
                        numbers(t[3:], 1, 1)
                    plate = t[2]
                    plates.add(plate)
                    # Changing the duration cannot create a second exit here.
                    triggers[-1] = ('stand', plate)
                elif t[1] in ('press', 'dead'):
                    check(len(t) == 3 and t[2] in (buttons if t[1] == 'press' else groups))
                elif t[1] == 'marked':
                    check(battery and len(t) == 3 and t[2] in populated and not re.search(r'[^\S \t]', line))
                    required.add(t[2])
                    fixed.append((rules, 'marked', t[2]))
                elif t[1] == 'sequence':
                    check(len(t) == 5 and t[2] != t[3] and {t[2], t[3]} <= buttons)
                    numbers(t[4:], 1, 1)
                else:
                    fixed.append(line)
            elif op == 'do':
                check(conditions and len(t) >= 3)
                in_actions = True
                actions += 1
                delay, = numbers(t[1:2], 1, 0, 2147483647)
                verb = t[2]
                if ending is not None:
                    check(ending == 'win' and not new_rule)
                    tail += 1
                    if authored is None:
                        win_tails[rules] = tail
                    else:
                        check((replay and rules in win_delays) or tail <= win_tails[rules])
                if verb == 'exit' or (targets and verb == 'win'):
                    check(ending is None and not re.search(r'[^\S \t]', line))
                    if verb == 'exit':
                        check(len(t) == 4 and t[3] in targets and not t[1].startswith('-') and delay >= latest)
                        check(any(c[0] != 'start' for c in triggers))
                    else:
                        check(len(t) == 3)
                        if authored is None:
                            win_delays[rules] = latest
                        elif not replay or rules not in win_delays:
                            check(latest <= max(delay, win_delays.get(rules, 0)))
                    ending = verb
                    # A conversion keeps the authored rule, delay and position
                    # among protected actions. Only append new spatial routes.
                    if not new_rule:
                        fixed.append((rules, 'victory', t[1]))
                    else:
                        check(any(c[0] in ('stand', 'enter') for c in triggers))
                    route = next((c for c in triggers if c[0] == 'stand'), tuple(sorted(triggers)))
                    check(route not in routes)
                    routes.add(route)
                    continue
                latest = max(latest, delay)
                membership[rules, op, 'checkpoint' if verb == 'checkpoint3' else verb] += 1
                if verb == 'say':
                    check(len(t) > 3 and len(line.split(None, 3)[3].encode()) <= 63)
                elif verb == 'bombard':
                    check(battery and len(t) == 4 and t[3] in populated)
                    check(not t[1].startswith('-') and not re.search(r'[^\S \t]', line))
                    # The editor adjusts timing, but preserves the target
                    # and the rule that makes it available.
                    ordered.add(t[3])
                    fixed.append((rules, verb, t[3]))
                elif verb == 'dust':
                    check(not re.search(r'[^\S \t]', line))
                    numbers(t[3:6], 3)
                    numbers(t[6:], 1, 1, 512)
                elif verb == 'camera':
                    try:
                        x, y, _, tx, ty, _ = numbers(t[3:9], 6)
                        check((x, y) != (tx, ty))
                        numbers(t[9:], 1, 1)
                    except ValueError:
                        # A custom shot outside the editor's supported range
                        # must match the original line and rule exactly.
                        fixed.append((rules, line))
                elif verb in ('checkpoint', 'checkpoint3'):
                    numbers(t[3:], 4 if verb == 'checkpoint3' else 3)
                elif verb in ('move', 'fall', 'hide', 'show', 'run', 'wake'):
                    check(len(t) >= 4 and t[3] in (groups if verb == 'wake' else pieces))
                    if verb == 'run':
                        check(t[3] in shuttles)
                    if verb == 'fall':
                        falls[t[3]] += 1
                    if verb == 'move' and t[3] in shuttles:
                        raise ValueError(f'Line {i}: edit the shuttle path for {t[3]} instead of using {verb}.')
                    if verb == 'move':
                        numbers(t[4:7], 3)
                        numbers(t[7:], 1, 1)
                    else:
                        numbers(t[4:], int(verb == 'fall'), 0)
                        if verb == 'show' and t[3] != plate:
                            visible.add(t[3])
                else:
                    # Includes ship logs: preserve the delay and all text (even
                    # standalone numbers) verbatim in the original rule.
                    fixed.append((rules, line))
            else:
                if op == 'pickup':
                    check(not rules)
                if op == 'group':
                    check(len(t) >= 2)
                    groups.add(t[1])
                    if len(t) > 2:
                        populated.add(t[1])
                fixed.append(line)
        if not required <= ordered:
            raise ValueError('Missing catapult order for a marked group')
        if (rules and not in_actions) or len(pieces) > 192 or len(buttons) > 24 or rules > 128 or actions > 256:
            raise ValueError('Incomplete rule or mission capacity exceeded')
        for name, travel in shuttles.items():
            if authored is None:
                prior[name] = travel, bounds[name], falls[name], name in buttons
                continue
            # A rebuild compares an old saved edit with the generated base.
            # Earlier versions allowed zero travel and falls on existing paths.
            # They could never add paths, so new ones always get every check.
            if replay and name in prior:
                continue
            old, box, count, switch = prior.get(name, (None, None, 0, False))
            if falls[name] > count or (name in buttons and not switch):
                raise ValueError(f'The shuttle path for {name} conflicts with a fall or switch')
            if not any(travel) and (old is None or any(old)):
                raise ValueError(f'Set travel on at least one axis for {name}')
            for axis, (low, high) in enumerate(bounds[name]):
                if old is not None and box[axis] == (low, high) and old[axis] == travel[axis]:
                    continue
                if low + travel[axis] < -32768 or high + travel[axis] > 32767:
                    raise ValueError(f'Keep the destination of {name} within -32768 to 32767 on {"XYZ"[axis]}. '
                                     'Shorten the trip or move the platform.')
        if not plates <= visible:
            raise ValueError('A pressure plate must be visible or have a show action')
        if floor is not None and any(z >= floor for z in pits):
            raise ValueError('Pit floor must be below the mission floor')
        return fixed, pieces, buttons, rules, actions, len(pits), membership, effects

    before = scan(original)
    after = scan(edited, before[1], before[3])
    if (not edited.strip() or before[0] != after[0]
            or not all(a <= b for a, b in zip(before[1:], after[1:]))):
        raise ValueError('Export removed mission content or changed records outside the editor')


def atomic_write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = NamedTemporaryFile(dir=path.parent, delete=False)
    try:
        with tmp:
            tmp.write(data)
        Path(tmp.name).replace(path)
    finally:
        Path(tmp.name).unlink(missing_ok=True)


def override_dir(out):
    return out.parent / 'mission-overrides'


def reject_link(path):
    try:
        info = path.lstat()
    except FileNotFoundError:
        return
    if (stat.S_ISLNK(info.st_mode) or getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT
            or (stat.S_ISREG(info.st_mode) and info.st_nlink > 1)):
        raise ValueError(f'Existing link preserved. Move {path} aside before rebuilding.')


@contextmanager
def pack_lock(out):
    """Exclude another builder or export from the entire rebuild, including undo."""
    reject_link(out / '.pack.lock')
    with (out / '.pack.lock').open('a+b') as lock:
        try:
            if os.name == 'nt':
                import msvcrt
                lock.seek(0)
                msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError as exc:
            raise ValueError(f'Cannot lock {out}. Finish any other pack build first.') from exc
        yield  # Closing the descriptor releases the lock, including on error.


def load_saved(path):
    record = json.loads(path.read_bytes())
    keys = {'base', 'level', 'edited', 'text'}
    if (not isinstance(record, dict) or set(record) != keys
            or not all(isinstance(v, str) for v in record.values())
            or digest(record['text'].encode()) != record['edited']):
        raise ValueError('Damaged override')
    return record


def check_pack_script(mission):
    """Recognise our last output independently of any pending edit."""
    name = mission.stem.upper()
    require_bonus(name)
    reject_link(mission)
    if name not in PROMOTED_MAPS:
        return None
    receipt = mission.with_suffix('.MIS.sha256')
    saved = override_dir(mission.parent) / (mission.stem + '.json')
    for path in (receipt, saved.parent, saved, mission.with_suffix('.LVL')):
        reject_link(path)
    previous = receipt.read_bytes() if receipt.exists() else None
    if previous is not None and not re.fullmatch(rb'[0-9a-f]{64}\n', previous):
        raise ValueError(f'Existing file preserved. Move {receipt} aside before rebuilding.')
    if mission.exists():
        current = digest(mission.read_bytes())
        expected = previous[:-1].decode() if previous else LEGACY_SCRIPTS.get(name)
        if current != expected:
            if previous is None and expected and saved.exists():
                record = load_saved(saved)
                if (record['base'] == expected and record['edited'] == current
                        and record['level'] == digest(level_path(mission).read_bytes())):
                    return receipt
            raise ValueError(f'Existing script preserved. Move {mission} aside before rebuilding.')
    return receipt


def write_pack_script(mission, data):
    """Keep the last generated digest separate from the next pending edit."""
    receipt = check_pack_script(mission)
    atomic_write(mission, data)
    if receipt is not None:
        atomic_write(receipt, (digest(data) + '\n').encode('ascii'))


def keep(mission, editor, export):
    if mission.parent.name != 'built' or export.suffix.lower() != '.mis':
        raise ValueError('Expected built/NAME.MIS and an exported .MIS')
    if mission.stem.upper() in BLANK_MAPS:
        raise ValueError(f'This map uses your own script. Back up your export and place a copy at {mission}.')
    receipt = check_pack_script(mission)
    match = re.search(r'^const data = (.*);$', editor.read_text(encoding='utf-8'), re.M)
    if not match:
        raise ValueError('Expected a generated editor HTML file')
    data = json.loads(match[1])
    source = mission.read_bytes()
    level = packed_editor_level(mission)
    if level is None:
        level = level_path(mission).read_bytes()
    if (not isinstance(data, dict) or data.get('name') != mission.name
            or data.get('source') != source.decode() or data.get('level') != digest(level)):
        raise ValueError('Editor does not match this build. Reopen the current mission.')
    path = override_dir(mission.parent) / (mission.stem + '.json')
    base = digest(source)
    if path.exists():
        saved = load_saved(path)
        if saved['level'] != data['level'] or base not in (saved['base'], saved['edited']):
            raise ValueError(f'Stale override preserved. Move {path} aside before replacing it.')
        if base != saved['edited']:
            raise ValueError('Pending edit preserved. Rebuild the pack and reopen the editor before replacing it.')
        base = saved['base']
    edited = export.read_bytes()
    validate_export(source.decode(), edited.decode(), material_limit(level), source_map=mission.stem.upper())
    record = dict(base=base, level=data['level'], edited=digest(edited), text=edited.decode())
    # Replacing a legacy override removes the only evidence for the installed edit.
    if not receipt.exists() and base != digest(source):
        atomic_write(receipt, (digest(source) + '\n').encode('ascii'))
    atomic_write(path, json.dumps(record).encode())
    print(f'Saved {path} for the next matching build. Current pack unchanged.')


def apply_overrides(out):
    """Call after generating the authored missions. Skip stale or damaged edits."""
    for path in sorted(override_dir(out).glob('*.json')):
        if path.stem.upper() not in CUSTOM:
            continue
        mission = out / (path.stem + '.MIS')
        try:
            if mission.stem.upper() in BLANK_MAPS:
                raise ValueError('this map uses a standalone script')
            saved = load_saved(path)
            source = mission.read_bytes()
            level = level_path(mission).read_bytes()
            if saved['base'] != digest(source) or saved['level'] != digest(level):
                raise ValueError('authored MIS or LVL changed')
            validate_export(source.decode(), saved['text'], material_limit(level),
                            source_map=mission.stem.upper(), replay=True)
            write_pack_script(mission, saved['text'].encode())
        except (OSError, ValueError, IndexError, KeyError, struct.error) as error:
            print(f'Skipped {path}: {error}. Saved edit preserved.', file=sys.stderr)
            continue
        print(f'Applied {path} to {mission}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mission', type=Path)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--all', action='store_true', help='Create built/NAME.html for each bonus mission')
    mode.add_argument('--out', type=Path, help='Create a self-contained HTML editor')
    mode.add_argument('--keep', nargs=2, type=Path, metavar=('EDITOR.html', 'EXPORT.MIS'),
                      help='Keep a local edit for future matching builds')
    args = parser.parse_args()
    if args.all:
        if args.mission.name != 'built' or not args.mission.is_dir():
            parser.error('Expected a built/ directory')
        try:
            with pack_lock(args.mission):
                for name in level_names():
                    generate(args.mission / (name + '.MIS'), args.mission / (name + '.html'), strict=True)
        except (OSError, ValueError, IndexError, KeyError, struct.error) as error:
            parser.error(str(error))
        return
    if args.mission.suffix.lower() != '.mis':
        parser.error('Expected a .MIS input')
    try:
        require_bonus(args.mission.stem.upper())
    except ValueError as error:
        parser.error(str(error))
    if args.keep:
        try:
            if args.mission.parent.name != 'built':
                parser.error('Expected built/NAME.MIS')
            with pack_lock(args.mission.parent):
                keep(args.mission, *args.keep)
        except (OSError, ValueError, IndexError, KeyError, struct.error) as error:
            parser.error(str(error))
        return
    if args.out.suffix.lower() != '.html':
        parser.error('Expected an .html output')
    try:
        generate(args.mission, args.out)
    except (OSError, ValueError) as error:
        parser.error(str(error))


def generate(mission, out, strict=False):
    if strict and out.exists():
        # --all chooses its own destinations; never replace unrelated HTML.
        with out.open('rb') as existing:
            if out.is_symlink() or b'const data = {"name":"' + mission.name.encode() + b'",' not in existing.read(16384):
                raise ValueError(f'Existing file preserved. Move {out} aside before generating editors.')
    source = mission_source(mission).decode('utf-8')
    fingerprint = None
    entry, spawns = None, {}
    # Check the archive before the standalone editor's grid fallback.
    level = packed_editor_level(mission)
    try:
        if level is None:
            level = level_path(mission).read_bytes()
        faces, limit = terrain(level, mission.stem)
        entry = struct.unpack_from('<3h', level, 0x2c)
        spawns = spawn_points(level, source)
        fingerprint = digest(level)
    except (OSError, ValueError, IndexError, KeyError, struct.error) as error:
        if strict or not source:
            raise ValueError(f'{mission.name}: missing or unreadable level: {error}') from error
        print(f'Using grid: {error}', file=sys.stderr)
        faces, limit = [], None
    data = dict(name=mission.name, source=source, faces=faces, limit=limit,
                level=fingerprint, entry=entry, spawns=spawns, exits=exit_targets(mission.stem.upper()))
    template = Path(__file__).with_name('mission_editor.html').read_text(encoding='utf-8')
    payload = json.dumps(data, separators=(',', ':')).replace('<', r'\u003c')
    atomic_write(out, template.replace('/*MISSION*/', payload).encode())
    print(f'{out}: {len(faces)} ground faces, material limit {limit}')


if __name__ == '__main__':
    main()
