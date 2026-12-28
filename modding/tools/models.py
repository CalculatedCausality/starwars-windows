"""SLES-02034: one silent GUNGA guard in GARDEN, borrowing green texture 18."""
from copy import copy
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
    for _, what in faces(b, parts):
        assert (what >> 16 & 1023) == 18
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
