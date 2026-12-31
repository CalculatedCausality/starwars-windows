"""Compare flight, contacts and hit records with the released C on i386 Linux."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
NATIVE = ROOT / "native"


def reference():
    # Keep the two gameplay corrections shipped by 31b372f. Do not depend
    # on line numbers, or on the compiler script that used to inject them.
    source = (NATIVE / "src/main.c").read_text()
    replacements = {
        "destroyShot(s); /* (and it is still used below) */": "destroyShot(s); s = NULL;",
        "normalizeVectorAndGetLength(s->speed.x, s->speed.y, s->speed.z, &d);\n        buildDirection":
            "saberReturn(s, by);\n        normalizeVectorAndGetLength(s->speed.x, s->speed.y, "
            "s->speed.z, &d);\n        buildDirection",
    }
    for old, new in replacements.items():
        if source.count(old) != 1:
            raise ValueError(f"Check the reference correction: {old}")
        source = source.replace(old, new)
    return 'void saberReturn(void *, void *);\n' + source


def main():
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        cc = ["clang", "-m32", "-std=gnu11", "-ffreestanding", "-O2", "-fwrapv",
              "-fno-strict-aliasing", "-fno-pie", "-ffunction-sections", "-mstackrealign",
              "-msse2", "-fno-math-errno", "-DTPM_PORT", "-DNON_MATCHING",
              "-I", NATIVE, "-I", NATIVE / "include"]
        names = ("allocateShot destroyShot bounceShotOffSurface updateShotFlight "
                 "dispatchShotFrameEvents handleShotTouch lookupHitDamageAndFlags").split()
        common = [*cc, "-include", "bridge.h", *(f"-D{n}=ref_{n}" for n in names)]
        flight, hits = folder / "flight.o", folder / "hits.o"
        subprocess.run([*common, "-Dmain=referenceMain", "-DD_80079354=shotKinds",
                        "-DD_800B6DDC=activeShots", "-DD_800B6B94=shotTick",
                        "-x", "c", "-", "-c", "-o", flight], input=reference(), text=True, check=True)
        subprocess.run([*common, "-DspawnImpactEffectAtCoords=levelImpact",
                        "-c", NATIVE / "src/level.c", "-o", hits], check=True)
        exe = folder / "shots"
        subprocess.run([*cc, "-Wall", "-Werror", "-nostdlib", "-no-pie", "-Wl,--gc-sections",
                        Path(__file__).with_suffix(".c"), flight, hits, "-o", exe], check=True)
        subprocess.run([exe], check=True, timeout=30)
        print("Matched 65,536 shot scenarios, 41 allocation kinds and 16,000 hit-profile queries")


if __name__ == "__main__":
    main()
