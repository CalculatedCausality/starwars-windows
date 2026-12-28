"""GARDEN MTT: local +Y points out of the bay; Z=0 is the field."""
from struct import pack, pack_into, unpack_from

from models import END, kinds, word


# Each row: position fore/aft, height in four-unit steps, lowering delay.
ROWS = ((0, 84, 0), (-204, 120, 12))
LANES = (-156, -52, 52, 156)
RELEASE = 1980
STROKE = 120
PARK = RELEASE - 8 * STROKE
# Material number and UV rectangle, all sampled from the original MTT.
ARMOUR = (7, 0, 2, 26, 23)
EDGE = (3, 0, 8, 14, 29)
RIB = (11, 0, 0, 28, 15)
STEEL = (1, 8, 0, 25, 6)
SHADOW = (0, 2, 26, 17, 31)
RECESS = (10, 1, 12, 13, 26)


def load(level, pack, trooper, centre, z):
    model = rig(level)
    rack = (pack / 'rack.script').read_text(encoding='utf-8')
    scripts = [level.add_script(rack, dict(ride=23+i)) for i in range(len(ROWS))]
    cargo = []
    for wave in range(2):
        for script, (offset, _, _) in zip(scripts, ROWS):
            for lane in LANES:
                pos = (128-RELEASE-offset, centre+lane, z)
                # GO 1 walks to way[place+1]. Give each rank an actual
                # destination and leave the second wave room to deploy.
                line = (-3060-offset+wave*400, centre+lane*2, z)
                i = level.add(trooper, [pos, line], script=script, here=False, facing=1024, health=20)
                assert i < 256
                pack_into('<hh', level.g, level.record(i)+0x14, 0, 8192)
                cargo.append(i)
    assert len(cargo) == 16
    source = (pack / 'carrier.script').read_text(encoding='utf-8')
    for group, first in enumerate((0, 8)):
        slots = range(first, first+8)
        # SIDE_IS >= 0 succeeds for any live body. Reuse a wave only once
        # every passenger is gone, so no two actors share the same spawn.
        checks = '\n'.join(f'SIDE_IS {i} 1 0 else free{i}\nEND\n:free{i}' for i in slots)
        source = source.replace(f'CHECK_GROUP_{group}', checks)
        source = source.replace(f'LOAD_GROUP_{group}', '\n'.join(f'MAKE {i} -1' for i in slots))
    script = level.add_script(source, {})
    i = level.add(40, [(128, centre, z)], script=script, others=cargo, facing=1024, health=600)
    at = level.record(i)
    pack_into('<I', level.g, at, 0x21)
    level.g[at+5] = 0
    level.g[at+0x18] = 2
    level.g[at+65] = model
    return i


