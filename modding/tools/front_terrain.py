"""Static native worlds. Dimensions in game units, heights relative to the deck."""
from collections import defaultdict
from math import cos, sin, hypot, pi
from random import Random
from struct import pack, pack_into

from field import FLOOR, WALL, block, face
from map import World

X, Y = 5120, 3072
GROUND = 0x10000000
UV = bytes((0, 0, 63, 0, 0, 63, 63, 63))


class Paint:
    """Pack authored 64-pixel tiles and RGB555 ramps in the viewer's VRJ layout."""
    stride = 256

    def __init__(self):
        self.pixels = bytearray(self.stride * 512)
        self.textures = bytearray(24)  # transparent boundary
        self.kinds = bytearray(8) + pack('<II', WALL, 0)
        self.ids = {}

    def tile(self, name, low, high, sample, accents=()):
        i = len(self.textures)//24
        x, y = (i % 16)*64, (i//16)*64
        assert y < 256 and name not in self.ids
        n = 15-len(accents)
        ramp = [tuple(round((a*(n-j)+b*j)/n) for a, b in zip(low, high))
                for j in range(n+1)]
        for j, (r, g, b) in enumerate(ramp + list(accents)):
            pack_into('<H', self.pixels, 2*(i*self.stride+j), (r>>3) | (g>>3)<<5 | (b>>3)<<10)
        for v in range(64):
            for u in range(64):
                k = max(0, min(15, round(sample(u, v))))
                self.pixels[2*self.stride*(y+v)+(x+u)//2] |= k << (4*(u%2))
        desc = (5+x//256) | i<<6 | (x%256)<<15 | y<<23
        self.textures.extend((pack('<I', desc)+UV)*2)
        for flags in (GROUND, WALL):
            self.ids[name, flags] = len(self.kinds)//8
            self.kinds.extend(pack('<II', flags, i))

    def vrj(self):
        return pack('<H2s', self.stride, b'JM') + self.pixels


def palette(relay, red=False):
    paint = Paint()
    rng = Random(283)

    def metal(style, u, v):
        dx, dy = min(u, 63-u), min(v, 63-v)
        edge = min(dx, dy)
        wear = rng.gauss(0, .85)
        if edge < 2:
            return 0 if not edge else 11
        if (dx-5)**2+(dy-5)**2 < 5:
            return 1 if v < 32 else 10
        if style == 'vent' and dx > 9 and dy > 6:
            return (0, 0, 1, 8, 11, 6)[v % 6] + wear
        if style == 'beam' and dx < 12:
            return (3 if dx in (3, 10, 11) else 10) + wear
        if style == 'hazard' and dy < 15:
            return 14 if (u+v)//10%2 else 1
        if style == 'lamp' and dy > 12 and dx > 4:
            return 15 if dx > 8 and dy > 16 else 13
        if style == 'lane' and 6 <= dy <= 9:
            return 14
        if style == 'crate' and min(abs(u-v), abs(63-u-v)) < 5:
            return 10 + wear
        if style == 'pad':
            radius = hypot(u-63, v-63)
            if 50 < radius < 54 or 57 < radius < 59:
                return 15
        return (4 if style in ('beam', 'crate', 'pad') else 7) + wear + .6*cos(v*.48)

    for style in ('deck', 'beam', 'crate', 'hazard', 'vent', 'lamp', 'lane', 'pad'):
        paint.tile(style, (15, 24, 39), (156, 183, 198),
                   lambda u, v: metal(style, u, v),
                   ((31, 132, 168), (243, 162, 57), (147, 246, 255)))
    if not relay:
        for i in range(6):
            # Fade ripples at the tile edge. Dust remains continuous across variants.
            def sand(u, v):
                fade = sin(pi*u/63)*sin(pi*v/63)
                ripple = sin(.56*v+2*sin(.13*u+i)+.11*u)
                grit = rng.gauss(0, 1.1) - 5*(rng.random() < .018)
                return 8 + fade*(1.6*ripple + 2.6*sin(.1*v+.08*u+i)) + grit
            paint.tile(f'sand{i}', (105, 40, 24) if red else (147, 76, 40),
                       (224, 128, 76) if red else (255, 206, 130), sand)
        for i, (lo, hi) in enumerate((
                ((61, 25, 26), (160, 69, 42)), ((98, 35, 24), (209, 97, 51)),
                ((130, 49, 29), (242, 145, 74)), ((157, 73, 37), (255, 188, 103)))):
            def strata(u, v):
                seam = v + 2*sin(.098*u) + sin(.196*u+.12*v)
                return 8 + 2*sin(.65*seam) + 2*cos(.17*seam) - 5*(seam%21 < 2) + rng.gauss(0, 1.4)
            if red:
                lo, hi = (lo[0], lo[1]*3//4, lo[2]*3//4), (hi[0]*7//8, hi[1]*2//3, hi[2]*2//3)
            paint.tile(f'rock{i}', lo, hi, strata)
    return paint


class Scene:
    def __init__(self, relay, X=X, Y=Y, red=False):
        self.paint = palette(relay, red)
        self.cells = defaultdict(lambda: defaultdict(list))
        rng = Random(19)
        for x in range(-X, X, 256):
            for y in range(-Y, Y, 256):
                pts = [(x+a, y+b, 0) for b in (0, 256) for a in (0, 256)]
                if relay:
                    dx, dy = abs(x+128), abs(y+128)
                    material = 'deck'
                    if dx == 2176 or dy == 1920:
                        material = 'vent'
                    elif dy == 384:
                        material = 'lane'
                    elif dx == dy == 128:
                        material = 'pad'
                        pts.sort(key=lambda p: (-abs(p[1]), -abs(p[0])))
                else:
                    material = f'sand{rng.randrange(6)}'
                self.add(material, pts, GROUND)
        for h in range(-256, 3072, 256):
            for sign in (-1, 1):
                for x in range(-X, X, 256):
                    self.panel(None, (x, sign*Y), (x+256, sign*Y), h, h+256)
                for y in range(-Y, Y, 256):
                    self.panel(None, (sign*X, y), (sign*X, y+256), h, h+256)

    def add(self, material, pts, flags=WALL):
        x, y, z = zip(*pts)
        u, v = min(x)//256, min(y)//256
        h = (max(z)-1)//256
        local = [(a-256*u, b-256*v, c-256*h) for a, b, c in pts]
        assert all(0 <= a <= 510 and 0 <= b <= 510 and not (a%2 or b%2 or c%4)
                   and -252 <= c <= 256 for a, b, c in local), local
        kind = self.paint.ids[material, flags] if material else 1
        self.cells[u, v][h].append((kind, local))

    def panel(self, material, a, b, low, high):
        self.add(material, [(*a, high), (*b, high), (*a, low), (*b, low)])

    def box(self, x, y, w, d, base, height, side, lid='deck'):
        a, b, c, e = [(x+i, y+j) for i, j in ((0, 0), (w, 0), (w, d), (0, d))]
        for p, q in ((a, b), (b, c), (c, e), (e, a)):
            self.panel(side, p, q, base, base+height)
        self.add(lid, [(*p, base+height) for p in (a, b, e, c)], GROUND)

    def barricade(self, u, v):
        x, y = u*256, v*256
        self.box(x+68, y, 120, 256, 0, 36, 'beam')
        self.box(x+88, y+8, 80, 240, 36, 128, 'hazard')
        self.box(x+76, y, 104, 256, 164, 16, 'beam')

    @staticmethod
    def shape(polys):
        # Multiple packets in one voxel share the 32-entry vertex scratchpad.
        chunks = []
        points, faces = {}, []
        for k, pts in polys:
            if len(set(points).union(pts)) > 23 or len(faces) == 64:
                chunks.append(block(256, points, faces))
                points, faces = {}, []
            ids = [points.setdefault(p, 9+len(points)) for p in pts]
            if len(ids) == 3:
                ids.append(ids[-1])
            faces.append(face(*ids, k))
        if not faces:
            return b''
        chunks.append(block(256, points, faces))
        return b''.join(bytes([c[0] | 32])+c[1:] for c in chunks[:-1]) + chunks[-1]

    def encode(self, original):
        source = World(original)
        first, last = min(y for x, y in self.cells), max(y for x, y in self.cells)
        pool = bytearray((last-first+1)*256*8)
        rows, shapes = bytearray(512), {b'': 0}
        for y in range(first, last+1):
            xs = sorted(x for x, v in self.cells if v == y)
            if not xs:
                continue
            at = (y+128)*2
            pack_into('<H', rows, at, len(rows)-at-2)
            for x in xs:
                if (x-1, y) not in self.cells:
                    rows.append(x+128)
                if (x+1, y) not in self.cells:
                    rows.append(x+129)
                stack = self.cells[x, y]
                low, high = min(stack), max(stack)+1
                words = []
                for h in range(low, high):
                    data = self.shape(stack[h])
                    if data not in shapes:
                        shapes[data] = len(pool)//4
                        pool.extend(data)
                    words.append(shapes[data] << 11)
                assert len(pool)//4 < 1 << 17
                z = FLOOR//256+128
                pack_into('<II', pool, ((y-first)*256+x+128)*8,
                          1 | (low+z)<<18 | (high+z)<<25, len(pool)//4)
                pool.extend(pack(f'<{len(words)}I', *words))
            rows.extend(b'\0\0')
        rows.extend(bytes(-len(rows)%4))
        offsets = []
        for table in (self.paint.textures, self.paint.kinds, rows,
                      original[source.lights:source.lights+516], bytes(4)):
            offsets.append(len(pool))
            pool.extend(table)
        return pack('<4sBB2s5I', b'FRNT', first+128, 3, b'JM', *offsets) + pool


def canyon(scene):
    rng = Random(61)
    # Successive ledges flare and recede behind the collision plane. The
    # skyline varies on both the scale of the pass and individual fractures.
    for sign in (-1, 1):
        for along, limit, across in ((True, X, Y), (False, Y, X)):
            previous = None
            for t in range(-limit, limit+1, 192 if limit == Y else 160):
                phase = t/560 + 3*sign + 2*along
                top = min(1800, 4*round(330 + 100*cos(phase) + 54*sin(2.4*phase) + rng.randrange(45)))
                if previous:
                    top = max(previous[-1][2]-68, min(previous[-1][2]+68, top))
                levels = []
                for j in range(11):
                    offset = 20*j + (48 if j in (3, 4, 8) else 0) + rng.randrange(0, 36, 2)
                    lateral = sign*(across + offset)
                    h = 4*round(top*j/40)
                    levels.append((t, lateral, h) if along else (lateral, t, h))
                if previous:
                    for j in range(10):
                        shade = (0, 1, 1, 2, 0, 1, 2, 3, 1, 2)[j]
                        scene.add(f'rock{shade}', [previous[j+1], levels[j+1], previous[j], levels[j]])
                previous = levels

    def stack(u, v, height, radius):
        x, y = 256*u+128, 256*v+128
        spokes = [(cos(a*pi/4), sin(a*pi/4), rng.uniform(.82, 1)) for a in range(8)]
        h, last = 0, None
        while True:
            scale = radius*(1-.42*h/height)*rng.uniform(.87, 1)
            rim = [(x+2*round(a*r*scale/2), y+2*round(b*r*scale/2), h)
                   for a, b, r in spokes]
            if last:
                for i in range(8):
                    shade = (1, 2, 2, 2, 1, 0, 0, 1)[i] + int(h == height)
                    scene.add(f'rock{shade}', [rim[i-1], rim[i], last[i-1], last[i]])
            if h == height:
                for i in range(8):
                    scene.add('rock3', [rim[i-1], rim[i], (x, y, h)], GROUND)
                break
            last = rim
            h = min(height, h+rng.randrange(92, 244, 4))

    for u, v, height in ((-16, 6, 940), (-13, -5, 616), (-9, 5, 1080), (-5, -6, 756),
                         (-1, 4, 1340), (3, -5, 1032), (7, 7, 864), (10, -6, 664),
                         (14, 4, 1016), (17, -5, 1212)):
        s = 1 if v > 0 else -1
        stack(u, v, height, 206)
        stack(u+1, v+s, 4*(height//7), 216)
        stack(u-1, v, 4*(height//13), 168)
        stack(u, v-s, 156, 128)
    for side in (-1, 1):
        for u in range(-20, 20):
            stack(u, 11 if side > 0 else -12, rng.randrange(400, 1336, 4), 204)
        for v in range(-10, 10):
            if v not in (-2, -1, 0, 1):
                stack(19 if side > 0 else -20, v, rng.randrange(416, 1232, 4), 200)
    for u, v in ((-13, 3), (-12, -3), (-7, -2), (-7, -3), (-2, 2),
                 (2, -3), (5, 2), (9, 3), (11, -4), (11, -3), (15, 2)):
        scene.barricade(u, v)


def relay(scene):
    # Ribbed buttresses standing clear of the three assault lanes.
    for sign in (-1, 1):
        for u, v in ((-11, 3), (-8, 8), (-3, 9), (2, 9), (7, 8), (10, 3)):
            x, y = 256*u, 256*(v if sign > 0 else -v-1)
            for base, height, inset, side in (
                    (0, 156, 0, 'vent'), (156, 60, 12, 'hazard'),
                    (216, 224, 36, 'beam'), (440, 48, 30, 'lamp'),
                    (488, 224, 36, 'beam'), (712, 184, 24, 'vent'),
                    (896, 48, 12, 'lamp'), (944, 144, 0, 'beam')):
                size = 256-2*inset
                scene.box(x+inset, y+inset, size, size, base, height, side)
        # A dark shutter in a deep frame, horizontal guide lights, heavy lintel.
        for v in range(-12, 12):
            y = v*256
            for j in range(5):
                door = -4 <= v < 4
                mat = ('vent' if door else 'beam') if j != 3 else ('lamp' if door else 'hazard')
                scene.panel(mat, (sign*X, y), (sign*X, y+256), j*256, (j+1)*256)
            if v in (-5, 4):
                for j in range(5):
                    scene.box(X-224 if sign > 0 else -X, y, 208, 256, j*256, 256, 'beam')
            if -4 <= v < 4:
                scene.box(X-224 if sign > 0 else -X, y, 208, 256, 1024, 192, 'hazard')
        for u in range(-20, 20):
            x = u*256
            for j, mat in enumerate(('beam', 'vent', 'beam', 'lamp', 'vent')):
                scene.panel(mat, (x, sign*Y), (x+256, sign*Y), j*192, (j+1)*192)
            if u%4 == 0:
                for j in range(6):
                    scene.box(x, Y-160 if sign > 0 else -Y, 128, 160, j*224, 224, 'beam')
        # Cargo bays: different stack heights silhouette the sides of the apron.
        for u, v, count in ((-16, 4, 2), (-15, 4, 1), (-15, 5, 3), (-13, 8, 2),
                            (12, 7, 2), (13, 7, 1), (14, 4, 1), (15, 4, 3)):
            for j in range(count):
                scene.box(u*256, 256*(v if sign > 0 else -v-1), 240, 240, j*224, 224, 'crate')
    for u, v in ((-6, 1), (-6, -2), (6, 4), (4, -5), (-1, 5), (-1, -6),
                 (8, 3), (8, -4), (-13, 2), (13, -3)):
        scene.barricade(u, v)


def geonosis(scene):
    """An open red plain between broken mesas and tall wind-cut spires."""
    X, Y = 8192, 5120
    rng = Random(1138)

    def spire(x, y, height, radius, sides=7, waist=True):
        spokes = [(cos(a*2*pi/sides), sin(a*2*pi/sides), rng.uniform(.78, 1)) for a in range(sides)]
        h, last, step = 0, None, 0
        while True:
            t = h/height
            swell = 1-.62*t + (.16*sin(step*2.1) if waist else 0)
            rim = [(x+2*round(a*r*radius*swell/2), y+2*round(b*r*radius*swell/2), h)
                   for a, b, r in spokes]
            if last:
                for i in range(sides):
                    scene.add(f'rock{(0, 1, 2, 2, 1, 0, 1)[i % 7]}', [rim[i-1], rim[i], last[i-1], last[i]])
            if h == height:
                for i in range(sides):
                    scene.add('rock3', [rim[i-1], rim[i], (x, y, h)], GROUND)
                return
            last = rim
            step += 1
            h = min(height, h+rng.randrange(128, 232, 4))

    def cell(u):
        return 256*u+128

    # Spire families down both flanks, clear of the three walker lanes.
    for u, v, height in ((-27, 13, 2100), (-19, 15, 1400), (-11, 14, 2500), (-2, 16, 1700),
                         (7, 13, 2800), (16, 15, 1900), (25, 12, 2400)):
        for side in (1, -1):
            x, y = cell(u+(side < 0)*3), side*cell(v)
            spire(x, y, height, 232)
            spire(x+256, y+256*side, 4*(height*5//32), 200)
            spire(x-256, y+256*side, 4*(height//12), 180)
            spire(x, y-256*side, 4*rng.randrange(60, 110), 150, waist=False)
    # A ragged rim so the far hives and ships stand above it.
    for side in (-1, 1):
        for u in range(-31, 32, 2):
            spire(cell(u), side*(Y-256), rng.randrange(280, 900, 4), 250)
        for v in range(-17, 18, 2):
            spire(side*(X-256), cell(v), rng.randrange(320, 1100, 4), 250)
    # Low rocks to fight from.
    for u, v in ((-20, 3), (-18, -5), (-13, 5), (-9, -3), (-5, 2), (-1, -10),
                 (4, 4), (8, -5), (11, 10), (15, -5), (-15, -11), (-6, 10)):
        spire(cell(u), cell(v), rng.randrange(120, 260, 4), rng.randrange(120, 190), waist=False)
    for u, v in ((-23, 1), (-22, -3), (-16, 1), (-12, -2), (-3, 1), (2, -3)):
        scene.barricade(u, v)


def check(data, clear, X=X, Y=Y, lane=True):
    world = World(data)
    floors = {(x, y) for x in range(-X, X, 256) for y in range(-Y, Y, 256)}
    walls = set()
    for h in range(FLOOR-256, FLOOR+3072, 256):
        for sign in (-1, 1):
            walls.update((x, sign*Y, h, 256, 0) for x in range(-X, X, 256))
            walls.update((sign*X, y, h, 0, 256) for y in range(-Y, Y, 256))
    for x, y, z, _, word in world.blocks():
        for _, flags, tex, pts in world.faces(x, y, z, word):
            a, b, c = zip(*pts)
            left, right, bottom, top = min(a), max(a), min(b), max(b)
            if tex == 0:
                assert flags == WALL and max(c)-min(c) == 256 and len(set(pts)) == 4
                walls.remove((left, bottom, min(c), right-left, top-bottom))
            elif flags == GROUND and max(c) == FLOOR:
                assert set(pts) == {(x+i, y+j, FLOOR) for i in (0, 256) for j in (0, 256)}
                floors.remove((x, y))
            elif min(c) < FLOOR+256:
                assert not lane or top <= -220 or bottom >= 220 or right <= -X or left >= X
                for u, v, radius in clear:
                    distance = hypot(max(0, left-u, u-right), max(0, bottom-v, v-top))
                    assert distance >= radius, (u, v, radius, pts)
    assert not floors and not walls
