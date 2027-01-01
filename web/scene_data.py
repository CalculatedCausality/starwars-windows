"""Build native scene resources from the supplied EU data."""
import struct


def _haze(data: bytes) -> bytes:
    # Shared lists become consecutive rooms for each level. Resolve the
    # relative color references here, including overrides to black.
    headers = bytearray()
    rooms = bytearray()
    for h in range(0, 11 * 8, 8):
        rgb, bottom, slope, delta = struct.unpack_from("<3sBhh", data, h)
        if slope >= 0:
            raise ValueError("Invalid haze slope")
        count = 0
        p = h + 4 + delta
        while delta:
            if p < 88 or p % 4 or p + 4 > len(data):
                raise ValueError("Invalid haze room list")
            if not any(data[p:p+4]):  # final sentinel is only four bytes
                break
            if p + 8 > len(data):
                raise ValueError("Incomplete haze room")
            bounds, value = struct.unpack_from("<6sh", data, p)
            color = 0
            if value <= 0:
                address = p + 4 - value
                if address % 4 or address + 4 > len(data):
                    raise ValueError("Invalid haze color")
                color, = struct.unpack_from("<I", data, address)
            rooms.extend(struct.pack("<6sHI", bounds, max(value, 0), color))
            count += 1
            p += 8
        color = int.from_bytes(rgb, "little")
        headers.extend(struct.pack("<IhBB", color | 0x040404 if color else 0,
                                   slope, bottom, count))
    if len(rooms) != 47 * 12:
        raise ValueError("Unexpected haze room count")
    return bytes(headers + rooms)


def sections(source: bytes) -> dict[str, bytes]:
    def block(offset, size):
        data = source[offset:offset+size]
        if len(data) != size:
            raise ValueError(f"Incomplete scene data at {offset:#x}")
        return data

    def text(index):
        address, = struct.unpack_from("<I", source, 0x68844 + 4 * index)
        if not address and not index:
            return b""
        start = address - 0x8000f800
        if not 0 <= start < len(source):
            raise ValueError(f"Invalid text address {index}")
        end = source.index(b"\0", start, start + (64 if index < 196 else 160))
        return source[start:end]  # Latin-1; keep inventory line breaks

    labels = bytearray()
    for i in range(196):
        label = text(i)
        labels.extend(struct.pack("<64s", b"" if any(c < 32 for c in label) else label))
    art = bytearray()
    for picture, index in struct.iter_unpack("<HH", block(0x685a8, 34 * 4)):
        if not 196 <= index <= 223:
            raise ValueError(f"Invalid item text ID {index}")
        description = text(index)
        if not description or any(c < 32 and c != 10 for c in description):
            raise ValueError(f"Invalid item description {index}")
        art.extend(struct.pack("<I160s", picture, description))

    return {
        "SLBL": bytes(labels),
        "SART": bytes(art),
        "SHAZ": _haze(block(0x47890, 0x1e8)),
        "SCOL": block(0x77bbc - 0xf800, 21 * 4),
        "SMAP": block(0x785b8 - 0xf800, 256),
        "SLIT": block(0x79328 - 0xf800, 11 * 8),
        "SGLO": block(0x82480 - 0xf800, 128),
        "SFAL": block(0x72f00, 64),
    }
