"""Scenery for scripted levels: reusable props built into the static world.

Heights are relative to the deck. `solid` props stop bodies, shots and the
camera; the rest is drawn only, so it cannot snag anyone.
"""
from math import cos, pi, sin
from random import Random

from front_terrain import WALL

DECOR = 0x80000000  # drawn, never collided with


def paint(sheet):
    """Extra tiles for scenery, added to a level's paint."""
    rng = Random(77)

    def grit(amount=1.0):
        return rng.gauss(0, amount)

    tile = sheet.tile

    tile('pipe', (30, 22, 20), (170, 140, 118),
         lambda u, v: 3 if v % 32 < 4 else 8 + 5*sin(pi*(u % 32)/31) - 4 + grit())
    tile('rust', (44, 18, 10), (168, 92, 44),
         lambda u, v: 7 + 3*sin(.21*u + 3*sin(.09*v)) + grit(1.6) - 4*(u % 31 < 2))
    tile('steel', (20, 24, 30), (150, 156, 160),
         lambda u, v: 2 if min(u % 21, v % 63) < 2 else 8 + 3*(abs((u % 21)-(v % 21)) < 3) + grit(.8))
    tile('hole', (4, 2, 2), (70, 28, 16),
         lambda u, v: max(0, 9 - 14*(1 - min(1, ((u-32)**2 + (v-32)**2)/900))) + grit(.5))
    tile('furnace', (60, 8, 0), (255, 220, 90),
         lambda u, v: 1 if v % 12 < 3 or u < 4 or u > 59 else 14 - abs(32-u)/4 + grit())
    tile('banner', (40, 8, 10), (226, 190, 130),
         lambda u, v: 14 if 17 < ((u-32)**2 + (v-26)**2)**.5 < 23 or (abs(u-32) < 3 and 8 < v < 52)
         else 1 if u < 5 or u > 58 else 6 + 2*sin(.3*u) + grit(.6))
    tile('bone', (96, 72, 50), (236, 214, 176),
         lambda u, v: 9 + 3*sin(.4*u)*sin(.05*v) + grit(1.2))
    tile('scorch', (20, 8, 6), (178, 88, 52),
         lambda u, v: min(13, 2 + ((u-32)**2 + (v-32)**2)**.5/2.6 + grit(1.4)))

    # Every material also comes as decor: the same picture, nothing collides with it.
    for name, flags in [key for key in sheet.ids if key[1] == WALL]:
        texture = sheet.kinds[8*sheet.ids[name, flags]+4:8*sheet.ids[name, flags]+8]
        sheet.ids[name, DECOR] = len(sheet.kinds)//8
        sheet.kinds.extend(DECOR.to_bytes(4, 'little') + bytes(texture))


