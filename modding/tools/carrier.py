"""GARDEN carrier rig. All distances in model units; 60 key times per second."""
from struct import pack, pack_into, unpack_from

from models import END, kinds, word

# Local +Y faces west at heading 1024. The rack slides from Y=1025
# to Y=1985; parent and child translations share the signed-byte travel.
RELEASE = 1985
TRAVEL = 120
DECK = 68
EXTEND = 52
LOWER = 74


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
    # Bone 5 is the single nose hatch. Its local X axle is already at
    # the upper seam. The toe at (Y=312,Z=-697) swings forward and up.
    assert unpack_from('<b3h', b, bones + 5 * 24 + 7) == (4, -5, 1007, 415)
    # Use the tail of the pool freed by add_guard for a central slide
    # reaching back into the hull and a transverse cradle on its end.
    points = bytearray()
    faces = bytearray()
    heights = []
    for width, rear, front, bottom in ((82, -960, -72, -44), (224, -72, 104, -32)):
        vertices = [(x, y, z) for z in (bottom, 0) for y in (rear, front) for x in (-width, width)]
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
                  (END + len(points) - word(b, 4)) // 4, 12, 12, 0, -428, -22, 0, 224, 532, 22, 580))
    root = len(b)
    b.extend(b[bones:bones + 8 * 24])
    b[root + 7 * 24 + 6] = 8
    # Only bone 1 gains a direct child; hang() walks exactly this many siblings.
    b[root + 24 + 3] += 1
    # Hull origin relative to the body: Y=-167, Z=564.
    assert [unpack_from('<2h', b, bones + 24*i + 10) for i in (0, 1)] == [(-10, 199), (-157, 365)]
    b.extend(pack('<8b8h', 0, 1, -1, 0, 1, -1, -1, 7,
                  0, RELEASE - 4*TRAVEL + 167, 4*DECK - 564, 0, 0, 0, 0, 0))
    pack_into('<5I', b, mtt + 64, 8, new, 0, 9, root)
    # 19/256 turn leaves the toe at Z=497, below the roof and
    # above the folded passengers. Ease at both limits of the hinge.
    open_ = (0, 0, 0, 19)
    parked = (0, -TRAVEL, 0, 0)
    for i in range(2):
        at = word(b, mtt + 60) + 36 * i + 32
        seq = word(b, at)
        assert word(b, seq + 4) == 0
        pack_into('<I', b, at, len(b))
        b.extend(pack('<4BIHHHH', 9, 0, 30, 255, 1 << 8, 0, 2, 4, 0) + track([parked]))

    def hinge(start, reverse=False):
        initial = [(0, 0, 0, 19 if reverse else 0)]
        if start:
            initial.append((start, 0, 0, 0))
        return track(initial + [
            (start + t, 0, 0, 19 - angle if reverse else angle)
            for t, angle in ((8, 2), (32, 17), (40, 19))])

    append_clip(b, mtt, 2, 120, {
        0: track([(0, -126, 0, 0), (52, -22, 0, 0), (76, 0, 0, 0)]),
        5: hinge(76),
        8: track([parked])})
    append_clip(b, mtt, 3, 168, {
        5: track([open_]),
        8: track([parked, (EXTEND, TRAVEL, 0, 0), (LOWER, TRAVEL, -DECK, 0),
                  (100, TRAVEL, -DECK, 0), (144, -TRAVEL, -DECK, 0), (166, -TRAVEL, 0, 0)])})
    append_clip(b, mtt, 4, 48, {5: hinge(0, True), 8: track([parked])})
    append_clip(b, mtt, 5, 48, {5: track([open_]), 8: track([parked])})
    append_clip(b, mtt, 6, 48, {5: hinge(0), 8: track([parked])})

    # Clip 12 rises from one knee. Tuck both legs, spine and neck for
    # transport, then unfold into its first key before playing it unmodified.
    stand = word(b, word(b, droid + 60) + 36 * 12 + 32)
    mask = word(b, stand + 4)
    offsets = iter(unpack_from(f'<{mask.bit_count()}H', b, stand + 12))
    assert not mask & 1
    pose = {0: track([(0, -TRAVEL, DECK, 0), (EXTEND, 0, DECK, 0), (LOWER, 0, 0, 0)])}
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
                start = pack('<3b', 0, -TRAVEL, -24) if j == 1 else xyz
                pose[j] = (pack('<B3sB3s', 132, start, 192, rot)
                           + pack('<B3sB3s', EXTEND, xyz, EXTEND, rot)
                           + pack('<B3sB3s', LOWER, xyz, LOWER, rot)
                           + pack('<B3sB3s', end, place, end, angles))
            else:
                pose[j] = b'\x81' + place + b'\0' + angles
    append_clip(b, droid, 23, 100, pose)
