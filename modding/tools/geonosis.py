"""Geonosis: landing field, gorge, droid foundry, holding pens and arena.

Only the fixed rock and metal is here. Everything that moves, breaks or can be
pressed is in native/mission.h, which shares these coordinates.
"""
from random import Random
from struct import pack_into

import creatures
import dressing
import droids
import front_terrain as terrain
from field import FLOOR
from level import Level
from mission import (Mission, after, blast, camera, checkpoint, dead, enter, fall, move, press,
                     run, say, shake, show, stand, start, wake, win)
from map import World

START = -7168
DEEP = -1280  # floor of the pits, below the deck
# (x0, x1, y0, y1) in game units, all multiples of 256.
ZONES = {
    'field': (-8192, -2304, -3584, 3584),
    'gorge': (-2304, 3840, -768, 768),
    'foundry': (3840, 9216, -1536, 1536),
    'pens': (9216, 12288, -1536, 1536),
    'cells': (10496, 11264, -2048, 2048),
    'arena': (12288, 17920, -3072, 3072),
}
ROOM = (9728, 11776, -1536, 1536)
ROOM_Z = -768
# The cell mouths span three terrain tiles. They sit half a tile east of
# the centre of the eight-tile room. Align the gates, posts and spawns.
PEN_X = (ZONES['cells'][0]+ZONES['cells'][1])//2
CHASM = (256, 1792, -768, 768)
PIT = (4608, 7680, -1536, 1536)
ISLAND = (5888, 6400, -512, 512)


def inside(box, x, y):
    return box[0] <= x < box[1] and box[2] <= y < box[3]


def zone(x, y):
    return next((name for name, box in ZONES.items() if inside(box, x, y)), None)


def depth(x, y):
    if inside(ROOM, x, y) or inside(ZONES['cells'], x, y):
        return ROOM_Z
    if (inside(CHASM, x, y) or inside(PIT, x, y)) and not inside(ISLAND, x, y):
        return DEEP
    return 0


