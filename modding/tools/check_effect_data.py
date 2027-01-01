"""Compare native effect sections with the original EU readers' inputs."""
from pathlib import Path
from struct import pack, unpack
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "web"))
import effect_data

source = (root / "disc/SLES_020.34").read_bytes()


def read(address, size):
    start = (address & 0xffffff) - 0xf800
    return source[start:start + size]


def picture(index):
    return read(0x79018 + index * 24, 20)


def mesh(address):
    xyz, n, palette, faces, count = unpack("<5I", read(address, 20))
    colors = unpack(f"<{n}I", read(palette, n * 4))
    return (read(xyz, n * 4) + b"".join(pack("<I", c & 0xffffff) for c in colors)
            + read(faces, count * 4))


shapes = bytearray()
for face in range(5):
    record = read(0x7ac10 + 20 * face, 20)
    material, = unpack("<I", record[:4])
    shapes += read(material, 4) + record[4:]

drop = read(0x7919c + 7 * 24, 10)
expected = {
    "FFAC": bytes(shapes), "FBOX": read(0x7abd0, 64),
    "FSTP": read(0x7ab88, 56), "FGRV": read(0x792ac, 8),
    "FLIF": drop[4:8], "FSCL": drop[8:], "FDRP": picture(unpack("<I", drop[:4])[0]),
    "FSTK": mesh(0x79f98), "FMSL": mesh(0x7a070),
    "FSIZ": read(0x78a90 + 0x40, 2), "FCOL": read(0x78a90 + 0x48, 8),
    "FCRV": read(0x7a084, 36), "FPIC": b"".join(picture(i) for i in [13, 14, 15, 6, 7]),
    "FKND": b"".join(read(0x789e0 + i * 88, 88) for i in range(18)),
    "FSIN": read(0x7b068, 1024),
}
actual = effect_data.sections(source)
assert actual.keys() == expected.keys()
for tag, data in expected.items():
    assert actual[tag] == data, tag
assert actual["FMSL"][29 * 4:30 * 4] == b"\xac\x9f\x07\x00"
print(f"{len(actual)} native effect sections match EU records, including all presets and fin RGB")
