"""Small hand-painted armour and machinery tiles for the native units."""
from math import sin
from random import Random

from PIL import Image, ImageDraw

TILE = 32
SIZE = 256
WHITE = '#e3dfcd'
EDGE = '#a7abab'
RUBBER = '#282e34'
GAP = '#12191e'
ALLOY = '#838883'
METAL = '#535b5d'
HULL = '#a6a69b'
LIGHT = '#c3c1b5'
RUST = '#9b4c2c'


class Paint:
    def __init__(self, accent):
        self.im = Image.new('RGB', (SIZE, SIZE))
        self.tiles = {}
        self.accent = accent
        self.common()

    def tile(self, name, colour, seam=None):
        i = len(self.tiles)
        assert i < 64 and name not in self.tiles
        x, y = i % 8 * TILE, i // 8 * TILE
        self.tiles[name] = x, y
        tile = Image.new('RGB', (TILE, TILE), colour)
        self.im.paste(tile, (x, y))
        d = ImageDraw.Draw(self.im)
        def box(a, b, c, e, ink):
            d.rectangle((x+a, y+b, x+c, y+e), fill=ink)
        def poly(ink, *pts):
            d.polygon([(x+a, y+b) for a, b in pts], fill=ink)
        def disc(r, ink):
            d.ellipse((x+16-r, y+16-r, x+15+r, y+15+r), fill=ink)
        if seam:
            box(0, 0, 31, 0, seam)
            box(0, 0, 0, 31, seam)
            box(0, 31, 31, 31, seam)
            box(31, 0, 31, 31, seam)
        return box, poly, disc

    def finish(self):
        # Keep the dusty corners and broad brush marks visible after bilinear filtering.
        rnd = Random(1204)
        for ox, oy in self.tiles.values():
            for y in range(TILE):
                for x in range(TILE):
                    pos = ox+x, oy+y
                    n = 1+.025*sin(x*.63+y*.23)+.017*sin(x*1.1)+.033*rnd.gauss(0, 1)
                    n *= 1.02-.08*(y/31)**2
                    edge = min(x, y, 31-x, 31-y)
                    if edge == 0:
                        n *= .75
                    if edge == 1:
                        n *= 1.08
                    fleck = rnd.choice((-38, 26)) if rnd.random() < (.033 if edge < 3 else .008) else 0
                    self.im.putpixel(pos, tuple(max(0, min(255, round(v*n)+fleck)) for v in self.im.getpixel(pos)))
        # The disc's models wear small 16-colour paint with its shading brushed
        # in: halve each tile, limit its colours and keep the texels blocky.
        for ox, oy in self.tiles.values():
            tile = self.im.crop((ox, oy, ox+TILE, oy+TILE)).resize((TILE//2, TILE//2), Image.BOX)
            for y in range(TILE//2):
                for x in range(TILE//2):
                    n = 1.09-.24*y/15 + .07*rnd.gauss(0, 1)
                    tile.putpixel((x, y), tuple(max(0, min(255, round(v*n))) & 0xf8 for v in tile.getpixel((x, y))))
            tile = tile.quantize(16, dither=Image.NONE).convert('RGB')
            self.im.paste(tile.resize((TILE, TILE), Image.NEAREST), (ox, oy))
        return self.im

    def uv(self, name, uv):
        x, y = self.tiles[name]
        u, v = uv
        return (x+.5+u*31)/SIZE, (y+.5+v*31)/SIZE

    def common(self):
        for name, colour in [('bone', WHITE), ('rim', EDGE), ('boot', RUBBER), ('black', GAP),
                             ('iron', METAL), ('armour', HULL), ('chalk', LIGHT), ('signal', self.accent)]:
            self.tile(name, colour)
        box, _, _ = self.tile('rib', RUBBER)
        for j in range(1, 31, 4):
            box(0, j, 31, j, METAL)
            box(0, j+2, 31, j+2, GAP)
        box, _, _ = self.tile('tool', METAL, RUBBER)
        box(4, 4, 28, 19, ALLOY)
        box(4, 19, 28, 20, GAP)
        box(12, 17, 19, 24, RUBBER)
        box(12, 18, 19, 20, LIGHT)
        box, _, _ = self.tile('receiver', RUBBER, GAP)
        box(2, 4, 30, 7, METAL)
        box(5, 9, 17, 15, GAP)
        box(7, 10, 16, 11, ALLOY)
        box(7, 23, 25, 25, METAL)
        for i in range(20, 30, 3):
            box(i, 9, i+1, 19, GAP)
        box(3, 17, 5, 19, '#ef8140')
        _, _, disc = self.tile('bore', METAL)
        disc(14, ALLOY)
        disc(12, RUBBER)
        disc(8, GAP)
        disc(4, '#080809')
        box, _, _ = self.tile('vent', ALLOY, RUBBER)
        box(3, 3, 28, 28, METAL)
        for i in range(5, 28, 4):
            box(4, i, 27, i+1, GAP)
            box(5, i+2, 26, i+2, HULL)

    def infantry(self):
        accent = self.accent
        box, poly, _ = self.tile('visor', WHITE)
        poly(RUBBER, (0, 4), (31, 4), (31, 18), (23, 22), (8, 22), (0, 18))
        poly('#07171f', (0, 7), (31, 7), (31, 16), (22, 19), (9, 19), (0, 16))
        poly('#335365', (1, 8), (30, 8), (25, 11), (6, 11))
        box(2, 8, 9, 8, '#97c7d5')
        for x in (0, 24):
            box(x, 25, x+7, 27, EDGE)
        box(12, 0, 19, 3, accent)
        box, poly, _ = self.tile('breather', WHITE)
        poly(EDGE, (0, 3), (6, 6), (12, 25), (19, 25), (26, 6), (31, 3), (31, 31), (0, 31))
        poly(RUBBER, (8, 15), (12, 11), (19, 11), (23, 15), (23, 28), (8, 28))
        for x in range(11, 22, 3):
            box(x, 15, x, 25, ALLOY)
        for x in (1, 26):
            box(x, 20, x+4, 26, GAP)
            box(x+1, 21, x+3, 22, METAL)
        box, _, disc = self.tile('ear', WHITE)
        box(0, 5, 31, 12, accent)
        disc(10, METAL)
        disc(8, EDGE)
        disc(6, WHITE)
        box(13, 14, 18, 15, METAL)
        box(13, 17, 18, 18, METAL)
        box, _, _ = self.tile('crest', WHITE)
        box(11, 0, 20, 31, accent)
        box(13, 0, 13, 31, LIGHT)
        box, poly, _ = self.tile('chest', WHITE)
        poly(EDGE, (0, 0), (31, 0), (24, 6), (8, 6))
        poly(RUBBER, (5, 0), (26, 0), (22, 3), (10, 3))
        poly(EDGE, (0, 24), (10, 28), (21, 28), (31, 24), (31, 31), (0, 31))
        box(4, 10, 11, 14, accent)
        box(5, 11, 6, 12, WHITE)
        box(8, 11, 9, 12, WHITE)
        box(22, 18, 28, 19, METAL)
        box(15, 26, 16, 29, METAL)
        box, _, _ = self.tile('back', EDGE, ALLOY)
        box(4, 3, 27, 26, WHITE)
        box(7, 6, 24, 16, METAL)
        for x in (9, 13, 17, 21):
            box(x, 7, x+1, 14, RUBBER)
        box(9, 20, 22, 21, accent)
        box, _, _ = self.tile('abdomen', WHITE)
        for y in (7, 15, 23):
            box(0, y, 31, y+1, EDGE)
        box(10, 4, 21, 26, ALLOY)
        box(12, 5, 19, 24, EDGE)
        for y in (7, 13, 19):
            box(14, y, 17, y+2, RUBBER)
        box, _, _ = self.tile('belt', RUBBER)
        for x in range(0, 32, 5):
            box(x, 3, min(x+3, 31), 16, LIGHT)
            box(x, 4, min(x+3, 31), 9, WHITE)
        box(11, 4, 20, 15, METAL)
        box(12, 6, 19, 13, EDGE)
        box(15, 7, 16, 11, RUBBER)
        box, poly, _ = self.tile('arm', WHITE)
        box(0, 0, 31, 11, accent)
        poly(accent, (6, 11), (25, 11), (15, 21))
        box(0, 28, 31, 31, EDGE)
        box, _, _ = self.tile('shin', WHITE)
        box(2, 2, 29, 9, LIGHT)
        box(3, 3, 28, 7, accent)
        box(14, 11, 16, 27, LIGHT)
        box(0, 28, 31, 31, ALLOY)
        box, _, _ = self.tile('gauntlet', WHITE)
        box(10, 5, 21, 23, EDGE)
        box(12, 7, 19, 18, METAL)
        box(14, 8, 15, 10, '#82dce7')
        box(17, 8, 18, 10, '#ff833c')
        box(0, 26, 31, 29, accent)
        box, _, _ = self.tile('skirt', RUBBER)
        box(1, 2, 3, 30, accent)
        box(2, 27, 31, 29, accent)
        return self

    def machinery(self):
        for name, colour in [('plate', '#777a74'), ('light', '#8f928a'), ('dark', '#585c59')]:
            box, _, _ = self.tile(name, colour, '#3f4444')
            box(2, 1, 29, 2, '#a9aba2')
            box(2, 28, 29, 30, '#4c504e')
            box(14, 3, 15, 27, '#4c504e')
            box(3, 15, 28, 16, '#4c504e')
            for x in (3, 27):
                for y in (3, 26):
                    box(x, y, x+1, y+1, METAL)
                    box(x, y+2, x+1, y+2, LIGHT)
            box(18, 26, 23, 26, METAL)
        box, _, _ = self.tile('door', HULL, METAL)
        box(3, 3, 28, 28, METAL)
        box(4, 4, 27, 27, LIGHT)
        box(5, 6, 26, 27, HULL)
        box(7, 9, 13, 12, METAL)
        box(8, 9, 12, 10, GAP)
        for j in (8, 22):
            box(25, j, 30, j+2, ALLOY)
            box(25, j, 30, j, LIGHT)
        box(7, 22, 14, 23, self.accent)
        box(16, 22, 17, 23, self.accent)
        box, _, _ = self.tile('deck', ALLOY, METAL)
        for j in (4, 16):
            box(j, 3, j+10, 28, METAL)
            box(j+1, 4, j+9, 26, HULL)
            for k in range(6, 22, 3):
                box(j+3, k, j+7, k, RUBBER)
        box, _, disc = self.tile('hub', METAL)
        for r, colour in ((15, LIGHT), (13, ALLOY), (11, RUBBER), (10, METAL),
                          (7, HULL), (5, ALLOY), (3, RUBBER)):
            disc(r, colour)
        for j in (4, 26):
            box(j, 15, j+1, 16, RUBBER)
            box(15, j, 16, j+1, RUBBER)
        box, _, _ = self.tile('strut', HULL, METAL)
        box(4, 2, 27, 29, ALLOY)
        box(6, 3, 25, 28, LIGHT)
        box(7, 4, 24, 27, HULL)
        box(9, 23, 22, 24, METAL)
        box(12, 5, 19, 6, self.accent)
        box, _, _ = self.tile('tread', ALLOY, RUBBER)
        box(0, 19, 31, 31, RUBBER)
        for x in range(2, 32, 6):
            box(x, 22, x+3, 29, METAL)
        box, _, _ = self.tile('neck', RUBBER)
        for i in range(0, 32, 5):
            box(i, 0, i+1, 31, METAL)
            box(i, 1, i, 29, ALLOY)
        box, _, _ = self.tile('port', HULL, METAL)
        box(2, 4, 29, 24, METAL)
        box(3, 6, 28, 21, GAP)
        box(5, 10, 26, 13, '#803823')
        box(5, 11, 26, 11, '#f1804c')
        box(4, 24, 27, 25, LIGHT)
        box, _, _ = self.tile('glass', RUBBER, ALLOY)
        box(2, 2, 29, 26, GAP)
        box(4, 6, 27, 9, '#3c545b')
        box(4, 7, 13, 7, '#829897')
        box, _, _ = self.tile('rail', METAL, RUBBER)
        for x in (4, 20):
            box(x, 0, x+7, 31, ALLOY)
            box(x+2, 2, x+3, 29, LIGHT)
        return self
