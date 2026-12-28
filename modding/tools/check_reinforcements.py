"""Check the packed palace reinforcements against the original FINAL geometry."""
from pathlib import Path
from struct import unpack_from
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from level import Level
from map import World
from scripts import Level as Scripts


def size(level, actor):
    kind, = unpack_from('<I', level.g, level.u32(7) + 4*actor['model'])
    return unpack_from('<hh', level.g, kind + 0x28)


def inside(x, y, a, b, c):
    # LVL quads are triangle strips; either winding can occur.
    sides = [(q[0]-p[0])*(y-p[1]) - (q[1]-p[1])*(x-p[0])
             for p, q in ((a, b), (b, c), (c, a))]
    return sum(sides) != 0 and (min(sides) >= 0 or max(sides) <= 0)


def check():
    original = Level(Path('modding/extracted/FINAL.LVL').read_bytes())
    level = Level(Path('modding/built/FINAL.LVL').read_bytes())
    assert len(original.actors) == 246 and len(level.actors) == 274
    # The squad can replace ordinary combat scripts. Keep the story patrol,
    # all original routes and the complete block of original script data.
    assert level.actors[27]['script'] == original.actors[27]['script'] == 96
    scripts = Scripts(original.g).scripts
    assert Scripts(level.g).scripts[:len(scripts)] == scripts
    payload = slice(min(scripts), original.u32(3))
    assert level.g[payload] == original.g[payload]
    for a in original.actors:
        i = a['id']
        assert level.actors[i]['pos'] == a['pos'] and level.waypoints(i) == original.waypoints(i), i

    world = World(original.g)
    spawns = level.actors[len(original.actors):]
    cells = {(a['pos'][0]//256, a['pos'][1]//256) for a in spawns}
    near = {(x+i, y+j) for x, y in cells for i in (-1, 0, 1) for j in (-1, 0, 1)}
    faces = [(flags, points) for x, y, z, _, block in world.blocks()
             if (x//256, y//256) in near
             for _, flags, _, points in world.faces(x, y, z, block)]
    errors = []
    for actor in spawns:
        i = actor['id']
        x, y, z = actor['pos']
        radius, height = size(level, actor)
        assert radius > 0 and height > 0 and level.waypoints(i) == [actor['pos']], i
        floor = blocked = False
        for flags, points in faces:
            xs, ys, zs = zip(*points)
            if not flags & 0x8000000b and min(zs) == max(zs) == z:
                floor |= any(inside(x, y, *points[k:k+3]) for k in range(len(points)-2))
            # Conservative clearance against wall bounds over the whole body.
            if flags & 1 and min(zs) < z+height and max(zs) > z:
                dx = max(min(xs)-x, 0, x-max(xs))
                dy = max(min(ys)-y, 0, y-max(ys))
                blocked |= dx*dx + dy*dy < radius*radius
        if not floor or blocked:
            errors.append((i, actor['pos'], 'wall' if blocked else 'no floor'))
        for other in level.actors:
            if other['id'] >= i or not other['flags'] & 1:
                continue
            xx, yy, zz = other['pos']
            r, h = size(level, other)
            if z < zz+h and zz < z+height and (x-xx)**2+(y-yy)**2 < (r+radius)**2:
                errors.append((i, 'overlaps', other['id']))
    assert not errors, errors
    print('FINAL: all 28 reinforcements on clear floor; original paths and script data intact')


if __name__ == '__main__':
    check()
