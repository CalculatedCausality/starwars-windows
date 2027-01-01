"""Offline RACE placement check. The Python packer has no live world index.

Use map.World's collision strips to find a connected subset of the stock
terrain. This is a static authoring constraint, not a player simulator:
doors open, no moving platforms, jumps, actor contacts or scripted events.
"""
from collections import defaultdict, deque
from functools import lru_cache
from struct import unpack_from

from map import World


def _samples(values, margin=0):
    return range((min(values)-margin+63)//64*64, max(values)+margin+1, 64)


def _near_edge(x, y, a, b):
    dx, dy = b[0]-a[0], b[1]-a[1]
    px, py = x-a[0], y-a[1]
    q = min(1, max(0, (px*dx+py*dy)/max(1, dx*dx+dy*dy)))
    return (px-q*dx)**2 + (py-q*dy)**2 < 56**2


def _terrain(data):
    world = World(data)
    floors = defaultdict(dict)
    walls = defaultdict(list)
    # Only the eastern streets, upper walkway and audience hall are needed.
    for x, y, z, _, block in world.blocks():
        if not (1024 <= x <= 15360 and -11520 <= y <= 1024):
            continue
        for _, flags, _, points in world.faces(x, y, z, block):
            if flags & 0x80080000:  # drawing only or FACE_MOVES
                continue
            for i in range(len(points)-2):
                a, b, c = points[i:i+3]
                u, v, h = (q-p for p, q in zip(a, b))
                s, t, k = (q-p for p, q in zip(a, c))
                d = u*t-v*s
                xs, ys, zs = zip(a, b, c)
                # FACE_NO_STAND, ceilings and slopes steeper than 1:1.
                # Expand panel edges so a thin wall between samples blocks travel.
                if not d or flags & 11 or (h*t-k*v)**2 + (k*u-h*s)**2 > d*d:
                    for X in _samples(xs, 56):
                        for Y in _samples(ys, 56):
                            if (_near_edge(X, Y, a, b) or _near_edge(X, Y, b, c)
                                    or _near_edge(X, Y, c, a)):
                                walls[X, Y].append((min(zs), max(zs)))
                    continue
                for X in _samples(xs):
                    for Y in _samples(ys):
                        m = ((X-a[0])*t-(Y-a[1])*s)/d
                        n = ((Y-a[1])*u-(X-a[0])*v)/d
                        if min(m, n) >= 0 and m+n <= 1:
                            Z = round(a[2]+m*h+n*k)
                            floors[X, Y][Z] = floors[X, Y].get(Z, 0) | flags
    return floors, walls


@lru_cache(maxsize=1)
def reachable(data):
    floors, walls = _terrain(data)
    start = unpack_from('<3h', data, 44)
    if start[2] not in floors[start[:2]]:
        raise ValueError('RACE start is off the ground')
    seen = {start}
    queue = deque([start])
    while queue:
        x, y, z = queue.popleft()
        for xy in ((x-64, y), (x+64, y), (x, y-64), (x, y+64)):
            for height, flags in floors.get(xy, {}).items():
                p = (*xy, height)
                # Keep decks separate. Exclude damage, water and water exits.
                if p in seen or abs(height-z) > 64 or flags & 0x2440:
                    continue
                if any(lo < height+160 and hi > height+64 for lo, hi in walls.get(xy, ())):
                    continue
                seen.add(p)
                queue.append(p)
    # Traversal may use ramps and pressure plates. Spawn only on ordinary
    # paving, clear of slides, crates, belts, switches and no-jump faces.
    return frozenset((x, y, z) for x, y, z in seen if not floors[x, y][z] & 0x41094)


def check_placements(data, level, first):
    sites = reachable(data)
    for i in range(first, len(level.table)):
        x, y, z = unpack_from('<3h', level.g, level.record(i)+68)
        if not all((x+dx, y+dy, z) in sites
                   for dx in (-64, 0, 64) for dy in (-64, 0, 64)):
            raise ValueError(f'RACE spawn {i} unreachable or unsafe at {(x, y, z)}')
