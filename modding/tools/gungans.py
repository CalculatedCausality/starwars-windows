"""Arm the guard imported by models.add_guard and reuse its model for the squad."""
from pathlib import Path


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
    z = -24450
    guard = len(level.table) - 1                                # the last of the squad
    arrive = level.add(guard, [(-5400, -10240, z)], here=False)  # a spot, never made into a character
    exit_ = level.add_script((Path(pack) / 'exit.script').read_text(encoding='utf-8'), {})
    level.add(guard, [gate], script=exit_, others=[arrive], health=999)

    brains = {a['script'] for a in level.actors if a['name'] == 'baron'}
    droid = next(a['id'] for a in level.actors
                 if a['name'] == 'baron' and level.g[level.record(a['id']) + 0x40] not in brains)
    wheel = next(a['id'] for a in level.actors
                 if a['name'] == 'destroyr' and a['flags'] & 1 and not a['flags'] & 0x2000)
    for x in (-2300, -1700):
        for y in (-11200, -10700, -10200, -9700, -9200):
            level.add(droid, [(x, y, z)])
    for y in (-10700, -9700):
        level.add(wheel, [(-900, y, z)])
