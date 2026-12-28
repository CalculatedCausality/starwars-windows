"""Optional encounters in the extracted campaign rooms. All spawns start asleep."""
from field import FLOOR
from front_terrain import GROUND
from mission import Mission, after, blast, camera, dead, enter, hide, move, press, run, sequence, stand, start, wake


def _ship(level):
    # West arm of the first crossroads. The original wall switch and health
    # recess are farther west, beyond x=-3840. Keep the centre aisle clear.
    deck = -22016 - FLOOR
    m = Mission({('pad', GROUND): 1693, ('lamp', GROUND): 1968,
                 ('panel', GROUND): 108}, floor=None)
    switch = m.console('security', -2480, 9136, deck)
    assert level.actors[15]['name'] == 'baronsec'
    assert level.g[level.record(15)+0x40] != level.actors[15]['script']
    guards = []
    release = []
    for i, x in enumerate((-3704, -3224)):
        # Retract the two cabinets in sequence, then activate the squad
        # together so neither can wander onto the other's spawn point.
        bay = m.piece(f'bay{i}', (x-104, x+104, 9232, 9440),
                      deck, 256, 'pad', 'panel')
        release.extend([after(10*i, blast(x, 9220, deck+180)),
                        after(10*i, move(bay, z=-264, ticks=18)),
                        after(10*i+19, hide(bay))])
        guards.append(level.add(15, [(x, 9336, -22004)], here=False, facing=3072))
    m.group('securityTeam', guards, keep=(-3832, -3080, 8720, 9464))
    m.when(press(switch), then=[*release, after(30, wake('securityTeam'))])

    locker = m.piece('locker', (-3560, -3368, 9232, 9440), deck, 144, 'lamp', 'panel')
    assert level.actors[118]['name'] == 'pwrbacta'
    m.group('bacta', [level.add(118, [(-3464, 9336, -22004)], here=False)])
    m.when(dead('securityTeam'), then=[move(locker, z=-152, ticks=15),
                                       after(16, hide(locker)), after(16, wake('bacta'))])

    # The south counter opposite the lockers is 124 above the deck. Ride
    # the plate to reach the breaker, then turn east to the exposed relay.
    m.piece('sill', (-3840, -3564, 8352, 8440), deck, 124, 'pad', 'panel')
    plate = m.piece('powerLift', (-3912, -3564, 8440, 8704), deck-100, 124, 'lamp', 'panel')
    breaker = m.console('breaker', -3760, 8272, deck+124)
    m.when(stand(plate), then=[move(plate, z=100, ticks=20)])
    cover = m.piece('relayCover', (-3464, -3336, 8544, 8704),
                    deck+124, 192, 'pad', 'panel')
    relay = m.console('relay', -3400, 8624, deck-168)
    m.when(stand(plate), press(breaker), then=[
        move(breaker, z=-168, ticks=14), after(15, hide(breaker)),
        after(6, move(cover, z=208, ticks=18)), after(25, hide(cover)),
        after(12, move(relay, z=292, ticks=20))])
    assert level.actors[123]['name'] == 'pwrrckt1'
    m.group('rockets', [level.add(123, [(-3760, 8272, -21880)], here=False)])
    m.when(press(breaker), press(relay), then=[
        move(relay, ticks=14), after(15, hide(relay)), after(16, wake('rockets'))])
    return m


