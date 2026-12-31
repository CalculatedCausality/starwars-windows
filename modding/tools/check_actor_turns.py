"""Compare the shared pose loop with the original two independent axis tests."""
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "native/src/actor1.c").read_text()
start = source.index("static inline s32 turnsBack(")
helper = source[start:source.index("\n}", start) + 2].replace("turnsBack", "referenceTurn")
program = r"""
#include <assert.h>
#include <string.h>
#include <stdint.h>
#define M2CTX
#include "actor.h"
#define TPM_PORT
#define NON_MATCHING
#include "clones/actor_scripts.c"
HELPER
int main(void) {
    static Model model;
    assert((uintptr_t)&model <= UINT32_MAX);
    SVec expected[257], actual[257];
    Skeleton rig = {.model = (uint32_t)(uintptr_t)&model, .rotationOffsets = actual + 1};
    Body body = {.skeleton = &rig};
    Actor actor = {.body = &body};
    const int speeds[] = {-32768, -1, 0, 1, 44, 2048, 32767};
    for (unsigned s = 0; s < sizeof speeds / sizeof *speeds; ++s) {
        actor.turnSpeed = speeds[s];
        for (int mask = 0; mask < 4; ++mask) {
            for (int base = -32768; base <= 32767; base += 255) {
                int n = 32768 - base;
                model.boneCount = n < 255 ? n : 255;
                memset(expected, 0x5a, sizeof expected);
                for (int i = 1; i <= model.boneCount; ++i) {
                    int angle = base + i - 1;
                    expected[i].x = mask & 1 ? angle : 0;
                    expected[i].y = mask & 2 ? -1 - angle : 0;
                }
                memcpy(actual, expected, sizeof actual);
                for (int i = 1; i <= model.boneCount; ++i) {
                    if (expected[i].y) expected[i].y = referenceTurn(expected[i].y, actor.turnSpeed);
                    if (expected[i].x) expected[i].x = referenceTurn(expected[i].x, actor.turnSpeed);
                }
                relaxPose(&actor);
                assert(!memcmp(actual, expected, sizeof actual));
            }
        }
    }
}
""".replace("HELPER", helper)

with tempfile.TemporaryDirectory() as directory:
    exe = Path(directory) / "turns"
    subprocess.run(["clang", "-std=gnu11", "-O2", "-fwrapv", "-no-pie", "-ffunction-sections",
                    "-Wl,--gc-sections", "-I", ROOT / "native/include", "-I", ROOT / "native",
                    "-x", "c", "-", "-o", exe], input=program, text=True, check=True)
    subprocess.run([exe], check=True)
