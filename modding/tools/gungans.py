"""Arm the guard imported by models.add_guard and reuse its model for the squad."""
from pathlib import Path
from struct import pack_into
import carrier
import droids
import field
from mission import Mission, GROUND, after, bombard, camera, dead, hold, marked, say, shake, start, win


def army(level, positions, pack=Path(__file__).resolve().parents[1] / 'packs' / 'first-pack'):
    """Call after add_guard, with its position first. Return the squad's spawn IDs."""
    positions = list(positions)
    first = len(level.table) - 1
    at = level.record(first)
    if (level.g[at + 0x40:at + 0x42] != bytes((0, 35)) or not positions
            or level.waypoints(first) != [tuple(positions[0])]):
        raise ValueError('Expected the newly imported GARDEN guard at positions[0]')

    script = level.add_script((Path(pack) / 'gungan.script').read_text(encoding='utf-8'), {})
    level.set_script(first, script)
    # Spawn.what initializes both actor and body side. SET_SIDE addresses
    # another spawn and leaves body.side unchanged. Droids already target 1.
    level.g[at + 0x18] = 1
    level.g[at + 0x34] = 12  # SHOOT 8 reads shots[0], as in GUNGA script 71
    level.g[at + 1] |= 0x10  # ACTOR_LOOKS (0x1000): navigate around walls
    level.g[at + 6:at + 8] = (400).to_bytes(2, 'little')  # health: the imported guard's 20 lasts seconds
    return [first] + [level.add(first, [pos]) for pos in positions[1:]]


