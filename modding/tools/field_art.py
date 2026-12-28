"""BATTLE terrain atlas. Native VRJ uses RGB555 palettes and two texels per byte."""
from itertools import product
from math import cos, hypot, sin
from random import Random
from struct import pack, pack_into, unpack_from


# Four corner colours, with a single shared texture for rotations/reflections.
# Use the inverse transform for the UVs. The two triangles must sample exactly
# the same diagonal, even when their heights differ.
def _transform(i, turn):
    i ^= turn & 3
    return ((i & 1) << 1 | i >> 1) if turn & 4 else i


TRANSFORMS = [tuple(_transform(i, t) for i in range(4)) for t in range(8)]
TILES = {}
GRASS_IDS = {}
for corners in product(range(4), repeat=4):
    if corners in GRASS_IDS:
        continue
    TILES[corners] = len(TILES)+1
    for transform in TRANSFORMS:
        key = tuple(corners[i] for i in transform)
        GRASS_IDS.setdefault(key, []).append((TILES[corners], transform))

DETAILS = ('stone', 'lichen', 'slate', 'cap', 'earth', 'bark', 'trunk',
           'canopy', 'leaf', 'bush', 'tuft', 'bloom')
STRIDE = 320


def _origin(tile):
    # First 64 pixels of every scanline are reserved for RGB555 palettes.
    assert 1 <= tile <= 76
    return (1+(tile-1) % 19)*64, (tile-1)//19*64


