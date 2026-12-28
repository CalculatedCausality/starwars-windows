"""Build the independent pass assault and uplink defence from GARDEN's actor pools."""
from math import hypot
from struct import pack_into, unpack_from

import droids
import front_terrain as terrain
from field import FLOOR
from level import Level
from scripts import Level as Decoded


def populate(level, original, pack, brain, relay, start):
    b = level.g
    first = len(level.table)
    for i, name in ((10, 'baron'), (19, 'baroncom'), (1, 'tank'), (118, 'destroyr')):
        assert level.actors[i]['name'] == name

    def deploy(src, script, x, y, facing, hp, side=2, active=True):
        route = [(x, y, FLOOR)]
        if relay and side == 2:
            route.append((0, 0, FLOOR))
        i = level.add(src, route, script=script, facing=facing, health=hp)
        at = level.record(i)
        flags = 0x20 if src in (1, 118) else 0x1000
        pack_into('<IBB', b, at, flags | active, 0, 0)
        pack_into('<hhB', b, at+0x14, 20000, 24000, side)
        b[at+0x19:at+0x34] = bytes(27)
        b[at+0x50:at+0x62] = bytes(18)
        if len(route) == 2:
            b[at+0x30] = 1  # GO 5 reads others[SPAWN_POINTS]

    rifle = level.add_script((pack/'rifle.script').read_text(), {})
    for dx, gap in ((-160, 432), (112, 288), (352, 544)):
        for sign in (-1, 1):
            deploy(10, rifle, start+dx, sign*gap, 3072, 90, side=1)

    if relay:
        assault = level.add_script((pack/'uplink.script').read_text(), {})
        for wave, facing in enumerate((2560, 1536, 1024)):
            for j in range(6):
                if wave < 2:
                    x = (2*wave-1)*(800+240*(j%3))
                    y = 1424+272*(j//3)
                else:
                    x = 1808+192*(j%2)
                    y = (-672, -448, -240, 240, 448, 672)[j]
                deploy(19 if not j else 10, assault, x, y, facing, 24 if not j else 16,
                       active=wave == 0)
    else:
        brains = droids.upgrade(level, original, brain, reinforcements=False)
        for x, flank in ((-2400, 1), (192, -1), (2368, 1)):
            for j, (dx, y) in enumerate(((0, 320), (0, -336), (224, 584),
                                         (224, -624), (400, 304), (400, -352))):
                src = 10 if j else 19
                deploy(src, brains[level.actors[src]['name']], x+dx, flank*y, 1024, 16 if j else 28)
        battery = (pack/'battery.script').read_text()
        turret = level.add_script(battery, dict(shot=8, anim=1, reach=3380))
        deploy(1, turret, 1376, 1264, 1344, 210, side=8)
        rollers = level.add_script((pack/'destroyer.script').read_text(), dict(reach=2112))
        for x, y in ((-704, -480), (2112, -944)):
            deploy(118, rollers, x, y, 1024, 60)
    level.table = level.table[first:]


def verify(data, relay, start):
    level = Level(data)
    scripts = Decoded(data)
    assert len(level.actors) == (24 if relay else 27)
    assert level.u32(86) == level.u32(108) == 0
    assert unpack_from('<3h', data, 0x2c) == (start, 0, FLOOR)
    assert unpack_from('<h', data, 0x36)[0] == 3072
    shots = [[args for _, _, op, args in scripts.steps(i)[0] if op == 21]
             for i in range(level.u32(8))]
    clear = [(start, 0, 128), (0, 0, 250)] if relay else [
        (start, 0, 128), (-1024, 640, 250), (1792, -640, 250), (3584, 0, 250)]
    for i, a in enumerate(level.actors):
        at = a['at']
        x, y, z = a['pos']
        assert z == FLOOR and abs(y) >= 220 and level.waypoints(i)[0] == a['pos']
        assert all(hypot(x-u, y-v) >= r for u, v, r in clear)
        assert bool(a['flags'] & 1) == (not relay or i < 12)
        assert data[at+0x18] == (1 if i < 6 else 8 if a['name'] == 'tank' else 2)
        assert not any(data[at+0x1c:at+0x30]) and not any(data[at+0x50:at+0x62])
        if i < 6:
            assert a['name'] == 'baron' and shots[a['script']] == [[1, 0, 2, 4]]
        elif relay:
            assert hypot(x, y) <= 2200 and shots[a['script']] == [[1, 0, 1, 4]]
            assert level.waypoints(i)[data[at+0x30]] == (0, 0, FLOOR)
        else:
            assert shots[a['script']][0][2] == 1
        clear.append((x, y, 320 if a['name'] == 'tank' else 80))
    terrain.check(data, clear)


def army(level, original, pack, brain):
    """Geonosis: a clone line against droids, two scout walkers and a transport."""
    first = len(level.table)

    def deploy(src, script, x, y, hp, side=2, facing=1024):
        i = level.add(src, [(x, y, FLOOR)], script=script, facing=facing, health=hp)
        at = level.record(i)
        pack_into('<IBB', level.g, at, (0x20 if src in (1, 118) else 0x1000) | 1, 0, 0)
        pack_into('<hhB', level.g, at+0x14, 30000, 32000, side)
        level.g[at+0x19:at+0x34] = bytes(27)
        level.g[at+0x50:at+0x62] = bytes(18)

    rifle = level.add_script((pack/'rifle.script').read_text(), {})
    for dx, gap in ((-160, 432), (112, 288), (352, 544)):
        for sign in (-1, 1):
            deploy(10, rifle, GSTART+dx, sign*gap, 90, side=1, facing=3072)
    brains = droids.upgrade(level, original, brain, reinforcements=False)
    for x, y in ((-3000, 1100), (-2200, -1300), (-200, 600), (1200, -700), (2600, 900), (4200, -1200)):
        for j, (dx, dy) in enumerate(((0, 0), (0, 300), (0, -300), (260, 150))):
            src = 10 if j else 19
            deploy(src, brains[level.actors[src]['name']], x+dx, y+dy, 16 if j else 28)
    turret = level.add_script((pack/'battery.script').read_text(), dict(shot=8, anim=1, reach=3380))
    # Health tells the viewer which walker wears the gun: 600 and up is the transport.
    for x, y, hp in ((-600, -1800, 240), (600, 1900, 240), (2200, 0, 900)):
        deploy(1, turret, x, y, hp, side=8)
    rollers = level.add_script((pack/'destroyer.script').read_text(), dict(reach=2112))
    for x, y in ((600, -900), (3400, 500)):
        deploy(118, rollers, x, y, 60)
    level.table = level.table[first:]


GSTART, GX, GY = -6400, 8192, 5120


def build(ext, pack, out, brain):
    original = (ext/'GARDEN.LVL').read_bytes()
    vrm = (ext/'GARDEN.VRM').read_bytes()
    out.mkdir(exist_ok=True)
    for name, start in (('CANYON', -4096), ('RELAY', -480), ('GEONOSIS', GSTART)):
        relay, geo = name == 'RELAY', name == 'GEONOSIS'
        level = Level(original)
        b = level.g
        del b[level.u32(3):]
        pack_into('<3I', b, 8, 0, len(b), len(b))
        level.text_end = len(b)
        pack_into('<2I', b, 0x20, 0, 0)
        if geo:
            army(level, original, pack, brain)
        else:
            populate(level, original, pack, brain, relay, start)
        # Preserve model, sound and player tables at their original offsets.
        for lo, hi in ((84, 107), (109, 89)):
            b[level.u32(lo):level.u32(hi)] = bytes(level.u32(hi)-level.u32(lo))
        for at in (0x158, 0x1b0):
            pack_into('<2I', b, at, 0, 0)
        b[0x2c:0x14c] = bytes(0x120)
        pack_into('<3h', b, 0x2c, start, 0, FLOOR)
        pack_into('<h', b, 0x36, 3072)
        pack_into('<3h', b, 0x3c, start-880, 0, FLOOR+416)
        scene = terrain.Scene(relay, GX, GY, red=True) if geo else terrain.Scene(relay)
        (terrain.geonosis if geo else terrain.relay if relay else terrain.canyon)(scene)
        level.pad()
        pack_into('<I', b, 0x14, len(b))
        b.extend(scene.encode(original))
        result = level.finish()
        if geo:
            terrain.check(result, [(start, 0, 128), (-600, -1800, 420), (600, 1900, 420), (2200, 0, 700)], GX, GY, lane=False)
        else:
            verify(result, relay, start)
        (out/f'{name}.LVL').write_bytes(result)
        (out/f'{name}.VRJ').write_bytes(scene.paint.vrj())
        (out/f'{name}.VRM').write_bytes(vrm)
        print(name, len(level.table), 'spawns')
