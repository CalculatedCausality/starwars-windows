"""Theed Gardens: use Level(field.lay(original)) before adding actors or scripts."""
from math import cos, sin
from struct import pack, pack_into, unpack_from

from map import World


FLOOR = -24576
FLAGS = 0x28000000  # walkable grass, camera slot 0: keep the MTT in the follow view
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
    # Continue the edge profile into the missing rows, then lift the
    # distant grass without amplifying the slopes along the seam.
    if x < -25:
        # Carry the stair landing level to its west edge before rising.
        return _height(-25, y) + 52 * max(0, -31-x)
    if y < -52 or x > 33 or y > -20:
        u, v = min(x, 33), min(-20, max(-52, y))
        return _height(u, v) + 52 * (x-u + abs(y-v))
    # Keep the arrival, approach and both battle lines level. Let the
    # northern ridge dip and rise behind them, with a second crest east.
    north = max(0, y + 34)
    east = max(0, x + 3)
    south = max(0, -46 - y)
    # Hold the eastern crest steady beyond the playable southern bank.
    crest_y = max(y, -46) if x > 2 else y
    rise = (north * (24 + 9 * sin(.29*x + .19*y)) +
            east * (8 + 5 * cos(.23*crest_y + .18*x)) +
            south * (46 + 12 * sin(.41*x)))
    return FLOOR + 4 * round(rise / 4)


def _materials(world):
    # Add local texture descriptors instead of editing the VRJ or changing
    # other rooms. Texture 18 has a tan border from V=61 (far: 30).
    textures = bytearray(bytes(-(world.kinds - world.textures) % 24))
    kinds = bytearray()
    first = (world.rows - world.kinds) // 8
    for turn in range(8):
        tex = (world.kinds - world.textures + len(textures)) // 24
        kinds.extend(pack('<II', FLAGS, tex))
        for far in (0, 1):
            page = world.word(world.textures + 18*24 + far*12)
            u, v = (31, 28) if far else (63, 57)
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
    kind = first + (seed >> 29)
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
    for kind in range(first, first+8):
        tex = world.word(world.kinds + kind*8 + 4) & 0xfff
        for far in (0, 1):
            page, *uv = unpack_from('<I8B', data, world.textures + tex*24 + far*12)
            if (page != world.word(world.textures + 18*24 + far*12)
                    or max(uv[::2]) > (63 >> far) or max(uv[1::2]) > (57 >> far)):
                raise ValueError(f'non-grass UVs for kind {kind}')
    seen = set()
    peak = FLOOR
    for x, y, z, start, count in world.columns():
        xy = x, y
        if xy in seen:
            raise ValueError(f'duplicate column {xy}')
        seen.add(xy)
        if xy in expected:
            low, slot, n, top, corners = expected[xy]
            cell = world.base + 8*((y//256+128-world.first)*256 + x//256+128)
            if (z, start, count, world.word(cell) & 0x3ffff) != (low, slot, n, 1):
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
                    any(flags != FLAGS or not first <= kind < first+8
                        for kind, flags, _, _ in faces)):
                raise ValueError(f'invalid grass floor at {xy}')
            peak = max(peak, max(h for *_, pts in faces for _, _, h in pts))
    if peak < FLOOR + 512:
        raise ValueError('missing grass ridges')
    if not expected.keys() <= seen:
        raise ValueError('field extends outside the map')


def lay(original):
    """Return fresh SLES-02034 GARDEN.LVL bytes, before Level appends any tables."""
    world = World(original)
    header = world.base - 28
    if (header != 343276 or len(original) != header + 329336
            or world.textures != world.base + 257828 or original[header+4:header+6] != b'\x3e\x03'):
        raise ValueError('expected unextended GARDEN.LVL')
    columns = {(x//256, y//256): (z, s, n) for x, y, z, s, n in world.columns()}
    # Extend past all four edges of viewer.c's field camera region, including
    # both sides of the western stairs. Only the original open ground can
    # participate in world.h collision; the new outer ring is scenery.
    ground = {(x, y) for y in range(-66, -14) for x in range(-25, 46)} - columns.keys()
    extra = {(x, y) for y in range(-78, -7) for x in range(-44, 58)} - set(_cells())
    data = bytearray(original)
    first, textures, kinds = _materials(world)

    # Unused cells contain live data, including the mover keys and exchange
    # lists. Preserve their offsets. Native extra columns precede textures.
    pool = bytearray()
    fringe = bytearray()
    geometry = {}
    expected = {}
    for x, y in (*_cells(), *sorted(extra)):
        xy = x*256, y*256
        vertices = [(x+a, y+b) for a, b in CORNERS]
        heights = [_height(*v) for v in vertices]
        if any(abs(heights[a]-heights[b]) > 80 for a,b in ((0,1), (0,2), (1,3), (2,3))):
            raise ValueError(f'steep grass slope at {xy}')
        if -22 <= x < -3 and -46 <= y < -34 and heights != [FLOOR]*4:
            raise ValueError(f'fight area is not level at {xy}')
        top, tile = _tile(x, y, heights, first)
        z, _, n = columns.get((x, y), (top-256, 0, 1))
        if tile not in geometry:
            geometry[tile] = (world.textures + len(pool) - world.base) // 4
            pool.extend(tile)
        if (x, y) in extra:
            block = geometry[tile] << 11
            fringe.extend(pack('<hhhHI', *xy, top-256, int((x, y) not in ground), block))
            continue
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
        # hand1.c:804-810: values below 128 are direct light indices.
        # Use the original grass strip's light 1 throughout.
        colors = 1 | (low//256 + 128) << 18 | (high//256 + 128) << 25
        pack_into('<II', data, cell, colors, offset)
        corners = {(a*256, b*256, h) for (a, b), h in zip(vertices, heights)}
        expected[xy] = low, start, count, top, corners

    pool.extend(fringe)
    pool.extend(pack('<I4s', len(extra), b'GRAS'))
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
