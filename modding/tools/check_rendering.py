"""After bash native/build.sh: nice -n 10 python3 -IB modding/tools/check_rendering.py

BATTLE, idle camera, one tick per rendered frame. Window hidden by default.
Use --visible to show the window without taking focus. No disc audio or playback.
Use --client-arrays to force the compatibility path. streamed_frames counts
only timed frames that actually drew models from the persistent buffer.
Full frame wall time includes simulation, drawing, swap and batch glFinish;
VSync may cap throughput. Counts: start / sampled batch peak / end. Combatants
are living NPCs on sides 1 and 2, including those outside the camera view.
"""
import argparse
import json
import math
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_population import EXE, benchmark_env, deployments, sha256, snapshot

FRAMES = 300


def parse_render(stdout, count, *, visible=False):
    prefix = 'RENDER_BENCHMARK '
    lines = [line[len(prefix):] for line in stdout.splitlines() if line.startswith(prefix)]
    if len(lines) != 1:
        raise ValueError('expected one RENDER_BENCHMARK line')
    data = json.loads(lines[0])
    if data.get('window') != ('visible' if visible else 'hidden'):
        raise ValueError('unexpected window visibility')
    expected = dict(frames=FRAMES, ticks=FRAMES, warmup=60, batch=30,
                    width=1280, height=720, wave_out=0, audio_disc=0,
                    reverb=0, classic_squads=0, trace=0)
    for key, value in expected.items():
        if type(data[key]) is not int or data[key] != value:
            raise ValueError(f'unexpected {key}')
    for key in ('gl_version', 'gl_renderer'):
        if not isinstance(data[key], str) or not data[key].strip():
            raise ValueError(f'missing {key}')
    for key in ('wall_ms', 'ms_per_frame', 'worst_batch_ms_per_frame',
                'simulation_ms', 'ms_per_tick'):
        value = data[key]
        if type(value) not in (int, float) or not math.isfinite(value) or value <= 0:
            raise ValueError(f'invalid {key}')
    if (data['simulation_ms'] > data['wall_ms']
            or not math.isclose(data['ms_per_frame'], data['wall_ms']/FRAMES, abs_tol=1e-9)
            or not math.isclose(data['ms_per_tick'], data['simulation_ms']/FRAMES, abs_tol=1e-9)
            or data['worst_batch_ms_per_frame'] < data['ms_per_frame']
            or data['worst_batch_ms_per_frame'] > data['wall_ms']/data['batch'] + 1e-9):
        raise ValueError('inconsistent frame timing')
    for key in ('actors', 'combatants', 'shots', 'bodies'):
        start, peak, end = data[key]
        if (any(type(n) is not int or n < 0 for n in (start, peak, end))
                or peak < max(start, end)):
            raise ValueError(f'inconsistent {key} counts')
    if (type(data['health']) is not int or data['health'] <= 0
            or data['combatants'][0] < count * .85 or not data['combatants'][2]
            or any(c > a for c, a in zip(data['combatants'], data['actors']))):
        raise ValueError('unexpected health or live population')
    return data


def check(root, *, visible=False, client_arrays=False):
    env = benchmark_env()
    if client_arrays:
        env.update(TPM_CLIENT_ARRAYS='1', WSLENV='LOCALAPPDATA/w:TPM_CLIENT_ARRAYS')
    exe = (root / EXE).resolve()
    digest = sha256(exe)
    for count, level_hash in deployments(root):
        option = '--benchmark-visible' if visible else '--benchmark-frames'
        proc = subprocess.run([str(exe), 'BATTLE', option, str(FRAMES)],
                              cwd=root, env=env, capture_output=True, timeout=300,
                              text=True, errors='replace')
        if proc.returncode:
            raise RuntimeError(f'{count} exit {proc.returncode}: {proc.stdout[-1500:]} {proc.stderr}')
        result = parse_render(proc.stdout, count, visible=visible)
        streamed = result['streamed_frames']
        if type(streamed) is not int or not 0 <= streamed <= FRAMES or (client_arrays and streamed):
            raise ValueError(f'unexpected number of streamed frames: {streamed}')
        print(json.dumps(dict(spawns=count, exe_sha256=digest, lvl_sha256=level_hash,
                              exit_code=proc.returncode, forced_client_arrays=client_arrays, scope=__doc__, **result),
                         allow_nan=False), flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--visible', action='store_true', help='show the Windows benchmark')
    parser.add_argument('--client-arrays', action='store_true', help='disable persistent model buffers')
    args = parser.parse_args()
    with TemporaryDirectory(dir='native/build', prefix='render-') as folder:
        snapshot(Path(folder))
        check(Path(folder), visible=args.visible, client_arrays=args.client_arrays)