class Mesh:
    """Solid members with separate caps and side panels."""
    def __init__(self):
        self.vertices = []
        self.faces = bytearray()
        self.triangles = 0

    def box(self, x, y, z, width, depth, height, material=ARMOUR, trim=EDGE):
        # Centre coordinates. The last two native quad indices form a strip.
        start = len(self.vertices) + 2
        self.vertices.extend((x+dx, y+dy, z+dz)
                             for dz in (-height//2, height//2)
                             for dy in (-depth//2, depth//2)
                             for dx in (-width//2, width//2))
        for i, ids in enumerate(((0, 2, 1, 3), (4, 5, 6, 7), (0, 1, 4, 5),
                                 (2, 6, 3, 7), (0, 4, 2, 6), (1, 3, 5, 7))):
            tex, u, v, s, t = trim if i < 2 else material
            self.faces.extend(pack('<I12B', 0x80000000 | tex << 16,
                                   *(start+j for j in ids), u, v, s, v, u, t, s, t))
        return self

    def triangle(self, corners, material, shade):
        indices = []
        for v in corners:
            if v[:3] not in self.vertices:
                self.vertices.append(v[:3])
            indices.append(self.vertices.index(v[:3])+2)
        if len(set(indices)) == 3:
            # Disc triangles store their third UV in the low half of word 0.
            self.faces.extend(pack('<2BH8B', *corners[2][3:], material, *indices,
                                   shade, *corners[0][3:], *corners[1][3:]))
            self.triangles += 1

    def write(self, b, pool):
        pts = self.vertices
        quads, remainder = divmod(len(self.faces)-12*self.triangles, 16)
        assert not remainder and 0 < len(pts) <= 248 and quads+self.triangles <= 255
        point = pool.put(b''.join(pack('<hh', x, y) for x, y, _ in pts)
                         + pack(f'<{len(pts)}h', *(z for _, _, z in pts)) + bytes(2*(len(pts)%2)))
        face = pool.put(self.faces)
        mid = [(min(a)+max(a))//2 for a in zip(*pts)]
        size = [max(abs(v-c) for v in a) for c, a in zip(mid, zip(*pts))]
        return pack('<HBBHBB8h', (point-word(b, 0))//4, len(pts), 2,
                    (face-word(b, 4))//4, quads+self.triangles, quads,
                    *mid, 0, *size, sum(size))


class Pool:
    """ModelPart indices are 16-bit word offsets. Extend add_guard's pool
    by moving the remaining contiguous part/bone tables to the level tail."""
    def __init__(self, b, original):
        self.b = b
        self.cursor = END
        start = word(b, original[7]+68)
        self.limit = start
        for k in original[7:35]:
            count, parts, _, n, bones = unpack_from('<5I', b, k+64)
            assert parts == self.limit and bones == parts + count*24
            self.limit = bones + n*24
            pack_into('<I', b, k+68, len(b)+parts-start)
            pack_into('<I', b, k+80, len(b)+bones-start)
        assert start == 100480 and self.limit == 115936
        b.extend(b[start:self.limit])

    def put(self, data):
        offset = self.cursor
        self.cursor += len(data)
        assert self.cursor <= self.limit and self.cursor % 4 == 0
        self.b[offset:self.cursor] = data
        return offset


def split_nose(b, meshes, skeleton):
    # Part 4 is the curved cap. The first 17 hull triangles wrap around
    # its rim. Swing those cheeks with it so the whole aperture clears.
    def origin(j):
        return [sum(axis) for axis in zip(*(unpack_from('<3h', skeleton[i], 8)
                                          for i in ([0, 1] if j == 0 else [0, 1, 5])))]

    leaves = []
    for side in (-1, 1):
        hinge = (side*184, 480, 564)
        leaf = Mesh()
        for part, n in ((0, 17), (4, 32)):
            x, count, base, f, total, quads = unpack_from('<HBBHBB', meshes[part])
            assert not quads and (count, total) == ((94, 130) if part == 0 else (24, 32))
            offset = origin(part)
            start = word(b, 0)+4*x
            p = unpack_from(f'<{count*3}h', b, start)
            def corner(index, uv):
                i = index-base
                xyz = (p[2*i], p[2*i+1], p[2*count+i])
                return tuple(a+d for a, d in zip(xyz, offset)) + tuple(uv)

            for i in range(n):
                at = word(b, 4)+4*f+12*i
                a, c, d, shade = b[at+4:at+8]
                tri = (corner(a, b[at+8:at+10]), corner(c, b[at+10:at+12]),
                       corner(d, b[at:at+2]))
                # Clip position and UV together. Both leaves round exactly
                # the same intersections so the closed seam has no gaps.
                polygon = []
                for before, after in zip(tri[-1:]+tri[:-1], tri):
                    if before[0]*after[0] < 0:
                        polygon.append(tuple(round((u*after[0]-v*before[0])/(after[0]-before[0]))
                                             for u, v in zip(before, after)))
                    if side*after[0] >= 0:
                        polygon.append(after)
                local = [tuple(v-o for v, o in zip(pt, hinge))+pt[3:] for pt in polygon]
                for j in range(2, len(local)):
                    leaf.triangle((local[0], local[j-1], local[j]), word(b, at) >> 16, shade)
        leaf.box(0, 0, 0, 36, 40, 234, STEEL)
        for z in (-80, 80):
            leaf.box(0, 0, z, 56, 60, 44, EDGE)
        leaves.append((leaf, hinge))
    hull = meshes[0]
    pack_into('<H', hull, 4, unpack_from('<H', hull, 4)[0]+17*3)
    hull[6] -= 17
    return leaves


def bay():
    m = Mesh().box(0, 444, 562, 262, 20, 524, SHADOW)
    for z in (314, 804):
        m.box(0, 480, z, 248, 90, 22, RECESS, SHADOW)
    for s in (-1, 1):
        m.box(121*s, 462, 562, 26, 50, 510, RECESS)
        m.box(174*s, 452, 564, 50, 58, 208, EDGE)
    return m


def rails():
    fixed, outer, inner = Mesh(), Mesh(), Mesh()
    for s in (-1, 1):
        x = 210*s
        fixed.box(x, 734, 798, 78, 766, 96, RECESS)
        fixed.box(x, 1080, 798, 94, 72, 116, EDGE)
        outer.box(x, -260, 798, 58, 602, 66, RIB)
        outer.box(x, 0, 798, 74, 80, 88, ARMOUR)
        inner.box(x, -242, 798, 36, 592, 42, STEEL)
        inner.box(x, -92, 748, 38, 312, 40, EDGE)
        for y, _, _ in ROWS:
            inner.box(x, y, 764, 56, 62, 108, ARMOUR)
    for y, _, _ in ROWS:
        inner.box(0, y, 740, 448, 48, 40, RIB)
    return fixed, outer, inner


def hoist(row, stage):
    # Three nested lifts keep the suspension rods inside the bay at rest.
    y, height, _ = row
    top = height*4 + 112
    m = Mesh()
    if stage == 0:
        for x in (-186, 186):
            m.box(x, y, (742+top)//2, 34, 38, 760-top, EDGE)
    for x in (-186, 186):
        m.box(x, y, top+height*2//3, 28-stage*6, 30-stage*6,
              4*height//3+18, STEEL if stage else RIB)
    if stage == 2:
        m.box(0, y, top, 400, 32, 26, EDGE)
        for x in LANES:
            m.box(x, y, top-28, 18, 22, 54, STEEL)
            m.box(x, y, top-44, 50, 24, 16, RIB)
    return m


def track(keys):
    """Key time, (lateral, forward, up) / 4 and XYZ angles in turns / 256."""
    data = bytearray()
    for i, (time, place, angles) in enumerate(keys):
        assert i == 0 and time == 0 or i > 0 and time > keys[i-1][0]
        data.extend(pack('<B3bB3b', time if i else 128+len(keys), *place,
                         time if i else 192, *angles))
    return data


ZERO = (0, 0, 0)


def move(*keys):
    return track([(t, (0, y, z), ZERO) for t, y, z in keys])


def append_clip(b, kind, index, length, tracks):
    count, old = unpack_from('<hI', b, kind+58)
    assert count == index and max(tracks) < word(b, kind+76) <= 32
    start = len(b)
    b.extend(pack('<4BIHH', word(b, kind+76), 0, 30, 255,
                  sum(1 << j for j in tracks), 0, length))
    b.extend(bytes(4*((len(tracks)+1)//2)))
    for i, j in enumerate(sorted(tracks)):
        pack_into('<H', b, start+12+i*2, (len(b)-start)//4)
        b.extend(tracks[j])
    pack_into('<hI', b, kind+58, count+1, len(b))
    b.extend(b[old:old+count*36])
    b.extend(pack('<9I', 0, 0, 0, 0, 0, 0, 0, start, start))


def rig(level):
    level.pad()
    b = level.g
    original = kinds(b)
    source, droid = original[0], original[11]
    assert b[source:source+8] == b'mtt.baf\0' and b[droid:droid+10] == b'baron.baf\0'
    pool = Pool(b, original)
    # Keep the campaign fly-bys on their original kind.
    kind = len(b)
    b.extend(b[source:source+116])
    pack_into('<2I', b, 24, len(original)+1, len(b))
    b.extend(pack(f'<{len(original)+1}I', *original, kind))
    parts, bones = word(b, source+68), word(b, source+80)
    meshes = [b[parts+i*24:parts+(i+1)*24] for i in range(7)]
    skeleton = [b[bones+i*24:bones+(i+1)*24] for i in range(8)]
    leaves = split_nose(b, meshes, skeleton)
    # The cap has moved to the door bones. Bone 5 anchors the bay.
    meshes[4] = bay().write(b, pool)
    pack_into('<3h', skeleton[5], 8, 1, 167, -564)

    def add(parent, mesh=None, xyz=ZERO):
        index = len(skeleton)
        skeleton.append(bytearray(pack('<8b8h', 0, 1, -1, 0, parent, -1, -1,
                                       len(meshes) if mesh else -1, *xyz, 0, 0, 0, 0, 0)))
        if mesh:
            meshes.append(mesh.write(b, pool))
        return index

    doors = [add(5, leaf, hinge) for leaf, hinge in leaves]
    fixed, outer, inner = rails()
    # Two joints share the 960-unit stow stroke (signed byte keys).
    recess = add(5)
    guide = add(recess, fixed)
    sleeve = add(guide, outer, (0, PARK, 0))
    carriage = add(sleeve, inner)
    lifts = []
    for row in ROWS:
        parent = carriage
        chain = []
        for stage in range(3):
            parent = add(parent, hoist(row, stage))
            chain.append(parent)
        lifts.append(chain)
    for i, bone in enumerate(skeleton):
        children = [j for j, child in enumerate(skeleton) if child[4] == i]
        bone[3] = len(children)
        bone[5] = children[0] if children else 255
        for j, sibling in zip(children, children[1:]+[255]):
            skeleton[j][6] = sibling
    pack_into('<h6I', b, kind+58, 0, 0, len(meshes), len(b), 0, len(skeleton), len(b)+24*len(meshes))
    b.extend(b''.join(meshes+skeleton))

    def swing(keys):
        # The native Euler Y field turns a bone about vertical Z. Stow
        # the rails inside the main body while the cheeks are together.
        tracks = {j: track([(t, ZERO, (0, sign*a, 0)) for t, a in keys])
                  for j, sign in zip(doors, (1, -1))}
        tracks[recess] = move(*[(t, 3*(a-40), (a-40)//2) for t, a in keys])
        tracks[guide] = move(*[(t, 3*(a-40), a-40) for t, a in keys])
        tracks[2] = move(*[(t, 0, -a) for t, a in keys])
        return tracks

    def clip(index, length, tracks):
        append_clip(b, kind, index, length, tracks)

    for index in (0, 1):
        clip(index, 2, swing([(0, 0)]))
    opening = [(0, 0), (10, 3), (46, 37), (58, 40)]
    clip(2, 140, {0: move((0, -126, 0), (52, -22, 0), (76, 0, 0)),
                  **swing([(0, 0)] + [(76+t, a) for t, a in opening])})
    # Both sleeves extend in sequence. Only the hanging frames descend.
    unload = swing([(0, 40)])
    unload[sleeve] = move((0, 0, 0), (36, STROKE, 0), (200, STROKE, 0), (236, 0, 0))
    unload[carriage] = move((0, 0, 0), (36, 0, 0), (72, STROKE, 0),
                            (164, STROKE, 0), (200, 0, 0))
    for chain, (_, height, delay) in zip(lifts, ROWS):
        for j in chain:
            unload[j] = move((0, 0, 0), (80+delay, 0, 0), (112+delay, 0, -height//3),
                             (118+delay, 0, -height//3), (150+delay, 0, 0))
    clip(3, 240, unload)
    clip(4, 72, swing([(58-t, a) for t, a in reversed(opening)]))
    clip(5, 60, swing(opening))
    for index, (_, height, delay) in enumerate(ROWS):
        passenger(b, droid, index+23, height, delay)
    return len(original)


def passenger(b, droid, index, height, delay):
    # Bone 0 rides the first sleeve and the hips ride the second. Finish
    # on the first pose of the original stand-up clip, including its rifle.
    stand = word(b, word(b, droid+60)+36*12+32)
    mask = word(b, stand+4)
    offsets = iter(unpack_from(f'<{mask.bit_count()}H', b, stand+12))
    assert not mask & 1
    pose = {0: move((0, -STROKE, height), (36, 0, height),
                    (80+delay, 0, height), (112+delay, 0, 0))}
    folded = {1: ZERO, 4: (-42, 0, 0), 13: (-52, 0, 0), 14: (12, 0, 0),
              15: (77, -4, 0), 18: (77, 4, 0), 16: (-112, 0, 0), 19: (-112, 0, 0)}
    for j in range(1, 21):
        if not mask & (1 << j):
            continue
        key = stand + next(offsets)*4
        place = unpack_from('<3b', b, key+1)
        angles = unpack_from('<3b', b, key+5)
        if j == 1:
            pose[j] = track([(0, (0, -STROKE, -24), ZERO), (36, (0, -STROKE, -24), ZERO),
                             (72, (0, 0, -24), ZERO), (124+delay, (0, 0, -24), ZERO),
                             (144+delay, place, angles)])
        elif j in folded:
            end = 150 if j in (13, 14) else 144
            pose[j] = track([(0, place, folded[j]), (124+delay, place, folded[j]),
                             (end+delay, place, angles)])
        else:
            pose[j] = track([(0, place, angles)])
    append_clip(b, droid, index, 152+delay, pose)
