"""Convert supplied EU effect and crate records to native resource sections."""
from struct import unpack_from


def sections(source: bytes) -> dict[str, bytes]:
    def block(offset, size):
        data = source[offset:offset + size]
        if offset < 0 or len(data) != size:
            raise ValueError("Incomplete effect data")
        return data

    def mesh(offset, vertices, triangles):
        xyz, n, colors, faces, count = unpack_from("<5I", source, offset)
        if (n, count) != (vertices, triangles):
            raise ValueError("Unexpected effect mesh dimensions")
        if not all(0x80079000 <= p < 0x8007A100 for p in (xyz, colors, faces)):
            raise ValueError("Invalid effect mesh address")
        indices = block(faces - 0x8000F800, 4 * count)
        if any(v >= n for i, v in enumerate(indices) if i % 4 != 3):
            raise ValueError("Invalid effect mesh index")
        # drawShotModel takes the last missile fin colour from the low
        # three bytes of the following descriptor. Discard the address byte.
        palette = bytearray(block(colors - 0x8000F800, 4 * n))
        palette[3::4] = bytes(n)
        return block(xyz - 0x8000F800, 4 * n) + palette + indices

    def picture(index):
        if index >= 16:
            raise ValueError("Invalid effect picture")
        return block(0x69818 + 24 * index, 20)

    shapes = bytearray(block(0x6B410, 5 * 20))
    for i in range(0, len(shapes), 20):
        material, *corners = unpack_from("<5I", shapes, i)
        if material not in (0x8007ABC0, 0x8007ABC8) or max(corners) >= 8:
            raise ValueError("Invalid crate face")
        shapes[i:i + 4] = block(material - 0x8000F800, 4)
        if not shapes[i] & 0x80:
            raise ValueError("Missing crate flag")

    drop, = unpack_from("<I", source, 0x69A44)
    return {
        "FBOX": block(0x6B3D0, 8 * 8),
        "FFAC": bytes(shapes),
        "FSTP": block(0x6B388, 14 * 4),
        "FGRV": block(0x69AAC, 8),
        "FLIF": block(0x69A48, 4),
        "FSCL": block(0x69A4C, 2),
        "FDRP": picture(drop),
        "FSTK": mesh(0x6A798, 7, 10),
        "FMSL": mesh(0x6A870, 15, 20),
        "FSIZ": block(0x692D0, 2),
        "FCOL": block(0x692D8, 8),
        "FCRV": block(0x6A884, 9 * 4),
        "FPIC": b"".join(map(picture, (13, 14, 15, 6, 7))),
        "FKND": block(0x691E0, 18 * 88),
        "FSIN": block(0x6B868, 512 * 2),
    }
