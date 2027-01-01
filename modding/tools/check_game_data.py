"""Host check for native/game_data.h. Add --eu to include the supplied EU tables."""
import argparse
from pathlib import Path
from struct import pack, unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory
from zlib import adler32


ROOT = Path(__file__).resolve().parents[2]
LIMIT = 65536
READER = r"""
#include <assert.h>
#include "game_data.h"

static GameData indexData;
static unsigned char expected[ASSET_LIMIT], copy[ASSET_LIMIT];

static void missing(const char *tag){
    size_t n=123;
    assert(!assetBlock(tag,&n) && !n);
    assert(!assetRead(tag,copy,0));
    assert(!assetRead(tag,copy,1));
}

int main(int argc,char **argv){
    assert(argc==3);
    packedGame=!strcmp(argv[1],"portable");
    const char *path=ASSET_PATH("game.tpr");
    if(!strcmp(argv[2],"retry")){
        missing("AAAA");
        assert(!rename("ready",path));
    }
    FILE *file=fopen(path,"rb");
    assert(file);
    size_t size=fread(indexData.bytes,1,sizeof indexData.bytes,file);
    if(fgetc(file)!=EOF)size++;
    assert(!ferror(file));
    fclose(file);
    indexData.count=1;
    if(!strcmp(argv[2],"reject")){
        assert(!assetIndex(&indexData,size) && !indexData.count);
        missing("AAAA");
        return 0;
    }
    assert(assetIndex(&indexData,size));
    missing("NONE");
    assert(!remove(path));  // Subsequent lookups must use the same cache.
    for(unsigned i=0;i<indexData.count;i++){
        char tag[4];
        uint32_t length;
        assert(fread(tag,1,4,stdin)==4 && fread(&length,4,1,stdin)==1);
        assert(length && length<sizeof copy);
        assert(fread(expected,1,length,stdin)==length);
        assert(!memcmp(indexData.index[i].tag,tag,4));
        assert(indexData.index[i].size==length);
        assert(length<=size && indexData.index[i].offset<=size-length);
        assert(!memcmp(indexData.bytes+indexData.index[i].offset,expected,length));
        size_t n=0;
        const unsigned char *p=assetBlock(tag,&n);
        assert(p && n==length && !memcmp(p,expected,n));
        memset(copy,0xa5,n+1);
        assert(!assetRead(tag,copy,n-1) && !assetRead(tag,copy,n+1));
        for(size_t j=0;j<=n;j++)assert(copy[j]==0xa5);
        assert(assetRead(tag,copy,n) && !memcmp(copy,expected,n));
        copy[0]^=1;
        assert(assetBlock(tag,&n)==p && n==length && !memcmp(p,expected,n));
    }
    assert(fgetc(stdin)==EOF && !ferror(stdin));
    return 0;
}
"""


def record(tag, data):
    return pack("<4sI", tag.encode("ascii"), len(data)) + data


def archive(body, count):
    return pack("<4sII", b"TPR1", count, adler32(body)) + body


def synthetic(tmp):
    first = record("AAAA", b"\x00")
    last = record("ZZZZ", b"end")
    body = first + record("QXYZ", bytes(range(256))) + last
    good = archive(body, 3)
    full = record("AAAA", bytes(LIMIT - 20))
    many = b"".join(record(f"AA{chr(65+i//26)}{chr(65+i%26)}", b"x") for i in range(97))

    for mode in ("installed", "portable"):
        run(tmp, mode, "retry", good, body)
        run(tmp, mode, "read", good, body)
    run(tmp, "installed", "read", archive(full, 1), full)
    run(tmp, "installed", "read", archive(many[:-9], 96), many[:-9])

    # Recompute checksums on malformed records to reach the structural checks.
    cases = {
        "empty": b"",
        "short header": good[:11],
        "wrong version": b"TPR2" + good[4:],
        "bad digest": good[:-1] + b"!",
        "short tag": archive(first + last[:3], 2),
        "short length": archive(first + last[:7], 2),
        "short payload": archive(body[:-1], 3),
        "lowercase": archive(first + record("ZZZz", b"x"), 2),
        "nonletter": archive(first + record("Z0ZZ", b"x"), 2),
        "duplicate": archive(first + first, 2),
        "unsorted": archive(last + first, 2),
        "empty record": archive(first + record("ZZZZ", b""), 2),
        "huge length": archive(first + b"ZZZZ\xff\xff\xff\xff", 2),
        "zero count": archive(b"", 0),
        "low count": archive(body, 2),
        "high count": archive(body, 4),
        "too many records": archive(many, 97),
        "trailing byte": archive(body + b"\0", 3),
        "oversize valid prefix": archive(full, 1) + b"x",
    }
    for name, data in cases.items():
        try:
            run(tmp, "installed", "reject", data)
        except subprocess.CalledProcessError as error:
            raise AssertionError(name) from error
    print(f"game.tpr: both roots, retry, cache, size limits and {len(cases)} rejection cases passed")


def run(tmp, mode, action, data, expected=b""):
    paths = {"portable": tmp / "refs/game.tpr", "installed": tmp / "native/build/assets/game.tpr"}
    for key, path in paths.items():
        path.parent.mkdir(parents=True, exist_ok=True)
        if key != mode:
            path.write_bytes(archive(record("AAAA", b"wrong root"), 1))
        elif action == "retry":
            path.unlink(missing_ok=True)
            (tmp / "ready").write_bytes(data)
        else:
            path.write_bytes(data)
    subprocess.run(["./reader", mode, action], cwd=tmp, input=expected, check=True)


def check_eu(tmp):
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(ROOT / "web"))
    import combat_data
    import effect_data
    import records
    import scene_data
    import sound_data

    source = (ROOT / "disc/SLES_020.34").read_bytes()
    data = records.game_data(source)
    count, = unpack_from("<I", data, 4)
    sections = {}
    pos = 12
    for _ in range(count):
        tag, size = unpack_from("<4sI", data, pos)
        pos += 8
        sections[tag.decode("ascii")] = data[pos:pos+size]
        pos += size
    body = b"".join(record(tag, sections[tag]) for tag in sorted(sections))
    assert data == archive(body, len(sections))
    run(tmp, "portable", "read", data, body)

    # Check aggregation against each producer, then the original viewer reads
    # independently of the converter's offsets and section sizes.
    for module in (combat_data, effect_data, scene_data, sound_data):
        for tag, payload in module.sections(source).items():
            assert sections[tag] == payload, tag
    assert sections["HICO"] == source[0x6B330:0x6B348]
    assert sections["HBAR"] == source[0x6B348:0x6B358]
    assert sections["WAVE"] == source[0x72F40:0x73040]
    brightness = source[0x712F8:0x71300]
    steps = source[0x6A8CC:0x6A8D4]
    bits = source[0x6A8D4:0x6A8D5]
    assert sections["TGRP"] == brightness + steps + bits
    print(f"game.tpr: {count} EU tags, HUD, waves and terrain passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--eu", action="store_true")
    args = parser.parse_args()
    with TemporaryDirectory() as directory:
        tmp = Path(directory)
        subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", ROOT / "native",
                        "-o", "reader", "-x", "c", "-"], cwd=tmp, input=READER.encode(), check=True)
        synthetic(tmp)
        if args.eu:
            check_eu(tmp)


if __name__ == "__main__":
    main()
