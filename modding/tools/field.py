"""Generate BATTLE's world, including the perimeter and distant hills."""
from collections import defaultdict
from math import cos, sin, pi
from random import Random
from struct import pack, pack_into

from map import World
from field_art import descriptors, vrj

FLOOR = -24576
START = (-5400, -10240, FLOOR)
LEFT, RIGHT, SOUTH, NORTH = -44, 20, -64, -16
MARGIN = 8  # solid banks beyond the barrier, including behind the follow camera
CORNERS = ((0, 0), (1, 0), (0, 1), (1, 1))
GRASS, SHRUB, WALL = 0x28000000, 0x80000000, 0x803
CENTRE = START[1]
# Centre X, offset from the centre line, X/Y radii and top above the turf.
# Only these rocks enter the deployment plain. Leave broad crossing lanes.
POSITIONS = ((-3168, -2450, 78, 142, 196), (-3200, -2268, 62, 70, 168),
             (-3160, -1430, 58, 88, 172), (-3188, -736, 76, 114, 180),
             (-3164, 800, 68, 126, 192), (-3196, 1710, 72, 100, 168),
             (-3158, 1834, 52, 64, 168), (-3160, 2550, 64, 98, 204))


def height(x, y):
    # Leave all deployments on the same plain. Swells become a continuous
    # ridge at the boundary and continue up behind the collision wall.
    distance = max(-24-x, x-4, abs(y+40)-14, 0)
    bank = max(0, abs(x+12)-28, abs(y+40)-20)
    rise = min(distance, 18)*(24 + 10*sin(.22*x+.18*y) + 8*cos(.17*x-.25*y))
    return FLOOR + 4*round((rise + 34*bank + 72*max(0, bank-7))/4)


def ground(x, y):
    """Exact turf height at a prop root, including the 00 to 11 diagonal."""
    u, a = divmod(x, 256)
    v, b = divmod(y, 256)
    h = height(u, v)*(256-max(a, b)) + height(u+1, v+1)*min(a, b)
    h += height(u+(a>b), v+(b>a))*abs(a-b)
    return 4*round(h/1024)


def tone(x, y):
    # Meandering tracks cross the ranks, split, and fade out on the banks.
    a = abs(y+39.5 - 1.9*sin(.23*x) - .7*cos(.43*x))
    b = abs(x+25 - 2.6*sin(.31*y) - .8*cos(.64*y))
    c = abs(y+25 + 2*sin(.18*x+.8))
    swath = sin(.32*x+.26*y+cos(.39*y)) + .73*cos(.29*x-.42*y) + .4*sin(.81*x+.53*y)
    if (a < .78+.28*sin(.64*x) and -35 < x < 16 or
            b < .62 and -58 < y < -21 or c < .57 and -25 < x < 11):
        return 3
    if min(a, b, c) < 1.25 or swath > 1.04:
        return 2
    return int(swath > -.93)


def face(a, b, c, d, kind):
    return a << 27 | b << 22 | c << 17 | d << 12 | kind


