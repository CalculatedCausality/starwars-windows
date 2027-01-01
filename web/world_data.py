"""TPRW v1. Little endian, offsets absolute, CRC32 over reconstructed bytes.

Header, sorted directory, section references in member order, shared payload.
Each directory record stores name, size, CRC, first reference and count.
References store type, offset and length. Only terrain strips need interleaving.
"""
from pathlib import Path
import re
import struct
from zlib import crc32


HEADER = struct.Struct("<4s5I")
ENTRY = struct.Struct("<48s4I")
REF = struct.Struct("<4sII")


def _level(data):
    h = struct.unpack_from("<110I", data)
    world = h[5]
    if h[0] != 440 or not h[0] <= h[1] < world <= len(data)-28:
        raise ValueError("Invalid LVL pools")
    starts = {0: b"HEAD", h[0]: b"VERT", h[1]: b"FACE"}
    # Custom missions append records and relocate tables independently.
    # Split on changes of record type, retaining all gaps and obsolete data.
    for i, kind in ((6, b"MODL"), (8, b"SCRP"), (83, b"SPWN")):
        count, table = h[i:i+2]
        if not count or not 440 <= table <= len(data)-4*count:
            raise ValueError("Invalid LVL table")
        starts[table] = kind
        for offset, in struct.iter_unpack("<I", data[table:table+4*count]):
            if not 440 <= offset < len(data):
                raise ValueError("Invalid LVL record")
            starts[offset] = kind
    if h[2]:
        starts[h[3]] = starts[h[4]] = b"DLOG"
    for i in (86, 88, 106, 108):
        if h[i]:
            starts[h[i+1]] = b"AUXT"
    starts[world] = b"WRLD"
    base = world + 28
    starts[base] = b"GEOM"
    prev = base
    for delta, tag in zip(struct.unpack_from("<5I", data, world+8),
                          (b"DESC", b"MATL", b"ROWS", b"LITE", b"STAT")):
        if not prev <= base+delta <= len(data):
            raise ValueError("Invalid LVL terrain")
        prev = base+delta
        starts[prev] = tag
    start, tag = 0, b"HEAD"
    for pos, next_tag in sorted(starts.items()):
        if pos > len(data):
            raise ValueError("Invalid LVL section")
        if tag != next_tag:
            yield tag, data[start:pos]
            start, tag = pos, next_tag
    if start < len(data):
        yield tag, data[start:]


def _sections(name, data):
    if name.endswith(".LVL"):
        yield from _level(data)
    elif name.endswith(".RGB"):
        # Identical margins, logo and loading frame are stored just once.
        if len(data) != 320*256*3:
            raise ValueError("Invalid loading picture")
        for start, end in ((0, 23), (23, 161), (161, 256)):
            yield b"RGB3", data[start*960:end*960]
    elif name.endswith(".TPD"):
        if len(data) != 2880 or data[:4] != b"TPD1":
            raise ValueError("Invalid tripod patch")
        yield b"TPD1", data[:48]
        yield b"MODL", data[48:48+2784]
        yield b"SCRP", data[48+2784:]
    elif name.endswith(".VRJ"):
        stride = 2*struct.unpack_from("<H", data)[0]
        if stride <= 32 or len(data) != 4+256*stride:
            raise ValueError("Invalid VRJ strips")
        rows = range(4, len(data), stride)
        yield b"STRP", data[:4]
        yield b"PAGE", b"".join(data[i+32:i+stride] for i in rows)
        yield b"CLUT", b"".join(data[i:i+32] for i in rows)
    elif name == "ETITLE.VRM":
        yield b"TITL", data
    elif name == "TPAGE1.BTP":
        yield b"PAGE", data
    else:
        end = 4 + struct.unpack_from("<I", data)[0]
        if (end-4) % 8 or end > len(data)-4:
            raise ValueError("Invalid VRM descriptors")
        yield b"DESC", data[:end]
        if name == "FRONT.VRM":
            pos = end
            end += 4 + 512*struct.unpack_from("<I", data, pos)[0]
            yield b"CLUT", data[pos:end]
        pages, = struct.unpack_from("<I", data, end)
        if end+4+32776*pages > len(data):
            raise ValueError("Incomplete VRM pages")
        yield b"PCNT", data[end:end+4]
        end += 4
        for _ in range(pages):
            yield b"PAGE", data[end:end+32776]
            end += 32776
        if end < len(data):
            yield b"TAIL", data[end:]


def campaign_level(name, data):
    """Reconstruct the campaign from verified disc inputs, never from an install."""
    if name == "RACE":
        from restored_mos_espa import restore_race
        return restore_race(data)
    if name in ("BIGCITY", "FINAL"):
        from restored_moments import restore_bigcity, restore_finale
        return (restore_bigcity if name == "BIGCITY" else restore_finale)(data)
    return data


def convert(files: dict[str, Path], target: Path, *, campaign=False):
    entries = bytearray()
    refs = []
    offsets = {}
    length = 0
    for logical, path in sorted(files.items()):
        if logical.endswith(".MIS"):
            continue
        if len(logical) >= 48 or not re.fullmatch(
                r"modding/(built|extracted)/[A-Z0-9_]+(?:\.TRIPOD)?\.(LVL|VRM|VRJ|TPD|BTP|RGB)", logical):
            raise ValueError(f"Invalid world resource: {logical}")
        data = path.read_bytes()
        # Raw fixtures and older installations retain their own level bytes.
        if campaign and logical.startswith("modding/extracted/") and logical.endswith(".LVL"):
            data = campaign_level(Path(logical).stem, data)
        if not 0 < len(data) <= 16 << 20:
            raise ValueError(f"Invalid resource size: {logical}")
        first = len(refs)
        for tag, part in _sections(logical.rsplit("/", 1)[1], data):
            if not part:
                raise ValueError(f"Empty section: {logical}")
            if part not in offsets:
                offsets[part] = length
                length += len(part)
            refs.append((tag, offsets[part], len(part)))
        entries.extend(ENTRY.pack(logical.encode(), len(data), crc32(data), first, len(refs)-first))

    count = len(entries)//ENTRY.size
    base = HEADER.size + len(entries) + REF.size*len(refs)
    if not 0 < count <= 256 or len(refs) > 8192 or base+length > 0x7fffffff:
        raise ValueError("World archive outside format limits")
    for tag, offset, size in refs:
        entries.extend(REF.pack(tag, base+offset, size))
    with target.open("wb") as out:
        out.write(HEADER.pack(b"TPRW", 1, base+length, count, len(refs), crc32(entries)))
        out.write(entries)
        out.writelines(offsets)
