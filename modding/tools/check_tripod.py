"""From root: nice -n 10 python3 -IB modding/tools/check_tripod.py"""
from pathlib import Path
from struct import pack_into, unpack_from
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from level import Level
from level_names import BATTLE_VARIANTS
from models import kinds, pages, word
from tripod import MAPS, append_tripod, build_tripod


ROOT = Path(__file__).resolve().parents[1]


def edited(original):
    level = Level(original)
    level.add_texts(['Keep this line.'])
    script = level.add_script('RUN_STATE\nstate xx\nEND', {})
    level.add(0, [(100, 200, -300)], script=script, health=37)
    return level.finish()


def check_rig(level, donor, vrm, augmented, textures):
    k, old = kinds(level)[-1], kinds(donor)[11]
    assert level[k:k+11] == b'tripod.baf\0'
    count, anim, n, parts, extra, m, bones = unpack_from('<h6I', level, k+58)
    assert (count, n, extra, m) == (1, 7, 0, 8)
    src = word(donor, old+80)
    assert level[bones:bones+192] == donor[src:src+192]
    seq = word(level, anim+32)
    orig = word(donor, old+60)
    assert level[anim:anim+20] == donor[orig:orig+20]
    assert unpack_from('<3I', level, anim+20) == (0, 0, seq)
    assert level[seq:seq+24] == donor[orig-24:orig]
    used = set()
    for i in range(n):
        p, q = parts+24*i, word(donor, old+68)+24*i
        assert level[p+6:p+24] == donor[q+6:q+24]
        x, size, base, y, faces = unpack_from('<HBBHB', level, p)
        u, length, first, v = unpack_from('<HBBH', donor, q)
        assert (size, base) == (length, first)
        a, b = word(level, 0)+4*x, word(donor, 0)+4*u
        assert level[a:a+6*size] == donor[b:b+6*size]
        a, b = word(level, 4)+4*y, word(donor, 4)+4*v
        for _ in range(faces):
            face, source = word(level, a), word(donor, b)
            assert not (face ^ source) & ~0x3ff0000
            size = 12 + 4*(source >> 31)
            assert level[a+4:a+size] == donor[b+4:b+size]
            used.add(((face >> 16) & 1023, (source >> 16) & 1023))
            a += size
            b += size

    start = word(vrm, 0)
    assert word(augmented, 0) == start+72 and augmented[4:start+4] == vrm[4:start+4]
    assert augmented[start+80:len(vrm)+72] == vrm[start+8:]
    assert used == {(start//8+i, 155+i) for i in range(9)}
    dst, src = pages(augmented), pages(textures)
    for new, old in used:
        c, t, w = unpack_from('<HHI', augmented, 4+8*new)
        d, u, z = unpack_from('<HHI', textures, 4+8*old)
        assert (c & ~60, t & ~15, w) == (d & ~60, u & ~15, z)
        for x, y in ((c >> 2, d >> 2), (t, u)):
            a, b = dst[(x & 15)*64], src[(y & 15)*64]
            assert augmented[a:a+32768] == textures[b:b+32768]


def check_level(before, after, end):
    a, b = Level(before), Level(after)
    assert before[8:24] == after[8:24] and before[40:] == after[40:len(before)]
    assert a.actors == b.actors and a.texts() == b.texts()
    assert kinds(after)[:-1] == kinds(before)
    v, f = unpack_from('<II', before)
    p, q = unpack_from('<II', after)
    assert p == (len(before)+3) & ~3 and q-p == f-v
    assert after[p:p+end-v] == before[v:end]
    n, t = unpack_from('<II', before, 32)
    count, table = unpack_from('<II', after, 32)
    assert count == n+1 and after[table:table+4*n] == before[t:t+4*n]
    script = word(after, table+4*n)
    assert unpack_from('<HHII', after, script) == (6, 2, script+36, script+36)
    assert after[script+12:script+40] == (
        b'\x01\x00my\xff\x89\0\0\xff\x01st\xff\x8a\0\0\xff\x01de\xff\x8a\0\0\x02\0\x04\0')


def reject(*args):
    try:
        append_tripod(*args)
    except ValueError:
        return
    raise AssertionError('Accepted an incompatible supplement')


def check(out):
    ext, built = ROOT / 'extracted', ROOT / 'built'
    donor = (ext / 'ASSAULT.LVL').read_bytes()
    textures = (ext / 'ASSAULT.VRM').read_bytes()
    for name in MAPS:
        for suffix in ('LVL', 'VRM', 'MIS'):
            file = f'{name}.{suffix}'
            (out / file).write_bytes((built / file).read_bytes())
    build_tripod(ext, out)
    for name in (*MAPS, *BATTLE_VARIANTS):
        art = 'BATTLE' if name in BATTLE_VARIANTS else name
        for suffix in ('LVL', 'VRM', 'MIS'):
            file = f'{art}.{suffix}'
            assert (out / file).read_bytes() == (built / file).read_bytes()
        original = (built / f'{name}.LVL').read_bytes()
        patch = (out / f'{art}.TPD').read_bytes()
        vrm = (out / f'{art}.VRM').read_bytes()
        augmented = (out / f'{art}.TRIPOD.VRM').read_bytes()
        end = {'BATTLE': 110920, 'GEONOSIS': 463396}.get(art, 96304)
        assert word(patch, 12) == end
        for before in (original, edited(original)):
            after = append_tripod(before, vrm, patch, augmented)
            check_level(before, after, end)
            check_rig(after, donor, vrm, augmented, textures)
        reject(after, vrm, patch, augmented)
        reject(before, vrm, patch[:-1], augmented)
        reject(before, vrm, patch, vrm)
        reject(before, augmented, patch, augmented)
        for offset in (0, end-1, word(before, 28)):
            bad = bytearray(before)
            bad[offset] ^= 1
            reject(bad, vrm, patch, augmented)
        full = bytearray(before)
        pack_into('<I', full, 32, 256)
        reject(full, vrm, patch, augmented)
        print(name, 'stock, edited, rig, materials and rejection checks passed')


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('Run without -O')
    with TemporaryDirectory(prefix='tripod-import-') as folder:
        check(Path(folder))
