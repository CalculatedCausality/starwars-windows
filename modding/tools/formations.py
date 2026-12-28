"""Expand the finished BATTLE level for play and population benchmarks."""
from level import Level
from level_names import BATTLE_VARIANTS

LARGE_COUNTS = tuple(int(name.removeprefix('BATTLE')) for name in BATTLE_VARIANTS)


def population(raw, count):
    level = Level(raw)
    if len(level.table) != 271 or not 271 <= count <= 1024:
        raise ValueError('expected the 271-spawn BATTLE layout')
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
                    # Only single-waypoint active infantry. Never copy the
                    # transport or reindex its byte-sized passenger links.
                    src = 0 if side == 1 else (130 if flank < 0 else 195)
                    a = level.actors[src]
                    at = a['at']
                    if (a['name'] != ('gunggrd' if side == 1 else 'baron')
                            or not a['flags'] & 1 or a['way'] != 1
                            or raw[at+24] != side or any(raw[at+0x24:at+0x34])):
                        raise ValueError(f'unexpected troop template {src}')
                    level.add(src, [(x, -10240 + flank*dy, -24576)])
    raise ValueError('deployment area full')
