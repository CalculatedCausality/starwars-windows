"""Rigid parts in metres. Right-handed, Z up, nose along +Y.

Author the joint paths in world space, then store each key relative to its
parent. The Windows renderer and the glTF exporter use exactly the same keys.
"""
from dataclasses import dataclass, field
from math import cos, sin, sqrt, tau

ZERO = (0., 0., 0.)
IDENTITY = (0., 0., 0., 1.)


def add(a, b):
    return tuple(x+y for x, y in zip(a, b))


def sub(a, b):
    return tuple(x-y for x, y in zip(a, b))


def scale(a, f):
    return tuple(x*f for x in a)


def dot(a, b):
    return sum(x*y for x, y in zip(a, b))


def cross(a, b):
    x, y, z = a
    u, v, w = b
    return y*w-z*v, z*u-x*w, x*v-y*u


def length(a):
    return sqrt(dot(a, a))


def unit(a):
    return scale(a, 1/length(a))


def mul(a, b):
    x, y, z, w = a
    i, j, k, l = b
    return (w*i+x*l+y*k-z*j, w*j+y*l+z*i-x*k,
            w*k+z*l+x*j-y*i, w*l-x*i-y*j-z*k)


def rot(x=0., y=0., z=0.):
    return mul((0, 0, sin(z/2), cos(z/2)),
               mul((0, sin(y/2), 0, cos(y/2)), (sin(x/2), 0, 0, cos(x/2))))


def rotate(q, p):
    t = scale(cross(q[:3], p), 2)
    return add(p, add(scale(t, q[3]), cross(q[:3], t)))


def align(a, b):
    """Shortest rotation between unit vectors, including opposite vectors."""
    w = 1+dot(a, b)
    if w < 1e-8:
        return (*unit(cross(a, (1, 0, 0) if abs(a[0]) < .9 else (0, 1, 0))), 0.)
    return unit((*cross(a, b), w))


def hinge(start, end, upper, lower, pole):
    """Place the middle of a two-link chain on the pole side of the axis."""
    axis = sub(end, start)
    d = length(axis)
    if not abs(upper-lower) < d < upper+lower+1e-6:
        raise ValueError(f'unreachable joint: {start} -> {end}, {d=} links {upper}, {lower}')
    axis = scale(axis, 1/d)
    bend = unit(sub(pole, scale(axis, dot(pole, axis))))
    along = .5*(d+(upper**2-lower**2)/d)
    return add(add(start, scale(axis, along)), scale(bend, sqrt(max(0, upper**2-along**2))))


def ease(f):
    t = max(0, min(1, f))
    return t*t*(3-2*t)


def step(phase, stride, contact, height):
    """A planted foot travels backwards at exactly the root's forward speed.

    Match that velocity at both ends of the swing. Each foot lands flat.
    """
    t = phase % 1
    swing = max(0, (t-contact)/(1-contact))
    return stride*(contact/2-t+ease(swing)), height*sin(swing*tau/2)**2


