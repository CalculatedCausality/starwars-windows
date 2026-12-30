"""Paint for the Geonosis transport, shared by the game and the glTF export."""
from math import cos, sin, tau
from random import Random

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageOps


# Rectangles in 64-pixel blocks. Keep long panels upright on the legs and
# lengthwise under the chassis. The cap UVs in Part.loft run across the hull.
PANELS = {
    'thigh': (0, 0, 2, 4), 'shin': (2, 0, 2, 4), 'brace': (4, 0, 1, 4),
    'piston': (5, 0, 1, 4), 'greave': (6, 0, 2, 4), 'rod': (8, 0, 1, 4),
    'neck': (9, 0, 1, 4), 'hub': (10, 0, 3, 3), 'tread': (10, 3, 3, 1),
    'socket': (13, 0, 3, 2), 'ankle': (13, 2, 3, 2),
    'aft': (0, 4, 4, 3), 'door': (4, 4, 4, 3), 'fore': (8, 4, 4, 3),
    'vent': (12, 4, 4, 3), 'belly': (0, 7, 8, 3), 'sill': (8, 7, 8, 2),
    'skirt': (8, 9, 8, 1), 'bow': (0, 10, 4, 2), 'axle': (4, 10, 4, 2),
    'cab': (8, 10, 4, 2), 'port': (12, 10, 4, 2), 'roof': (0, 12, 6, 3),
    'eaves': (0, 15, 6, 1), 'deck': (6, 12, 2, 4), 'light': (8, 12, 3, 2),
    'rail': (8, 14, 3, 1), 'jaw': (8, 15, 3, 1), 'dark': (11, 12, 2, 2),
    'iron': (13, 12, 1, 4), 'rib': (14, 12, 1, 2), 'bore': (15, 12, 1, 1),
    'boot': (11, 14, 2, 2), 'drum': (14, 14, 2, 2), 'collar': (15, 13, 1, 1),
}
PAD = 8


def plate(d, x, y, r, b, tone, cut=5):
    """Clipped corners, a recessed seam and a sunlit upper lip."""
    edge = [(x, b-cut), (x, y+cut), (x+cut, y), (r-cut, y), (r, y+cut), (r, b-cut),
            (r-cut, b), (x+cut, b)]
    d.polygon(edge, tone, 27)
    d.line([(a+2, c+2) for a, c in edge[:3]]+[(r-cut-1, y+2)], tone+43, 2)
    d.line([(r-2, y+cut), (r-2, b-cut), (r-cut, b-2), (x+cut, b-2)], tone-37, 3)


def bolt(d, x, y, r=3):
    d.ellipse((x-r, y-r+1, x+r, y+r+2), 193)
    d.ellipse((x-r, y-r, x+r, y+r), 36)
    d.ellipse((x-r+1, y-r+1, x+r-1, y+r-2), 110)


