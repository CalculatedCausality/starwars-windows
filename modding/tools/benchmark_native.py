"""Run fresh native Windows processes; each warms up before measuring.

nice -n 10 python3 -IB modding/tools/benchmark_native.py BATTLE FEDSHIP --out run.json
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
from statistics import median
import subprocess
import sys

if __name__ == '__main__':
    sys.path.insert(0, str(Path(__file__).resolve().parent))
from level_names import BATTLE_VARIANTS, EXTRACTED_CAMPAIGN

ROOT = Path(__file__).resolve().parents[2]
EXE = ROOT / "native/build/level.exe"


def sha256(path):
    with path.open("rb") as f:
        digest = hashlib.sha256()
        for block in iter(lambda: f.read(1024 * 1024), b""):
            digest.update(block)
        return digest.hexdigest()


def pack_files(level):
    built = ROOT / "modding/built"
    extracted = ROOT / "modding/extracted"
    custom = (built / f"{level}.LVL").is_file()
    shared = 'BATTLE' if level in BATTLE_VARIANTS else level
    for ext in ("LVL", "VRJ", "VRM", "MIS"):
        name = f"{level if ext == 'LVL' else shared}.{ext}"
        if (custom or (ext == "MIS" and level in EXTRACTED_CAMPAIGN)) and (built / name).is_file():
            yield built / name
        elif ext != "MIS" and (extracted / name).is_file():
            yield extracted / name
    if custom and shared != 'BATTLE':
        yield from sorted(built.glob("*.unit"))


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
    parser.add_argument("levels", nargs="+", type=str.upper)
    parser.add_argument("--ticks", type=int, default=600, help="measured ticks per run")
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--out", required=True, type=Path, help="new JSON report")
    args = parser.parse_args()
    if not all(re.fullmatch("[A-Z0-9_]+", name) for name in args.levels):
        parser.error("use bare level names")
    if args.runs < 1 or not 1 <= args.ticks <= 180000:
        parser.error("use positive runs and 1–180000 ticks")

    files = {p for name in args.levels for p in pack_files(name)}
    report = {
        "checkout": git("rev-parse", "HEAD"),
        "dirty": bool(git("--no-optional-locks", "status", "--porcelain")),
        "exe_sha256": sha256(EXE),
        "pack_sha256": {p.relative_to(ROOT).as_posix(): sha256(p) for p in sorted(files)},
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
