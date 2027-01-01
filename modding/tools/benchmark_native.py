"""Run fresh native Windows processes; each warms up before measuring.

nice -n 10 python3 -IB modding/tools/benchmark_native.py BATTLE FEDSHIP --out run.json
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
from statistics import median
import subprocess
import sys

if __name__ == '__main__':
    sys.path.insert(0, str(Path(__file__).resolve().parent))
from level_names import BATTLE_VARIANTS, CAMPAIGN, CUSTOM

ROOT = Path(__file__).resolve().parents[2]
EXE = ROOT / "native/build/level.exe"


def sha256(path):
    with path.open("rb") as f:
        digest = hashlib.sha256()
        for block in iter(lambda: f.read(1024 * 1024), b""):
            digest.update(block)
        return digest.hexdigest()


def pack_files(level):
    """Loose reference inputs for modding and conversion comparisons."""
    if level not in CAMPAIGN + CUSTOM + BATTLE_VARIANTS:
        raise ValueError(f"Unknown level: {level}")
    campaign = level in CAMPAIGN
    folder = ROOT / ("modding/extracted" if campaign else "modding/built")
    shared = 'BATTLE' if level in BATTLE_VARIANTS else level
    for ext in ("LVL", "VRJ", "VRM", "MIS"):
        name = f"{level if ext == 'LVL' else shared}.{ext}"
        if ext == "MIS" and campaign:
            continue
        if (folder / name).is_file():
            yield folder / name


def script_hashes(levels):
    scripts = {"BATTLE" if level in BATTLE_VARIANTS else level
               for level in levels if level not in CAMPAIGN}
    hashes = {}
    for name in sorted(scripts):
        script = f"modding/built/{name}.MIS"
        try:
            hashes[script] = sha256(ROOT / script)
        except FileNotFoundError:
            if name != "BATTLE":
                raise
            # BATTLE and its variants also run without a mission script.
            hashes[script] = None
    return hashes


def parse_result(stdout, ticks, *, disc_audio=True):
    lines = [s[10:] for s in stdout.splitlines() if s.startswith("BENCHMARK ")]
    if len(lines) != 1:
        raise ValueError("expected one BENCHMARK line")
    data = json.loads(lines[0])
    if data["ticks"] != ticks or data["warmup"] <= 0 or data["batch"] <= 0:
        raise ValueError("unexpected tick counts")
    wall = data["wall_ms"]
    if not (math.isfinite(wall) and wall > 0
            and math.isclose(data["ms_per_tick"], wall / ticks, rel_tol=1e-5)
            and math.isclose(data["realtime_30hz"], 1000 * ticks / (30 * wall), rel_tol=1e-5)):
        raise ValueError("inconsistent timing")
    for key in ("actors", "combatants", "shots", "bodies"):
        start, peak, end = data[key]
        if min(start, end) < 0 or peak < max(start, end):
            raise ValueError(f"inconsistent {key} counts")
    if data["audio_disc"] != int(disc_audio) or data["trace"]:
        raise ValueError(f"comparison requires disc audio {int(disc_audio)} and tracing off")
    return data


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("levels", nargs="+", type=str.upper, choices=CAMPAIGN + CUSTOM + BATTLE_VARIANTS)
    parser.add_argument("--ticks", type=int, default=600, help="measured ticks per run")
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--out", required=True, type=Path, help="new JSON report")
    args = parser.parse_args()
    if args.runs < 1 or not 1 <= args.ticks <= 180000:
        parser.error("use positive runs and 1–180000 ticks")

    from native_fixture import records
    # Measure the same verified sound banks and maps as the installed player.
    assets = EXE.parent / "assets"
    hashes = {str((assets / name).relative_to(ROOT)): records.check(assets / name, allow_legacy=True)
              for name in records.RECORDS}
    hashes.update(script_hashes(args.levels))
    report = {
        "checkout": git("rev-parse", "HEAD"),
        "dirty": bool(git("--no-optional-locks", "status", "--porcelain")),
        "exe_sha256": sha256(EXE),
        "pack_sha256": hashes,
        "counts": "start, sampled peak, end; combatants = living NPCs on sides 1 and 2",
        "runs": [],
    }
    failed = False
    print("Headless simulation with audio processing, no rendering. Median of warmed runs:")
    with args.out.open("x", encoding="utf-8") as out:
        for level in args.levels:
            times = []
            for _ in range(args.runs):
                cmd = [str(EXE), level, "--benchmark", str(args.ticks)]
                run = {"command": cmd}
                report["runs"].append(run)
                try:
                    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True)
                    run.update(exit_code=proc.returncode, stdout=proc.stdout.decode(errors="replace"),
                               stderr=proc.stderr.decode(errors="replace"))
                    if proc.returncode:
                        raise ValueError(f"native exit {proc.returncode}")
                    if "audio disabled" in run["stderr"]:
                        raise ValueError("benchmark ran without audio")
                    run["result"] = parse_result(run["stdout"], args.ticks)
                    times.append(run["result"]["ms_per_tick"])
                except (OSError, ValueError, TypeError, KeyError) as exc:
                    run["error"] = str(exc)
                    print(f"{level}: {exc}", file=sys.stderr)
                    failed = True
                    break
            if len(times) == args.runs:
                ms = median(times)
                print(f"{level} ({len(times)} × {args.ticks} ticks): {ms:.4f} ms/tick, "
                      f"{1000 / (30 * ms):.2f}× real time at 30 Hz")
        json.dump(report, out, indent=2)
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
