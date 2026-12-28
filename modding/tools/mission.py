"""The level editor: describe moving pieces and the rules that drive them.

A Mission writes NAME.MIS, which native/mission.h runs for any level, disc levels
included, and draws a top-down map of the layout for checking it.

Rules read as `when(conditions..., then=[actions...])`. Conditions are `start()`,
`enter(box)`, `press(piece)`, `sequence(first, second, ticks)`, `dead(group)`
and `stand(piece)`. An action may be delayed by `after(ticks, action)`; 30 ticks a second.
"""
from field import FLOOR
from front_terrain import GROUND

start = lambda: 'start'
enter = lambda box: 'enter ' + ' '.join(map(str, box))
press = lambda piece: f'press {piece}'
dead = lambda group: f'dead {group}'
stand = lambda piece: f'stand {piece}'


def sequence(first, second, ticks):
    """Press the second switch within this many ticks of pressing the first."""
    assert first != second and type(ticks) is int and 1 <= ticks <= 32767
    return f'sequence {first} {second} {ticks}'


def _do(verb, *args):
    return (0, ' '.join(map(str, (verb, *args))))


say = lambda text: _do('say', text)
checkpoint = lambda x, y, angle: _do('checkpoint', x, y, angle)
checkpoint3 = lambda x, y, z, angle: _do('checkpoint3', x, y, FLOOR+z, angle)
move = lambda piece, x=0, y=0, z=0, ticks=30: _do('move', piece, x, y, z, ticks)
fall = lambda piece, delay=0: _do('fall', piece, delay)
show = lambda piece: _do('show', piece)
hide = lambda piece: _do('hide', piece)
run = lambda piece: _do('run', piece)
wake = lambda group: _do('wake', group)
blast = lambda x, y, z=0: _do('blast', x, y, FLOOR+z)
shake = lambda ticks: _do('shake', ticks)
win = lambda: _do('win')


def camera(eye, target, ticks):
    """Look from `eye` at `target` for a while; heights are above the deck."""
    return _do('camera', eye[0], eye[1], FLOOR+eye[2], target[0], target[1], FLOOR+target[2], ticks)


def after(ticks, action):
    return (ticks+action[0], action[1])


class Mission:
    def __init__(self, kinds, *, floor=FLOOR):
        """Use floor=None on campaign maps to retain their existing fall handling.

        Geometry is always authored relative to field.FLOOR. The floor record
        only sets the threshold for recovering from an out-of-bounds fall.
        """
        self.kinds = kinds
        self.floor = floor
        self.pieces = {}
        self.lines = []
        self.groups = {}
        self.rules = []

    def piece(self, name, box, z, height, top, side=None, hidden=False, restores=False, crushes=False):
        """A solid block over box = (x0, x1, y0, y1), its bottom `z` above the deck."""
        assert name not in self.pieces and ' ' not in name and box[0] < box[1] and box[2] < box[3] and height > 0
        kind = lambda material: self.kinds[material, GROUND]
        self.pieces[name] = box
        self.lines.append(f'piece {name} {" ".join(map(str, box))} {FLOOR+z} {FLOOR+z+height} '
                          f'{kind(top)} {kind(side or top)} {int(hidden)} {int(restores)} {int(crushes)}')
        return name

    def console(self, name, x, y, z=0):
        """A waist-high switch; the player faces any side of it and presses use."""
        self.piece(name, (x-64, x+64, y-64, y+64), z, 160, 'pad', 'lamp')
        self.lines.append(f'button {name}')
        return name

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

    def group(self, name, ids, keep=None):
        self.groups[name] = list(ids)
        self.lines.append(f'group {name} {" ".join(map(str, ids))}')
        if keep:
            self.lines.append(f'keep {name} {" ".join(map(str, keep))}')

    def when(self, *conditions, then):
        assert 0 < len(conditions) <= 4 and then
        for condition in conditions:
            kind, *rest = condition.split()
            assert kind not in ('press', 'stand') or rest[0] in self.pieces, condition
            if kind == 'sequence':
                first, second, ticks = rest
                assert condition == sequence(first, second, int(ticks))
                assert all(f'button {name}' in self.lines for name in (first, second)), condition
            assert kind != 'dead' or rest[0] in self.groups, condition
        for _, action in then:
            verb, *rest = action.split()
            assert verb not in ('move', 'fall', 'show', 'hide', 'run') or rest[0] in self.pieces, action
            assert verb != 'wake' or rest[0] in self.groups, action
        self.rules.append((conditions, then))

    def text(self):
        out = [] if self.floor is None else [f'floor {self.floor}']
        out.extend(self.lines)
        for conditions, then in self.rules:
            out.append('when')
            out += [f'if {c}' for c in conditions]
            out += [f'do {delay} {action}' for delay, action in then]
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
