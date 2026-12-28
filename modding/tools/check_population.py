"""After bash native/build.sh: nice -n 10 python3 -IB modding/tools/check_population.py

Print JSON lines. Each fresh process measures idle-input simulation after
warmup. Counts are start / batch-boundary peak / end; combatants approximate
living NPCs on sides 1 and 2. No rendering, playback or disc audio image.
Extra ranks share existing scripts and squad flags; casualties vary by size.
"""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from benchmark_native import parse_result, sha256
from level import Level

EXE = Path('native/build/level.exe')
MAP = Path('modding/built/BATTLE.LVL')
TICKS = 300


def snapshot(root):
    receipt = EXE.with_suffix('.exe.sha256')
    expected = receipt.read_text(encoding='ascii').split()
    if len(expected) != 2 or expected[1] != 'build/level.exe':
        raise ValueError('Expected the receipt from native/build.sh')
    for source in (EXE, Path('disc/SLES_020.34'),
                   *(Path('modding/extracted') / name for name in
                     ('FRONT.VRM', 'TPAGE1.BTP', 'ETITLE.VRM')),
                   MAP, MAP.with_suffix('.VRJ'), MAP.with_suffix('.VRM')):
        dest = root / source
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, dest)
    if sha256(root / EXE) != expected[0]:
        raise ValueError('Executable differs from the last native build. Rebuild with native/build.sh.')


def population(raw, count):
    level = Level(raw)
    if len(level.table) != 271 or not 271 <= count <= 1024:
        raise ValueError('expected the 271-spawn BATTLE layout')
    # field.py: flat prop-free wings, clear of central rocks, player,
    # original ranks (|dy| <= 1696) and launchers at (-5170, ±1930).
    # Alternate teams and flanks; smaller runs use the same first ranks.
    for row in range(11):
        for depth in range(18):
            for flank in (-1, 1):
                for side, x in ((1, -3490 - 144*depth), (2, -2820 + 144*depth)):
                    if len(level.table) == count:
                        return raw if count == 271 else level.finish()
                    dy = 2000 + 136*row
                    if abs(x + 5170) < 240 and dy < 2170:
                        continue
                    # Only single-waypoint active infantry. Never copy the
                    # transport or reindex its byte-sized passenger links.
                    src = 0 if side == 1 else (130 if flank < 0 else 195)
                    a = level.actors[src]
                    at = a['at']
                    if (a['name'] != ('gunggrd' if side == 1 else 'baron')
                            or not a['flags'] & 1 or a['way'] != 1
                            or raw[at+24] != side or any(raw[at+0x24:at+0x34])):
                        raise ValueError(f'unexpected troop template {src}')
                    level.add(src, [(x, -10240 + flank*dy, -24576)])
    raise ValueError('deployment area full')


def deployments(root):
    """Validate each generated scenario identically for both Windows timers."""
    path = root / MAP
    raw = path.read_bytes()
    for count in (271, 512, 1024):
        data = population(raw, count)
        level = Level(data)
        if len(level.table) != count or any(
                a['script'] >= level.u32(8) or a['model'] >= level.u32(6)
                or any(i >= count for i in data[a['at']+0x24:a['at']+0x34])
                for a in level.actors):
            raise ValueError('invalid spawn table')
        path.write_bytes(data)
        yield count, sha256(path)


def benchmark_env():
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith('TPM_')}
    # saveLocation creates its directory even for a benchmark.
    env.update(LOCALAPPDATA='.', WSLENV='LOCALAPPDATA/w')
    return env


def check(root):
    env = benchmark_env()
    print(json.dumps({'exe_sha256': sha256(root / EXE), 'scope': __doc__}), flush=True)
    for count, level_hash in deployments(root):
        proc = subprocess.run([str((root / EXE).resolve()), 'BATTLE', '--benchmark', str(TICKS)],
                              cwd=root, env=env, capture_output=True, timeout=120,
                              text=True, errors='replace')
        if proc.returncode:
            raise RuntimeError(f'{count} exit {proc.returncode}: {proc.stdout[-1500:]} {proc.stderr}')
        result = parse_result(proc.stdout, TICKS, disc_audio=False)
        if (result['reverb'] or result['classic_squads']
                or result['combatants'][0] < count * .85 or result['combatants'][2] <= 0):
            raise ValueError('unexpected settings or live population')
        print(json.dumps(dict(spawns=count, lvl_sha256=level_hash,
                              exit_code=proc.returncode, **result)), flush=True)


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='population-') as folder:
        snapshot(Path(folder))
        check(Path(folder))