def grille(d, x, y, w, h, pitch=8):
    d.rectangle((x-1, y-1, x+w+1, y+h+2), 148)
    d.rectangle((x, y, x+w, y+h), 23)
    for j in range(y+3, y+h-2, pitch):
        d.rectangle((x+3, j, x+w-3, j+pitch//2), 66)
        d.line((x+3, j+pitch//2, x+w-3, j+pitch//2), 139, 2)


def bearing(d, x, y, radius):
    # Fit the outer flange inside the flats of the six-sided joint.
    for fraction, tone in [(1, 28), (.96, 177), (.86, 108), (.79, 43), (.73, 70),
                           (.65, 28), (.58, 159), (.47, 132), (.31, 61), (.22, 38), (.16, 103)]:
        r = round(radius*fraction)
        box = (x-r, y-r, x+r, y+r)
        d.ellipse(box, tone)
        d.arc(box, 195, 335, tone+47, 2)
        d.arc(box, 15, 155, max(12, tone-48), 2)
    for i in range(12):
        a = i*tau/12
        bolt(d, x+round(.9*radius*cos(a)), y+round(.9*radius*sin(a)), 3)
        if i % 2 == 0:
            d.arc((x-49, y-49, x+49, y+49), 30*i+4, 30*i+24, 121, 5)


def leg(name, d, w, h):
    if name == 'hub':
        bearing(d, w//2, h//2, 73)
    elif name in ('thigh', 'shin', 'greave'):
        # Long pale castings above the hinge, replaceable guards below it.
        plate(d, 2, 0, 109, 239, 122, 10)
        plate(d, 10, 12, 101, 221, 162 if name == 'thigh' else 147, 14)
        if name == 'thigh':
            plate(d, 21, 32, 90, 170, 173, 7)
            grille(d, 32, 43, 47, 20, 6)
            d.rectangle((34, 139, 77, 144), 87)
            d.rectangle((35, 145, 76, 147), 206)
            plate(d, 29, 180, 82, 204, 126)
        elif name == 'shin':
            for x in (18, 71):
                plate(d, x, 50, x+22, 196, 175)
                d.rectangle((x+7, 68, x+14, 165), 105)
                bolt(d, x+11, 181)
            for y in (59, 106, 153):
                d.line((42, y, 69, y), 65)
                d.line((42, y+1, 69, y+1), 198)
                bolt(d, 48, y+6, 2)
                bolt(d, 63, y+6, 2)
        else:
            plate(d, 31, 42, 80, 212, 175, 8)
            for x in (43, 62):
                d.rectangle((x, 57, x+6, 161), 99)
                d.line((x+7, 57, x+7, 161), 194, 2)
                for y in (63, 142):
                    d.rectangle((x, y, x+6, y+14), 60)
            for x in (15, 82):
                plate(d, x, 122, x+14, 187, 122, 3)
                bolt(d, x+7, 131, 2)
                bolt(d, x+7, 177, 2)
            grille(d, 41, 175, 29, 23)
        for x in (21, 90):
            for y in (26, 205):
                bolt(d, x, y)
    elif name in ('brace', 'piston', 'rod', 'iron'):
        # A longitudinal highlight on the ram, with shaded guide collars.
        for x, shade in enumerate((47, 83, 123, 181, 147, 114, 92, 67)):
            d.rectangle((6*x, 0, 6*x+5, h), shade)
        if name == 'brace':
            plate(d, 2, 0, 45, 179, 156)
            plate(d, 9, 19, 38, 141, 174)
            for y in (34, 125, 156):
                bolt(d, 24, y)
        for y in (0, 187, 223) if name != 'piston' else (0, 35, 208):
            plate(d, 0, y, w-1, y+16, 97, 2)
    elif name in ('neck', 'rib'):
        for y in range(0, h, 19 if name == 'neck' else 14):
            for dy, tone in ((0, 83), (1, 144), (3, 102), (6, 54), (9, 21)):
                d.line((0, y+dy, w, y+dy), tone, 3)
    elif name == 'drum':
        for y in (0, 84):
            plate(d, 0, y, w-1, y+27, 104)
            for x in (10, 101):
                bolt(d, x, y+13, 4)
            d.rectangle((23, y+9, 88, y+18), 64)
        for x in range(3, w, 12):
            d.rectangle((x, 31, x+8, 80), 77)
            d.line((x, 32, x, 79), 121, 2)
    elif name == 'collar':
        for y in (4, 35):
            d.rectangle((0, y, w, y+8), 102)
            d.line((0, y+8, w, y+8), 29, 2)
        plate(d, 15, 1, 32, h-2, 123, 3)
        for y in (9, 37):
            bolt(d, 23, y)
    elif name in ('ankle', 'socket'):
        plate(d, 0, 0, w-1, h-1, 117)
        plate(d, 11, 10, w-12, h-11, 151, 11)
        for x in (24, 151):
            for y in (26, 85):
                bolt(d, x, y, 4)
        if name == 'ankle':
            plate(d, 48, 13, 127, 98, 135, 7)
            plate(d, 58, 20, 117, 67, 99)
            for x in (63, 81, 99):
                plate(d, x, 23, x+12, 53, 165, 3)
            for x in (65, 111):
                bolt(d, x, 81, 4)
        else:
            grille(d, 47, 30, 81, 50, 10)
    elif name in ('tread', 'boot'):
        d.rectangle((0, 0, w, h), 42)
        for x in range(3, w-12, 25):
            plate(d, x, 2, x+19, h-11, 87, 3)
            d.rectangle((x+5, 14, x+14, 21), 43)
            d.line((x+1, h-9, x+18, h-9), 95, 2)
    else:
        raise KeyError(name)


def hull(name, d, w, h):
    if name in ('fore', 'aft', 'door'):
        plate(d, 1, 1, 238, 174, 129)
        if name == 'door':
            plate(d, 15, 10, 224, 164, 163, 12)
            plate(d, 47, 18, 192, 154, 145, 8)
            d.rectangle((117, 19, 122, 153), 47)
            for x in (38, 180):
                for y in (36, 116):
                    plate(d, x, y, x+22, y+18, 118, 2)
            for x in (92, 128):
                grille(d, x, 78, 19, 13)
        else:
            plate(d, 9, 9, 230, 131, 159 if name == 'fore' else 146, 9)
            plate(d, 10, 136, 229, 166, 118, 4)
            if name == 'fore':
                plate(d, 35, 35, 110, 93, 143)
                grille(d, 49, 49, 46, 28, 7)
                d.rectangle((174, 105, 209, 111), 89)
            else:
                for x in (22, 131):
                    grille(d, x, 74, 86, 41)
        for x in (23, 216):
            for y in (23, 150):
                bolt(d, x, y)
    elif name in ('belly', 'axle', 'bow'):
        # Side-by-side housings and a shadowed central run of cooling fins.
        mid = w//2
        for x, r in ((2, mid-4), (mid+3, w-3)):
            plate(d, x, 1, r, h-2, 87 if name == 'belly' else 113)
            plate(d, x+9, 9, r-9, h-11, 120 if name == 'bow' else 82, 10)
            for y in (18, h-21):
                for i in (x+19, r-19):
                    bolt(d, i, y)
            if name == 'belly':
                grille(d, x+29, 32, 95, 106, 10)
                for i in (x+140, x+167, x+194):
                    d.rectangle((i, 19, i+21, h-21), 39)
                    d.rectangle((i+6, 20, i+16, h-22), 92)
                    d.line((i+7, 20, i+7, h-22), 154, 3)
                    for y in (31, 124):
                        plate(d, i-1, y, i+22, y+14, 109, 3)
            else:
                grille(d, x+24, h//3, r-x-48, h//3, 9)
        for x in (mid-12, mid+1):
            d.rectangle((x, 0, x+10, h), 46)
            d.line((x+4, 0, x+4, h), 148, 3)
    elif name in ('vent', 'deck'):
        plate(d, 0, 0, w-1, h-1, 122)
        for x in (10, w//2+5):
            grille(d, x, 13, w//2-16, h-26, 13)
    elif name in ('sill', 'skirt', 'roof', 'eaves'):
        for i in range(6):
            x, r = i*w//6, (i+1)*w//6-1
            tone = {'sill': 88, 'skirt': 109, 'roof': 157, 'eaves': 169}[name]
            plate(d, x+1, 1, r, h-2, tone+(i%3)*4, 4)
            if i in (1, 4) and name in ('roof', 'sill'):
                grille(d, x+12, h//3, r-x-24, h//3)
            else:
                bolt(d, x+9, 10)
                bolt(d, r-9, h-11)
    elif name in ('rail', 'jaw', 'light', 'cab', 'dark'):
        plate(d, 1, 1, w-2, h-2, {'rail': 84, 'jaw': 90, 'light': 162, 'cab': 145, 'dark': 72}[name])
        if name == 'cab':
            plate(d, 8, 9, 156, 102, 163)
            grille(d, 174, 29, 46, 60)
        elif name in ('rail', 'jaw'):
            for x in (15, 121):
                grille(d, x, 10, 39, 25)
    elif name == 'port':
        plate(d, 0, 0, w-1, h-1, 155)
        plate(d, 11, 12, 228, 80, 76, 10)
        d.polygon([(17, 22), (222, 22), (210, 68), (29, 68)], 13)
        d.rectangle((37, 85, 202, 90), 94)
    elif name == 'bore':
        for r, tone in ((22, 142), (19, 63), (14, 16), (10, 3)):
            d.ellipse((24-r, 24-r, 23+r, 23+r), tone)
    else:
        leg(name, d, w, h)


def weather(im, name):
    """Stain the paint around recessed joints. Keep dust low on the legs."""
    w, h = im.size
    rnd = Random(name)
    def noise(dx, dy, strength):
        size = (max(1, w//dx), max(1, h//dy))
        raw = Image.frombytes('L', size, rnd.randbytes(size[0]*size[1]))
        return raw.point(lambda v: round(128+(v-128)*strength)).resize(im.size, Image.BICUBIC)

    seams = im.point(lambda v: max(0, 90-v)).filter(ImageFilter.GaussianBlur(3))
    im = ImageChops.subtract(im, seams)
    d = ImageDraw.Draw(im)
    for _ in range(w*h//270):
        x, y = rnd.randrange(w), rnd.randrange(h)
        # Short scratches along the exposed lips of the castings.
        if seams.getpixel((x, y)) > 6:
            end = x+rnd.randrange(2, 10), y-rnd.randrange(3)
            d.line((x, y+1, end[0], end[1]+1), 61)
            d.line((x, y, *end), 188)
    fade = Image.new('L', (1, h))
    fade.putdata([round(135-36*(y/h)**2) for y in range(h)])
    mottling = noise(12, 17, .14)
    for layer in (fade.resize(im.size), mottling, noise(2, 24, .07), noise(1, 1, .11)):
        im = ImageChops.add(im, layer, offset=-128)
    rgb = ImageOps.colorize(im, '#080d14', '#fff9eb', mid='#81868a')
    dust = {'boot': 141, 'tread': 139, 'ankle': 105, 'collar': 71,
            'socket': 54, 'shin': 46, 'greave': 46, 'piston': 39, 'rod': 39}.get(name)
    if dust:
        fade.putdata([round(dust*(.2+.8*(y/h)**2)) for y in range(h)])
        mask = ImageChops.add(fade.resize(im.size), mottling, offset=-128)
        ochre = ImageOps.colorize(im, '#28150e', '#ebbb87', mid='#935134')
        rgb = Image.composite(ochre, rgb, mask)
    return rgb


def paint(name, w, h):
    im = Image.new('L', (w, h), 52)
    hull(name, ImageDraw.Draw(im), w, h)
    rgb = weather(im, name)
    d = ImageDraw.Draw(rgb)
    if name == 'port':
        d.rectangle((28, 34, 211, 49), '#813729')
        d.rectangle((32, 41, 207, 44), '#ea7747')
    if name in ('fore', 'thigh', 'door'):
        x, y = {'fore': (33, 106), 'thigh': (39, 78), 'door': (65, 132)}[name]
        d.rectangle((x, y, x+22, y+4), '#964936')
        d.rectangle((x+27, y, x+31, y+4), '#964936')
    return rgb


class TransportPaint:
    def finish(self):
        atlas = Image.new('RGB', (1024, 1024), '#54585d')
        for name, (x, y, cols, rows) in PANELS.items():
            w, h = cols*64-2*PAD, rows*64-2*PAD
            tile = paint(name, w, h)
            # Extrude the outer texels, including corners, for filtering at distance.
            padded = Image.new('RGB', (w+2*PAD, h+2*PAD))
            padded.paste(tile, (PAD, PAD))
            for a, b in ((0, 0), (w-1, w+PAD)):
                padded.paste(tile.crop((a, 0, a+1, h)).resize((PAD, h)), (b, PAD))
            for a, b in ((PAD, 0), (h+PAD-1, h+PAD)):
                padded.paste(padded.crop((0, a, padded.width, a+1)).resize((padded.width, PAD)), (0, b))
            atlas.paste(padded, (x*64, y*64))
        return atlas

    def uv(self, name, uv):
        x, y, cols, rows = PANELS[name]
        u, v = uv
        if name in ('belly', 'roof'):
            u, v = v, 1-u
        return ((64*x+PAD+.5+u*(64*cols-2*PAD-1))/1024,
                (64*y+PAD+.5+v*(64*rows-2*PAD-1))/1024)
