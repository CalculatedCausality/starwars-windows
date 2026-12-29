"""Check native trigger audio against recovered level.c without running the game."""
import argparse
import re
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
    particles = compact("particles.h")
    trigger = particles.split("voidspawnTriggeredEffect(", 1)[1].split("case20:", 1)[1]
    assert trigger.split("break;", 1)[0].endswith(
        "spawnOrQueueExplosion(at,384,2048,15,ticks&1);fxTriggeredExplosionAudio(at);"
    ), "call fxTriggeredExplosionAudio(at) immediately after queueing trigger 20"
    assert particles.count("fxTriggeredExplosionAudio(") == 1
    print("Trigger 20 queues the flash and starts its sound once at the trigger site")


if __name__ == "__main__":
    main()
