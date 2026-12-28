"""Compare prepareActorFrame's bone loop with the original two independent tests."""
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / "native/src/actor1.c").read_text()
start = source.index("static inline s32 turnsBack(")
helper = source[start:source.index("\n}", start) + 2]
start = source.index("        for (i = 0; i < model->boneCount;", start)
loop = source[start:source.index("\n    }\n    updateActorGroundLighting", start)]
program = r"""
#include <assert.h>
#include <string.h>
#define M2CTX
#include "actor.h"
HELPER
static void update(Actor *actor, Model *model, SVec *turns) {
    int i;
LOOP
}
int main(void) {
    Actor actor = {0};
    Model model = {0};
    SVec expected[257], actual[257];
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
                    if (expected[i].y) expected[i].y = turnsBack(expected[i].y, actor.turnSpeed);
                    if (expected[i].x) expected[i].x = turnsBack(expected[i].x, actor.turnSpeed);
                }
                update(&actor, &model, actual + 1);
                assert(!memcmp(actual, expected, sizeof actual));
            }
        }
    }
}
""".replace("HELPER", helper).replace("LOOP", loop)

with tempfile.TemporaryDirectory() as directory:
    exe = Path(directory) / "turns"
    subprocess.run(["clang", "-std=gnu11", "-O2", "-fwrapv", "-I", ROOT / "native/include",
                    "-x", "c", "-", "-o", exe], input=program, text=True, check=True)
    subprocess.run([exe], check=True)