def _page(tile):
    x, y = _origin(tile)
    return (5+x//256) | tile << 6 | (x % 256) << 15 | y << 23


def descriptors(grass, shrub, wall):
    textures, kinds = bytearray(24), bytearray(8)
    ids = {}

    def material(tile, order, flags):
        tex = len(textures)//24
        uv = bytes(c for i in order for c in ((i & 1)*63, (i >> 1)*63))
        textures.extend((pack('<I', _page(tile))+uv)*2)
        kinds.extend(pack('<II', flags, tex))
        return tex

    for corners, variants in GRASS_IDS.items():
        ids[corners] = [tuple(material(tile, [turn[i] for i in order], grass)
                              for order in ((0, 1, 3, 3), (3, 2, 0, 0)))
                        for tile, turn in variants]
    for tile, name in enumerate(DETAILS, len(TILES)+1):
        flags = shrub if name in ('canopy', 'leaf', 'bush', 'tuft', 'bloom') else wall
        if name == 'cap':
            flags = 0x10000000  # walkable top of the cover
        ids[name] = material(tile, (0, 1, 2, 3), flags)
    ids['wall'] = len(kinds)//8
    kinds.extend(pack('<II', wall, 0))
    return textures, kinds, ids


def _ramp(low, high, n=16):
    return [tuple(round(a+(b-a)*j/(n-1)) for a, b in zip(low, high)) for j in range(n)]


def _ground(tile, corners, turf, rng):
    # Interpolate in a common colour ramp, perturbing the boundary between
    # tones inside the tile only. Reserve the last four colours for worn soil.
    a, b, c, d = [(2, 6, 9, 14)[i] for i in corners]
    for y in range(64):
        v = y/63
        for x in range(64):
            u = x/63
            bend = u*(1-u)*v*(1-v)
            s = u + bend*(sin(.23*y+.1*x)+.45*cos(.52*y))
            t = v + bend*(cos(.21*x-.11*y)+.45*sin(.48*x))
            tone = (a+(b-a)*s)*(1-t) + (c+(d-c)*s)*t
            detail = turf[(x+tile*17)%64, (y+tile*9)%56]
            yield tone + .52*(detail-9.5) + rng.uniform(-.95, .95)


def _stems(rng, flowers):
    blades = [0]*4096
    for _ in range(145):
        x = rng.uniform(12, 52)
        lean = rng.uniform(-11, 11) + (x-32)*.45
        h = rng.randint(11, 58) - int(abs(x-32)*.35)
        tone = rng.randint(4, 13)
        for k in range(h):
            u = round(x+lean*(k/h)**2)
            if 0 < u < 63:
                p = (63-k)*64+u
                blades[p] = tone-3+int(3*k/h)
                if k < h*.56:
                    blades[p+1] = tone-3
        if flowers and h > 32 and rng.random() < .33 and 2 < u < 61:
            for offset in (0, 1, -1, -64, 64, 65):
                blades[p+offset] = 14+(offset == 0)
    return blades


def vrj(original_vrj):
    """Sample the disc's GARDEN.VRJ grass 18 and leaf spray 594, not its scenery."""
    stride, magic = unpack_from('<H2s', original_vrj)
    if stride != 659 or magic != b'JM' or len(original_vrj) != 4+512*stride:
        raise ValueError('expected GARDEN.VRJ')
    rng = Random(1647)
    pixels = bytearray(STRIDE*512)

    def sample(x, y):
        pos = 4 + 2*stride*y + x//2
        return original_vrj[pos] >> (4*(x % 2)) & 15

    def put(i, palette, values):
        x, y = _origin(i)
        for j, (r, g, b) in enumerate(palette):
            pack_into('<H', pixels, 2*(i*STRIDE+j), (r>>3) | (g>>3)<<5 | (b>>3)<<10)
        for k, value in enumerate(values):
            p = 2*STRIDE*(y+k//64) + (x+k%64)//2
            pixels[p] |= max(0, min(15, round(value))) << (4*(k % 2))

    grass = unpack_from('<16H', original_vrj, 4+2*87*stride)
    turf = {(x, y): grass[sample(256+x, 192+y)] >> 5 & 31
            for x in range(64) for y in range(56)}
    meadow = (_ramp((29, 55, 29), (86, 119, 48), 8)
              + _ramp((98, 128, 51), (142, 149, 72), 4)
              + _ramp((142, 127, 77), (195, 162, 105), 4))
    for corners, i in TILES.items():
        put(i, meadow, _ground(i, corners, turf, rng))

    stone = {
        'stone': ((53, 48, 42), (177, 160, 129)),
        'lichen': ((39, 46, 35), (154, 151, 107)),
        'slate': ((38, 37, 35), (131, 120, 98)),
        'cap': ((87, 80, 60), (211, 193, 150)),
        'earth': ((56, 41, 26), (169, 125, 74)),
        'bark': ((41, 31, 18), (141, 108, 63)),
        'trunk': ((27, 22, 16), (101, 77, 51)),
    }
    for i, name in enumerate(DETAILS, len(TILES)+1):
        if name in stone:
            bark = name in ('bark', 'trunk')
            values = []
            for y in range(64):
                for x in range(64):
                    line = x+2*sin(.14*y+x*.09) if bark else y+3*sin(.14*x+.06*y)+x*.18
                    grain = sin(line*(1.5 if bark else .47)) + sin(line*.25)
                    split = (line + 2*sin(.32*line+x*.22)) % 24 < 1.5
                    light = 0 if name == 'cap' else 2.8-5.6*y/63
                    values.append(7 + light + 1.4*grain - 3*split + rng.gauss(0, 1.8))
            put(i, _ramp(*stone[name]), values)
        elif name in ('tuft', 'bloom'):
            put(i, [(0, 0, 0)]+_ramp((46, 76, 25), (172, 177, 72), 13)
                + [(255, 225, 131), (236, 143, 49)], _stems(rng, name == 'bloom'))
        else:
            # Fit irregular lobes to the canopy. The disc leaf spray supplies
            # the fine edge and vein detail; upper leaves catch more light.
            bright = name == 'leaf'
            ramp = _ramp((22, 45, 23), (171, 189, 68) if bright else (114, 150, 60), 15)
            values = []
            for y in range(64):
                for x in range(64):
                    r = hypot(x-31.5, y-31.5)
                    edge = 28+2*sin(.34*x+.1*y)+2*cos(.48*y)+rng.uniform(-3, 3)-r
                    leaf = sample(192+x, 192+y)
                    if name == 'bush':
                        edge = 1 if leaf else -1
                    if edge < 0 or (not leaf and edge < 5):
                        values.append(0)
                    else:
                        shade = 10-y*.13+2*sin(.3*x+.2*y)+rng.uniform(-2, 2)
                        values.append(max(1, shade + (leaf % 5)*.7))
            put(i, [(0, 0, 0)]+ramp, values)
    return pack('<H2s', STRIDE, magic)+pixels
