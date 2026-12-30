"""Optional ASSAULT tripod for custom maps. BATTLE variants use BATTLE's pair.

NAME.TPD: 12 little-endian uint32s followed by a fixed 2,832-byte payload.
  0 magic b'TPD1', 4 old vertex base V, 8 old face base F, 12 pool end E,
 16 old model count, 20 old model table offset, 24 checksum LVL[V:E],
 28 checksum old model pointer table, 32 checksum original VRM,
 36 checksum NAME.TRIPOD.VRM, 40 checksum payload, 44 reserved zero.
Checksums are edCheck (32-bit FNV-1a). Match bases, model count/table and
checksums before append. Script count/table are always from the current LVL.

Append at aligned EOF: copy LVL[V:E] to P, then append payload at A:
  0 points (832), 832 faces (1416), 2248 kind (116), 2364 parts (168),
  2532 bones (192), 2724 animation (36), 2760 keys (24), 2784 script (40+8 pad).
Add A to payload u32 fields at 2308,2316,2328,2752,2756,2788,2792.
Append old model table + u32(A+2248), then current script table + u32(A+2784).
Update LVL header at 0 with P,P+F-V; at 24 and 32 with incremented counts
and new table offsets. No actor edits. Place actor separately (ASSAULT 120).
"""
from pathlib import Path
from struct import pack, pack_into, Struct, unpack_from

from models import kinds, pages, word
from script_compiler import compile_script


MAPS = ('CANYON', 'RELAY', 'BATTLE')
HEADER = Struct('<4s11I')
KIND, PARTS, BONES, ANIM, SCRIPT, SIZE = 2248, 2364, 2532, 2724, 2784, 2832
RELOC = {KIND+60: ANIM, KIND+68: PARTS, KIND+80: BONES,
         ANIM+28: ANIM+36, ANIM+32: ANIM+36, SCRIPT+4: SCRIPT+36, SCRIPT+8: SCRIPT+36}
IDLE = compile_script('RUN_STATE\nstate st\nEND\nstate de\nEND')


