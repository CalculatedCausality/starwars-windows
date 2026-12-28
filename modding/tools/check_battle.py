"""Run from the repo root: check_battle.py native/build/level.exe OUTPUT_DIR."""
from pathlib import Path
import re
import subprocess
import sys

from PIL import Image, ImageDraw


def check(exe, folder):
    folder.mkdir(parents=True, exist_ok=True)
    route = Path('native/build/battle-edge.txt')
    montage = Image.new('RGB', (1280, 3*380))
    for i, (label, x, y, axis, limit) in enumerate((
            ('Formation', 0, 0, 0, 0),
            ('Behind the line', -15000, -10240, 0, 0),
            ('West', -15000, -10240, 0, -11264),
            ('North', -5400, 0, 1, -4096),
            ('East', 9100, -6480, 0, 5120),
            ('South', -5400, -21000, 1, -16384))):
        args = [exe, '--battle']
        if not i:
            args += ['--capture']
        else:
            # Skirt the MTT on the way east. Continue pushing well past
            # contact. A turn in place before running gives the rear view.
            via = '-5400 -6480 180 600 R\n' if label == 'East' else ''
            route.write_text(via + f'{x} {y} 80 1200 R\n')
            ticks = 38 if i == 1 else 950 if via else 510
            args += ['--route', str(route), '--route-frame', str(ticks)]
        run = subprocess.run(args, capture_output=True, text=True, timeout=60)
        if run.returncode:
            raise RuntimeError(run.stdout[-1200:] + run.stderr)
        if i:
            pos = re.search(r'Battle position (-?\d+) (-?\d+) (-?\d+) ground (-?\d+)', run.stdout)
            coords = list(map(int, pos.groups()))
            print(label, coords, flush=True)
            if limit and (abs(coords[axis]-limit) > 120 or abs(coords[3]) > 16):
                raise ValueError(f'{label} did not reach solid ground at boundary')
        with Image.open('native/build/level.bmp') as frame:
            shot = frame.resize((640, 380), Image.LANCZOS)
        draw = ImageDraw.Draw(shot)
        draw.text((12, 10), label, fill='white', stroke_width=2, stroke_fill='black')
        montage.paste(shot, (640*(i%2), 380*(i//2)))
    montage.save(folder / 'battle-level.png')


if __name__ == '__main__':
    check(sys.argv[1], Path(sys.argv[2]))
