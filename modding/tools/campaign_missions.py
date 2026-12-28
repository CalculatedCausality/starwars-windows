"""Optional encounters in the extracted campaign rooms. All spawns start asleep."""
from field import FLOOR
from front_terrain import GROUND
from mission import Mission, after, blast, dead, hide, move, press, wake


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
    return m


def build(name, level, out):
    """Call after squad upgrades and campaign additions, before Level.finish()."""
    author = {'FEDSHIP': _ship, 'GARDEN': _garden}.get(name)
    if author:
        mission = author(level)
        (out / f'{name}.MIS').write_text(mission.text(), encoding='ascii')
