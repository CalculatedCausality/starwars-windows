"""The level editor: describe moving pieces and the rules that drive them.

A Mission writes NAME.MIS, which native/mission.h runs for any level, disc levels
included, and draws a top-down map of the layout for checking it.

Rules read as `when(conditions..., then=[actions...])`. Conditions are `start()`,
`enter(box)`, `press(piece)`, `sequence(first, second, ticks)`, `dead(group)`,
`stand(piece)` and `hold(piece, ticks)`. In BATTLE, `bombard(group)` directs
the catapults and satisfies `marked(group)` from the next tick.
Delay an action with `after(ticks, action)`.
"""
from textwrap import wrap

from field import FLOOR
from front_terrain import GROUND
from level_names import CUSTOM, BATTLE_VARIANTS

start = lambda: 'start'
enter = lambda box: 'enter ' + ' '.join(map(str, box))
press = lambda piece: f'press {piece}'
dead = lambda group: f'dead {group}'
marked = lambda group: f'marked {group}'
stand = lambda piece: f'stand {piece}'


def hold(piece, ticks):
    """Stand here for consecutive ticks once the other conditions are met (30 per second)."""
    if type(ticks) is not int or not 1 <= ticks <= 32767:
        raise ValueError('Hold a plate for 1 to 32767 ticks')
    return f'hold {piece} {ticks}'


def sequence(first, second, ticks):
    """Press the second switch within this many ticks of pressing the first."""
    assert first != second and type(ticks) is int and 1 <= ticks <= 32767
    return f'sequence {first} {second} {ticks}'


def _do(verb, *args):
    return (0, ' '.join(map(str, (verb, *args))))


say = lambda text: _do('say', text)


def ship_log(title, body, detail):
    """One optional record, with a two-line footer in the paused FRONT frame."""
    def lines(text, count):
        rows = wrap(text, 32, break_long_words=False, break_on_hyphens=False)
        if len(rows) > count or any(len(s) > 33 for s in rows):
            raise ValueError(f'Shorten the ship log: {text}')
        return rows + [''] * (count - len(rows))

    if not title.strip() or len(title) > 31 or not body.strip() or any(
            not s.isascii() or not s.isprintable() or '|' in s for s in (title, body, detail)):
        raise ValueError('Expected a short ship log title and printable text')
    return _do('log', '|'.join([title, *lines(body, 6), *lines(detail, 2)]))


checkpoint = lambda x, y, angle: _do('checkpoint', x, y, angle)
checkpoint3 = lambda x, y, z, angle: _do('checkpoint3', x, y, FLOOR+z, angle)
move = lambda piece, x=0, y=0, z=0, ticks=30: _do('move', piece, x, y, z, ticks)
fall = lambda piece, delay=0: _do('fall', piece, delay)
show = lambda piece: _do('show', piece)
hide = lambda piece: _do('hide', piece)
run = lambda piece: _do('run', piece)
wake = lambda group: _do('wake', group)
bombard = lambda group: _do('bombard', group)
blast = lambda x, y, z=0: _do('blast', x, y, FLOOR+z)
shake = lambda ticks: _do('shake', ticks)
win = lambda: _do('win')


def exit_targets(source):
    """Army sizes use the same BATTLE mission and cannot link to each other."""
    if source not in CUSTOM:
        return []
    return [name for name in CUSTOM + BATTLE_VARIANTS
            if name != source and not (source == 'BATTLE' and name in BATTLE_VARIANTS)]


def exit_to(source, destination):
    """Win this custom map and offer a fresh start on another map."""
    if destination not in exit_targets(source):
        raise ValueError(f'Invalid exit from {source} to {destination}')
    return _do('exit', destination)


def dust(x, y, z=0, size=180):
    """One sand puff; like blast(), z is above the deck."""
    if (any(type(n) is not int for n in (x, y, z, size)) or not 1 <= size <= 512
            or not all(-32768 <= n <= 32767 for n in (x, y, FLOOR+z))):
        raise ValueError('Invalid dust position or size')
    return _do('dust', x, y, FLOOR+z, size)


def camera(eye, target, ticks):
    """Look from `eye` at `target` for a while; heights are above the deck."""
    return _do('camera', eye[0], eye[1], FLOOR+eye[2], target[0], target[1], FLOOR+target[2], ticks)


def after(ticks, action):
    return (ticks+action[0], action[1])


def signal(number):
    """Trigger one original mover, using its one-based number in Switches."""
    if type(number) is not int or not 1 <= number <= 254:
        raise ValueError('Choose one original level mover')
    return _do('signal', number)


