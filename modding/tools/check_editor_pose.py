"""Default: read-only LVL/frame-zero reference. --sampler: isolated C regression (cc)."""
from collections import Counter
from pathlib import Path
from struct import iter_unpack, unpack_from
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
ORIGINAL = "FEDSHIP SWAMP GUNGA GARDEN QUEEN ESPA RACE MAUL BIGCITY ASSAULT FINAL"
PACK = "FEDSHIP SWAMP GARDEN QUEEN ASSAULT FINAL BATTLE BATTLE512 BATTLE1024 BATTLE2048 CANYON RELAY GEONOSIS"
PLAYERS = {"obiwan.baf", "quigon.baf", "panaka.baf", "queen.baf"}


def check_sampler():
    # Compile the actual sampler and its game interpolation helpers without GL.
    native = ROOT.parent / "native"
    game = (native / "src/game_57738.c").read_text()
    models = (native / "editor/models.h").read_text()
    code = r"""
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "game.h"
static u8 file[2048];
static unsigned length=sizeof file;
static unsigned word(const u8 *p){unsigned x; memcpy(&x,p,4); return x;}
"""
    code += game[game.index("#define BETWEEN("):game.index("static void pose(")]
    code += models[models.index("static int edModelSpan("):models.index("static int edBoneTree(")]
    code += r"""
int main(void){
    ModelBone rest[32]={0}, posed[32];
    rest[31].place.x=100;
    rest[31].part=7;
    BodyKind k={.animCount=2,.anims=(AnimSounds*)1024,
                .model={.boneCount=32,.bones=rest}};
    /* Only clip 1 exists. Bone 31 moves and crosses the angle seam at tick 2. */
    unsigned seq=1536;
    memcpy(file+1024+sizeof(AnimSounds)+32,&seq,4);
    const u8 data[]={32,0,0,0, 0,0,0,128, 0,0,8,0, 4,0,0,0,
                     2,0,0,0, 192,120,0,0, 4,10,0,0, 0,136,0,0};
    memcpy(file+seq,data,sizeof data);
    assert(!edSamplePose(&k,0,0,posed) && !edSamplePose(&k,2,0,posed));
    assert(!edSamplePose(&k,1,8,posed));
    file[seq]=k.model.boneCount=33;
    assert(!edSamplePose(&k,1,0,posed));
    file[seq]=k.model.boneCount=32;
    assert(edSamplePose(&k,1,2,posed));
    assert(posed[31].place.x==120 && posed[31].angles.x==2048);
    assert(posed[31].part==7 && !memcmp(posed,rest,31*sizeof *rest));
    assert(edSamplePose(&k,1,4,posed) && posed[31].angles.x==-1920);
    assert(edSamplePose(&k,1,6,posed) && posed[31].place.x==120);
    file[seq+16]|=ANIM_HOLDS;
    assert(edSamplePose(&k,1,6,posed) && posed[31].place.x==140);
    assert(rest[31].place.x==100 && rest[31].angles.x==0);
    file[seq+24]=9; /* Even a future key must validate before using the pose. */
    assert(!edSamplePose(&k,1,2,posed));
}
"""
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "pose"
        subprocess.run(["cc", "-DM2CTX", "-I", native / "include", "-x", "c", "-", "-o", exe],
                       input=code, text=True, check=True)
        subprocess.run([exe], cwd=tmp, check=True)
    print("Editor sampler: clip selection, interpolation, loop, hold and bounds passed")


def span(data, start, size):
    assert start >= 0x1B8 and start % 4 == 0 and start + size <= len(data)
    return memoryview(data)[start:start + size]


def inspect(data, kind):
    count, table = unpack_from("<hI", kind, 0x3A)
    n, bones = unpack_from("<II", kind, 0x4C)
    assert 1 <= n <= 32 and count >= 0
    rest = span(data, bones, 24 * n)
    if not count:
        return "absent"
    seq, = unpack_from("<I", span(data, table, count * 36), 32)
    size, mask, length = unpack_from("<B3xI2xh", span(data, seq, 12))
    assert size == n and not mask >> n and 0 < length <= 255
    if not mask:
        return "empty"
    moved = [i for i in range(n) if mask & (1 << i)]
    header = 12 + 2 * len(moved)
    offsets = unpack_from(f"<{len(moved)}H", span(data, seq, header), 12)
    rotates = translates = False
    for i, words in zip(moved, offsets):
        assert 4 * words >= header
        start = seq + 4 * words
        initial = span(data, start, 8)
        keys, flags = initial[0] & 127, initial[4] & 192
        assert keys
        stride = 8 if flags == 192 else 4
        channel = span(data, start, 8 + stride * (keys - 1))
        place, angle = 0, 4
        if flags:
            times = list(channel[8::stride])
            assert times == sorted(set(times)) and all(t <= length for t in times)
            if times and times[0] == 0:
                if flags & 64:
                    place = 8
                if flags & 128:
                    angle = 8 + stride - 4
        translates |= any(channel[place + 1:place + 4])
        before = unpack_from("<hhh", rest, 24 * i + 16)
        after = unpack_from("bbb", channel, angle + 1)
        rotates |= any((16 * a - b) % 4096 for a, b in zip(after, before))
    return "rotated" if rotates else "translated" if translates else "unchanged"


def main():
    totals, changed, players = Counter(), set(), Counter()
    for folder, levels in (("extracted", ORIGINAL), ("built", PACK)):
        for level in levels.split():
            path = ROOT / folder / (level + ".LVL")
            data = path.read_bytes()
            count, table = unpack_from("<II", data, 24)
            for offset, in iter_unpack("<I", span(data, table, count * 4)):
                kind = span(data, offset, 0x70)
                name = bytes(kind[:36]).split(b"\0")[0].decode("ascii").lower()
                if name in {"null", "null.baf"}:
                    continue
                try:
                    result = inspect(data, kind)
                except AssertionError as error:
                    raise AssertionError((path, name, offset)) from error
                totals[result] += 1
                if result in {"rotated", "translated"}:
                    changed.add(name)
                    if name in PLAYERS:
                        players[name] += 1
    assert set(players) == PLAYERS
    print(len(ORIGINAL.split()) + len(PACK.split()), "LVLs:", totals)
    print(len(changed), "distinct changed names; player changes:", players)


if __name__ == "__main__":
    if sys.argv[1:] == ["--sampler"]:
        check_sampler()
    else:
        main()
