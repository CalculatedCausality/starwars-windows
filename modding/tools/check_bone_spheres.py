"""Exercise the native bone sphere lookup with host Clang and sanitizers."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
PRELUDE = r"""
#include <assert.h>
#include <limits.h>
#include <stdint.h>
#define M2CTX
#include "game.h"

static Model model;

static Matrix matrices[33];
static ModelBone bones[33];
static ModelPart parts[2];
static Skeleton skeleton = {.bones=matrices, .drawn=-1};
static Body body = {.skeleton=&skeleton, .height=11, .x=7, .y=8, .z=9};
static int calls, expectedBone, expectedPart;

void rotateByTransposeAndTranslate(SVec* to, SVec* center, Matrix* matrix) {
    ++calls;
    assert(matrix == &matrices[expectedBone]);
    assert(center == &parts[expectedPart].center);
    *to = (SVec){11, 12, 13};
}
"""

CASES = r"""
static void check(int bone, int part) {
    SVec at = {0};
    calls = 0;
    expectedBone = bone;
    expectedPart = part;
    int radius = getBoneBoundingSphere(&body, bone, &at);
    if (part >= 0) {
        assert(calls == 1 && radius == parts[part].radius);
        assert(at.x == 11 && at.y == 12 && at.z == 13);
    } else {
        assert(calls == 0 && radius == 20);
        if (body.skeleton && skeleton.bones)
            assert(at.x == 1 && at.y == -2 && at.z == 8);
        else
            assert(at.x == 7 && at.y == 8 && at.z == 14);
    }
}

int main(void) {
    assert((uintptr_t)&model <= UINT32_MAX);
    skeleton.model = (u32)(uintptr_t)&model;
    model = (Model){.unk0=2, .parts=parts, .boneCount=33, .bones=bones};
    matrices[0] = (Matrix){.t={1,-2,3}};
    parts[0].radius = 37;
    parts[1].radius = 56;
    bones[31].part = 1;
    check(0, 0);
    check(31, 1);
    check(32, -1);
    check(-1, -1);
    check(INT_MIN, -1);
    check(INT_MAX, -1);
    skeleton.drawn = 1;
    check(31, -1);
    skeleton.drawn = -1;
    model.boneCount = 31;
    check(31, -1);
    bones[0].part = -1;
    check(0, -1);
    bones[0].part = 2;
    check(0, -1);
    bones[0].part = 127;
    check(0, -1);
    bones[0].part = 0;
    model.parts = NULL;
    check(0, -1);
    model.parts = parts;
    model.bones = NULL;
    check(0, -1);
    skeleton.model = 0;
    check(0, -1);
    skeleton.bones = NULL;
    check(0, -1);
    body.skeleton = NULL;
    check(0, -1);
}
"""


def main():
    source = '#include "clones/body_physics.c"\n'
    with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR", "/tmp/opencode")) as work:
        exe = Path(work) / "spheres"
        subprocess.run(["clang", "-O2", "-no-pie", "-fsanitize=address,undefined",
                        "-fno-sanitize-recover=all", "-I", ROOT / "native/include",
                        "-ffunction-sections", "-Wl,--gc-sections", "-I", ROOT / "native",
                        "-x", "c", "-", "-o", exe], input=PRELUDE + source + CASES,
                       text=True, cwd=work, env=dict(os.environ, TMPDIR=work), check=True)
        subprocess.run([exe], cwd=work, check=True)


if __name__ == "__main__":
    main()