class Kit:
    def __init__(self, scene, seed=5):
        self.scene = scene
        self.rng = Random(seed)

    def quad(self, material, a, b, c, d, flags=DECOR):
        """a-b is one edge, d-c the opposite one; split to fit the world's cells."""
        lerp = lambda p, q, t: tuple(i+(j-i)*t for i, j in zip(p, q))
        span = lambda p, q: max(abs(i-j) for i, j in zip(p, q))
        n = max(1, int(-(-max(span(a, b), span(d, c)) // 200)))
        m = max(1, int(-(-max(span(a, d), span(b, c)) // 200)))
        snap = lambda p: (2*round(p[0]/2), 2*round(p[1]/2), 4*round(p[2]/4))
        for i in range(n):
            for j in range(m):
                p, q, r, s = (snap(lerp(lerp(a, b, u/n), lerp(d, c, u/n), v/m))
                              for u, v in ((i, j), (i+1, j), (i+1, j+1), (i, j+1)))
                if len({p, q, r, s}) >= 3:
                    self.scene.add(material, [s, r, p, q], flags)

    def prism(self, material, a, b, radius, sides=6, end=None, flags=DECOR, taper=1.0):
        """A round bar between two points: pipes, masts, columns, ribs."""
        axis = [j-i for i, j in zip(a, b)]
        length = sum(v*v for v in axis)**.5
        w = [v/length for v in axis]
        u = (-w[1], w[0], 0) if abs(w[2]) < .9 else (1, 0, 0)
        norm = sum(v*v for v in u)**.5
        u = [v/norm for v in u]
        v = (w[1]*u[2]-w[2]*u[1], w[2]*u[0]-w[0]*u[2], w[0]*u[1]-w[1]*u[0])
        ring = lambda at, r: [tuple(at[k] + r*(cos(2*pi*i/sides)*u[k] + sin(2*pi*i/sides)*v[k])
                                    for k in range(3)) for i in range(sides)]
        low, high = ring(a, radius), ring(b, radius*taper)
        for i in range(sides):
            self.quad(material, low[i-1], low[i], high[i], high[i-1], flags)
        if end:
            for i in range(sides):
                self.quad(end, high[i-1], high[i], b, b, flags)

    def chain(self, material, points, radius, **kw):
        for a, b in zip(points, points[1:]):
            self.prism(material, a, b, radius, **kw)

    def block(self, x, y, z, w, d, h, side, lid=None, flags=DECOR, turn=0.0):
        c, s = cos(turn), sin(turn)
        corner = [(x + (i*w*c - j*d*s)/2, y + (i*w*s + j*d*c)/2)
                  for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        for p, q in zip(corner, corner[1:]+corner[:1]):
            self.quad(side, (*p, z), (*q, z), (*q, z+h), (*p, z+h), flags)
        self.quad(lid or side, *[(*p, z+h) for p in corner], flags)

    # ---- things that stand on the ground ----

    def stack(self, x, y, count=3):
        """Supply containers, some knocked askew."""
        for i in range(count):
            dx, dy = ((0, 0), (190, 30), (90, 20), (-170, 100), (40, -180))[i % 5]
            self.block(x+dx, y+dy, 168 if i == 2 else 0, 180, 180, 168, 'crate', 'vent',
                       flags=WALL, turn=self.rng.uniform(-.35, .35))

    def mast(self, x, y, height=900):
        self.prism('steel', (x, y, 0), (x, y, height), 26, 4, flags=WALL)
        for h in range(260, height, 260):
            self.prism('steel', (x-110, y, h), (x+110, y, h), 10, 3)
        for dx, dy in ((220, 0), (-160, 190), (-160, -190)):
            self.prism('pipe', (x+dx, y+dy, 0), (x, y, height*2//3), 6, 3)
        self.block(x, y, height, 90, 90, 70, 'lamp')

    def wreck(self, x, y, turn=0.0):
        """A downed droid transport, broken in two and half buried."""
        c, s = cos(turn), sin(turn)
        at = lambda u, v, z: (x + u*c - v*s, y + u*s + v*c, z)
        self.prism('rust', at(-620, 0, 40), at(60, 0, 190), 250, 7, end='hole', flags=WALL, taper=.86)
        self.prism('steel', at(190, 90, 140), at(720, 250, -40), 190, 7, end='hole', taper=.5)
        for u, lean in ((-500, 1), (-260, -1), (-20, 1)):
            self.quad('rust', at(u, lean*230, 120), at(u+170, lean*250, 140),
                      at(u+120, lean*520, 20), at(u-10, lean*500, 10))
        for i in range(6):
            self.block(*at(self.rng.randrange(-300, 800), self.rng.choice((-1, 1))*self.rng.randrange(280, 520), 0),
                       self.rng.randrange(50, 150), self.rng.randrange(40, 110), self.rng.randrange(24, 70),
                       'rust', turn=self.rng.uniform(0, 3))

    def bones(self, x, y, turn=0.0, size=1.0, base=0):
        """The ribs of something very large."""
        c, s = cos(turn), sin(turn)
        at = lambda u, v, z: (x + (u*c - v*s)*size, y + (u*s + v*c)*size, base+z*size)
        for i in range(5):
            u = -360 + 180*i
            for side in (-1, 1):
                self.chain('bone', [at(u, side*40, 16), at(u, side*240, 190), at(u+20, side*230, 370),
                                    at(u+50, side*90, 470-20*i)], 22*size, sides=4)
        self.prism('bone', at(-460, 0, 26), at(520, 0, 40), 46*size, 5)

    def rubble(self, box, count, material='rock1'):
        for _ in range(count):
            x = self.rng.randrange(box[0], box[1])
            y = self.rng.randrange(box[2], box[3])
            r = self.rng.randrange(18, 56)
            self.prism(material, (x, y, 0), (x+self.rng.randrange(-20, 20), y, r), r, 5, end=material, taper=.5)

    def scorch(self, x, y, size=260):
        h = size/2
        self.quad('scorch', (x-h, y-h, 4), (x+h, y-h, 4), (x+h, y+h, 4), (x-h, y+h, 4))

    # ---- things on walls and overhead ----

    def arch(self, x, y0, y1, height, thick=110, material='rock1'):
        """A natural span across a way running along X, clear of the camera."""
        mid, half = (y0+y1)/2, (y1-y0)/2
        points = [(x + self.rng.randrange(-90, 90), mid - half*cos(pi*i/8), 620 + height*.6*sin(pi*i/8))
                  for i in range(9)]
        self.chain(material, points, thick, sides=5)

    def hive(self, x, y, z, along, size=280):
        """A dark burrow mouth on a wall; `along` is 'x' or 'y', the wall's run."""
        step = (1, 0) if along == 'x' else (0, 1)
        rim = [(x + step[0]*size/2*cos(a), y + step[1]*size/2*cos(a), z + size*.62*sin(a))
               for a in (pi*i/6 for i in range(7))]
        for p, q in zip(rim, rim[1:]):
            self.quad('hole', (x, y, z), p, q, (x, y, z))
            self.prism('rock3', p, q, 34, 4)

    def pipes(self, a, b, heights, radius=42, material='pipe'):
        """Parallel runs along a wall from a to b (x, y), with collars."""
        for i, z in enumerate(heights):
            r = radius*(1 if i % 2 == 0 else .6)
            self.prism(material, (*a, z), (*b, z), r, 6)
            count = max(1, int(max(abs(b[0]-a[0]), abs(b[1]-a[1]))//640))
            for k in range(count+1):
                p = tuple(a[j] + (b[j]-a[j])*k/count for j in range(2))
                q = tuple(a[j] + (b[j]-a[j])*min(1, k/count + .03) for j in range(2))
                if p != q:
                    self.prism('steel', (*p, z), (*q, z), r+16, 6)

    def girder(self, x, y0, y1, z):
        self.block(x, (y0+y1)/2, z, 90, y1-y0, 80, 'steel')
        for y in range(int(y0)+200, int(y1)-100, 420):
            self.prism('steel', (x, y, z), (x, y+200, z-150), 14, 3)
            self.prism('steel', (x, y+200, z-150), (x, y+400, z), 14, 3)

    def hanging(self, x, y, top, length):
        self.prism('steel', (x, y, top-length), (x, y, top), 8, 3)
        self.block(x, y, top-length-110, 110, 110, 110, 'rust', turn=self.rng.uniform(0, 1.5))

    def furnace(self, x, y, facing, z=0):
        """A glowing mouth set against a wall that runs along X."""
        out = 1 if facing > 0 else -1
        self.quad('furnace', (x-190, y+out*14, z), (x+190, y+out*14, z),
                  (x+190, y+out*14, z+330), (x-190, y+out*14, z+330))
        for dx in (-230, 230):
            self.block(x+dx, y+out*40, z, 90, 90, 420, 'rust')
        self.block(x, y+out*40, z+360, 560, 100, 110, 'hazard')

    def banner(self, x, y, z, along='x', width=240, length=520):
        dx, dy = (width/2, 0) if along == 'x' else (0, width/2)
        self.quad('banner', (x-dx, y-dy, z), (x+dx, y+dy, z), (x+dx, y+dy, z+length), (x-dx, y-dy, z+length))
        self.prism('steel', (x-dx*1.15, y-dy*1.15, z+length), (x+dx*1.15, y+dy*1.15, z+length), 14, 4)

    def column(self, x, y, height=900, radius=110):
        self.prism('rock2', (x, y, 0), (x, y, height), radius, 8, flags=WALL, taper=.82)
        for z, r in ((0, radius+50), (height, radius+40)):
            self.prism('rock3', (x, y, z), (x, y, z+80), r, 8, end='rock3')

    def stands(self, a, b, out, tiers=4):
        """Arena seating climbing away from the wall between a and b; `out` points away from the floor."""
        for i in range(tiers):
            near, far = i*150, (i+1)*150
            z0, z1 = 360+i*190, 550+i*190
            p = lambda q, d, z: (q[0]+out[0]*d, q[1]+out[1]*d, z)
            self.quad('rock0', p(a, near, z0), p(b, near, z0), p(b, near, z1), p(a, near, z1))
            self.quad('rock3', p(a, near, z1), p(b, near, z1), p(b, far, z1), p(a, far, z1))


def holding_pens(kit, room, z, x):
    """Recesses, tracks and winches line up with the two moving portcullises."""
    left, right, bottom, top = room
    for wall, side in ((bottom, -1), (top, 1)):
        kit.block(x, wall, 0, 980, 196, 188, 'rust', 'steel')
        kit.block(x, wall-104*side, 40, 660, 40, 92, 'hazard')
        for sign in (-1, 1):
            post = x+418*sign
            kit.block(post, wall-side*24, z, 72, 112, 240-z, 'steel')
            kit.prism('pipe', (post, wall-side*90, z+72), (post, wall-side*90, 268), 20, 5)
            kit.block(post, wall-side*115, z+486, 104, 42, 64, 'lamp')
            kit.hanging(post-170*sign, wall-side*140, 88, 250)
            kit.banner(x+744*sign, wall-side*12, z+380, 'x', 214, 520)
        kit.hive(x, wall+side*502, z, 'x', 610)
        kit.girder(right-120 if side > 0 else left+120, bottom, top, 714)
    for sign in (-1, 1):
        kit.prism('steel', (right-30, 400*sign, z), (right-30, 400*sign, 420), 36, 6)
        kit.block(right-56, 400*sign, z+348, 56, 52, 116, 'lamp')
    kit.bones(left+254, bottom+350, .55, .54, z)
    kit.bones(right-266, top-364, 1.9, .68, z)


def geonosis(scene, arena, room, room_z, pen_x):
    kit = Kit(scene, 1138)

    # Landing field: the battle has been going on for a while.
    kit.wreck(-6400, 2500, .35)
    kit.wreck(-4100, -2650, 2.8)
    kit.bones(-6900, -2400, .9)
    for x, y, n in ((-7600, 800, 3), (-7500, -900, 4), (-2900, 1500, 3), (-2800, -1700, 5), (-5200, 3100, 3)):
        kit.stack(x, y, n)
    for x, y in ((-7900, 2900), (-7900, -2900), (-2560, 1100), (-2560, -1100), (-5000, -3300)):
        kit.mast(x, y)
    for x, y in ((-6200, 300), (-5300, -500), (-4400, 700), (-3800, -1500), (-3500, 1700), (-5800, -1900),
                 (-4900, 2300), (-2900, -300), (-6700, 1500), (-4100, -200)):
        kit.scorch(x, y, kit.rng.randrange(220, 420))
    kit.rubble((-8000, -2500, -3400, 3400), 150)
    for x in range(-7600, -2600, 760):
        kit.hive(x, 3576, 40, 'x', 300)
        kit.hive(x+380, -3576, 40, 'x', 300)

    # Gorge: overhead spans, burrows and the remains of earlier visitors.
    for x, h in ((-1760, 620), (-640, 560), (1024, 700), (2720, 600), (3520, 520)):
        kit.arch(x, -760, 760, h)
    for x in range(-1900, 3700, 520):
        side = 1 if (x//520) % 2 else -1
        kit.hive(x, side*764, 60+kit.rng.randrange(0, 240), 'x', 250)
        kit.prism('rock2', (x+260, -side*740, 0), (x+260, -side*700, kit.rng.randrange(260, 640)),
                  90, 5, end='rock3', taper=.2, flags=WALL)
    kit.bones(-320, 520, 1.6, .62)
    kit.rubble((-2200, 200, -740, 740), 70)
    kit.rubble((1800, 3800, -740, 740), 70)
    for y in (-700, 700):
        for x in (192, 1856):
            kit.mast(x, y, 420)

    # Foundry: services run everywhere and the melt lights it from below.
    for side in (-1, 1):
        kit.pipes((3900, side*1470), (9150, side*1470), (620, 760, 900))
        kit.pipes((4608, side*1500), (7680, side*1500), (-760, -400), 70, 'rust')
        for x in (4140, 8120, 8800):
            kit.furnace(x, side*1536, -side)
        for x in range(4096, 9100, 1024):
            kit.prism('steel', (x, side*1440, -1280 if 4608 <= x < 7680 else 0), (x, side*1440, 1024), 56, 6)
        for x in (5200, 6900):
            kit.banner(x, side*1420, 260, 'x')
    for x in range(4096, 9100, 640):
        kit.girder(x, -1536, 1536, 1180)
    for x, y, length in ((4900, -900, 420), (5500, 700, 300), (6600, -800, 520), (7200, 650, 380),
                         (5300, -420, 240), (8900, 900, 400)):
        kit.hanging(x, y, 1180, length)
    for x in (4900, 5600, 6800, 7400):
        kit.prism('pipe', (x, -1470, -1280), (x, -1470, 620), 60, 6)
        kit.prism('pipe', (x+200, 1470, -1280), (x+200, 1470, 900), 60, 6)
    for x, y in ((4000, 1360), (4000, -1360), (9000, 1360), (9000, -1360)):
        kit.stack(x, y, 3)

    holding_pens(kit, room, room_z, pen_x)
    # Arena: tiers, columns and the house colours.
    start, end, south, north = arena
    kit.stands((start+184, north), (end-48, north), (0, 1))
    kit.stands((end-48, south), (start+184, south), (0, -1))
    kit.stands((end, north-72), (end, south+72), (1, 0))
    for x in range(start+784, end-248, 900):
        for y in (-2960, 2960):
            kit.column(x, y)
        kit.banner(x+450, 3040, 460, 'x', 300, 640)
        kit.banner(x+450, -3040, 460, 'x', 300, 640)
    for y in range(-2400, 2500, 800):
        kit.column(end-108, y, 1100, 130)
    for x, y in ((1684, 700), (2284, -600), (3084, 300), (4484, -900), (4684, 1000), (3484, -1900)):
        kit.scorch(start+x, y, 460)
    kit.bones(start+1984, 2400, .2, .9)
    kit.rubble((start+384, end-148, -2900, 2900), 110)