def _garden(level):
    # The opening walk locks the controls until the lower pier has closed.
    # Cross the west rail just before the bridge's first flower post.
    walk = 128
    m = Mission({('pad', GROUND): 141, ('lamp', GROUND): 1426,
                 ('stone', GROUND): 572, ('cap', GROUND): 509}, floor=None)
    for i in range(3):
        x = -7616-96*i
        m.piece(f'step{i}', (x-96, x, -9984, -9728), 0, 32*(i+1), 'pad', 'stone')
    m.piece('porch', (-8576, -7936, -9984, -9408), 0, walk, 'pad', 'stone')
    control = m.console('pier', -8256, -9512, walk)

    # Even an early jump lands on a solid lower deck. Raise the far span
    # first, so the near end only becomes level once the way back is clear.
    lift = []
    for i in range(4):
        x = -8576-384*i
        slab = m.piece(f'span{i}', (x-384, x, -9984, -9584),
                       -96, 96, 'pad', 'stone')
        lift.append(after((3-i)*12, move(slab, z=walk, ticks=26)))
    m.when(press(control), then=lift)
    m.piece('landing', (-10880, -10112, -9984, -9584), 0, walk, 'pad', 'stone')
    for name, y in [('south', -10016), ('north', -9584)]:
        m.piece(name, (-10880, -8576, y, y+32), -16, 304, 'cap', 'stone')
    m.piece('end', (-10912, -10880, -10016, -9552), 0, 288, 'cap', 'stone')

    latch = m.console('cache', -10776, -9784, walk)
    assert level.actors[131]['name'] == 'pwrrckt1'
    assert level.actors[133]['name'] == 'pwrbacta'
    m.group('supplies', [level.add(src, [(x, -9784, FLOOR+walk+12)], here=False)
                         for src, x in [(131, -10432), (133, -10200)]])
    m.when(press(control), press(latch), then=[move(latch, z=-168, ticks=16),
                                               after(17, hide(latch)), after(17, wake('supplies'))])

    # From the far bank, vault the parapet west of the tank. Leave the
    # channel beside the broken bridge and the water below it unobstructed.
    deck = 224
    floor = m.piece('sluice', (-9344, -8000, -8832, -7424), deck-160, 160, 'pad', 'stone')
    for i, x in enumerate((-9344, -8064)):
        m.piece(f'edge{i}', (x, x+64, -8832, -7424), deck, 240, 'cap', 'stone')
    m.piece('back', (-9280, -8064, -8832, -8768), deck, 512, 'cap', 'stone')
    gate = m.piece('grille', (-9280, -8064, -7552, -7488), deck-512, 512, 'cap', 'stone')
    # XY alone also catches swimmers. Wait for a landing inside the grille.
    release = [move(gate, z=512, ticks=18)]
    guards = []
    assert level.actors[10]['name'] == 'baron'
    for i, x in enumerate((-9056, -8288)):
        hood = m.piece(f'hood{i}', (x-144, x+144, -8768, -8480), deck, 320, 'cap', 'stone')
        delay = 12+i*10
        release.extend([after(delay, blast(x, -8472, deck+160)),
                        after(delay, move(hood, z=-328, ticks=16)), after(delay+17, hide(hood))])
        guards.append(level.add(10, [(x, -8624, FLOOR+deck+12)], here=False, facing=0))
    m.group('sentries', guards, keep=(-9280, -8064, -8768, -7552))
    m.when(enter((-9280, -8064, -8768, -7808)), stand(floor),
           then=[*release, after(40, wake('sentries'))])
    assert level.actors[144]['name'] == 'pwrthrm1'
    m.group('charges', [level.add(144, [(-8672, -8624, FLOOR+deck+12)], here=False)])
    m.when(dead('sentries'), then=[move(gate, ticks=18), after(19, hide(gate)), wake('charges')])
    return m


def _swamp(level):
    # The eastern edge of the starting shoal, inside the bank at x=13568.
    # Both arms stay raised so the player can retrace the bend to the shoal.
    shoal = -25856 - FLOOR
    m = Mission({('moss', GROUND): 608, ('bark', GROUND): 103,
                 ('rock', GROUND): 265}, floor=None)
    plate = m.piece('float', (12032, 12480, -16352, -15904), shoal-192, 224, 'moss', 'bark')
    span = m.piece('raft', (12480, 12928, -16320, -15936), shoal-320, 192, 'rock', 'bark')
    bend = m.piece('bend', (12928, 13376, -16352, -15904), shoal-320, 192, 'moss', 'bark')
    m.when(stand(plate), then=[move(plate, z=128, ticks=24),
                               move(span, z=288, ticks=24), move(bend, z=288, ticks=24)])
    rise = []
    for i in range(3):
        y = -15904 + 320*i
        log = m.piece(f'log{i}', (12960, 13344, y, y+320), shoal-320, 192, 'rock', 'bark')
        rise.append(after(8*i, move(log, z=288, ticks=20)))
    m.when(stand(bend), then=rise)
    end = m.piece('nest', (12864, 13440, -14944, -14368), shoal-256, 416, 'moss', 'bark')
    assert level.actors[204]['name'] == 'pwrgball'
    m.group('cache', [level.add(204, [(13152, -14512, FLOOR+shoal+172)], here=False)])
    m.when(stand(end), then=[wake('cache')])
    return m


