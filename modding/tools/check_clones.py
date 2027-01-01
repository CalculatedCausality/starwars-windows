"""Compile selected shared C modules in isolation. See native/README.md."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(TOOLS.parents[1] / "web"))
from level_names import BATTLE_VARIANTS, CAMPAIGN, CUSTOM
import world_data

ROOT = TOOLS.parents[1]
NATIVE = ROOT / "native"
CHECKS = ("actors", "script_effects", "motion", "ground", "movers", "audio", "animation", "levels")


def check(name, directory):
    source = TOOLS / f"check_clone_{name}.c"
    flags = ["-O2", "-std=c11", "-Wall", "-Wextra", "-Werror", "-fwrapv",
             "-fno-strict-aliasing", "-I", NATIVE, "-I", NATIVE / "include"]
    if name == "levels":
        # Validate actual LVL offsets using the game's 32-bit layout.
        output = directory / "levels.js"
        compiler = ["emcc", "-DTPM_PORT", "-DNON_MATCHING", "-sNODERAWFS=1", "-sENVIRONMENT=node"]
        web = NATIVE / "build/web"
        run = ["node", output, web / "world.tpr"]
        for level in CAMPAIGN:
            key = f"modding/extracted/{level}.LVL"
            # RACE, BIGCITY and FINAL ship with restored scenes.
            reference = directory / f"{level}.LVL"
            reference.write_bytes(world_data.campaign_level(level, (ROOT / key).read_bytes()))
            run.extend([key, reference])
        for level in CUSTOM + BATTLE_VARIANTS:
            # Only the web pack can supply bonus references; installed maps may be stale.
            reference = web / "pack" / f"{level}.LVL"
            run.extend([f"modding/built/{level}.LVL", reference if reference.is_file() else "-"])
    else:
        output = directory / name
        compiler = ["cc", "-fsanitize=undefined", "-fno-sanitize-recover=all"]
        if name in ("actors", "script_effects", "animation", "motion"):
            compiler.append("-DM2CTX")
        if name == "animation":
            compiler.append("-no-pie")
        run = [output]
    variants = [[], ["-U__SSE2__"]] if name == "animation" else [[]]
    for extra in variants:
        subprocess.run([*compiler, *flags, *extra, source, "-o", output], check=True)
        subprocess.run(run, check=True)
    print(f"Passed: {name}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("modules", nargs="+", choices=CHECKS)
    with tempfile.TemporaryDirectory() as tmp:
        for module in parser.parse_args().modules:
            check(module, Path(tmp))
