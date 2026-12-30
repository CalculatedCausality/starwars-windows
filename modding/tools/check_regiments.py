"""Check the 2,048 deployment in memory: python3 -IB modding/tools/check_regiments.py"""
from collections import Counter
from math import hypot
from pathlib import Path
from struct import unpack_from
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import field
import gungans
from formations import population
from level import Level
from scripts import Level as Scripts


def check():
    built = Path(__file__).resolve().parents[1] / 'built'
    raw = (built / 'BATTLE.LVL').read_bytes()
    for count, name in ((271, 'BATTLE'), (512, 'BATTLE512'), (1024, 'BATTLE1024')):
        assert population(raw, count) == (built / f'{name}.LVL').read_bytes(), name

    data = population(raw, 2048)
    old, level = Level(raw), Level(data)
    assert len(level.table) == len(set(level.table)) == 2048
    assert level.table[:271] == old.table
    # Only the spawn count and table pointer may change in the original bytes.
    assert data[:332] == raw[:332] and data[340:len(raw)] == raw[340:]
    links = {i: data[t+36:t+52] for i, t in enumerate(level.table) if any(data[t+36:t+52])}
    assert links == {17: bytes(range(1, 17))}
    assert gungans.orders(level) == gungans.orders(old)
    assert sum(a['way'] for a in level.actors) == 2065
    assert Counter(data[t+24] for t in level.table) == {1: 1001, 2: 1045, 8: 2}

    added = level.actors[271:]
    for south, guards in ((True, 445), (False, 444)):
        wing = [a for a in added if (a['pos'][1] < field.CENTRE) == south]
        assert Counter(a['name'] for a in wing) == {'gunggrd': guards, 'baron': 426, 'baroncom': 18}
    scripts = Scripts(data)
    for script in {a['script'] for a in added}:
        steps, labels = scripts.steps(script)
        assert all(step[2] != 40 for step in steps), script  # no speech
        if script != old.actors[0]['script']:
            assert [steps[labels[k]][3] for k in (1, 3, 6)] == ['hu', 'sl', 'di']

    # Original passengers share positions. Check each addition against every
    # prior footprint, including all alternate waypoints in the base level.
    prior = []
    for a in level.actors:
        i = a['id']
        route = level.waypoints(i)
        kind, = unpack_from('<I', data, level.u32(7) + 4*a['model'])
        radius, = unpack_from('<h', data, kind + 0x28)
        if i >= 271:
            x, y, z = a['pos']
            dy = abs(y - field.CENTRE)
            assert a['flags'] & 1 and route == [a['pos']] and radius > 0, i
            assert data[a['at']+24] == (1 if a['name'] == 'gunggrd' else 2), i
            assert z == field.FLOOR and min(x+6144, 768-x, 3450-dy) > radius, i
            assert min(abs(x+5400)-128, dy-421, abs(y+6480)-180) > radius, i
            assert hypot(x+5170, min(abs(dy-660), abs(dy-1930))) > 240+radius, i
            assert hypot(x+4660, dy-1220) > 129+radius, i
            for u, v, rx, ry, _ in field.POSITIONS:
                assert abs(x-u) > rx+radius or abs(y-field.CENTRE-v) > ry+radius, i
            for u, v, r, j in prior:
                assert hypot(x-u, y-v) > radius+r, (i, j)
        prior.extend((u, v, radius, i) for u, v, _ in set(route + [a['pos']]))
    return data


if __name__ == '__main__':
    check()
    print('BATTLE2048 formation passed')
