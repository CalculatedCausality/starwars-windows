"""Theed Gardens: use Level(field.lay(original)) before adding actors or scripts."""
from math import cos, sin
from struct import pack, pack_into, unpack_from

from map import World


FLOOR = -24576
FLAGS = 0x28004000  # original walkable grass, kind 16
CORNERS = ((0, 0), (1, 0), (0, 1), (1, 1))
# Small foreground groups frame the two sides of the fight.
FRINGE = {(-23, -44), (-23, -43), (-19, -34), (-18, -34), (-13, -33),
          (-9, -34), (-4, -33), (-2, -38), (-17, -47), (-16, -48), (-12, -47)}


def _cells():
    # 58 x 26 contiguous columns, the approach from the stairs, and two
    # southern banks. Gaps in the original rows contain live geometry.
    for left, right, bottom, top in ((-25, 33, -46, -20), (-31, -25, -45, -41),
                                     (-25, -10, -52, -46), (-3, 2, -52, -46)):
        for y in range(bottom, top):
            for x in range(left, right):
                yield x, y


def _height(x, y):
    # Keep the arrival, approach and both battle lines level. Let the
    # northern ridge dip and rise behind them, with a second crest east.
    north = max(0, y + 34)
    east = max(0, x + 3)
    south = max(0, -46 - y)
    rise = (north * (24 + 9 * sin(.29*x + .19*y)) +
            east * (8 + 5 * cos(.23*y + .18*x)) +
            south * (46 + 12 * sin(.41*x)))
    return FLOOR + 4 * round(rise / 4)


def _shade(x, y):
    # Broad swathes of warm sunlight, with cooler shadows on reverse slopes.
    slope = _height(x+1, y) - _height(x-1, y)
    light = 8 + 4*sin(.44*x + .29*y) + 3*cos(.65*y - .22*x) - slope/24
    return 3 + min(16, max(0, round(light)))


def _materials(world):
    # Add local texture descriptors instead of editing the VRJ or changing
    # other rooms. Texture 18 has a tan border from V=61 (far: 30).
    textures = bytearray(bytes(-(world.kinds - world.textures) % 24))
    kinds = bytearray()
    first = (world.rows - world.kinds) // 8
    for source in (18, 555, 97):
        for turn in range(8):
            tex = (world.kinds - world.textures + len(textures)) // 24
            kinds.extend(pack('<II', FLAGS, tex))
            for far in (0, 1):
                page, *uv = unpack_from('<I8B', world.data, world.textures + source*24 + far*12)
                u, v = max(uv[::2]), max(uv[1::2])
                if source == 18:
                    v = 28 if far else 57
                # Same winding as the original grass, with eight UV orientations.
                textures.extend(pack('<I', page))
                for i in (1, 3, 0, 2):
                    a, b = CORNERS[i ^ (turn & 3)]
                    if turn & 4:
                        a, b = b, a
                    textures.extend((a*u, b*v))
    return first, textures, kinds