def checksum(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


def pool_end(level):
    # BATTLE interleaves guard and transport vertices and polygons. Keep
    # both bases at their original distance and copy through the last use.
    v, f = unpack_from('<II', level)
    end = f
    for k in kinds(level):
        count, start = unpack_from('<II', level, k+64)
        for at in range(start, start+24*count, 24):
            x, n, _, y, polygons, quads = unpack_from('<HBBHBB', level, at)
            end = max(end, v+4*x+((6*n+3) & ~3), f+4*y+12*polygons+4*quads)
    return end


def _materials(vrm, donor, ids):
    """Copy just the pages addressed by the selected textures and their palettes."""
    src = pages(donor)
    pages_dst = pages(vrm)
    free = iter(x for x in range(960, -1, -64) if x not in pages_dst)
    mapped = {}
    data = bytearray()

    def page(old):
        if old not in mapped:
            # Native readMaterials has its own 16 slots, independent of screen VRAM.
            x = next(free, None)
            if x is None:
                raise ValueError('No free native VRM page')
            start = src[old * 64]
            data.extend(pack('<II', x, 256))
            data.extend(donor[start:start + 32768])
            mapped[old] = x // 64
        return mapped[old]

    end = 4 + word(vrm, 0)
    out = bytearray(vrm[:end])
    indices = {}
    for i in sorted(ids):
        assert 8 * i < word(donor, 0)
        clut, tex, window = unpack_from('<HHI', donor, 4 + 8 * i)
        assert 256 <= clut >> 6 < 512 and 16 <= tex < 32
        clut = (clut & ~60) | (page((clut >> 2) & 15) << 2)
        tex = (tex & ~15) | page(tex & 15)
        indices[i] = (len(out) - 4) // 8
        assert indices[i] < 1024
        out.extend(pack('<HHI', clut, tex, window))
    pack_into('<I', out, 0, len(out) - 4)
    out.extend(pack('<I', len(pages_dst) + len(mapped)))
    out.extend(vrm[end + 4:])
    out.extend(data)
    return bytes(out), indices


def _geometry(src, parts, points, faces):
    """Append ordinary textured parts. Pool references are unsigned word offsets."""
    vertices, polygons = unpack_from('<II', src)
    materials = {}
    for p in range(0, len(parts), 24):
        x, n, base, f, count, quads, shiny = unpack_from('<HBBHBB6xH', parts, p)
        assert not shiny and base == 2 and n and count
        pack_into('<H', parts, p, len(points) // 4)
        pack_into('<H', parts, p + 4, len(faces) // 4)
        start = vertices + 4 * x
        end = start + ((6 * n + 3) & ~3)
        assert end <= polygons
        points.extend(src[start:end])
        at = polygons + 4 * f
        for _ in range(count):
            what = word(src, at)
            quad = what >> 31
            assert not what & 0x20000000
            assert all(base <= i < base + n for i in src[at + 4:at + 7 + quad])
            materials[len(faces)] = (what >> 16) & 1023
            size = 12 + 4 * quad
            faces.extend(src[at:at + size])
            at += size
            quads -= quad
        assert quads == 0
    return materials


def _animations(src, anim, count, bones, out):
    """Keep track metadata and relative bone keys; omit all donor sound records."""
    table = len(out)
    out.extend(src[anim:anim + 36 * count])
    for i in range(count):
        a = anim + 36 * i
        seq = word(src, a + 32)
        end = word(src, a + 36 + 28) if i + 1 < count else anim
        assert seq == word(src, a + 28) + 28 * word(src, a + 20)
        assert seq < end <= anim and src[seq] == bones
        mask = word(src, seq + 4)
        assert 0 < mask < 1 << bones
        n = mask.bit_count()
        cursor = seq + 12 + 4 * ((n + 1) // 2)
        for offset in unpack_from(f'<{n}H', src, seq + 12):
            assert seq + offset * 4 == cursor <= end - 8
            times = src[cursor] & 127
            assert times
            cursor += 8 + 4 * (times - 1) * (src[cursor + 4] >> 6).bit_count()
        assert cursor == end
        # load.c relocates both pointers even with zero sound events.
        pack_into('<4I', out, table + i * 36 + 20, 0, 0, len(out), len(out))
        out.extend(src[seq:end])
    return table


def supplement(level, vrm, src, textures):
    if not __debug__:
        raise RuntimeError('Tripod checks require Python without -O')
    actor = word(src, word(src, 336)+4*120)
    k = kinds(src)[11]
    assert src[actor+65] == 11 and src[k:k+11] == b'tripod.baf\0'
    count, anim, n, p, extra, m, r = unpack_from('<h6I', src, k+58)
    assert (count, n, extra, m) == (1, 7, 0, 8)
    bones = src[r:r+24*m]
    assert set(bones[2::24]) >= {24, 25, 26, 27}

    v, f = unpack_from('<II', level)
    end = pool_end(level)
    assert v < f < end <= len(level) and not (v | f | end) & 3
    parts = bytearray(src[p:p+24*n])
    points, faces = bytearray(), bytearray()
    refs = _geometry(src, parts, points, faces)
    assert len(points) == 832 and len(faces) == 1416
    for at in range(0, len(parts), 24):
        x, y = unpack_from('<H2xH', parts, at)
        pack_into('<H', parts, at, x+(end-v)//4)
        pack_into('<H', parts, at+4, y+(end+len(points)-f)//4)
    assert set(refs.values()) == set(range(155, 164))
    augmented, ids = _materials(vrm, textures, set(refs.values()))
    for at, old in refs.items():
        pack_into('<I', faces, at, (word(faces, at) & ~0x3ff0000) | (ids[old] << 16))
    data = points + faces + src[k:k+116] + parts + bones
    table = _animations(src, anim, count, m, data)
    assert table == ANIM and len(data) == SCRIPT
    for field in (60, 68, 80):
        pack_into('<I', data, KIND+field, RELOC[KIND+field])
    data.extend(IDLE(SCRIPT) + bytes(8))
    models, offset = unpack_from('<II', level, 24)
    header = HEADER.pack(b'TPD1', v, f, end, models, offset, checksum(level[v:end]),
                         checksum(level[offset:offset+4*models]), checksum(vrm),
                         checksum(augmented), checksum(data), 0)
    return header + data, augmented


def build_tripod(ext: Path, out: Path):
    src = (ext / 'ASSAULT.LVL').read_bytes()
    textures = (ext / 'ASSAULT.VRM').read_bytes()
    for name in MAPS:
        level = (out / f'{name}.LVL').read_bytes()
        vrm = (out / f'{name}.VRM').read_bytes()
        patch, augmented = supplement(level, vrm, src, textures)
        (out / f'{name}.TPD').write_bytes(patch)
        (out / f'{name}.TRIPOD.VRM').write_bytes(augmented)


def parse_tripod(level, vrm, patch, augmented):
    """Check the supplement against the current edited LVL and the VRM pair."""
    if len(patch) != HEADER.size + SIZE or len(level) < 440:
        raise ValueError('Invalid tripod or level size')
    magic, v, f, end, n, t, pool, models, old, new, payload, reserved = HEADER.unpack_from(patch)
    data = patch[HEADER.size:]
    if (magic != b'TPD1' or reserved or not 440 <= v < f < end <= len(level)
            or not 0 < n < 256 or not 440 <= t <= len(level)-4*n
            or (v | f | end | t) & 3 or (v, f) != unpack_from('<II', level)
            or (n, t) != unpack_from('<II', level, 24)
            or pool != checksum(level[v:end]) or models != checksum(level[t:t+4*n])
            or old != checksum(vrm) or new != checksum(augmented)
            or payload != checksum(data)
            or any(word(data, at) != dest for at, dest in RELOC.items())):
        raise ValueError('Incompatible tripod supplement')
    return end, data


def append_tripod(level, vrm, patch, augmented):
    """Reference append; new model/script IDs are the two previous counts."""
    end, data = parse_tripod(level, vrm, patch, augmented)
    v, f = unpack_from('<II', level)
    n, t, count, scripts = unpack_from('<4I', level, 24)
    if not 0 < count < 256 or scripts & 3 or not 440 <= scripts <= len(level)-4*count:
        raise ValueError('Invalid or full script table')
    out = bytearray(level)
    out.extend(bytes(-len(out) % 4))
    pool = len(out)
    out.extend(level[v:end])
    base = len(out)
    out.extend(data)
    for field in RELOC:
        pack_into('<I', out, base+field, base+word(data, field))
    pack_into('<II', out, 0, pool, pool+f-v)
    for header, number, offset, entry in ((24, n, t, KIND), (32, count, scripts, SCRIPT)):
        pack_into('<II', out, header, number+1, len(out))
        out.extend(level[offset:offset+4*number])
        out.extend((base+entry).to_bytes(4, 'little'))
    return bytes(out)