@dataclass
class Part:
    name: str
    parent: int
    vertices: list = field(default_factory=list)

    def face(self, points, tile, uv=None):
        if not tile:
            return
        uv = uv or ((0, 1), (1, 1), (1, 0), (0, 0))
        for j in range(2, len(points)):
            ids = (0, j-1, j)
            n = unit(cross(sub(points[j-1], points[0]), sub(points[j], points[0])))
            self.vertices.extend((points[k], n, tile, uv[k]) for k in ids)

    def loft(self, rows, paint, sides=4, caps=True):
        """Horizontal sections (z, full width, full depth, optional y, x).
        Paint can vary by band and by face: front, left, rear, right.
        """
        rings = []
        for z, w, d, *offset in rows:
            y, x = (offset+[0, 0])[:2]
            if sides == 4:
                profile = [(1, 1), (-1, 1), (-1, -1), (1, -1)]
            elif sides == 8:
                profile = [(.65, 1), (-.65, 1), (-1, .58), (-1, -.58),
                           (-.65, -1), (.65, -1), (1, -.58), (1, .58)]
            else:
                profile = [(sin((.5-i)*tau/sides), cos((.5-i)*tau/sides)) for i in range(sides)]
            rings.append([(x+u*w*.5, y+v*d*.5, z) for u, v in profile])
        for i, (a, b) in enumerate(zip(rings, rings[1:])):
            band = paint[i] if isinstance(paint, list) else paint
            for j in range(sides):
                tex = band[j] if isinstance(band, tuple) else band
                k = (j+1) % sides
                self.face((a[j], a[k], b[k], b[j]), tex)
        if caps:
            if caps is True:
                caps = (paint, paint)
            for ring, tile in zip((rings[0][::-1], rings[-1]), caps):
                if isinstance(tile, list):
                    tile = tile[0]
                if isinstance(tile, tuple):
                    tile = tile[0]
                xs, ys, _ = zip(*ring)
                self.face(ring, tile, [((x-min(xs))/(max(xs)-min(xs)), (y-min(ys))/(max(ys)-min(ys)))
                                       for x, y, _ in ring])

    def box(self, centre, size, tile, caps=True):
        x, y, z = centre
        w, d, h = size
        self.loft([(z-h/2, w, d, y, x), (z+h/2, w, d, y, x)], tile, caps=caps)

    def cylinder(self, a, b, radius, tile, n=6, end=None, taper=1.0):
        direction = unit(sub(b, a))
        x = unit(cross(direction, (0, 0, 1) if abs(direction[2]) < .9 else (0, 1, 0)))
        y = cross(direction, x)
        circle = [(cos(tau*i/n), sin(tau*i/n)) for i in range(n)]
        def ring(c, r):
            return [add(c, add(scale(x, u*r), scale(y, v*r))) for u, v in circle]
        lower, upper = ring(a, radius), ring(b, radius*taper)
        for i in range(n):
            self.face((lower[i-1], lower[i], upper[i], upper[i-1]), tile)
        if end:
            uv = [(.5+.49*u, .5-.49*v) for u, v in circle]
            self.face(lower[::-1], end, uv[::-1])
            self.face(upper, end, uv)


class Pose:
    def __init__(self, rig):
        self.rig = rig
        self.world = {}
        self.keys = {}

    def put(self, name, at, q=IDENTITY):
        i = self.rig.index[name]
        parent = self.rig.parts[i].parent
        self.world[i] = at, q
        if parent >= 0:
            p, r = self.world[parent]
            inv = (-r[0], -r[1], -r[2], r[3])
            at, q = rotate(inv, sub(at, p)), mul(inv, q)
        self.keys[i] = (*at, *unit(q))

    def link(self, name, top, bottom):
        self.put(name, top, align((0, 0, -1), unit(sub(bottom, top))))


class Rig:
    def __init__(self, name):
        self.name = name
        self.index = {}
        self.parts = []
        self.clips = []

    def part(self, name, parent=None):
        if name in self.index:
            raise ValueError(name)
        part = Part(name, -1 if parent is None else self.index[parent])
        self.index[name] = len(self.parts)
        self.parts.append(part)
        return part

    def clip(self, name, frames, stride, animator, loop=True):
        keys = []
        for frame in range(frames+1):
            pose = Pose(self)
            animator(pose, frame/frames)
            current = [pose.keys[i] for i in range(len(self.parts))]
            if keys:
                for i, key in enumerate(current):
                    if dot(keys[-1][i][3:], key[3:]) < 0:
                        current[i] = (*key[:3], *scale(key[3:], -1))
            keys.append(current)
        if loop:
            for part, a, b in zip(self.parts, keys[0], keys[-1]):
                if length(sub(a, b)) > 1e-5:
                    raise ValueError(f'{self.name}/{name}: {part.name} does not loop')
        self.clips.append((name, keys, stride, loop))