def _gunga(level):
    # Along the south wall of the entrance bubble, clear of the centre disc.
    deck = -20096 - FLOOR
    m = Mission({('pad', GROUND): 1553, ('lamp', GROUND): 2641,
                 ('east', GROUND): 1064, ('west', GROUND): 1063,
                 ('shell', GROUND): 2636}, floor=None)
    # Let the opening scene finish before the first switch rises.
    east = m.console('ebb', -14720, -6592, deck-168)
    foot = m.piece('foot', (-14784, -14656, -6656, -6528), deck-192, 24, 'shell', 'lamp')
    m.when(start(), then=[after(370, move(p, z=192, ticks=20)) for p in (east, foot)])
    west = m.console('flood', -15488, -6592, deck-168)
    stem = m.piece('stem', (-15552, -15424, -6656, -6528), deck-288, 120, 'shell', 'lamp')
    wave = []
    for i, material in enumerate(('east', 'pad', 'pad', 'west')):
        x = -14592-256*i
        leaf = m.piece(f'leaf{i}', (x-256, x, -6528, -6272),
                       deck-120, 144, material, 'lamp')
        if i:
            wave.append(after(5*(i-1), move(leaf, z=i*32, ticks=15)))
    # The stairs stay open on timeout. Each new press restarts the clock.
    m.when(press(east), then=[*wave, after(10, move(west, z=288, ticks=24)),
                              after(10, move(stem, z=288, ticks=24))])
    open_fan = [
        move(east, ticks=18), move(west, ticks=18),
        move(foot, ticks=18), move(stem, ticks=18),
        after(19, hide(foot)), after(19, hide(stem)),
        after(19, hide(east)), after(19, hide(west)),
        after(20, move('leaf2', z=96, ticks=12)),
        after(24, move('leaf1', z=96, ticks=16)),
        after(28, move('leaf0', z=96, ticks=20)),
        after(12, camera((-14800, -6000, deck+720), (-15192, -6470, deck+124), 65))]
    for i, height in enumerate((208, 144, 80, 144, 208)):
        x = -15584+192*i
        rib = m.piece(f'rib{i}', (x, x+192, -6656, -6528),
                      deck-height-296, height, 'shell', 'lamp')
        open_fan.append(after(22+6*abs(i-2), move(rib, z=height+296, ticks=26)))
    m.when(sequence(east, west, 165), then=open_fan)
    return m


def _palace(level):
    # At the top of the first balcony the escort heads south. The two
    # controls sit in the dead end to the north, clear of the patrol route.
    deck = -21760 - FLOOR
    # These faces are seen from above. Use the palace equipment panels;
    # the original wall switch decal has a hole through its centre.
    m = Mission({('pad', GROUND): 549, ('lamp', GROUND): 596,
                 ('lid', GROUND): 3136, ('case', GROUND): 3520}, floor=None)
    east = m.console('east', -5200, 20416, deck)
    north = m.console('north', -5520, 20896, deck)
    locker = m.piece('locker', (-5616, -5440, 20328, 20504), deck, 144, 'lid', 'case')
    # A full-health arrival can still collect the rockets. Leave the bacta
    # available on the way back from the guards farther down the balcony.
    # Rocket 242 runs a story script that can replace it with another pickup.
    # Both donors here use the ordinary idle item script.
    assert level.actors[165]['name'] == 'pwrrckt1' and level.actors[243]['name'] == 'pwrbacta'
    assert level.actors[165]['script'] == level.actors[243]['script'] == 0
    m.group('supplies', [level.add(src, [(x, 20416, -21748)], here=False)
                         for src, x in ((165, -5528), (243, -5200))])
    m.when(sequence(east, north, 150), then=[
        move(east, z=-168, ticks=14), after(15, hide(east)),
        after(6, move(locker, z=-152, ticks=14)), after(21, hide(locker)),
        after(22, wake('supplies')),
        # Face back along the balcony as the locker retracts. Both pickups
        # are behind the player when the second switch is pressed.
        camera((-5320, 20110, deck+500), (-5368, 20572, deck+75), 55)])
    return m


