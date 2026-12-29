"""Expand the finished BATTLE level for play and population benchmarks."""
from level import Level
from level_names import BATTLE_VARIANTS

LARGE_COUNTS = tuple(int(name.removeprefix('BATTLE')) for name in BATTLE_VARIANTS)


def _place(level, src, name, side, x, flank, dy):
    # Only single-waypoint active infantry. Never copy the transport
    # or reindex its byte-sized passenger links.
    a = level.actors[src]
    at = a['at']
    if (a['name'] != name or not a['flags'] & 1 or a['way'] != 1
            or level.g[at+24] != side or any(level.g[at+0x24:at+0x34])):
        raise ValueError(f'unexpected troop template {src}')
    level.add(src, [(x, -10240 + flank*dy, -24576)])


def _regiments(level):
    # Mirror the wings. Stagger adjacent files by half a pitch: guards
    # (radius 51) have 106 between centres, even across files.
    for flank in (-1, 1):
        # 290 guards beyond the old ranks, leaving the outer sling free.
        for file in range(21):
            for row in range(5 if file >= 16 else 0, 15):
                _place(level, 0, 'gunggrd', 1, -3370 - 92*file, flank, 1800 + 106*row + 53*(file % 2))
        # Reserves west of the player's x=-5400 lane. Odd total: one
        # extra southern guard, furthest from the original deployment.
        for file in range(6):
            rows = 26 if file < 5 else (25 if flank < 0 else 24)
            for row in range(rows):
                _place(level, 0, 'gunggrd', 1, -5620 - 92*file, flank, 556 + 106*row + 53*(file % 2))

        # 444 rifles per wing including an officer per 5x5 platoon.
        # Cycle the wing's four quiet scripts, never the speaking leader.
        for file in range(30):
            for row in range(14 if file % 5 == 4 else 15):
                src = (130 if flank < 0 else 195) + 16*((file//5 + row//5) % 4)
                command = file % 5 == row % 5 == 2
                _place(level, src + (5 if command else 0), 'baroncom' if command else 'baron',
                       2, -2900 + 100*file, flank, 1860 + 102*row + 51*(file % 2))
    return level.finish()


def population(raw, count):
    level = Level(raw)
    if len(level.table) != 271 or not (271 <= count <= 1024 or count == 2048):
        raise ValueError('expected the 271-spawn BATTLE layout')
    if count == 2048:
        return _regiments(level)
    # field.py: flat prop-free wings, clear of central rocks, player,
    # original ranks (|dy| <= 1696) and launchers at (-5170, ±1930).
    # Alternate teams and flanks; smaller runs use the same first ranks.
    for row in range(11):
        for depth in range(18):
            for flank in (-1, 1):
                for side, x in ((1, -3490 - 144*depth), (2, -2820 + 144*depth)):
                    if len(level.table) == count:
                        return raw if count == 271 else level.finish()
                    dy = 2000 + 136*row
                    if abs(x + 5170) < 240 and dy < 2170:
                        continue
                    src = 0 if side == 1 else (130 if flank < 0 else 195)
                    _place(level, src, 'gunggrd' if side == 1 else 'baron', side, x, flank, dy)
    raise ValueError('deployment area full')
