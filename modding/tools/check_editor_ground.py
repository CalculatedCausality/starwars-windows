"""Check editor faces against fixed game coordinates on the extracted maps."""
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from edit_mission import spawn_points, terrain


def check(name, probes):
    data = (Path(__file__).resolve().parents[1] / 'extracted' / f'{name}.LVL').read_bytes()
    faces, _ = terrain(data, name)
    for spawn, expected, floor, kind in probes:
        if spawn is None:
            point = struct.unpack_from('<3h', data, 0x2c)
        else:
            point = spawn_points(data, f'group probe {spawn}')[spawn]
        assert point == expected, (name, point, expected)
        x, y, _ = point
        # Each probe lies on a full, flat cell (ASSAULT starts at a corner).
        corners = {(x // 256 * 256 + dx, y // 256 * 256 + dy, floor)
                   for dx in (0, 256) for dy in (0, 256)}
        assert any(z == floor and material == kind and set(vertices) == corners
                   for z, material, *vertices in faces), (name, point, floor, kind)
        print(name, point, 'ground', floor, 'material', kind)


if __name__ == '__main__':
    check('SWAMP', [(None, (11776, -16128, -25600), -25856, 608)])
    check('GUNGA', [(None, (-14720, -5760, -20224), -20096, 1553)])
    check('BIGCITY', [(None, (-11136, -10880, -9165), -9240, 94),
                      (12, (-128, -15232, -29440), -29440, 967)])
    check('ASSAULT', [(None, (-16640, -18432, -22272), -22272, 36)])