def _espa(level):
    # The grate on the market ramp starts both parts of the freight lift.
    # They keep cycling so the player can try again after missing a ride.
    street = -26112 - FLOOR
    m = Mission({('grate', GROUND): 1392, ('rim', GROUND): 1092,
                 ('deck', GROUND): 1916, ('support', GROUND): 1451}, floor=None)
    lift = m.piece('freightLift', (-3584, -3328, -8952, -8704),
                   street+384, 24, 'grate', 'rim')
    # The returning section slides between the vent cap at 952 and the
    # underside of the fixed deck at 1060. Step off west of the pipes.
    tongue = m.piece('tongue', (-4352, -3968, -8952, -8704),
                     street+1024, 32, 'grate', 'rim')
    m.piece('catwalk', (-4864, -3968, -8952, -8704),
            street+1060, 20, 'deck', 'rim')
    for i, x in enumerate((-4752, -4432)):
        m.piece(f'joist{i}', (x-32, x+32, -8864, -8800),
                street+512, 548, 'deck', 'support')
    m.shuttle(lift, z=648, period=48, pause=64)
    m.shuttle(tongue, x=384, period=48, pause=64)
    m.when(stand(lift), then=[run(lift), run(tongue)])
    return m


def _assault(level):
    # West of the starting aisle. A missed jump lands on the original floor.
    deck = -22272 - FLOOR
    m = Mission({('pad', GROUND): 566, ('lamp', GROUND): 570,
                 ('grate', GROUND): 639, ('steel', GROUND): 190}, floor=None)
    # Guards 41 and 45 run directly across the hoist. Recess the assembly,
    # keeping only the shallow control between their path and the wall.
    apron = m.piece('apron', (-17216, -16928, -18000, -17744), deck-168, 160, 'grate', 'steel')
    control = m.console('hoist', -17072, -17712, deck, half_depth=32)
    m.when(enter((-17500, -16864, -18304, -17664)), then=[move(apron, z=40, ticks=12)])
    lift = [move(apron, z=168, ticks=24), move(control, z=160, ticks=24),
            camera((-17112, -18540, deck+566), (-17440, -17848, deck+168), 49)]
    for i in range(3):
        x = -17216-128*i
        span = m.piece(f'tread{i}', (x-128, x, -18000, -17696),
                       deck-168, 160, 'grate', 'steel')
        lift.append(after(i*9, move(span, z=168, ticks=24)))
    latch = m.piece('latch', (-17760, -17600, -18000, -17696), deck-168, 160, 'pad', 'steel')
    bay = m.piece('bay', (-17952, -17760, -18000, -17696), deck-168, 160, 'grate', 'steel')
    shutter = m.piece('shutter', (-17952, -17760, -18000, -17696),
                      deck-264, 256, 'lamp', 'steel')
    m.when(stand(apron), press(control), then=[*lift, move(bay, z=168, ticks=18),
           move(latch, z=168, ticks=18), move(shutter, z=424, ticks=23)])
    assert level.actors[186]['name'] == 'pwrrckt1'
    m.group('rockets', [m.pickup(level, 186, (-17856, -17848, -22100))])
    m.when(press(control), stand(latch), then=[move(shutter, ticks=18),
                                              after(19, hide(shutter)), after(20, wake('rockets'))])
    # The corridor leads into the escort scene. Clear the route even if
    # the player starts the lift but leaves without opening the shutter.
    retract = []
    for piece in m.pieces:
        retract.extend([move(piece, z=-168 if piece == control else 0, ticks=18),
                        after(19, hide(piece))])
    m.when(enter((-20000, -12000, -16640, -15000)), then=retract)
    return m


AUTHORS = {'FEDSHIP': _ship, 'SWAMP': _swamp, 'GUNGA': _gunga, 'GARDEN': _garden,
           'QUEEN': _palace, 'ESPA': _espa, 'ASSAULT': _assault}


def build(name, level):
    """Call after squad upgrades and campaign additions, before Level.finish()."""
    author = AUTHORS.get(name)
    if author:
        return author(level).text()
