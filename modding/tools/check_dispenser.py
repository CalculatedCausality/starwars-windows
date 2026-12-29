"""After native/build.sh: nice -n 10 python3 -IB modding/tools/check_dispenser.py"""
from math import cos, degrees, isfinite, remainder, sin, tau
from pathlib import Path
import subprocess
import sys
from typing import NamedTuple

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'modding/tools'))
from check_population import EXE, benchmark_env

END = 1465


class View(NamedTuple):
    tick: int
    line: int
    x: int
    y: int
    z: int
    heading: int
    button: int
    pressing: int
    hp: int
    camera: int
    ex: float
    ey: float
    ez: float
    yaw: float
    pitch: float


def framing(v):
    # viewer.c modelview and glFrustum, using a conservative 4:3 viewport.
    x, y = v.x - v.ex, v.y - v.ey
    right = x*cos(v.yaw) - y*sin(v.yaw)
    forward = x*sin(v.yaw) + y*cos(v.yaw)
    for height in (0, 125, 200):  # feet, follow target, head
        z = v.z + height - v.ez
        depth = forward*cos(v.pitch) + z*sin(v.pitch)
        up = z*cos(v.pitch) - forward*sin(v.pitch)
        if not 4 < depth < 60000:
            raise ValueError(f'tick {v.tick}: height {height} clipped, depth {depth:.2f}')
        nx, ny = 1.2*right/depth, 1.6*up/depth
        if not (abs(nx) < 1 and abs(ny) < 1):
            raise ValueError(f'tick {v.tick}: height {height} outside frame '
                             f'({nx:.3f}, {ny:.3f}), depth {depth:.2f}')


def check(text, mode):
    folder = 'extracted' if mode == 'original' else 'built'
    if f'Loading modding/{folder}/FEDSHIP.LVL' not in text.splitlines():
        raise ValueError(f'expected FEDSHIP from modding/{folder}')
    views = []
    for line in text.splitlines():
        if not line.startswith('View '):
            continue
        fields = line.split()[1:]
        try:
            v = View(*map(int, fields[:10]), *map(float, fields[10:]))
        except (ValueError, TypeError) as exc:
            raise ValueError(f'invalid trace: {line}') from exc
        # The earlier door also uses camera 4. Start on the dispenser approach.
        if v.line >= 11:
            views.append(v)
    if not views or views[0].line != 11 or views[-1].tick != END:
        raise ValueError(f'incomplete dispenser trace through {END}: last {views[-1:]}')

    changes = []
    peak_yaw = peak_pitch = 0
    for v in views:
        if not all(map(isfinite, v[10:])):
            raise ValueError(f'non-finite camera: {v}')
        framing(v)
        # No orbit input here. Catch gradual reversals as well as sudden cuts.
        offset = degrees(remainder(v.yaw + v.heading*tau/4096, tau))
        if abs(offset) > 15:
            raise ValueError(f'tick {v.tick}: yaw off player heading by {offset:.1f}°')
    for a, b in zip(views, views[1:]):
        if b.tick != a.tick + 1:
            raise ValueError(f'nonconsecutive View ticks {a.tick}, {b.tick}')
        if a.camera != b.camera:
            changes.append((a.camera, b.camera, b.tick))
        dy = abs(degrees(remainder(b.yaw - a.yaw, tau)))
        dp = abs(degrees(b.pitch - a.pitch))
        if max(dy, dp) > 10:
            raise ValueError(f'ticks {a.tick}-{b.tick}: camera {a.camera}->{b.camera} '
                             f'jump yaw {dy:.2f}°, pitch {dp:.2f}°')
        peak_yaw, peak_pitch = max(peak_yaw, dy), max(peak_pitch, dp)

    if [(a, b) for a, b, _ in changes] != [(0, 4), (4, 0)]:
        raise ValueError(f'expected camera 0->4->0, got transitions {changes}')
    entry, exit_tick = (tick for _, _, tick in changes)
    inside = [v for v in views if v.camera == 4]
    press = next((v for v in inside if v.button == 5 and v.pressing == 1), None)
    if press is None:
        raise ValueError(f'no active switch 5 press during camera 4 ({entry}-{exit_tick})')
    heal = next(((a, b) for a, b in zip(inside, inside[1:])
                 if a.tick >= press.tick and 0 < a.hp < b.hp == 100), None)
    if heal is None:
        raise ValueError(f'no heal to full after switch 5 at {press.tick}, '
                         f'HP at press {press.hp}, before exit {inside[-1].hp}')
    before, after = heal
    return (f'{mode}: camera 4 entered {entry}, switch 5 pressed {press.tick}, '
            f'HP {before.hp}->100 at {after.tick}, exited {exit_tick}; '
            f'{len(views)} views in frustum, max yaw/pitch step '
            f'{peak_yaw:.1f}/{peak_pitch:.1f} deg')


if __name__ == '__main__':
    for mode, flags in [('original', ['--original']), ('expanded', [])]:
        cmd = [str(ROOT / EXE), 'FEDSHIP', '--route', 'native/routes/FEDSHIP-health.txt',
               '--route-frame', str(END), *flags]
        try:
            run = subprocess.run(cmd, cwd=ROOT, env=benchmark_env(), timeout=120,
                                 capture_output=True, text=True, errors='replace')
            if run.returncode:
                raise ValueError(f'exit {run.returncode}: {run.stdout[-1000:]} {run.stderr}')
            print(check(run.stdout, mode), flush=True)
        except (OSError, subprocess.TimeoutExpired, ValueError) as exc:
            sys.exit(f'{mode}: {exc}')
