"""SLES-02034: add_guard borrows texture 18 until write_guard_vrm installs the originals."""
from copy import copy
from pathlib import Path
from struct import pack, pack_into, unpack_from
from level import Level


def word(b, at):
    return unpack_from('<I', b, at)[0]


def kinds(b):
    n, table = unpack_from('<2I', b, 24)
    return unpack_from(f'<{n}I', b, table)


# Both pools use unsigned 16-bit word offsets. The end of GARDEN is too far
# away, so move the first seven skeletons there and use their space for geometry.
POINTS = 96304
FACES = POINTS + 4 * (523 - 170)  # includes points shared with gngsold1
END = FACES + 4 * (1277 - 669)


def faces(b, parts):
    cursor = FACES
    for p in range(parts, parts + 19 * 24, 24):
        x, n, base, f, count, quads = unpack_from('<HBBHBB', b, p)
        assert base == 2 and n and count and not word(b, p + 12) >> 16
        assert POINTS <= word(b, 0) + 4 * x <= FACES - 6 * n
        assert word(b, 4) + 4 * f == cursor
        for _ in range(count):
            what = word(b, cursor)
            quad = what >> 31
            assert not what & 0x20000000  # no light sword streaks
            assert cursor + 12 + 4 * quad <= END
            assert all(base <= c < base + n for c in b[cursor + 4:cursor + 7 + quad])
            yield cursor, what
            cursor += 12 + 4 * quad
            quads -= quad
        assert quads == 0
    assert cursor == END


