"""Theed Gardens: use Level(field.lay(original)) before adding actors or scripts."""
from struct import pack_into

from map import World


FLOOR = -24576
GRASS = 0x01D5A000  # kind 16, texture 18: GARDEN.VRJ near/far mean RGB 62/78/42, 61/77/42


def _cells():
    # East of the moving bridge and west of the lever. Leave the stairs
    # and the original landing at their head, opening its east wall.
    for left, right, bottom, top in ((-6144, 1024, -11776, -8704),
                                     (-7936, -6144, -11520, -10496)):
        for y in range(bottom, top, 256):
            for x in range(left, right, 256):
                yield x, y


def _check(data, expected):
    world = World(data)
    seen = set()
    for x, y, z, start, count in world.columns():
        xy = x, y
        if xy in seen:
            raise ValueError(f'duplicate column {xy}')
        seen.add(xy)
        if xy in expected and (z, start, count) != expected[xy]:
            raise ValueError(f'wrong grass stack at {xy}')
        for i in range(count):
            height = z + 256 * i
            block = world.word(start + 4 * i)
            faces = list(world.faces(x, y, height, block))
            if xy not in expected:
                continue
            if height != FLOOR - 256:
                if block:
                    raise ValueError(f'obstruction at {xy}')
                continue
            corners = {(x + dx, y + dy, FLOOR) for dx in (0, 256) for dy in (0, 256)}
            if (block != GRASS or len(faces) != 1 or faces[0][:3] != (16, 0x28004000, 18)
                    or set(faces[0][3]) != corners):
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
    stacks = bytearray()
    expected = {}
    for x, y in _cells():
        z, n = columns[x, y]
        # hand1.c:block_at can temporarily write into a stack. Give each
        # column private slots and retain its full original vertical range.
        low = min(z, FLOOR - 256)
        high = max(z + 256 * n, FLOOR)
        start = world.textures + len(stacks)
        offset = (start - world.base) // 4
        cell = world.base + 8 * ((y // 256 + 128 - world.first) * 256 + x // 256 + 128)
        if offset >= 1 << 17 or world.word(cell + 4) & 0xfe0000:
            raise ValueError(f'oversized offset or moving object mark at {(x, y)}')
        # Constant light 1 and no face groups, as at (13824,1536).
        colors = 1 | (low // 256 + 128) << 18 | (high // 256 + 128) << 25
        pack_into('<II', data, cell, colors, offset)
        expected[x, y] = low, start, (high - low) // 256
        stacks.extend(bytes((high - low) // 64))
        pack_into('<I', stacks, start - world.textures + (FLOOR - 256 - low) // 64, GRASS)

    # The MAP is the last section. Only the five relative table pointers
    # move; all original block, face and mover addresses stay put.
    data[world.textures:world.textures] = stacks
    for p in range(header + 8, world.base, 4):
        pack_into('<I', data, p, world.word(p) + len(stacks))
    _check(data, expected)
    return bytes(data)
