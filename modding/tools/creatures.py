"""Import EU creature rigs into the native Windows mission before adding spawns."""
from struct import pack, pack_into, unpack_from

from models import kinds, pages, word
from mission import (after, camera, checkpoint3, dead, enter, fall, hide, move,
                     run, say, shake, show, stand, wake)


# LVL/VRM pair, spawn, BodyKind. Process in this order even for a set of names.
DONORS = {'tatcrit': ('ESPA', 73, 45), 'bigguy': ('RACE', 32, 6)}

# Animations and weapon types from each animal's own combat script. In
# particular the second swing uses the other attachment on the skeleton.
# Give the player time to circle or counter after each committed swing.
COMBAT = {
    'tatcrit': dict(radius=76, height=256, threat=2, idle=5, run=3, death=10,
                    pace=844, charge=982, reach=155, swipe=14, claw=14, backhand=15, blow=6,
                    rest=40, weight=1536, turn=51, hp=200),
    'bigguy': dict(radius=153, height=332, threat=6, idle=6, run=1, death=5,
                   pace=512, charge=768, reach=230, swipe=2, claw=4, backhand=3, blow=13,
                   rest=45, weight=768, turn=45, hp=180),
}


def spawn(level, pack, models, name, at, facing, *, template):
    """Create a dormant combatant without importing its donor's story events."""
    stats = COMBAT[name]
    script = level.add_script((pack / 'creature.script').read_text(),
                              dict(stats, wounded=stats['hp']//2))
    i = level.add(template, [at], script=script, here=False, facing=facing, health=stats['hp'])
    p = level.record(i)
    # Stiff torso, pathfinding, stable footing. Wake only when the cell opens.
    pack_into('<IBB', level.g, p, 0x1022, 0, 0)
    pack_into('<5h', level.g, p+8, stats['pace'], stats['weight'], stats['turn'], 2048, 2048)
    pack_into('<hhB', level.g, p+0x14, 4608, 6144, 2)
    level.g[p+0x19:p+0x40] = bytes(0x40-0x19)
    level.g[p+0x41] = models[name]
    level.g[p+0x4a:p+0x62] = bytes(24)
    return i


def pit_encounter(m, box, z, x, first, second):
    """Cross a trapped deck, face two pens in sequence, then ride the exit lift.

    The room has a 768-unit-wide recess centred at x in each long wall.
    Its two groups are dormant, one in each recess. Travel is towards +X.
    """
    x0, x1, y0, y1 = box
    y = (y0+y1)//2
    assert x1-x0 >= 1792 and y1-y0 >= 2048 and -896 <= z <= -640
    assert x0+384 <= x <= x1-384
    m.pit((x0, x1, y0-512, y1+512), z)
    deck = m.piece('trapdoor', box, -48, 48, 'vent', 'hazard')
    # Seal the foundry behind the player. Otherwise the pursuing patrol
    # drops through the open grating and shoots into both melee fights.
    entry = m.piece('pit-shutter', (x0-224, x0-96, y0, y1), 1024, 1024, 'hazard', 'vent')
    exit_gate = m.piece('pit-exit', (x1, x1+128, y0, y1), 0, 1024, 'hazard', 'beam')
    lift = m.piece('pit-lift', (x1-640, x1, y-320, y+320), z-48, 64, 'pad', 'hazard', hidden=True)
    m.shuttle(lift, z=-z-16, period=72, pause=40)

    def portcullis(name, wall):
        bars = [m.piece(f'{name}{i}', (u-18, u+18, wall-24, wall+24), z, -z, 'steel', 'pipe')
                for i, u in enumerate(range(x-336, x+337, 96))]
        bars.append(m.piece(name+'-rail', (x-384, x+384, wall-32, wall+32), z+60, 48, 'rust'))
        return [move(bar, z=-z, ticks=30) for bar in bars]

    north, south = portcullis('north-cell', y1), portcullis('south-cell', y0)
    # Drop the deck out of the way before it reaches the room below.
    m.when(enter((x0+256, x1, y0-512, y1+512)), then=[
        checkpoint3(x0+384, y, z, 3072), shake(24), move(entry, z=-1024, ticks=10),
        fall(deck, 5), after(14, hide(deck)),
        say('The floor is giving way!'),
        after(22, camera((x0+224, y-768, z+570), (x, y1-368, z+128), 48)),
        *[after(22, a) for a in north], after(23, wake(first)),
        after(42, say('Defeat the creature from the north pen'))])
    m.when(dead(first), then=[
        after(20, shake(16)), *[after(20, a) for a in south],
        after(20, camera((x1-150, y+128, z+520), (x, y0, z+160), 42)),
        after(21, wake(second)), after(21, say('The south pen is open. Defeat the second creature'))])
    m.when(dead(second), then=[
        after(20, move(exit_gate, z=1152, ticks=45)), after(20, show(lift)),
        after(20, say('Stand on the marked lift to reach the arena')),
        after(20, camera((x0+128, y+540, z+680), (x1-290, y, z+160), 55))])
    m.when(stand(lift), dead(second), then=[run(lift), say('Ride up and enter the arena')])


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


def import_creatures(level, ext, vrm, names):
    """Extend a prepared GARDEN Level in place; return model indices and VRM bytes."""
    if not __debug__:
        raise RuntimeError('Creature checks require Python without -O')
    requested = set(names)
    if requested - DONORS.keys():
        raise ValueError(f'Unknown creatures: {requested - DONORS.keys()}')
    if not requested:
        return {}, vrm

    b = level.g
    models = list(kinds(b))
    first, split = unpack_from('<II', b)
    stop = min(word(b, k + 68) for k in models)
    assert (len(models), first, split, stop) == (35, 440, 28880, 96304)
    points, faces = b[first:split], b[split:stop]
    out = b.copy()
    out.extend(bytes(-len(out) % 4))
    indices = {}
    for name, (file, spawn, index) in DONORS.items():
        if name not in requested:
            continue
        src = (ext / f'{file}.LVL').read_bytes()
        assert src[word(src, word(src, 336) + 4 * spawn) + 65] == index
        k = kinds(src)[index]
        assert src[k:k + 36].split(b'\0')[0] == (name + '.baf').encode()
        count, anim, n, p, unused, m, r = unpack_from('<h6I', src, k + 58)
        assert not unused and 0 < n < 256 and 0 < m <= 32 and count > 0
        parts = bytearray(src[p:p + 24 * n])
        refs = _geometry(src, parts, points, faces)
        donor = (ext / f'{file}.VRM').read_bytes()
        vrm, ids = _materials(vrm, donor, set(refs.values()))
        for at, old in refs.items():
            pack_into('<I', faces, at, (word(faces, at) & ~0x3ff0000) | (ids[old] << 16))

        indices[name] = len(models)
        kind = len(out)
        models.append(kind)
        out.extend(src[k:k + 116])  # includes the original bounds and attachment bones
        pack_into('<I', out, kind + 68, len(out))
        out.extend(parts)
        pack_into('<I', out, kind + 80, len(out))
        out.extend(src[r:r + 24 * m])
        table = _animations(src, anim, count, m, out)
        pack_into('<I', out, kind + 60, table)

    pack_into('<II', out, 24, len(models), len(out))
    out.extend(pack(f'<{len(models)}I', *models))
    pack_into('<II', out, 0, len(out), len(out) + len(points))
    out.extend(points)
    out.extend(faces)
    b[:] = out
    return indices, vrm