def battle(level, squad, brains, pack):
    """Populate the standalone battlefield, using Garden records only as templates."""
    z = field.FLOOR
    centre = field.START[1]
    guard = squad[-1]
    first = squad[0]
    fighters = []

    def deploy(i):
        pack_into('<hh', level.g, level.record(i) + 0x14, 20000, 24000)
        fighters.append(i)

    def upgraded(name):
        return next(a['id'] for a in level.actors if a['name'] == name
                    and level.g[level.record(a['id']) + 64] == brains[name])

    trooper, officer = upgraded('baron'), upgraded('baroncom')
    transport = carrier.load(level, Path(pack), trooper, centre, z)
    deploy(transport)

    # Leave a central aisle for the player. Re-form the existing squad
    # and its single-point routes before cloning the remaining spearmen.
    for row in range(7):
        x = -3480 - 150 * row
        gap = 224 + 96 * (row % 2)
        for flank in (-1, 1):
            for rank in range(8):
                pos = (x, centre + flank * (gap + 192 * rank), z)
                if squad:
                    i = squad.pop()
                    at = level.record(i)
                    for offset in (0x44, 0x64):
                        pack_into('<3h', level.g, at + offset, *pos)
                    pack_into('<h', level.g, at + 0x12, 3072)  # east
                else:
                    i = level.add(guard, [pos], facing=3072)
                deploy(i)

    # Each 4x4 platoon has its own two firing turns. Keep the seven states
    # and v4 timers used by squad.h. Only the first wing leader can shout.
    quiet = '\n'.join(line for line in droids.brain_source(pack).splitlines()
                      if not line.lstrip().startswith('SAY '))
    kit = dict(k0=1, k1=0, k2=1, k3=4, aim=9, death=6)  # both Garden rifles
    for wing, flank in enumerate((-1, 1)):
        for block in range(4):
            flag = 972 + wing * 8 + block * 2
            script = level.add_script(quiet.replace('970', str(flag)).replace('971', str(flag+1)), kit)
            if block == 0:
                lead = (-2976, centre + flank * 1008, z)
                deploy(level.add(officer, [lead], script=script if wing else brains['baroncom'],
                                 facing=1024, health=35))
            for row in range(4):
                depth = 4 * (block // 2) + row
                x = -2832 + depth * 144
                for column in range(4):
                    lane = 4 * (block % 2) + column
                    # Leave the carrier's fan-out (up to +/-312) and
                    # the rolling destroyers' outside lanes clear.
                    dy = 464 + lane * 150 + (depth % 2) * 75
                    command = row == 1 and column == 1
                    pos = (x, centre + flank * dy, z)
                    deploy(level.add(officer if command else trooper, [pos], script=script,
                                     facing=1024, health=35 if command else 20))

    # Hold the centre with a transport; leave its long nose a clear lane.
    # GARDEN 1 uses shot slot 0 = 9 (turret). The fly-by STAP and MTT
    # scripts have no weapons, so give them ordinary Federation bolts.
    source = (Path(pack) / 'battery.script').read_text(encoding='utf-8')
    rollers = level.add_script((Path(pack) / 'destroyer.script').read_text(), dict(reach=2304))
    for src, model, x, offsets, hp, shot, anim, reach in (
        (1, 'tank', -576, (-960, 960), 250, 8, 1, 4096),
        (128, 'stap', -1408, (-1312, 1312), 55, 1, 0, 3072),
        (118, 'destroyr', -1584, (-640, 640), 75, 2, 1, 2304),
        (118, 'destroyr', -1152, (-1696, 1696), 55, 2, 1, 2304),
    ):
        assert level.actors[src]['name'] == model
        script = rollers if model == 'destroyr' else level.add_script(
            source, dict(shot=shot, anim=anim, reach=reach))
        positions = [(x, centre + dy, z) for dy in offsets]
        if model == 'destroyr' and x == -1152:
            positions.extend((rear, centre + dy, z) for rear in (-736, -320) for dy in offsets)
        for pos in positions:
            i = level.add(src, [pos], script=script, facing=1024, health=hp)
            at = level.record(i)
            pack_into('<I', level.g, at, 0x21)  # present and firm
            if model == 'destroyr':
                level.g[at + 4] = int(x == -1152)  # wa: two sentries; mo: six outriders
            level.g[at + 5] = 0
            level.g[at + 0x18] = 8 if model == 'tank' else 2
            deploy(i)
    # Only the transport references other spawns. Rebase its passenger
    # slots before discarding the templates, and clear inherited links.
    for i in range(first, len(level.table)):
        at = level.record(i)
        level.g[at+0x1c:at+0x24] = bytes(8)
        level.g[at+0x50:at+0x62] = bytes(18)
        links = level.g[at+0x24:at+0x34]
        level.g[at+0x24:at+0x34] = bytes(j-first for j in links) if i == transport else bytes(16)
        if i not in fighters:
            pack_into('<hh', level.g, at+0x14, 0, 24000)
    level.table = level.table[first:]


def orders(level):
    """Fire-control plates shared by every deployment. Keep the player lane clear."""
    ids = field.Plain().ids
    m = Mission({(key, GROUND): ids[key] for key in ('cap', 'slate')}, floor=None)
    # Refer only to the common 271 placements. Do not wait for the passengers:
    # some never dismount if the player destroys the carrier early.
    for group, index, kind in (('northTank', 260, 'tank'), ('southTank', 259, 'tank'), ('carrier', 17, 'mtt')):
        actor = level.actors[index]
        if actor['name'] != kind or not actor['flags'] & 1 or actor['health'] <= 0:
            raise ValueError(f'Expected active {kind} at BATTLE spawn {index}')
        m.group(group, [index])
    y = field.CENTRE
    north = m.piece('north', (-4944, -4560, y+336, y+720), 0, 16, 'cap', 'slate')
    south = m.piece('south', (-4944, -4560, y-720, y-336), 0, 16, 'cap', 'slate')
    front = m.piece('forward', (-3376, -2928, y-224, y+224), 0, 16, 'cap', 'slate')
    m.when(start(), then=[say('Stand on either gold plate to target a tank')])
    for plate, target in ((north, 'northTank'), (south, 'southTank')):
        m.when(hold(plate, 36), then=[bombard(target), say('Tank marked. Stand on the other gold plate')])
    ready = (marked('northTank'), marked('southTank'))
    m.when(*ready, then=[say('Mark the carrier from the plate between the rocks')])
    m.when(*ready, hold(front, 60), then=[
        bombard('carrier'), say('Catapults firing. Fall back under the shields'),
        after(30, camera((-2420, y-1770, 910), (-690, y, 600), 42))])
    m.when(marked('carrier'), dead('northTank'), dead('southTank'), dead('carrier'), then=[
        say('Both tanks and the carrier destroyed'), shake(12),
        camera((-3050, y+2110, 1120), (-510, y, 630), 60),
        after(60, win())])
    return m.text()