def scene():
    s = terrain.Scene(False, red=True)
    s.paint.tile('lava', (120, 16, 0), (255, 190, 40),
                 lambda u, v: 6 + 5*terrain.sin(.19*u + 2*terrain.sin(.11*v)) + 3*terrain.cos(.23*v + .07*u))
    rng = Random(1138)
    cells = [(x, y) for x in range(-8192, ZONES['arena'][1], 256)
             for y in range(-3584, 3584, 256) if zone(x, y)]
    for x, y in cells:
        low, area = depth(x, y), zone(x, y)
        if low == DEEP:
            material = 'lava'
        elif area == 'cells':
            material = 'vent'
        elif area == 'pens' and not low:
            material = 'hazard'
        elif area == 'foundry':
            material = 'vent' if depth(x-256, y) or depth(x+256, y) else 'deck'
        else:
            material = f'sand{rng.randrange(6)}'
        s.add(material, [(x+a, y+b, low) for b in (0, 256) for a in (0, 256)], terrain.GROUND)
        # Walls face every side that is not part of the mission; pit sides face every step down.
        for dx, dy, a, b in ((-256, 0, (0, 0), (0, 256)), (256, 0, (256, 0), (256, 256)),
                             (0, -256, (0, 0), (256, 0)), (0, 256, (0, 256), (256, 256))):
            p, q = (x+a[0], y+a[1]), (x+b[0], y+b[1])
            if not zone(x+dx, y+dy):
                metal = area == 'foundry'
                top = 1024 if metal else 256*rng.randrange(3, 7)
                for h in range(low, top, 256):
                    tile = (('beam', 'vent', 'deck', 'lamp', 'vent')[max(0, h)//256 % 5] if metal
                            else f'rock{(0, 1, 2, 1, 3, 2, 0, 1)[(h//256) % 8]}')
                    s.panel(tile, p, q, h, h+256)
                # Nothing leaves over the top.
                for h in range(top, 3072, 256):
                    s.panel(None, p, q, h, h+256)
            elif depth(x+dx, y+dy) > low:
                for h in range(low, depth(x+dx, y+dy), 256):
                    s.panel('beam' if area == 'foundry' else 'rock0', p, q, h, h+256)

    def rock(x, y, height, radius):
        spokes = [(terrain.cos(i*terrain.pi/3), terrain.sin(i*terrain.pi/3), rng.uniform(.75, 1)) for i in range(6)]
        h, last = 0, None
        while True:
            swell = 1 - .6*h/height
            rim = [(x+2*round(a*r*radius*swell/2), y+2*round(b*r*radius*swell/2), h) for a, b, r in spokes]
            if last:
                for i in range(6):
                    s.add(f'rock{(0, 1, 2, 2, 1, 0)[i]}', [rim[i-1], rim[i], last[i-1], last[i]])
            if h == height:
                for i in range(6):
                    s.add('rock3', [rim[i-1], rim[i], (x, y, h)], terrain.GROUND)
                return
            last, h = rim, min(height, h+rng.randrange(160, 244, 4))

    # Spires along the landing field and arena edges.
    for x, y, height in ((-7424, 3200, 1500), (-5888, -3200, 1900), (-4352, 3200, 1300), (-3072, -3200, 1600),
                         (-6656, -3200, 900), (-3200, 3200, 2100), (-7808, 1792, 1100), (-7808, -1792, 1200),
                         (13056, 2688, 1700), (14592, -2688, 1400), (16128, 2688, 1900), (17536, -1920, 1500),
                         (17536, 1920, 1200), (13056, -2688, 1100)):
        rock(x, y, height, 230)
    # Cover.
    for x, y in ((-5504, 640), (-5248, -896), (-3968, 1152), (-3712, -640), (2432, 384), (2944, -448),
                 (13824, 1152), (13952, -1280), (15104, 896), (15232, -768)):
        rock(x, y, rng.randrange(200, 300, 4), 150)
    for x, y in ((-4608, 0), (-3072, 768)):
        s.barricade(x//256, y//256)
    dressing.paint(s.paint)
    dressing.geonosis(s, ZONES['arena'], ROOM, ROOM_Z, PEN_X)
    return s


def army(level, original, pack, brain, models):
    """Returns the spawn groups native/mission.h wakes."""
    first = len(level.table)
    groups = {}

    def deploy(group, src, script, x, y, hp, side=2, facing=1024, awake=False):
        i = level.add(src, [(x, y, FLOOR)], script=script, facing=facing, health=hp)
        at = level.record(i)
        pack_into('<IBB', level.g, at, (0x20 if src in (1, 118) else 0x1000) | awake, 0, 0)
        pack_into('<hhB', level.g, at+0x14, 30000, 32000, side)
        level.g[at+0x19:at+0x34] = bytes(27)
        level.g[at+0x50:at+0x62] = bytes(18)
        groups.setdefault(group, []).append(i-first)

    rifle = level.add_script((pack/'rifle.script').read_text(), {})
    for dx, gap in ((-160, 432), (112, 288), (352, 544)):
        for sign in (-1, 1):
            deploy('clones', 10, rifle, START+dx, sign*gap, 90, side=1, facing=3072, awake=True)
    brains = droids.upgrade(level, original, brain, reinforcements=False)

    def squad(group, x, y, count=4, awake=False):
        for j, (dx, dy) in enumerate(((0, 0), (0, 288), (0, -288), (256, 144), (256, -144))[:count]):
            src = 10 if j else 19
            deploy(group, src, brains[level.actors[src]['name']], x+dx, y+dy, 16 if j else 28, awake=awake)

    rollers = level.add_script((pack/'destroyer.script').read_text(), dict(reach=2112))
    battery = (pack/'battery.script').read_text()
    cannon = dict(shot=8, anim=1, reach=3380)
    gun = level.add_script(battery, cannon)
    # Only the transport gets the disc's enemy health bar.
    boss = level.add_script('SPECIAL 15 0 0 else pilot\n:pilot\n' + battery, cannon)
    squad('field', -4864, 1536, awake=True)
    squad('field', -4608, -1792, awake=True)
    squad('field', -3328, 0, awake=True)
    # Health tells the viewer which walker wears the gun: 600 and up is the transport.
    deploy('scouts', 1, gun, -3584, 2304, 240, side=8, awake=True)
    deploy('scouts', 1, gun, -3584, -2304, 240, side=8, awake=True)
    squad('gorge', -512, 0, 3)
    for y in (-448, 448):
        deploy('ambush', 118, rollers, 3456, y, 60)
    squad('ambush', 3072, 0, 4)
    squad('foundry', 8960, 0, 3)
    squad('foundry', 6144, -256, 1)
    deploy('boss', 1, boss, 16384, 0, 900, side=8)
    for y in (-1536, 1536):
        deploy('guard', 118, rollers, 15360, y, 60)
    squad('guard', 14848, 0, 5)
    # Append reinforcements so existing actor references keep their meaning.
    assault = level.add_script((pack/'assault.script').read_text(), {})
    for group, x, y in (('ambush', 3584, 0), ('foundry', 8960, -624),
                        ('guard', 15744, -1088), ('guard', 15744, 1088)):
        deploy(group, 10, assault, x, y, 56)
    for name, y, facing in (('tatcrit', 1792, 2048), ('bigguy', -1792, 0)):
        i = creatures.spawn(level, pack, models, name, (PEN_X, y, FLOOR+ROOM_Z), facing, template=10)
        groups[name] = [i-first]

    # Ordinary Garden pickups, with neither a respawn nor a mission health grant.
    pickup = level.add_script('RUN_STATE\nstate No\nEND', {})
    for src, x, y in ((133, -3200, 2688), (133, -2944, -2688), (134, -1088, 0),
                      (134, 1984, 0), (133, 2752, 496), (133, 3264, -512), (134, 4224, 0),
                      (133, 6016, 0), (134, 7808, 0), (134, 9472, 0),
                      (134, 10048, 704), (133, 11520, -704),
                      (134, 12032, 0), (134, 13952, 768), (134, 14080, -896),
                      (133, 15616, 384), (133, 16640, -832)):
        assert level.actors[src]['name'] in ('pwrbacta', 'pwrhlth1')
        i = level.add(src, [(x, y, FLOOR+depth(x, y))], script=pickup)
        groups.setdefault('supplies', []).append(i-first)
    level.table = level.table[first:]
    return groups


def script(mission):
    """Everything that moves, breaks, opens or happens, in the order it is met."""
    m = mission
    east = 3072  # facing +X

    # 1. The landing field: two power consoles drop the shield gate.
    m.piece('gate1', (-2432, -2304, -768, 768), 0, 768, 'hazard', 'lamp')
    m.console('power-north', -3072, 2816)
    m.console('power-south', -3072, -2816)
    m.when(start(), then=[say('Power both gate consoles'), checkpoint(START, 0, east)])
    m.when(press('power-north'), then=[say('One console left'), blast(-3072, 2816, 400)])
    m.when(press('power-south'), then=[say('One console left'), blast(-3072, -2816, 400)])
    m.when(press('power-north'), press('power-south'), then=[
        say('The gate is open. Enter the gorge'),
        camera((-3900, -600, 800), (-2368, 0, 300), 100),
        after(20, move('gate1', z=-800, ticks=60)), after(20, shake(60))])

    # Smoke off the wrecks, dust off the open ground.
    for x, y in ((-6400, 2500), (-4100, -2650)):
        m.smoke(x, y, 260, 9, 150, 0x303438)
        m.embers(x+120, y, 160, 24)
    for x, y in ((-6800, -700), (-5200, 1100), (-3600, -2100), (-3000, 800)):
        m.smoke(x, y, 20, 46, 260, 0x4a6890)
    # Embers off the melt, steam from the pipe joints, fire in the furnaces.
    for x in range(4736, 7680, 384):
        m.embers(x, 900 if x//384 % 2 else -900, -1150, 16)
        m.embers(x+190, 0, -1180, 22, 0x20a0ff)
    for x, y in ((4140, 1360), (5400, -1360), (6650, 1360), (8120, -1360), (8800, 1360), (7300, -1360)):
        m.smoke(x, y, 640, 8, 70, 0xb0b4b8)
    for x in (4140, 8120, 8800):
        for side in (-1, 1):
            m.embers(x, side*1440, 120, 14)

    # 2. The gorge: rocks seal the way back, the bridge breaks, an ambush waits.
    rocks = []
    for i, (x, y, size) in enumerate(((-1920, -640, 512), (-1984, -128, 640), (-1856, 384, 384),
                                      (-1600, -704, 384), (-1664, 448, 320))):
        rocks.append(m.piece(f'rock{i}', (x, x+256, y, y+min(size, 768-y)), 1800+200*i, size, 'rock3', 'rock1'))
    m.when(enter((-1280, -768, -768, 768)), then=[
        checkpoint(-1024, 0, east), say('Rockfall! Press on'), shake(75), wake('gorge'),
        camera((-500, -500, 600), (-1800, 0, 300), 75),
        *[after(6*i, move(r, z=-(1800+200*i), ticks=26)) for i, r in enumerate(rocks)],
        *[after(26+6*i, blast(-1850+90*i, -500+250*i, 60)) for i in range(5)],
        after(75, say('Cross the old bridge. It will not hold long'))])
    for i in range(6):
        x = CHASM[0]+256*i
        plank = m.piece(f'plank{i}', (x, x+256, -256, 256), -48, 48, 'beam', 'hazard', restores=True)
        m.when(stand(plank), then=[fall(plank, 24), after(20, shake(8))])
    m.piece('gate2', (3840, 3968, -768, 768), 0, 768, 'hazard', 'lamp')
    m.when(enter((2304, 2816, -768, 768)), then=[
        checkpoint(2048, 0, east), wake('ambush'), say('Ambush! Destroy them to open the foundry'),
        camera((2200, -550, 500), (3400, 0, 150), 70)])
    m.when(dead('ambush'), then=[say('The foundry is open'), move('gate2', z=-800, ticks=45)])

    # 3. The foundry: a ferry over the melt, a bridge to extend, then crushers.
    m.console('ferry-power', 4416, -1024)
    ferry = m.piece('ferry', (4608, 5120, -256, 256), -64, 64, 'pad', 'hazard')
    m.shuttle(ferry, x=768, period=75, pause=60)
    m.when(enter((4096, 4608, -1536, 1536)), then=[
        checkpoint(4224, 0, east), wake('foundry'), say('Start the ferry from the console'),
        camera((3950, 700, 800), (5400, 0, -100), 80)])
    m.when(press('ferry-power'), then=[say('Ride the ferry to the island'), run(ferry)])
    m.console('bridge-power', 6144, 384)
    # The bridge waits under the far bank and slides out, a length at a time.
    for i in range(5):
        x = ISLAND[1]+256*i
        m.piece(f'span{i}', (x+1280-256*i, x+1536-256*i, -256, 256), -64, 64, 'lane', 'beam', hidden=True)
    m.when(enter((ISLAND[0], ISLAND[1], -512, 512)), then=[
        checkpoint(6016, -128, east), say('Extend the bridge')])
    m.when(press('bridge-power'), then=[
        say('Cross the bridge'), camera((5900, -900, 700), (7000, 0, 0), 90),
        *[after(12*i, show(f'span{i}')) for i in range(5)],
        *[after(12*i, move(f'span{i}', x=-(1280-256*i), ticks=36)) for i in range(5)]])
    for i, x in enumerate((8064, 8576)):
        for side, (y0, y1) in enumerate(((-1536, -384), (384, 1536))):
            m.piece(f'wall{i}{side}', (x-64, x+448, y0, y1), 0, 1024, 'vent', 'beam')
        crusher = m.piece(f'crusher{i}', (x, x+384, -384, 384), 16, 384, 'hazard', 'vent', crushes=True)
        m.shuttle(crusher, z=560, period=18, pause=34+14*i, running=True)
    m.when(enter((7680, 8064, -1536, 1536)), then=[checkpoint(7808, 0, east), say('Time your run past the crushers')])

    # 4. An apparent shortcut across the holding pens.
    m.when(enter((9216, 9728, -1536, 1536)), then=[
        checkpoint(9472, 0, east), say('Cross the grating to the arena')])
    creatures.pit_encounter(m, ROOM, ROOM_Z, PEN_X, 'tatcrit', 'bigguy')

    # 5. The arena: the door slams, the transport wakes.
    m.piece('gate3', (12288, 12416, -1536, 1536), 1024, 768, 'hazard', 'lamp')
    m.when(enter((12928, 13440, -3072, 3072)), dead('bigguy'), then=[
        checkpoint(13056, 0, east), move('gate3', z=-1024, ticks=12), after(12, shake(30)),
        after(12, blast(12352, -600, 60)), after(12, blast(12352, 600, 60)),
        wake('guard'), wake('boss'), say('Destroy the AT-AT'),
        camera((13272, -1900, 500), (16384, 0, 1400), 130)])
    m.when(dead('boss'), then=[
        say('The transport is down'),
        camera((13184, -1376, 1680), (16384, 0, 820), 132),
        after(72, shake(32)), after(150, win())])


def build(ext, pack, out, brain):
    original = (ext/'GARDEN.LVL').read_bytes()
    level = Level(original)
    b = level.g
    del b[level.u32(3):]
    pack_into('<3I', b, 8, 0, len(b), len(b))
    level.text_end = len(b)
    pack_into('<2I', b, 0x20, 0, 0)
    models, vrm = creatures.import_creatures(level, ext, (ext/'GARDEN.VRM').read_bytes(),
                                            ('tatcrit', 'bigguy'))
    groups = army(level, original, pack, brain, models)
    # Preserve model, sound and player tables at their original offsets.
    for lo, hi in ((84, 107), (109, 89)):
        b[level.u32(lo):level.u32(hi)] = bytes(level.u32(hi)-level.u32(lo))
    for at in (0x158, 0x1b0):
        pack_into('<2I', b, at, 0, 0)
    b[0x2c:0x14c] = bytes(0x120)
    pack_into('<3h', b, 0x2c, START, 0, FLOOR)
    pack_into('<h', b, 0x36, 3072)
    pack_into('<3h', b, 0x3c, START-880, 0, FLOOR+416)
    stage = scene()
    level.pad()
    pack_into('<I', b, 0x14, len(b))
    b.extend(stage.encode(original))
    result = level.finish()
    world = World(result)
    polygons = sum(1 for x, y, z, _, word in world.blocks() for _ in world.faces(x, y, z, word))
    assert polygons > 2000 and len(level.table) == sum(map(len, groups.values()))
    for a in Level(result).actors:
        x, y, z = a['pos']
        assert zone(x, y) and depth(x, y) != DEEP and z == FLOOR+depth(x, y), (x, y, z)
    mission = Mission(stage.paint.ids)
    bounds = {'scouts': (-8192, -2560, -3584, 3584), 'boss': (12800, 17920, -3072, 3072)}
    for name, ids in groups.items():
        mission.group(name, ids, bounds.get(name))
    script(mission)
    (out/'GEONOSIS.MIS').write_text(mission.text(), newline='\n')
    floors = [(x, y, depth(x, y)) for x in range(-8192, ZONES['arena'][1], 256)
              for y in range(-3584, 3584, 256) if zone(x, y)]
    actors = Level(result).actors
    mission.draw(out/'GEONOSIS-map.png', floors,
                 [(*actors[i]['pos'][:2], name) for name, ids in groups.items() for i in ids])
    (out/'GEONOSIS.LVL').write_bytes(result)
    (out/'GEONOSIS.VRJ').write_bytes(stage.paint.vrj())
    (out/'GEONOSIS.VRM').write_bytes(vrm)
    print('GEONOSIS', len(level.table), 'spawns', polygons, 'polygons')
