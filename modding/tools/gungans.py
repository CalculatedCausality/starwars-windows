"""Arm the guard imported by models.add_guard and reuse its model for the squad."""
from math import dist
from pathlib import Path
from struct import pack_into, unpack_from
import carrier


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


def battle(level, gate, pack=Path(__file__).resolve().parents[1] / 'packs' / 'first-pack'):
    """The battle on the grass field (tools/field.py). A Gungan at `gate` sends the player there.
    Call after army(): the squad already stands on the field."""
    z = -24576
    centre = -10240
    landing = (-5400, centre, -24450)
    guard = len(level.table) - 1                                # the last of the squad
    squad = []
    while guard - len(squad) >= 0 and level.g[level.record(guard - len(squad)) + 65] == 35:
        squad.append(guard - len(squad))
    if not 1 <= len(squad) <= 12 or len(level.table) > 255:
        raise ValueError('Expected up to 12 guards and a byte-addressable landing spot')
    arrive = level.add(guard, [landing], here=False)
    exit_ = level.add_script((Path(pack) / 'exit.script').read_text(encoding='utf-8'), {})
    level.add(guard, [gate], script=exit_, others=[arrive], health=999)

    # Only the gate needs a byte-sized reference. The engine enumerates
    # independent spawns with a full count and stores their IDs as shorts.
    fighters = []

    def deploy(i):
        # Wake up together at the landing, not while the player approaches
        # the gate. Keep a margin for turning back during the fight.
        at = level.record(i)
        pos = unpack_from('<3h', level.g, at + 0x44)
        radius = int(dist(landing, pos)) + 256
        # The pursuing guards regroup at 4352; don't unload them first.
        far = 4864 if level.g[at + 65] == 35 else radius + 512
        pack_into('<hh', level.g, at + 0x14, radius, far)
        fighters.append(i)

    # Leave a central aisle for the player. Re-form the existing squad
    # and its single-point routes before cloning the remaining spearmen.
    for x, gap in ((-4416, 320), (-3968, 192)):
        for flank in (-1, 1):
            for rank in range(3):
                pos = (x, centre + flank * (gap + 416 * rank), z)
                if squad:
                    i = squad.pop()
                    at = level.record(i)
                    for offset in (0x44, 0x64):
                        pack_into('<3h', level.g, at + offset, *pos)
                    pack_into('<h', level.g, at + 0x12, 3072)  # east
                else:
                    i = level.add(guard, [pos], facing=3072)
                deploy(i)

    # Two staggered ranks, a command droid leading each wing. Use the
    # upgraded scripts, never the originals that advance the level.
    def upgraded(name):
        return next(a['id'] for a in level.actors if a['name'] == name
                    and level.g[level.record(a['id']) + 64] != a['script'])

    trooper, officer = upgraded('baron'), upgraded('baroncom')
    carrier.rig(level)
    # MAKE uses byte references. Reserve the cargo before the independent ranks.
    mounted = level.add_script((Path(pack) / 'rack.script').read_text(encoding='utf-8'), {})
    cargo = []
    for wave in range(3):
        for lane in (-156, -52, 52, 156):
            i = level.add(trooper, [(128 - carrier.RELEASE, centre + lane, z)], script=mounted,
                          here=False, facing=1024, health=20)
            assert i < 256
            pack_into('<hh', level.g, level.record(i) + 0x14, 0, 8192)
            cargo.append(i)
    transport = level.add_script((Path(pack) / 'carrier.script').read_text(encoding='utf-8'), {})
    i = level.add(40, [(128, centre, z)], script=transport, others=cargo, facing=1024, health=600)
    at = level.record(i)
    pack_into('<I', level.g, at, 0x21)
    level.g[at + 5] = 0
    level.g[at + 0x18] = 2
    deploy(i)
    for x, gap in ((-2304, 368), (-1984, 480)):
        for flank in (-1, 1):
            for rank in range(4):
                command = x == -2304 and rank == 0
                pos = (x, centre + flank * (gap + 304 * rank), z)
                deploy(level.add(officer if command else trooper, [pos], facing=1024,
                                 health=35 if command else 20))

    # Hold the centre with a transport; leave its long nose a clear lane.
    # GARDEN 1 uses shot slot 0 = 9 (turret). The fly-by STAP and MTT
    # scripts have no weapons, so give them ordinary Federation bolts.
    source = (Path(pack) / 'battery.script').read_text(encoding='utf-8')
    for src, model, x, offsets, hp, shot, anim, reach in (
        (1, 'tank', -576, (-960, 960), 250, 8, 1, 4096),
        (128, 'stap', -1408, (-1312, 1312), 55, 1, 0, 3072),
        (118, 'destroyr', -1584, (-640, 640), 75, 2, 1, 2304),
    ):
        assert level.actors[src]['name'] == model
        gun = source
        if model == 'destroyr':
            # Already deployed, unlike the rolling ship patrols. Use the
            # original GARDEN destroyer's SPECIAL 2 colour and drop it on death.
            gun = gun.replace('state wa\n', 'state wa\nSPECIAL 2 0 0 else armed\n:armed\n')
            gun = gun.replace('state di\n', 'state di\nSPECIAL 3 0 0 else down\n:down\n')
        script = level.add_script(gun, dict(shot=shot, anim=anim, reach=reach))
        for dy in offsets:
            i = level.add(src, [(x, centre + dy, z)], script=script, facing=1024, health=hp)
            at = level.record(i)
            pack_into('<I', level.g, at, 0x21)  # present and firm
            level.g[at + 5] = 0
            level.g[at + 0x18] = 8 if model == 'tank' else 2
            deploy(i)
    return fighters
