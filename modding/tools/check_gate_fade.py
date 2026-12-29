"""Windows FEDSHIP gate: run from the repository root after native/build.sh.

check_scene_input.py covers the mid-fade save and both historical recordings.
"""
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_population import EXE, benchmark_env
from check_scene_input import SLOT, held_route, run, timed_replay
from check_story import entry, play_route, rating_entry, snapshot


def brightness(root):
    bmp = root / EXE.with_suffix('.bmp')
    for tick, light in ((927, 32), (935, 16), (943, 0), (946, 0), (947, 2), (962, 32)):
        bmp.unlink(missing_ok=True)
        log = run(root, 'FEDSHIP', '--route', 'run.txt', '--route-frame', str(tick))
        if f'Frame {tick} scripted ' not in log:
            raise ValueError(f'Missing capture at {tick}')
        with Image.open(bmp) as image:
            peak = max(high for low, high in image.convert('RGB').getextrema())
        print('Capture', tick, 'light', light, 'peak', peak)
        if peak > min(255, 8*light)+1 or bool(peak) != bool(light) or (light == 32 and peak < 200):
            raise ValueError(f'Unexpected shade at {tick}')


def check(root):
    snapshot(root, ['FEDSHIP', 'SWAMP'])
    shutil.copyfile('modding/extracted/FEDSHIP.LVL', root / 'modding/extracted/FEDSHIP.LVL')
    held_route(root, 965)
    timed_replay(root, 965)
    brightness(root)
    log, _, after = play_route(root, 'FEDSHIP', 'FEDSHIP', None, None, True, None)
    if 'Speech 543:' not in log or 'Campaign transition, save and replay passed' not in after:
        raise ValueError('Missing voiced campaign transition')
    entry(root / SLOT, 1, check_level=True)
    rating_entry(root / SLOT, 1)
    print('SWAMP carry and rating verified')
    next((root / 'disc').glob('*.bin')).unlink()
    for flags in (['--original'], []):
        proc = subprocess.run([str(root / EXE), 'FEDSHIP', '--route', 'native/routes/FEDSHIP.txt', *flags],
                              cwd=root, env=benchmark_env(), timeout=120, text=True,
                              errors='replace', capture_output=True)
        print('Silent', flags, 'exit', proc.returncode)
        if (proc.returncode or 'Route won FEDSHIP' not in proc.stdout
                or 'EU disc image unavailable' not in proc.stderr or 'Mechanics test:' in proc.stdout):
            raise RuntimeError(proc.stdout[-500:] + proc.stderr[-500:])


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='gate-') as folder:
        check(Path(folder).resolve())
