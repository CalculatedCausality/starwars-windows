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
        self.wear = 1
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
                    n = 1+self.wear*(.025*sin(x*.63+y*.23)+.017*sin(x*1.1)+.033*rnd.gauss(0, 1))
                    n *= 1+self.wear*(.02-.08*(y/31)**2)
                    edge = min(x, y, 31-x, 31-y)
                    if edge == 0:
                        n *= 1-.25*self.wear
                    if edge == 1:
                        n *= 1+.08*self.wear
                    fleck = rnd.choice((-38, 26)) if rnd.random() < self.wear*(.033 if edge < 3 else .008) else 0
                    self.im.putpixel(pos, tuple(max(0, min(255, round(v*n)+fleck)) for v in self.im.getpixel(pos)))
        # The disc's models wear small 16-colour paint with its shading brushed
        # in: halve each tile, limit its colours and keep the texels blocky.
        for ox, oy in self.tiles.values():
            tile = self.im.crop((ox, oy, ox+TILE, oy+TILE)).resize((TILE//2, TILE//2), Image.BOX)
            for y in range(TILE//2):
                for x in range(TILE//2):
                    n = 1+self.wear*(.09-.24*y/15 + .07*rnd.gauss(0, 1))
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
        # The squad wears painted white plates. Reserve the warm, pitted
        # finish for machinery and use a cooler, quieter surface on the suits.
        self.wear = .38
        white, shadow, seam = '#edeeeb', '#cdd2d6', '#929ba6'
        d = ImageDraw.Draw(self.im)
        for tile, colour in (('bone', white), ('chalk', shadow), ('rim', seam),
                             ('black', '#080a10'), ('boot', '#181c22')):
            x, y = self.tiles[tile]
            d.rectangle((x, y, x+31, y+31), fill=colour)
        box, poly, _ = self.tile('visor', '#070a10')
        poly('#172333', (0, 3), (31, 2), (31, 5), (0, 8))
        box, _, _ = self.tile('breather', '#525962')
        for x in (3, 13, 23):
            box(x, 4, x+5, 27, GAP)
        box, _, _ = self.tile('chin', '#111720')
        for x in (4, 12, 20, 28):
            box(x, 2, x+1, 27, METAL)
        box, _, _ = self.tile('vents', shadow)
        for x in range(1, 30, 5):
            box(x, 4, x+2, 22, '#616e7b')
        box, _, _ = self.tile('rear-lamp', '#313337')
        box(4, 4, 27, 26, '#aa3529')
        box, _, disc = self.tile('ear', shadow)
        disc(12, seam)
        disc(9, white)
        disc(4, EDGE)
        box, _, _ = self.tile('backband', shadow)
        box(0, 1, 31, 9, seam)
        box(0, 10, 31, 12, white)
        box, _, _ = self.tile('chest', white)
        for y in (19, 23):
            box(4, y, 11, y+1, '#53616c')
        box(29, 0, 30, 31, shadow)
        box, _, _ = self.tile('back', shadow, white)
        box(4, 4, 27, 27, seam)
        box(6, 6, 25, 25, shadow)
        for x in (7, 12, 17, 22):
            box(x, 8, x+3, 12, RUBBER)
        box(8, 16, 14, 17, ALLOY)
        box(8, 20, 14, 21, ALLOY)
        box(17, 16, 23, 22, white)
        box, poly, _ = self.tile('abdomen', shadow)
        for x in (0, 31):
            poly(white, (x, 1), (x, 31), (16, 31), (16, 15))
        for y in (10, 21):
            box(0, y, 31, y+1, seam)
        box, _, _ = self.tile('belt', white, seam)
        for x in (10, 15, 20):
            box(x, 5, x+2, 26, seam)
            box(x, 7, x+1, 23, shadow)
        box, _, _ = self.tile('pouch', white, seam)
        box(3, 6, 28, 8, shadow)
        box(4, 22, 26, 25, shadow)
        box(11, 23, 19, 25, accent)
        box, poly, _ = self.tile('arm', white)
        poly(accent, (0, 0), (31, 0), (31, 5), (16, 14), (0, 5))
        box, poly, _ = self.tile('thigh', white)
        poly(shadow, (0, 31), (14, 20), (14, 0), (17, 0), (17, 21), (31, 31))
        box, _, _ = self.tile('knee', white)
        box(14, 0, 17, 31, shadow)
        box(0, 2, 31, 6, accent)
        box, poly, _ = self.tile('shin', white)
        poly(shadow, (0, 0), (31, 0), (17, 9), (17, 29), (14, 29), (14, 9))
        box(0, 29, 31, 31, seam)
        box, _, _ = self.tile('gauntlet', white)
        box(10, 5, 21, 23, EDGE)
        box(12, 7, 19, 18, METAL)
        box(14, 8, 15, 10, '#82dce7')
        box(17, 8, 18, 10, '#ff833c')
        box(0, 26, 31, 29, accent)
        box, _, _ = self.tile('skirt', RUBBER)
        box(1, 2, 3, 30, accent)
        box(2, 27, 31, 29, accent)
        box, _, _ = self.tile('lens', RUBBER)
        box(0, 4, 31, 22, '#07171f')
        box(0, 5, 31, 8, '#29414d')
        box, _, _ = self.tile('knuckle', RUBBER)
        box(3, 6, 28, 23, shadow)
        box(4, 7, 27, 17, white)
        box, _, _ = self.tile('cooling', '#282e34')
        for y in range(1, 31, 3):
            box(0, y, 31, y+1, '#111720')
        # Broad chips survive the final reduction to sixteen texels per side.
        x, y = self.tiles['signal']
        d.polygon([(x+4, y+31), (x+7, y+27), (x+14, y+31)], fill=LIGHT)
        d.line((x+24, y+4, x+28, y+2), fill=EDGE, width=2)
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