class Mission:
    def __init__(self, kinds, *, floor=FLOOR, idle_script=0):
        """Use floor=None on campaign maps to retain their existing fall handling.

        Geometry is always authored relative to field.FLOOR. The floor record
        only sets the threshold for recovering from an out-of-bounds fall.
        """
        self.kinds = kinds
        self.floor = floor
        self.idle_script = idle_script
        self._retained = None
        self.pieces = {}
        self.lines = []
        self._pickup_level = None
        self._pickup_count = 0
        self._items = set()
        self._locks = set()
        self.groups = {}
        self.rules = []

    def retain_existing(self):
        """Keep the declarations and rules older LVL-only saves used to replay."""
        if self._retained or self._pickup_count or self.floor is not None or not self.lines or not self.rules:
            raise ValueError('Retain the packed campaign mission before adding pickups')
        self._retained = len(self.lines), len(self.rules)

    def piece(self, name, box, z, height, top, side=None, hidden=False, restores=False, crushes=False):
        """A solid block over box = (x0, x1, y0, y1), its bottom `z` above the deck."""
        assert name not in self.pieces and ' ' not in name and box[0] < box[1] and box[2] < box[3] and height > 0
        kind = lambda material: self.kinds[material, GROUND]
        self.pieces[name] = box
        self.lines.append(f'piece {name} {" ".join(map(str, box))} {FLOOR+z} {FLOOR+z+height} '
                          f'{kind(top)} {kind(side or top)} {int(hidden)} {int(restores)} {int(crushes)}')
        return name

    def rock(self, name, box, z, height, top, side=None):
        """A solid faceted rock inside the given piece bounds."""
        if (any(type(n) is not int or not -32768 <= n <= 32767
                for n in (*box, FLOOR+z, FLOOR+z+height)) or len(name) > 23):
            raise ValueError('Invalid rock bounds or name')
        self.piece(name, box, z, height, top, side)
        self.lines.append(f'rock {name}')
        return name

    def button(self, name):
        """Make the sides of an existing piece respond to the player's Use action."""
        assert name in self.pieces and f'button {name}' not in self.lines
        self.lines.append(f'button {name}')
        return name

    def console(self, name, x, y, z=0, *, half_depth=64):
        """A waist-high switch; the player faces any side of it and presses use."""
        self.piece(name, (x-64, x+64, y-half_depth, y+half_depth), z, 160, 'pad', 'lamp')
        return self.button(name)

    def shuttle(self, piece, x=0, y=0, z=0, period=60, pause=30, running=False):
        """Ping-pong by (x, y, z), resting `pause` ticks at each end."""
        assert piece in self.pieces
        self.lines.append(f'shuttle {piece} {x} {y} {z} {period} {pause} {int(running)}')

    def pit(self, box, z):
        """Use the lower floor of a real room for fall recovery, only inside its walls."""
        assert box[0] < box[1] and box[2] < box[3] and -32768 <= FLOOR+z < FLOOR
        self.lines.append(f'pit {" ".join(map(str, box))} {FLOOR+z}')

    def smoke(self, x, y, z=0, period=14, size=90, colour=0x788088):
        """A puff from a fixed place every `period` ticks; colour is 0xBBGGRR."""
        self.lines.append(f'smoke {x} {y} {FLOOR+z} {period} {size} {colour:x}')

    def embers(self, x, y, z=0, period=20, colour=0x1070ff):
        self.lines.append(f'embers {x} {y} {FLOOR+z} {period} 0 {colour:x}')

    def item(self, flag, x, y, z):
        """Place a collectible at absolute floor XYZ, including on campaign maps."""
        if type(flag) is not int or not 51 <= flag <= 84 or flag in self._items:
            raise ValueError('Choose an unused item flag from 51 to 84')
        if not all(type(n) is int and -32768 <= n <= 32767 for n in (x, y, z)):
            raise ValueError('Expected signed 16-bit item coordinates')
        self.lines.append(f'item {flag} {x} {y} {z}')
        self._items.add(flag)
        return flag

    def lock(self, button, flag):
        """Require a collectible flag on an existing switch. Scripts can grant it too."""
        if type(flag) is not int or not 51 <= flag <= 84:
            raise ValueError('Expected an item flag from 51 to 84')
        if (not isinstance(button, str) or button.split() != [button] or len(button.encode()) > 23
                or f'button {button}' not in self.lines or button in self._locks):
            raise ValueError('Choose an existing button without a lock')
        self.lines.append(f'lock {button} {flag}')
        self._locks.add(button)

    def pickup(self, level, source, at):
        """Place an idle pickup at absolute XYZ without changing the packed LVL."""
        base = len(level.table)
        if self._pickup_level is not None and (level is not self._pickup_level or base != self._base_count):
            raise ValueError('Pickup base level changed')
        index = base + self._pickup_count
        # Actor.number is signed, even though the LVL holds a wider count.
        if self._pickup_count >= 32 or index > 32767:
            raise ValueError('Mission pickup capacity exceeded')
        if type(source) is not int or not 0 <= source < base:
            raise ValueError('Pickup source must be a base level spawn')
        record = level.record(source)
        what = level.g[record + 0x18]
        # Mirror handlePlayerItemPickup: shield, health and weapon ammo.
        if (not (what == 10 or 13 <= what <= 15 or 17 <= what <= 27)
                or not 0 <= self.idle_script < level.u32(8) or level.g[record + 0x41] >= level.u32(6)
                or level.g[record + 0x40] != self.idle_script
                or len(level.waypoints(source)) != 1):
            raise ValueError('Expected an idle single-waypoint pickup')
        x, y, z = at
        if not all(type(n) is int and -32768 <= n <= 32767 for n in (x, y, z)):
            raise ValueError('Expected signed 16-bit pickup coordinates')
        self.lines.append(f'pickup {index} {source} {x} {y} {z}')
        self._pickup_level, self._base_count = level, base
        self._pickup_count += 1
        return index

    def group(self, name, ids, keep=None):
        self.groups[name] = list(ids)
        self.lines.append(f'group {name} {" ".join(map(str, ids))}')
        if keep:
            self.lines.append(f'keep {name} {" ".join(map(str, keep))}')

    def when(self, *conditions, then):
        assert 0 < len(conditions) <= 4 and then
        if any(action.split()[0] == 'exit' for _, action in then):
            delay, last = then[-1]
            if (last.split()[0] != 'exit' or type(delay) is not int or not 0 <= delay <= 2147483647
                    or not any(c != 'start' for c in conditions)
                    or any(d > delay or a.split()[0] in ('win', 'exit') for d, a in then[:-1])):
                raise ValueError('End a conditional rule with one exit after its other actions')
        plate = None
        for condition in conditions:
            kind, *rest = condition.split()
            if kind in ('hold', 'stand'):
                if plate is not None or not rest or rest[0] not in self.pieces:
                    raise ValueError('Choose one existing pressure plate per rule')
                plate = rest[0]
                if kind == 'stand' and len(rest) != 1:
                    raise ValueError('Expected stand PIECE')
                if kind == 'hold' and (len(rest) != 2 or condition != hold(plate, int(rest[1]))):
                    raise ValueError('Expected hold PIECE TICKS')
            assert kind != 'press' or rest[0] in self.pieces, condition
            if kind == 'sequence':
                first, second, ticks = rest
                assert condition == sequence(first, second, int(ticks))
                assert all(f'button {name}' in self.lines for name in (first, second)), condition
            if kind == 'marked' and (len(rest) != 1 or not self.groups.get(rest[0])):
                raise ValueError('A catapult order needs a nonempty target group')
            assert kind != 'dead' or rest[0] in self.groups, condition
        for delay, action in then:
            verb, *rest = action.split()
            if verb == 'bombard' and (len(rest) != 1 or not self.groups.get(rest[0])
                                      or type(delay) is not int or not 0 <= delay <= 2147483647):
                raise ValueError('Choose a target group and a nonnegative catapult delay')
            assert verb not in ('move', 'fall', 'show', 'hide', 'run') or rest[0] in self.pieces, action
            assert verb != 'wake' or rest[0] in self.groups, action
        self.rules.append((conditions, then))

    def text(self):
        if self._pickup_level is not None and len(self._pickup_level.table) != self._base_count:
            raise ValueError('Finish base level spawns before adding mission pickups')
        # Older saves played the same LVL without these spawns or orders.
        orders = {action.split()[1] for _, actions in self.rules
                  for _, action in actions if action.startswith('bombard ')}
        required = {c.split()[1] for conditions, _ in self.rules for c in conditions if c.startswith('marked ')}
        if not required <= orders:
            raise ValueError('Missing catapult order for a marked group')
        signals = any(action.startswith('signal ') for _, actions in self.rules for _, action in actions)
        out = ['overlay'] if self._pickup_count or orders or self._retained or signals else []
        if self.floor is not None:
            out.append(f'floor {self.floor}')
        if self._retained:
            declarations, rules = self._retained
            out.extend(['retain', *self.lines[:declarations], 'endretain', *self.lines[declarations:], 'retain'])
        else:
            out.extend(self.lines)
        for i, (conditions, then) in enumerate(self.rules, 1):
            out.append('when')
            out += [f'if {c}' for c in conditions]
            out += [f'do {delay} {action}' for delay, action in then]
            if self._retained and i == rules:
                out.append('endretain')
        return '\n'.join(out)+'\n'

    def draw(self, path, floors, spawns):
        """floors: (x, y, depth) of each 256 cell; spawns: (x, y, group)."""
        from PIL import Image, ImageDraw
        scale = 1/24
        x0 = min(x for x, _, _ in floors)
        y1 = max(y for _, y, _ in floors)+256
        width = int((max(x for x, _, _ in floors)+256-x0)*scale)+1
        height = int((y1-min(y for _, y, _ in floors))*scale)+1
        image = Image.new('RGB', (width, height), '#14161a')
        pen = ImageDraw.Draw(image)

        def box(a, b, c, d):
            return [(a-x0)*scale, (y1-d)*scale, (b-x0)*scale, (y1-c)*scale]

        for x, y, depth in floors:
            pen.rectangle(box(x, x+256, y, y+256), fill='#7a2a10' if depth else '#8a6a50')
        for name, area in self.pieces.items():
            pen.rectangle(box(*area), outline='#ffffff', fill='#4a78a8')
            pen.text(box(*area)[:2], name, fill='#ffffff')
        for x, y, group in spawns:
            colour = '#60e060' if group == 'clones' else '#ffd030'
            pen.ellipse(box(x-90, x+90, y-90, y+90), fill=colour)
        image.save(path)
