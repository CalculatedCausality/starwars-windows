"""Build identical gun copies for the Wasm and Windows gameplay checks."""
from dataclasses import dataclass
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from level import Level
from tripod import append_tripod, checksum


@dataclass(frozen=True)
class Case:
    name: str
    edition: str
    actor: int
    position: tuple
    facing: int
    fire: str
    shift: int = 0


def custom_level(name, original, donor, vrm, patch, augmented):
    # Match edAddTripod: append the model and idle script, then the complete
    # EU donor record and a new spawn table. Keep the map's existing start.
    if len(donor) != 884116 or checksum(donor) != 0x267710e2 or Level(donor).record(120) != 358348:
        raise ValueError('Expected EU ASSAULT actor 120')
    level = Level(append_tripod(original, vrm, patch, augmented))
    x, y, z = struct.unpack_from('<3h', original, 0x2c)
    facing, = struct.unpack_from('<h', original, 0x36)
    if facing != 3072 or z != -24576:
        raise ValueError(f'{name}: check the approach and floor')
    position = (x + 112, y, z)
    model = level.u32(6) - 1
    script = level.u32(8) - 1
    actor = len(level.table)
    record = bytearray(donor[358348:358348+108])
    struct.pack_into('<h', record, 18, facing)
    record[64:66] = bytes((script, model))
    for offset in (68, 100):
        struct.pack_into('<3h', record, offset, *position)
    level.table.append(len(level.g))
    level.g.extend(record)
    edited = Level(level.finish())
    gun = edited.actors[actor]
    if (edited.actors[:-1] != level.actors or gun['name'] != 'tripod'
            or gun['script'] != script or gun['model'] != model
            or not edited.g[gun['at'] + 24] & 4 or gun['pos'] != position
            or edited.waypoints(actor) != [position]):
        raise ValueError(f'{name}: bad imported actor {gun}')
    return edited.g, Case(name, 'Bonus', actor, position, facing, 'm')


def assault_level(original, shift):
    level = Level(original)
    gun = level.actors[120]
    q = gun['at']
    if (gun['name'] != 'tripod' or not level.g[q + 0x18] & 4
            or struct.unpack_from('<h', level.g, q + 0x12)[0] != 1024
            or level.waypoints(120) != [gun['pos']]):
        raise ValueError(f'Unexpected ASSAULT gun: {gun}')
    x, y, z = gun['pos']
    y += shift
    if shift:
        for offset in (0x44, 0x64):  # spawn and its single waypoint
            struct.pack_into('<h', level.g, q + offset + 2, y)
    struct.pack_into('<3h', level.g, 0x2c, x + 112, y, z)
    struct.pack_into('<h', level.g, 0x36, 1024)
    return level.g, Case('ASSAULT', 'Base', 120, (x, y, z), 1024, 'm' if shift else 'A', shift)


if __name__ == '__main__':
    name, shift = sys.argv[1:]
    raw = sys.stdin.buffer
    def chunk():
        size, = struct.unpack('<I', raw.read(4))
        data = raw.read(size)
        assert len(data) == size
        return data
    data, case = (assault_level(chunk(), int(shift)) if name == 'ASSAULT'
                  else custom_level(name, *(chunk() for _ in range(5))))
    sys.stdout.buffer.write(data)
