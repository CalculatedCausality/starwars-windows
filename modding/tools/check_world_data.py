"""Host differential check. Optional arguments: pack directory, extracted directory."""
import ctypes as ct
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
from zlib import crc32

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "web"), str(ROOT / "modding/tools")]
from records import installed_level, world_inputs
from world_data import ENTRY, HEADER, REF, convert, campaign_level


def resources(pack, extracted=ROOT/"modding/extracted"):
    return world_inputs(extracted, pack)


def reader(tmp):
    lib = tmp / "reader.so"
    subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-shared",
                    "-fPIC", "-I", ROOT/"native", "-o", lib, "-x", "c", "-"],
                   input=b"""
        #include "world_data.h"
        int has(const char *a,const char *k){return worldHas(a,k);}
        unsigned char *load(const char *a,const char *k,size_t limit,size_t *n){
            return worldRead(a,k,limit,n);
        }
        void release(unsigned char *p){free(p);}
    """, check=True)
    dll = ct.CDLL(str(lib))
    dll.has.argtypes = [ct.c_char_p, ct.c_char_p]
    dll.load.argtypes = dll.has.argtypes + [ct.c_size_t, ct.POINTER(ct.c_size_t)]
    dll.load.restype = ct.POINTER(ct.c_ubyte)
    dll.release.argtypes = [dll.load.restype]
    dll.release.restype = None
    return dll


def check(tmp, files):
    dll = reader(tmp)
    target = tmp / "world.tpr"
    archive = bytes(target)
    size = ct.c_size_t()

    def rejected(key, limit=1 << 26, present=False):
        assert bool(dll.has(archive, key)) == present
        size.value = 123
        assert not dll.load(archive, key, limit, ct.byref(size)) and not size.value

    assert len(files) == 90
    convert({**files, "modding/built/BATTLE.MIS": tmp/"absent"}, target, campaign=True)
    raw = target.read_bytes()
    convert(dict(reversed(files.items())), target, campaign=True)
    assert raw == target.read_bytes()
    magic, version, length, count, refs, checksum = HEADER.unpack_from(raw)
    assert (magic, version, length, count) == (b"TPRW", 1, len(raw), len(files))
    ref_base = HEADER.size + count*ENTRY.size
    payload = ref_base + refs*REF.size
    assert crc32(raw[HEADER.size:payload]) == checksum
    parts = list(REF.iter_unpack(raw[ref_base:payload]))
    assert {b"HEAD", b"VERT", b"FACE", b"MODL", b"SCRP", b"DLOG", b"SPWN",
            b"WRLD", b"DESC", b"PAGE", b"CLUT", b"TPD1", b"TITL"} <= {r[0] for r in parts}
    unique = {}
    for _, offset, n in parts:
        assert unique.setdefault(raw[offset:offset+n], offset) == offset
    assert len(unique) < refs
    total = 0
    for i, name in enumerate(sorted(files)):
        key = name.encode()
        expected = files[name].read_bytes()
        if name.startswith("modding/extracted/") and name.endswith(".LVL"):
            expected = campaign_level(Path(name).stem, expected)
            assert installed_level(target, Path(name).stem) == expected, name
        if name.startswith("modding/built/") and name.endswith(".LVL"):
            assert installed_level(target, Path(name).stem, bonus=True) == expected, name
        total += len(expected)
        record = ENTRY.unpack_from(raw, HEADER.size+i*ENTRY.size)
        assert record[:3] == (key.ljust(48, b"\0"), len(expected), crc32(expected))
        rejected(key, len(expected)-1, True)
        p = dll.load(archive, key, len(expected), ct.byref(size))
        assert p and size.value == len(expected) and not p[size.value], name
        assert ct.string_at(p, size.value) == expected, name
        p[0] ^= 1
        dll.release(p)
    assert length < total
    rejected(b"modding/built/BATTLE.MIS")
    rejected(b"../modding/built/BATTLE.LVL")
    key = min(files).encode()
    for bad in (raw[:12], raw[:-1], raw+b"\0"):
        target.write_bytes(bad)
        rejected(key)

    # Recompute the index CRC to exercise range checks independently.
    for pos, value in ((0, 0), (4, 2), (12, 257), (16, 8193), (20, 0),
                       (HEADER.size+48, 0xffffffff), (HEADER.size+56, 1),
                       (HEADER.size+60, 0xffffffff), (ref_base+4, payload-1),
                       (ref_base+4, length-1), (ref_base+8, 0xffffffff)):
        bad = bytearray(raw)
        struct.pack_into("<I", bad, pos, value)
        if pos >= HEADER.size:
            struct.pack_into("<I", bad, 20, crc32(bad[HEADER.size:payload]))
        target.write_bytes(bad)
        rejected(key)
    bad = bytearray(raw)
    bad[payload] ^= 1
    target.write_bytes(bad)
    rejected(key, present=True)
    # Damage to one LVL must not break unrelated reads.
    p = dll.load(archive, b"modding/extracted/FRONT.VRM", 1 << 20, None)
    assert p
    dll.release(p)
    print(f"{count} resources, {len(unique)}/{refs} unique sections, "
          f"{total} -> {length} bytes (saved {total-length}); malformed checks passed")


if __name__ == "__main__":
    pack = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT/"modding/built"
    with TemporaryDirectory() as folder:
        extracted = Path(sys.argv[2]) if len(sys.argv)>2 else ROOT/"modding/extracted"
        check(Path(folder), resources(pack, extracted))
