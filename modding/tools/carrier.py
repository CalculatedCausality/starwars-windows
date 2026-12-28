"""GARDEN carrier rig. All distances in model units; 60 key times per second."""
from struct import pack, pack_into, unpack_from

from models import END, kinds, word


def track(keys):
    # Each key: time, forward, up, pitch. Signed bytes, 4 units or 1/256 turn.
    data = bytearray()
    for i, (time, y, z, angle) in enumerate(keys):
        data.extend(pack('<BbbbBbbb', time if i else 128 + len(keys), 0, y, z,
                         time if i else 192, angle, 0, 0))
    return data


def append_clip(b, kind, index, length, tracks):
    count, old = unpack_from('<hI', b, kind + 58)
    assert count == index
    start = len(b)
    b.extend(pack('<4BIHH', word(b, kind + 76), 0, 30, 255,
                  sum(1 << j for j in tracks), 0, length))
    b.extend(bytes(4 * ((len(tracks) + 1) // 2)))
    for i, j in enumerate(sorted(tracks)):
        pack_into('<H', b, start + 12 + i * 2, (len(b) - start) // 4)
        b.extend(tracks[j])
    pack_into('<hI', b, kind + 58, count + 1, len(b))
    b.extend(b[old:old + count * 36])
    b.extend(pack('<9I', 0, 0, 0, 0, 0, 0, 0, start, start))


def rig(level):
    level.pad()
    b = level.g
    mtt, droid = kinds(b)[0], kinds(b)[11]
    assert b[mtt:mtt + 8] == b'mtt.baf\0' and b[droid:droid + 10] == b'baron.baf\0'
    parts, bones = word(b, mtt + 68), word(b, mtt + 80)
    assert bones == parts + 7 * 24 and word(b, mtt + 76) == 8
    # Use the tail of the pool freed by add_guard. The two crossbars use
    # the hatch material, with their top faces at the droids' feet.
    points = bytearray()
    faces = bytearray()
    heights = []
    for y in (-92, 8):
        vertices = [(x, y + dy, z) for z in (-24, 0) for dy in (0, 48) for x in (-224, 224)]
        base = 2 + len(heights)
        heights.extend(z for _, _, z in vertices)
        points.extend(b''.join(pack('<hh', x, v) for x, v, _ in vertices))
        for ids in ((0, 2, 1, 3), (4, 5, 6, 7), (0, 1, 4, 5),
                    (2, 6, 3, 7), (0, 4, 2, 6), (1, 3, 5, 7)):
            faces.extend(pack('<I4B8B', 0x80020000, *(base + i for i in ids),
                              2, 2, 29, 2, 2, 10, 29, 10))
    # Model points store all XY pairs followed by all heights.
    points.extend(pack('<16h', *heights))
    assert END + len(points) + len(faces) <= 100480
    b[END:END + len(points) + len(faces)] = points + faces
    new = len(b)
    b.extend(b[parts:bones])
    b.extend(pack('<HBBHBB8h', (END - word(b, 0)) // 4, 16, 2,
                  (END + len(points) - word(b, 4)) // 4, 12, 12, 0, -18, -12, 0, 224, 74, 12, 240))
    root = len(b)
    b.extend(b[bones:bones + 8 * 24])
    b[root + 7 * 24 + 6] = 8
    # Only bone 1 gains a direct child; hang() walks exactly this many siblings.
    b[root + 24 + 3] += 1
    b.extend(pack('<8b8h', 0, 1, -1, 0, 1, -1, -1, 7, 0, 1152, -112, 0, 0, 0, 0, 0))
    pack_into('<5I', b, mtt + 64, 8, new, 0, 9, root)
    for i in range(2):
        seq = word(b, word(b, mtt + 60) + 36 * i + 32)
        assert word(b, seq + 4) == 0
        b[seq] = 9
    shut, open_ = (0, 0, 0, 0), (0, 0, 0, 66)
    append_clip(b, mtt, 2, 120, {
        0: track([(0, -126, 0, 0), (52, -22, 0, 0), (76, 0, 0, 0)]),
        5: track([shut, (76, 0, 0, 0), (116, 0, 0, 66)])})
    append_clip(b, mtt, 3, 168, {
        5: track([open_]),
        8: track([shut, (40, 126, 0, 0), (74, 126, -113, 0),
                  (100, 126, -113, 0), (134, 0, -113, 0), (166, 0, 0, 0)])})
    append_clip(b, mtt, 4, 48, {5: track([open_, (46, 0, 0, 0)])})
    append_clip(b, mtt, 5, 48, {5: track([open_])})
    append_clip(b, mtt, 6, 48, {5: track([shut, (46, 0, 0, 66)])})

    # Clip 12 rises from one knee. Tuck both legs, spine and neck for
    # transport, then unfold into its first key before playing it unmodified.
    stand = word(b, word(b, droid + 60) + 36 * 12 + 32)
    mask = word(b, stand + 4)
    offsets = iter(unpack_from(f'<{mask.bit_count()}H', b, stand + 12))
    assert not mask & 1
    pose = {0: track([(0, -126, 113, 0), (40, 0, 113, 0), (74, 0, 0, 0)])}
    folded = {1: (0, 0, -24, 0, 0, 0), 4: (0, 0, 0, -42, 0, 0),
              13: (0, 0, 0, -52, 0, 0), 14: (0, 0, 0, 12, 0, 0),
              15: (0, 0, 0, 77, -4, 0), 18: (0, 0, 0, 77, 4, 0),
              16: (0, 0, 0, -112, 0, 0), 19: (0, 0, 0, -112, 0, 0)}
    for j in range(1, 21):
        if mask & (1 << j):
            key = stand + next(offsets) * 4
            place, angles = b[key + 1:key + 4], b[key + 5:key + 8]
            if j in folded:
                initial = pack('<6b', *folded[j])
                xyz, rot = initial[:3], initial[3:]
                end = 98 if j in (13, 14) else 92
                pose[j] = (pack('<B3sB3s', 131, xyz, 192, rot)
                           + pack('<B3sB3s', 74, xyz, 74, rot)
                           + pack('<B3sB3s', end, place, end, angles))
            else:
                pose[j] = b'\x81' + place + b'\0' + angles
    append_clip(b, droid, 23, 100, pose)