def add_guard(garden, gunga, pos=(13824, 1536, -24576)):
    """Return a Level. If passed a Level, extend it in place before relocate()."""
    if not __debug__:
        raise RuntimeError('Model checks require Python without -O')
    level = garden if isinstance(garden, Level) else Level(garden)
    b = level.g
    old = kinds(b)
    assert len(old) == 35 and unpack_from('<2I', b) == (440, 28880)
    assert kinds(gunga)[2] == 235656 and unpack_from('<2I', gunga) == (440, 18316)
    assert gunga[235656:235668] == b'gunggrd.baf\0'
    assert unpack_from('<h6I', gunga, 235656 + 58) == (20, 99116, 19, 69232, 0, 20, 69688)
    assert level.actors[76]['name'] == 'nguard'
    level.pad()
    start = len(b)
    stop = word(b, old[7] + 68)
    assert END <= stop == 100480
    b.extend(b[POINTS:stop])
    for k in old[:7]:
        for field in (68, 80):
            at = word(b, k + field)
            assert POINTS <= at < stop
            pack_into('<I', b, k + field, start + at - POINTS)

    b[POINTS:FACES] = gunga[440 + 4 * 170:440 + 4 * 523]
    b[FACES:END] = gunga[18316 + 4 * 669:18316 + 4 * 1277]
    parts = len(b)
    b.extend(gunga[69232:70168])
    for p in range(parts, parts + 456, 24):
        x, f = unpack_from('<H2xH', b, p)
        pack_into('<H', b, p, (POINTS - 440) // 4 + x - 170)
        pack_into('<H', b, p + 4, (FACES - 28880) // 4 + f - 669)
    for at, what in faces(b, parts):
        assert 16 <= (what >> 16 & 1023) <= 32
        pack_into('<I', b, at, (what & ~0x3ff0000) | (18 << 16))

    delta = len(b) - 91044
    b.extend(gunga[91044:99836])
    for a in range(99116 + delta, len(b), 36):
        seq = word(b, a + 32) + delta
        pack_into('<I', b, a + 20, 0)  # no sound events
        pack_into('<2I', b, a + 28, word(b, a + 28) + delta, seq)
    kind = len(b)
    b.extend(gunga[235656:235772])
    pack_into('<I', b, kind + 60, 99116 + delta)
    pack_into('<I', b, kind + 68, parts)
    pack_into('<I', b, kind + 80, parts + 456)
    pack_into('<2I', b, 24, 36, len(b))
    b.extend(pack('<36I', *old, kind))
    i = level.add(76, [pos], script=0, health=20)
    b[level.record(i) + 65] = 35

    # finish appends the spawn table. Keep the real Level open for build_pack.
    trial = copy(level)
    trial.g = b.copy()
    size, data = trial.finish()
    check_guard(data[:size], i)
    return level


def check_guard(b, i):
    """Re-read the finished LVL, including moved tables and bone key streams."""
    ks = kinds(b)
    assert len(ks) == 36 and all(440 <= k <= len(b) - 116 for k in ks)
    k = ks[35]
    count, anim, np, parts, _, nb, bones = unpack_from('<h6I', b, k + 58)
    assert (count, np, nb) == (20, 19, 20)
    assert bones == parts + 456 and bones + 480 == anim - 8072 and anim + 720 == k
    cursor = parts - (100480 - POINTS)
    assert cursor >= 672612
    for model in ks[:7]:
        n, p, _, m, q = unpack_from('<5I', b, model + 64)
        assert p == cursor and q == p + 24 * n
        cursor = q + 24 * m
    assert cursor == parts
    textures = {what >> 16 & 1023 for _, what in faces(b, parts)}
    assert textures in ({18}, set(range(297, 314)))
    for j in range(nb):
        parent, child, sibling, part = unpack_from('<4b', b, bones + 24 * j + 4)
        assert -1 <= parent < j and -1 <= part < np
        assert all(v == -1 or j < v < nb for v in (child, sibling))
    cursor = bones + 480
    for a in range(anim, k, 36):
        seq = word(b, a + 32)
        assert not word(b, a + 20) and word(b, a + 28) == cursor
        assert seq - cursor in (0, 28)  # at most one unused sound
        assert bones + 480 <= seq <= anim - 12 and seq % 4 == 0 and b[seq] == nb
        moves = word(b, seq + 4)
        assert 0 < moves < 1 << nb
        n = moves.bit_count()
        cursor = seq + 12 + 4 * ((n + 1) // 2)
        for offset in unpack_from(f'<{n}H', b, seq + 12):
            assert seq + 4 * offset == cursor <= anim - 8
            times = b[cursor] & 127
            assert times
            cursor += 8 + 4 * (times - 1) * (b[cursor + 4] >> 6).bit_count()
        assert cursor <= anim
    assert cursor == anim
    level = Level(b)
    actor = level.actors[i]
    assert actor['name'] == 'gunggrd' and actor['model'] == 35 and actor['script'] == 0
    assert level.record(i) + 108 <= len(b) and level.waypoints(i) == [actor['pos']]
    assert level.u32(8) > 0
    script = word(b, level.u32(9))
    assert unpack_from('<2H2I', b, script) == (4, 1, script + 28, script + 28)
    assert word(b, script + 28) == 2
    assert b[script + 12:script + 28] == b'\x01\x00id\x01\x89\0\0\xff\x01sh\xff\x8a\0\0'


def pages(vrm):
    """VRAM page x -> first pixel byte. Both files load only the y=256 bank."""
    at = 4 + word(vrm, 0)
    assert at + 4 + word(vrm, at) * 32776 == len(vrm)
    out = {}
    for p in range(at + 4, len(vrm), 32776):
        x, y = unpack_from('<II', vrm, p)
        assert y == 256 and x % 64 == 0 and x not in out
        out[x] = p + 8
    return out


def picture(vrm, offsets, i):
    """Decode a 4-bit PS1 texture window and CLUT into byte ranges, one per row."""
    assert 0 <= 8 * i < word(vrm, 0)
    clut, page, window = unpack_from('<HHI', vrm, 4 + 8 * i)
    assert page in (29, 30, 31) and window >> 20 == 0xe20
    mx, my = window & 31, window >> 5 & 31
    assert mx in (16, 24, 28, 30, 31) and my in (16, 24, 28, 30, 31)
    x = (window >> 10 & mx) * 4  # 8 pixels per unit, two pixels per byte
    y = (window >> 15 & my) * 8
    start = offsets[(page & 15) * 64] + y * 128 + x
    rows = [slice(p, p + (32 - mx) * 4) for p in range(start, start + (32 - my) * 1024, 128)]
    assert 256 <= clut >> 6 < 512
    pal = offsets[(clut & 63) // 4 * 64] + ((clut >> 6) - 256) * 128 + (clut & 3) * 32
    return rows + [slice(pal, pal + 32)]


def guard_vrm(garden, gunga):
    """Return GARDEN.VRM with entries 297..313. No changes to either input."""
    if not __debug__:
        raise RuntimeError('Texture checks require Python without -O')
    assert word(garden, 0) == 297 * 8 and word(gunga, 0) == 249 * 8
    src = pages(gunga)
    at = 4 + 297 * 8
    out = bytearray(garden[:at] + bytes(17 * 8) + garden[at:])
    pack_into('<I', out, 0, 314 * 8)
    dst = pages(out)
    assert set(dst) == {832, 896, 960}
    # Page 832 holds GARDEN palettes through y=298. Reserve y=320..415 for
    # aligned 32x32 tiles and 416..420 for palettes. VRJ is at y=0..255;
    # framebuffers, loading bar, menu CLUT and effects all end before x=576.
    lo, hi = dst[832] + 64 * 128, dst[832] + 165 * 128
    assert not any(out[lo:hi])
    for i in range(297):
        for r in picture(out, dst, i):
            assert r.stop <= lo or r.start >= hi
    for j in range(17):
        window = word(gunga, 8 + (16 + j) * 8)
        x, y = 4 * (j % 8), 8 + 4 * (j // 8)  # units of eight texels
        clut = (416 + j // 4) * 64 + 52 + j % 4
        window = (window & 0xfff003ff) | x << 10 | y << 15
        pack_into('<HHI', out, at + j * 8, clut, 29, window)
        old, new = picture(gunga, src, 16 + j), picture(out, dst, 297 + j)
        assert len(old) == len(new) <= 33 and old[0].stop - old[0].start <= 16
        for a, b in zip(old, new):
            assert lo <= b.start < b.stop <= hi and a.stop - a.start == b.stop - b.start
            out[b] = gunga[a]
    for j in range(17):
        assert [out[r] for r in picture(out, dst, 297 + j)] == [
            gunga[r] for r in picture(gunga, src, 16 + j)]
    return bytes(out)


def write_guard_vrm(level, ext, overlay, patch):
    """Call immediately after add_guard, before relocate. Only writes through pack callbacks."""
    ext = Path(ext)
    garden = (ext / 'GARDEN.VRM').read_bytes()
    data = guard_vrm(garden, (ext / 'GUNGA.VRM').read_bytes())
    gunga = (ext / 'GUNGA.LVL').read_bytes()
    b = level.g
    parts = word(b, kinds(b)[35] + 68)
    for p, what in faces(b, parts):
        original = word(gunga, 18316 + 669 * 4 + p - FACES)
        texture = original >> 16 & 1023
        assert 16 <= texture <= 32 and what == (original & ~0x3ff0000) | (18 << 16)
        pack_into('<I', b, p, (original & ~0x3ff0000) | ((297 + texture - 16) << 16))
    # FILE.000 01:47:30, LBA 7928. The extra 136 bytes are verified zero
    # padding in sector 7977. GRAY1.VRM starts at 7978; only the length changes.
    assert len(garden) == 100712 and len(data) == 100848 < 50 * 2048
    overlay('droid-army', 7928 * 2048, 'garden-guard.vrm', data, garden + bytes(136))
    patch('droid-army', 0x80071900, len(data))
