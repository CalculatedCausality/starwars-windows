"""Read room geometry: map.py FILE.LVL X Y [X Y ...] or map.py FILE.LVL --check."""
import struct, sys


class World:
    def __init__(self, data):
        self.data = data
        world = self.word(0x14)
        self.first = data[world + 4]
        self.base = world + 0x1c
        self.textures, self.kinds, self.rows, self.lights = (
            self.base + self.word(world + i) for i in range(8, 24, 4))
        if not self.base < self.textures < self.kinds < self.rows < self.lights <= len(data):
            raise ValueError('invalid world tables')

    def word(self, p):
        return struct.unpack_from('<I', self.data, p)[0]

    def columns(self):
        # Row pointers are relative to the end of each 16-bit entry.
        for y in range(256):
            p = self.rows + y * 2
            delta = struct.unpack_from('<H', self.data, p)[0]
            if not delta:
                continue
            p += 2 + delta
            while p < self.lights and self.data[p]:
                left, right = self.data[p:p+2]
                if not left < right or y < self.first:
                    raise ValueError(f'bad range at {p:#x}')
                for x in range(left, right):
                    cell = self.base + 8 * ((y - self.first) * 256 + x)
                    a, b = struct.unpack_from('<II', self.data, cell)
                    low, high = a >> 18 & 127, a >> 25
                    start = self.base + 4 * (b & 0x1ffff)
                    if low > high or max(cell + 8, start + 4 * (high - low)) > self.textures:
                        raise ValueError(f'bad column at {cell:#x}')
                    yield (x-128)*256, (y-128)*256, (low-128)*256, start, high-low
                p += 2
            if p >= self.lights:
                raise ValueError(f'unterminated row {y}')

    def blocks(self):
        for x, y, z, start, count in self.columns():
            for i in range(count):
                p = start + i * 4
                yield x, y, z + i * 256, p, self.word(p)

    def faces(self, x, y, z, block):
        """Yield kind, collision flags, texture and world points in file order."""
        if not block:
            return
        p = self.base + (block >> 9 & 0xffffc)

        def take():
            nonlocal p
            if p + 4 > self.textures:
                raise ValueError(f'geometry overrun at {p:#x}')
            p += 4
            return self.word(p - 4)

        def point(u, v, h):
            if block & 0x40000000:
                u = (256 - u) & 511
            if block & 0x80000000:
                v = (256 - v) & 511
            if block & 0x20000000:
                u, v = v, u
            return x + u, y + v, z + h

        points = {i+1: point((i&1)*256, (i&2)*128, (i&4)*64) for i in range(8)}
        while True:
            head = take()
            for _ in range(head & 31):
                w = take()
                points[w >> 27] = point((w >> 3 & 255)*2, (w >> 11 & 255)*2,
                                        256 - (w >> 20 & 127)*4)
            for _ in range((head >> 6 & 63) + 1):
                w = take()
                kind = (w & 0xfff) or take()
                k = self.kinds + kind * 8
                if k + 8 > self.rows:
                    raise ValueError(f'bad kind {kind} at {p:#x}')
                flags, texture = self.word(k), self.word(k+4) & 0xfff
                if self.textures + (texture + 1)*24 > self.kinds:
                    raise ValueError(f'bad texture {texture} for kind {kind}')
                if w >> 27 == 0:
                    take()  # camera-facing picture, no collision polygon
                    continue
                ids = [w >> s & 31 for s in (27, 22, 17, 12)]
                if ids[2] == ids[3]:
                    ids.pop()
                yield kind, flags, texture, [points[i] for i in ids]
            if not head & 32:
                break


def swap_block(data, x, y, z, old, new):
    """Replace one unshared slot with an existing block from this LVL."""
    world = World(data)
    target = (x//256*256, y//256*256, z//256*256)
    slots = list(world.blocks())
    matches = [p for a,b,c,p,w in slots if (a,b,c) == target and w == old]
    if len(matches) != 1:
        raise ValueError('expected one matching block at target')
    p = matches[0]
    if sum(q == p for _,_,_,q,_ in slots) != 1:
        raise ValueError('shared block slot')
    if new and not any(w == new for *_,w in slots):
        raise ValueError('unknown donor block')
    list(world.faces(*target, new))
    return bytes(data[:p]) + struct.pack('<I', new) + bytes(data[p+4:])


if __name__ == '__main__':
    if len(sys.argv) < 3 or (sys.argv[2:] != ['--check'] and len(sys.argv) % 2):
        sys.exit(__doc__)
    with open(sys.argv[1], 'rb') as f:
        world = World(f.read())
    if sys.argv[2:] == ['--check']:
        blocks = faces = 0
        for x,y,z,p,w in world.blocks():
            blocks += bool(w)
            faces += sum(1 for _ in world.faces(x,y,z,w))
        print(sum(1 for _ in world.columns()), 'columns,', blocks, 'nonzero blocks,', faces, 'polygons')
    else:
        for i in range(2, len(sys.argv), 2):
            a, b = map(int, sys.argv[i:i+2])
            print(f'X={a} Y={b}')
            for x,y,z,p,w in world.blocks():
                if x <= a < x+256 and y <= b < y+256:
                    print(f'  Z={z} LVL+{p:#x} {w:#010x}')
                    for kind,flags,tex,pts in world.faces(x,y,z,w):
                        print(f'    kind={kind} flags={flags:#x} texture={tex}', pts)
