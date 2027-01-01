"""Build the independent pass assault and uplink defence from GARDEN's actor pools."""
from math import hypot
from struct import pack_into, unpack_from

import droids
import edit_mission
import front_terrain as terrain
from field import FLOOR
from level import Level
from mission import Mission, after, dead, move, press, say, shake, stand, start, wake, win
from scripts import Level as Decoded


def canyon_mission(m):
    # Each lock sinks into the sand to form the next section of walkway.
    m.when(start(), then=[say('Use the north gate switch')])
    for name, x, y, gate, objective in (
            ('north', -1024, 640, -384, 'Cross to the south gate switch'),
            ('south', 1792, -640, 2944, 'Reach the lit exit pad')):
        m.console(name, x, y)
        for suffix, lo, hi in (('left', 512, terrain.Y), ('right', -terrain.Y, -512)):
            m.piece(name+suffix, (gate, gate+256, lo, hi), 0, 1536, 'rock3', 'rock1')
        door = m.piece(name+'gate', (gate, gate+256, -512, 512), 0, 1024, 'lane', 'hazard')
        m.when(press(name), then=[move(name, z=-176, ticks=12), shake(8),
                                  move(door, z=-1012, ticks=36), say(objective)])
        for side in (-1, 1):
            m.smoke(gate-32, side*512, 40, 22, 96, 0x506884)
            m.embers(gate-16, side*512, 256, 30)

    pad = m.piece('exit', (3328, 3840, -256, 256), 0, 12, 'lamp', 'beam')
    m.when(press('north'), press('south'), stand(pad), then=[say('Pass secured'), win()])
    for x, y in ((-3100, 560), (-1920, -960), (640, 960), (2016, -1320)):
        m.smoke(x, y, 24, 42, 210, 0x506884)


def relay_mission(m):
    # The first six slots belong to the escort. Only the first wave starts awake.
    for i in range(3):
        m.group(f'wave{i+1}', range(6+i*6, 12+i*6))
    m.when(start(), then=[say('Defend the uplink: wave 1 of 3')])
    for i in range(1, 4):
        # Raise one signal bar per cleared wave, clear of the approach lanes.
        x = (i-2)*192
        bar = m.piece(f'signal{i}', (x-64, x+64, -1920, -1792), -512, 544, 'beam', 'lamp')
        actions = [move(bar, z=128*i, ticks=24)]
        if i < 3:
            actions += [say(f'Defend the uplink: wave {i+1} of 3'), after(60, wake(f'wave{i+1}'))]
        else:
            actions += [say('Uplink secure'), after(30, win())]
        m.when(dead(f'wave{i}'), then=actions)
    for x, y in ((-1152, 1920), (1152, 1920), (2176, -640), (2176, 640)):
        m.smoke(x, y, 16, 18, 124, 0x989080)
        m.embers(x, y, 48, 26)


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
        brains = droids.add_brains(level, original, brain)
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


def garden(original):
    level = Level(original)
    b = level.g
    del b[level.u32(3):]
    pack_into('<3I', b, 8, 0, len(b), len(b))
    level.text_end = len(b)
    pack_into('<2I', b, 0x20, 0, 0)
    return level


def assemble(level, original, scene, spawn, facing, camera):
    b = level.g
    # Preserve model, sound and player tables at their original offsets.
    for lo, hi in ((84, 107), (109, 89)):
        b[level.u32(lo):level.u32(hi)] = bytes(level.u32(hi)-level.u32(lo))
    for at in (0x158, 0x1b0):
        pack_into('<2I', b, at, 0, 0)
    b[0x2c:0x14c] = bytes(0x120)
    pack_into('<3h', b, 0x2c, *spawn)
    pack_into('<h', b, 0x36, facing)
    pack_into('<3h', b, 0x3c, *camera)
    level.pad()
    pack_into('<I', b, 0x14, len(b))
    b.extend(scene.encode(original))
    return level.finish()


def build(ext, pack, out, brain):
    original = (ext/'GARDEN.LVL').read_bytes()
    vrm = (ext/'GARDEN.VRM').read_bytes()
    out.mkdir(exist_ok=True)
    for name, start in (('CANYON', -4096), ('RELAY', -480)):
        relay = name == 'RELAY'
        level = garden(original)
        populate(level, original, pack, brain, relay, start)
        scene = terrain.Scene(relay)
        (terrain.relay if relay else terrain.canyon)(scene)
        result = assemble(level, original, scene, (start, 0, FLOOR), 3072, (start-880, 0, FLOOR+416))
        verify(result, relay, start)
        mission = Mission(scene.paint.ids)
        (relay_mission if relay else canyon_mission)(mission)
        edit_mission.write_pack_script(out/f'{name}.MIS', mission.text().encode('ascii'))
        (out/f'{name}.LVL').write_bytes(result)
        (out/f'{name}.VRJ').write_bytes(scene.paint.vrj())
        (out/f'{name}.VRM').write_bytes(vrm)
        print(name, len(level.table), 'spawns')