def _tile(x, y, heights, first):
    # Stable scatter, independent of iteration order. Group bushes away
    # from the battle lines, in small clumps with gaps between them.
    seed = ((x*73856093 ^ y*19349663) * 2654435761) & 0xffffffff
    bush = (x, y) in FRINGE or (x >= -25 and (y >= -34 or y < -46 or x >= -2)
                               and seed % 11 < 2 and sin(.72*x + .27*y) + cos(.83*y) > .72)
    patch = sin(.53*x + .39*y) + cos(.58*y - .21*x)
    material = 2 if bush else int(patch > 1.38)
    kind = first + 8*material + (seed >> 29)
    top = ((max(heights) + 255) // 256) * 256
    points = []
    ids = []
    for i, ((a, b), h) in enumerate(zip(CORNERS, heights)):
        depth = top - h
        if depth in (0, 256):
            ids.append(i + (5 if not depth else 1))
        else:
            ids.append(9+i)
            points.append((9+i) << 27 | (depth//4) << 20 | b << 18 | a << 10 | i)

    a, b, c, d = ids
    if heights[0] + heights[3] == heights[1] + heights[2]:
        faces = [b << 27 | d << 22 | a << 17 | c << 12 | kind]
    else:
        # Split warped quads along the same diagonal for collision and
        # rendering. Reversing both UV axes keeps the grass continuous.
        faces = [b << 27 | d << 22 | a << 17 | a << 12 | kind,
                 c << 27 | a << 22 | d << 17 | d << 12 | (first + ((kind-first) ^ 3))]
    head = 0x80000000 | (len(faces) + int(bush) - 1) << 6 | len(points)
    if bush:
        # Camera-facing foliage from GARDEN block 0x05333800 (texture 594).
        # The picture uses unit Z, unlike polygon points. Sink its base.
        size = 12 + seed % 18
        faces.extend((0x04000421 | size << 20 | (size*7) << 12,
                      ((top - sum(heights)//4 + 24) & ~1) << 18 | 128 << 10 | 128 << 2))
    words = [head, *points, *faces]
    return top, pack(f'<{len(words)}I', *words)


def _check(data, expected, first):
    world = World(data)
    seen = set()
    for x, y, z, start, count in world.columns():
        xy = x, y
        if xy in seen:
            raise ValueError(f'duplicate column {xy}')
        seen.add(xy)
        if xy in expected:
            low, slot, n, top, corners, shades = expected[xy]
            cell = world.base + 8*((y//256+128-world.first)*256 + x//256+128)
            lights = world.base + 4*((world.word(cell) & 0x3ffff) - 128)
            if ((z, start, count, lights) != (low, slot, n, shades)
                    or shades + 4*(n+1) > world.textures
                    or max(data[shades:shades+4*(n+1)]) > 19):
                raise ValueError(f'wrong grass stack at {xy}')
        for i in range(count):
            height = z + 256*i
            block = world.word(start + 4*i)
            faces = list(world.faces(x, y, height, block))
            if xy not in expected:
                continue
            if height != top - 256:
                if block:
                    raise ValueError(f'obstruction at {xy}')
                continue
            if ({p for *_, pts in faces for p in pts} != corners or
                    sorted(len(f[3]) for f in faces) not in ([4], [3, 3]) or
                    any(flags != FLAGS or not first <= kind < first+24
                        for kind, flags, _, _ in faces)):
                raise ValueError(f'invalid grass floor at {xy}')
    if not expected.keys() <= seen:
        raise ValueError('field extends outside the map')


def lay(original):
    """Return fresh SLES-02034 GARDEN.LVL bytes, before Level appends any tables."""
    world = World(original)
    header = world.base - 28
    if (header != 343276 or len(original) != header + 329336
            or world.textures != world.base + 257828 or original[header+4:header+6] != b'\x3e\x03'):
        raise ValueError('expected unextended GARDEN.LVL')
    columns = {(x, y): (z, n) for x, y, z, _, n in world.columns()}
    data = bytearray(original)
    first, textures, kinds = _materials(world)
    for i in range(17):
        at = world.lights + (3+i)*4
        if world.word(at):
            raise ValueError('occupied lighting slot')
        pack_into('<4B', data, at, 120+5*i, 148+4*i, 122-i, 0x2c)

    pool = bytearray()
    geometry = {}
    expected = {}
    for x, y in _cells():
        xy = x*256, y*256
        z, n = columns[xy]
        vertices = [(x+a, y+b) for a, b in CORNERS]
        heights = [_height(*v) for v in vertices]
        if any(abs(heights[a]-heights[b]) > 80 for a,b in ((0,1), (0,2), (1,3), (2,3))):
            raise ValueError(f'steep grass slope at {xy}')
        if -22 <= x < -3 and -46 <= y < -34 and heights != [FLOOR]*4:
            raise ValueError(f'fight area is not level at {xy}')
        top, tile = _tile(x, y, heights, first)
        if tile not in geometry:
            geometry[tile] = (world.textures + len(pool) - world.base) // 4
            pool.extend(tile)
        # hand1.c:block_at can write temporary objects. Retain the full
        # original vertical range and give each column private slots.
        low = min(z, top-256)
        high = max(z + 256*n, top)
        count = (high-low)//256
        start = world.textures + len(pool)
        offset = (start-world.base)//4
        cell = world.base + 8*((y+128-world.first)*256 + x+128)
        if offset >= 1 << 17 or world.word(cell+4) & 0xfe0000:
            raise ValueError(f'oversized offset or moving object mark at {xy}')
        pool.extend(bytes(4*count))
        pack_into('<I', pool, start-world.textures + 4*((top-low)//256-1), geometry[tile] << 11)
        shades = world.textures + len(pool)
        pool.extend(bytes(_shade(*v) for v in vertices) * (count+1))
        colors = (shades-world.base)//4 + 128
        colors |= (low//256 + 128) << 18 | (high//256 + 128) << 25
        pack_into('<II', data, cell, colors, offset)
        corners = {(a*256, b*256, h) for (a, b), h in zip(vertices, heights)}
        expected[xy] = low, start, count, top, corners, shades

    # Insert from the end backwards so all source offsets remain valid.
    data[world.rows:world.rows] = kinds
    data[world.kinds:world.kinds] = textures
    data[world.textures:world.textures] = pool
    for p in range(header+8, world.base, 4):
        shift = len(pool) + (len(textures) if p >= header+12 else 0)
        if p >= header+16:
            shift += len(kinds)
        pack_into('<I', data, p, world.word(p) + shift)
    _check(data, expected, first)
    return bytes(data)
