"""Check native trigger audio against recovered level.c without running the game."""
import argparse
import re
import subprocess
from tempfile import TemporaryDirectory
from pathlib import Path


NATIVE = Path(__file__).resolve().parents[2] / "native"


def compact(path):
    text = (NATIVE / path).read_text(encoding="utf-8")
    return re.sub(r"\s+", "", re.sub(r"/\*.*?\*/|//[^\n]*", "", text, flags=re.S))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--helper-only", action="store_true",
                        help="check the sound definition before wiring particles.h")
    args = parser.parse_args()
    original = compact("src/level.c").split("voidspawnTriggeredEffect(", 1)[1]
    original = original.split("case20:", 1)[1].split("break;", 1)[0]
    assert original.endswith(
        "spawnOrQueueExplosion(at,384,2048,15,rand()&1);"
        "setCustomSoundParameter(0,255);setCustomSoundParameter(3,999<<12);"
        "playCustomSoundEffect(0,0x8116,NULL,&at->x,SND_OWN_VOLUME);"
    )
    effects = compact("effects.h")
    assert (
        "staticvoidfxTriggeredExplosionAudio(constSVec*at){"
        "effectVoice((SoundDef){0x8116,0,255,SND_OWN_VOLUME,999<<12},NULL,&at->x);}"
    ) in effects.split('#include"particles.h"', 1)[0]
    assert effects.count("fxTriggeredExplosionAudio(") == 1
    if args.helper_only:
        print("Trigger 20 sound definition matches level.c; caller unchecked")
        return
    particles = (NATIVE / "particles.h").read_text()
    source = r'''
#include <assert.h>
typedef struct {int x,y,z;} SVec;
static int ticks, D_800B6AD4, stage;
static SVec point;
#define fxSource(p,id,follow) assert(!stage && (id)==16)
#define fxFlash(...) assert(0)
#define spawnSparkBurst(...) assert(!stage)
static void spawnOrQueueExplosion(SVec *p,int size,int speed,int delay,int kind){
    assert(!stage && p==&point && size==384 && speed==2048 && delay==15 && kind==(ticks&1));
    stage=1;
}
static void fxTriggeredExplosionAudio(SVec *p){
    assert(stage==1 && p==&point);
    stage=2;
}
'''
    for name in ("static void triggerBlast(", "void spawnTriggeredEffect("):
        start = particles.index(name)
        source += particles[start:particles.index("\n}", start)+2] + "\n"
    source += r'''
int main(void){
    for(ticks=0;ticks<2;ticks++){
        stage=0;
        spawnTriggeredEffect(&point,20);
        assert(stage==2);
    }
}
'''
    with TemporaryDirectory() as directory:
        binary = Path(directory) / "trigger-audio"
        subprocess.run(["cc", "-std=c11", "-Wall", "-Werror", "-x", "c", "-", "-o", binary],
                       text=True, input=source, check=True)
        subprocess.run([binary], check=True)
    print("Trigger 20 queues the flash and starts its sound once at the trigger site")


if __name__ == "__main__":
    main()