def block(top, points, faces):
    words = [0x80000000 | (len(faces)-1) << 6 | len(points)]
    for i, (x, y, z) in enumerate(points, 9):
        if not 0 <= top-z <= 508 or (top-z) % 4:
            raise ValueError('vertex outside block')
        words.append(i << 27 | ((top-z)//4) << 20 | y << 10 | x << 2)
    words.extend(faces)
    return pack(f'<{len(words)}I', *words)


def clear(x, y, r):
    """Allow props only outside deployments and the three traversal lanes."""
    return (abs(y-CENTRE) > 500+r and abs(y+6480) > 300+r and
            abs(x+5400) > 270+r and
            (x < -6200-r or x > 960+r or abs(y-CENTRE) > 3450+r))


class Plain:
    def __init__(self):
        self.textures, self.kinds, self.ids = descriptors(GRASS, SHRUB, WALL)
        self.cells = defaultdict(lambda: defaultdict(list))
        self.rng = Random(502)
        self.shadows = set()

    def add(self, material, *pts):
        # Native builds their triangle index from the final world vertices.
        # Index each face at its minimum XY, allowing it to cross cell seams.
        x, y, z = zip(*pts)
        u, v, h = min(x)//256, min(y)//256, (max(z)-1)//256
        local = [(a-u*256, b-v*256, c-h*256) for a, b, c in pts]
        if any(not (0 <= a <= 510 and 0 <= b <= 510 and -252 <= c <= 256)
               or a%2 or b%2 or c%4 for a, b, c in local):
            raise ValueError(f'bad {material} polygon: {pts}')
        kind = material if isinstance(material, int) else self.ids[material]
        self.cells[u, v][h].append((kind, local))

    def terrain(self):
        for y in range(SOUTH-MARGIN, NORTH+MARGIN):
            for x in range(LEFT-MARGIN, RIGHT+MARGIN):
                verts = [(x+a, y+b) for a, b in CORNERS]
                a,b,c,d = [(u*256, v*256, height(u,v)) for u,v in verts]
                colours = tuple(0 if p in self.shadows else tone(*p) for p in verts)
                # Vary the grain only with orientations preserving the four
                # corner tones, so a path continues across the next tile.
                first, second = self.rng.choice(self.ids[colours])
                self.add(first, a,b,d)
                self.add(second, d,c,a)
                bottom = min(a[2], b[2], c[2], d[2])//256-1
                for i in range(bottom, bottom+13):
                    if x in (LEFT, RIGHT):
                        self.cells[x,y][i].append((self.ids['wall'], [(0,j*256,k*256) for j,k in CORNERS]))
                    if y in (SOUTH, NORTH):
                        self.cells[x,y][i].append((self.ids['wall'], [(j*256,0,k*256) for j,k in CORNERS]))

    def stone(self, x, y, rx, ry, size, earth=False):
        # A broken octagonal face, deeper on the shady side. Keep the sides
        # vertical through waist height so walking and bolt probes agree.
        r = self.rng
        cut = [r.choice((.38, .58, .76)) for _ in range(8)]
        rim = [(x+2*round(rx*a/2), y+2*round(ry*b/2)) for a,b in (
            (-1,-cut[0]), (-cut[1],-1), (cut[2],-1), (1,-cut[3]),
            (1,cut[4]), (cut[5],1), (-cut[6],1), (-1,cut[7]))]
        root = ground(x,y)
        self.shadows.add((round(x/256), round(y/256)))
        floor = min(ground(*p) for p in rim)-32
        chips = [r.choice((0,4,8,12)) for _ in rim]
        shoulder = [(a,b,root+size-24-chips[i]) for i,(a,b) in enumerate(rim)]
        crown = [(x+2*round((a-x)*(.36+.12*cut[i])),
                  y+2*round((b-y)*(.35+.13*cut[i-1])), root+size-chips[i])
                 for i,(a,b) in enumerate(rim)]
        for i, (a,b) in enumerate(zip(shoulder, shoulder[1:]+shoulder[:1])):
            name = 'earth' if earth else ('slate', 'stone', 'stone', 'lichen',
                                           'lichen', 'slate', 'slate', 'stone')[i]
            # Split tall faces into horizontal courses at voxel boundaries.
            base = floor
            while max(a[2],b[2])-base > 252:
                level = min(base+192, min(a[2],b[2])-16)
                self.add(name, (*a[:2],level), (*b[:2],level), (*a[:2],base), (*b[:2],base))
                base = level
            self.add(name, a,b, (*a[:2],base), (*b[:2],base))
            c, d = crown[i], crown[(i+1)%8]
            self.add(name if earth else 'stone', c,d,a,b)
            self.add('cap', c,d, (x,y,root+size+8))

    def spray(self, name, x,y,z, radius, size):
        angle = self.rng.random()*pi
        for t in (angle, angle+pi/2):
            a, b = 2*round(radius*cos(t)/2), 2*round(radius*sin(t)/2)
            self.add(name, (x-a,y-b,z+size), (x+a,y+b,z+size), (x-a,y-b,z), (x+a,y+b,z))

    def tree(self, x,y):
        rng = self.rng
        z = ground(x,y)
        self.shadows.update((round(x/256)+a, round(y/256)+b) for a,b in CORNERS)
        radius = rng.randrange(36, 68, 2)
        fork = z+rng.randrange(288, 496, 4)
        lean = rng.randrange(-46, 48, 2)

        def ring(cx, cy, h, width):
            return [(cx+2*round(width*cos(i*pi/3)/2), cy+2*round(width*sin(i*pi/3)/2), h)
                    for i in range(6)]

        def trunk(bottom, top):
            for i in range(6):
                self.add('bark' if 1 <= i <= 3 else 'trunk',
                         top[i-1], top[i], bottom[i-1], bottom[i])

        lower = ring(x,y,z-60,radius+14)
        for j in range(1,4):
            upper = ring(x+2*round(lean*j/6), y, z-60+4*round((fork-z+60)*j/12), radius-6*j)
            trunk(lower, upper)
            lower = upper
        # Two divergent boughs carry overlapping sprays with shaded undersides.
        for sign in (-1,1):
            a = x+lean+sign*rng.randrange(70,148,2)
            b = y+rng.randrange(-94,96,2)
            tip = fork+rng.randrange(92,184,4)
            trunk(lower, ring(a,b,tip,14))
            self.spray('canopy', a,b,tip-100, 126, 224)
            for j in range(4):
                theta = j*pi/2 + rng.random()
                u = a+2*round(56*cos(theta))
                v = b+2*round(56*sin(theta))
                self.spray('leaf' if j%2 else 'canopy', u,v,tip-64+rng.randrange(0,92,4),
                           rng.randrange(88,128,2), rng.randrange(152,236,4))
        self.spray('leaf', x+lean,y,fork+152, 126, 216)

    def populate(self):
        rng = self.rng
        for x, offset, rx, ry, size in POSITIONS:
            self.stone(x, CENTRE+offset, rx, ry, size)

        # Interrupted revetments guarding the rear approaches and side paths.
        for x,y,dx,dy in ((-7470,-11430,38,-200), (-8230,-9160,-48,200),
                           (-4170,-14600,210,38), (-2880,-5590,212,-30),
                           (1730,-8960,42,208), (2520,-13200,-50,212)):
            for j in (0,1,2,5,6):
                a,b = x+j*dx, y+j*dy
                if clear(a,b,140):
                    rx, ry = (124,82) if abs(dx) > abs(dy) else (82,124)
                    self.stone(a,b,rx,ry,rng.randrange(144,224,4), j in (1,5))

        # Uneven copses frame the open centre. A few spill over the ridges.
        for x,y in ((-7010,-8310), (-9380,-11820), (-8900,-14200), (-10040,-5710),
                    (-6980,-15270), (-3960,-15400), (-1720,-5180), (-120,-14200),
                    (1450,-7550), (2210,-12040), (4210,-8940), (3380,-15100),
                    (4190,-5530), (-11500,-12700), (5630,-11800), (6020,-7440)):
            occupied = []
            for j in range(11):
                a,b = x+rng.randrange(-680,682,2), y+rng.randrange(-700,702,2)
                if not clear(a,b,370) or any((a-u)**2+(b-v)**2 < 330**2 for u,v in occupied):
                    continue
                occupied.append((a,b))
                if j < 6:
                    self.tree(a,b)
                else:
                    self.stone(a,b,rng.randrange(80,128,2),rng.randrange(78,126,2),
                               rng.randrange(152,368,4))
        for _ in range(285):
            x,y = rng.randrange(-10900,4920,2), rng.randrange(-16100,-4310,2)
            if not clear(x,y,230):
                continue
            for j in range(rng.randint(2,5)):
                a,b = x+rng.randrange(-120,122,2), y+rng.randrange(-120,122,2)
                if j == 0 and rng.random() < .56:
                    self.spray('bush', a,b,ground(a,b)-20, rng.randrange(62,104,2), rng.randrange(96,176,4))
                else:
                    self.spray('tuft' if j%3 else 'bloom', a,b,ground(a,b)-8,
                               rng.randrange(32,70,2), rng.randrange(40,88,4))


def world_bytes(original):
    # Share the packet writer with the other native battlefields. Import
    # here because front_terrain itself imports the block and face helpers.
    from front_terrain import Scene
    source = World(original)
    plain = Plain()
    plain.populate()
    plain.terrain()
    first, last = SOUTH-MARGIN, NORTH+MARGIN
    left, right = LEFT-MARGIN, RIGHT+MARGIN
    pool = bytearray((last-first)*256*8)
    rows = bytearray(512)
    # Stack addresses have 17 bits, geometry addresses 18. Reserve the
    # full stack region first so a dense grove cannot overflow the former.
    cursor = len(pool)
    pool.extend(bytes(4*sum(max(s)-min(s)+1 for s in plain.cells.values())))
    shape_start = len(pool)
    if shape_start > 1 << 19:
        raise ValueError('stack index overflow')
    shapes = {b'': 0}
    for y in range(first, last):
        at = 2*(y+128)
        pack_into('<H', rows, at, len(rows)-at-2)
        rows.extend((left+128, right+128, 0, 0))
        for x in range(left, right):
            stack = plain.cells[x,y]
            low, high = min(stack), max(stack)+1
            at = ((y-first)*256 + x+128)*8
            pack_into('<II', pool, at, 1 | (low+128) << 18 | (high+128) << 25, cursor//4)
            for h in range(low, high):
                shape = Scene.shape(stack[h])
                if shape not in shapes:
                    if len(pool) + len(shape) > 1 << 20:
                        raise ValueError('geometry index overflow')
                    shapes[shape] = len(pool)//4
                    pool.extend(shape)
                pack_into('<I', pool, cursor, shapes[shape] << 11)
                cursor += 4
    if cursor != shape_start:
        raise ValueError('object outside map')
    offsets = []
    for table in (plain.textures, plain.kinds, rows, source.data[source.lights:source.lights+516], bytes(4)):
        offsets.append(len(pool))
        pool.extend(table)
    return pack('<4sBB2s5I', b'BTLE', first+128, 3, b'JM', *offsets) + pool


def check(data):
    world = World(data)
    seen = set()
    textures, kinds, _ = descriptors(GRASS, SHRUB, WALL)
    if data[world.textures:world.kinds] != textures or data[world.kinds:world.rows] != kinds:
        raise ValueError('unexpected battlefield materials')
    cover = set()
    for x, y, z, slot, n in world.columns():
        u, v = x//256, y//256
        corners = {(x+256*a, y+256*b, height(u+a, v+b)) for a, b in CORNERS}
        grass = []
        bottom = min(p[2] for p in corners)//256-1
        for j in range(n):
            walls = []
            for k, flags, tex, pts in world.faces(x, y, z+j*256, world.word(slot+4*j)):
                if flags == GRASS:
                    grass.append(pts)
                elif flags == WALL and tex == 0:
                    walls.append(set(pts))
                else:
                    xs, ys, zs = zip(*pts)
                    if (min(ys) <= CENTRE+320 and max(ys) >= CENTRE-320 or
                            min(xs) <= -5272 and max(xs) >= -5528 or
                            min(ys) <= -6300 and max(ys) >= -6660):
                        raise ValueError('obstructed test lane')
                    if (min(xs) <= 700 and max(xs) >= -6000 and
                            min(ys) <= CENTRE+3400 and max(ys) >= CENTRE-3400):
                        if not -3290 <= min(xs) <= max(xs) <= -3088:
                            raise ValueError('cover intrudes on formation')
                        if flags == WALL and min(zs) < FLOOR and sorted(zs)[-2] > FLOOR+128:
                            for a,b,rx,ry,_ in POSITIONS:
                                if min(xs) == max(xs) == a-rx and min(ys) < CENTRE+b < max(ys):
                                    cover.add((a,b))
            h = z+j*256
            expected = []
            if u in (LEFT, RIGHT) and bottom <= h//256 < bottom+13:
                expected.append({(x,y+256*a,h+256*b) for a,b in CORNERS})
            if v in (SOUTH, NORTH) and bottom <= h//256 < bottom+13:
                expected.append({(x+256*a,y,h+256*b) for a,b in CORNERS})
            if walls != expected:
                raise ValueError(f'open boundary at {x}, {y}, {h}')
        if ((u in (LEFT, RIGHT) or v in (SOUTH, NORTH)) and
                (z//256 > bottom or z//256+n < bottom+13)):
            raise ValueError(f'truncated boundary at {x}, {y}')
        if (len(grass) != 2 or {p for tri in grass for p in tri} != corners
                or set(grass[0]) & set(grass[1]) != {p for p in corners if p[0]-x == p[1]-y}):
            raise ValueError(f'incomplete floor at {x}, {y}')
        if (-24 <= u < 3 and -54 <= v < -26 and any(p[2] != FLOOR for p in corners)):
            raise ValueError('uneven formation ground')
        seen.add((u, v))
    if seen != {(u, v) for u in range(LEFT-MARGIN, RIGHT+MARGIN)
                for v in range(SOUTH-MARGIN, NORTH+MARGIN)}:
        raise ValueError('missing battlefield cells')
    if len(cover) != len(POSITIONS):
        raise ValueError('missing centre cover')
