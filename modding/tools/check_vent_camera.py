"""After native/build.sh: nice -n 10 python3 -IB modding/tools/check_vent_camera.py

Pass --frames DIR to keep ordinary gameplay BMPs from the private runs.
"""
import argparse
import math
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_population import EXE, benchmark_env, snapshot
from check_vent_collapse import END, prepare


def play(root, flags, end):
    env = benchmark_env()
    env.update(TPM_MOVER_TRACE=f'1:{end}:41', WSLENV=env['WSLENV'] + ':TPM_MOVER_TRACE/w')
    proc = subprocess.run([str((root / EXE).resolve()), 'FEDSHIP', *flags,
                           '--route', 'route.txt', '--route-frame', str(end)],
                          cwd=root, env=env, capture_output=True, text=True,
                          errors='replace', timeout=90)
    if proc.returncode or f'Frame {end} ' not in proc.stdout or 'Mechanics test:' in proc.stdout:
        raise RuntimeError(f'FEDSHIP exit {proc.returncode}: {proc.stdout[-800:]} {proc.stderr}')
    return proc.stdout.splitlines()


def check_duct(views):
    # Both routes pass the same lintel and four decorative ribs before
    # reaching the grate. They extend across the duct down to Z -21760.
    # Check the whole sight line, including the blend out of ground slot 4.
    covered = set()
    for v in views:
        x, y, z = map(int, v[3:6])
        if z != -22016 or not 11776 <= y < 12032 or not 4226 <= x < 6144:
            continue
        ex, ey, ez, yaw, pitch = map(float, v[11:16])
        ahead = (x-ex)*math.sin(yaw) + (y-ey)*math.cos(yaw)
        if (ez >= -21760 or ahead < 200 or
                abs(pitch - math.atan2(z+125-ez, ahead)) > .001):
            raise ValueError(f'Obstructed duct view: {" ".join(v)}')
        for rib in (4352, 4738, 5250, 5506, 5762):
            if ex <= rib <= x:
                covered.add(rib)
    if len(covered) != 5:
        raise ValueError(f'Incomplete duct approach: {sorted(covered)}')


def verify(lines):
    # Discover the start after dialogue and combat, independently for each route.
    drop = next((int(s.split()[1]) for s in lines
                 if s.startswith('Mover ') and s.split()[2:4] == ['41', '16384']), None)
    if drop is None:
        raise ValueError('No #41 approach signal')
    views = {int(s.split()[1]): s for s in lines if s.startswith('View ')}
    check_duct(s.split() for s in views.values())
    crossed = []
    for tick in range(drop + 1, drop + 112):
        fields = views[tick].split()
        x, y, z, heading = map(int, fields[3:7])
        # Both halves of the static vent roof lie on z = y - 33792.
        # Select rays whose unrestricted 480-unit arm crosses its footprint.
        yaw = -heading / 651.89865
        dx = -math.sin(yaw) * math.cos(.44)
        dy = -math.cos(yaw) * math.cos(.44)
        dz = math.sin(.44)
        clearance = y - 33792 - (z + 125)
        if clearance <= 0 or dz <= dy:
            continue
        distance = clearance / (dz - dy)
        if not (distance < 480 and 6400 <= x + dx*distance <= 6912
                and 11008 <= y + dy*distance <= 11520):
            continue
        ex, ey, ez, angle, pitch = map(float, fields[11:16])
        # Check the actual view, including clearance for the top of the
        # player. Gameplay projects +/-2.5 at depth 4 (projection.h).
        ahead = (x-ex)*math.sin(angle) + (y-ey)*math.cos(angle)
        top = z + 218 - ez
        depth = ahead*math.cos(pitch) + top*math.sin(pitch)
        up = top*math.cos(pitch) - ahead*math.sin(pitch)
        if (fields[10] != '0' or ez >= ey - 33792 or ahead < 170
                or depth <= 4 or not 0 < up < .59*depth
                or abs(math.remainder(angle-yaw, math.tau)) > .001
                or abs(pitch - math.atan2(z+125-ez, ahead)) > .001):
            raise ValueError(f'Follow arm failed at #41 +{tick-drop}: {views[tick]}')
        crossed.append(tick)
    landing = views[drop+140].split()
    if len(crossed) < 20 or landing[5] != '-23296' or landing[10] != '4':
        raise ValueError('Expected descent through the chute and camera 4 at landing')
    return drop, crossed, views


def check(root, frames):
    snapshot(root)
    prepare(root, trace_view=True)
    for edition, flags in [('Expanded', []), ('Base', ['--original'])]:
        drop, crossed, views = verify(play(root, flags, END))
        print(f'{edition}: #41 at {drop}, {len(crossed)} clear rays '
              f'from {crossed[0]} to {crossed[-1]}, camera 4 on landing', flush=True)
        if frames:
            frames.mkdir(parents=True, exist_ok=True)
            for tick in (drop+19, crossed[0], crossed[len(crossed)//2], crossed[-1], drop+140):
                if views[tick] not in play(root, flags, tick):
                    raise ValueError(f'Camera changed during capture at tick {tick}')
                shutil.copyfile(root / 'native/build/level.bmp', frames / f'{edition}-{tick}.bmp')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--frames', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(dir='native/build', prefix='vent-camera-') as folder:
        check(Path(folder), args.frames)
