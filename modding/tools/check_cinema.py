"""Check the EU movie files and play short silent excerpts through the Windows menu.

With --visible also play movie 0 in full, with sound, in a window. No level
or save files are present in the standalone movie player's test directory.
"""
import argparse
from mmap import ACCESS_READ, mmap
from pathlib import Path
import re
from shutil import copyfile
from struct import Struct
import subprocess
import sys
from tempfile import TemporaryDirectory

from PIL import Image, ImageChops, ImageStat

sys.path.insert(0, str(Path(__file__).resolve().parent))
from benchmark_native import pack_files, sha256
from check_population import EXE, benchmark_env
from movies import END, SECTOR, scan

HEADER = Struct('<4s4I')
DISC = Path('disc/Star Wars - Episode I - The Phantom Menace (Europe).bin')


def excerpts(folder):
    # The XA stream has 2,016 sample pairs per audio sector at 37.8 kHz,
    # or 2,352 pairs at 44.1 kHz. Its end need not match the last video frame.
    images = {}
    with DISC.open('rb') as file, mmap(file.fileno(), 0, access=ACCESS_READ) as disc:
        segments = scan(disc)
        for i, (start, n, w, h) in enumerate(segments):
            end = segments[i+1][0] if i+1 < len(segments) else END
            audio = sum(bool(disc[k*SECTOR+18] & 4) for k in range(start, end))
            src = Path('modding/movies') / f'movie{i:02}.fmv'
            stride = w*h*3
            with src.open('rb') as source:
                header = HEADER.unpack(source.read(HEADER.size))
                if header != (b'FMV1', w, h, n, audio*2352*4):
                    raise ValueError(f'Movie {i}: disc and converted header differ: {header}')
                if src.stat().st_size != HEADER.size + n*stride + header[4]:
                    raise ValueError(f'Movie {i}: unexpected size')
                source.seek(HEADER.size + (n*2//5)*stride)
                pixels = source.read(stride*2)
                if i in (10, 11):
                    images[i] = Image.frombytes('RGB', (w,h), pixels[:stride], 'raw', 'RGB', 0, -1)
            with (folder/src.name).open('xb') as out:
                silence = bytes(2*2940*4)
                out.write(HEADER.pack(b'FMV1', w, h, 2, len(silence)))
                out.write(pixels)
                out.write(silence)
    return images


def run(root, *args, expected=0):
    # WSL can interleave stdout and stderr one byte at a time when both
    # point at the same pipe. Keep diagnostic messages intact.
    p = subprocess.run([str(root/EXE), *args], cwd=root, env=benchmark_env(), timeout=40,
                       capture_output=True, text=True, errors='replace')
    log = p.stdout + p.stderr
    if p.returncode != expected:
        raise RuntimeError(f'{args} exit {p.returncode}\n{log[-2500:]}')
    return log


def check(root, visible, pictures):
    dst = root / EXE
    dst.parent.mkdir(parents=True)
    copyfile(EXE, dst)
    assert EXE.with_suffix('.exe.sha256').read_text().split() == [sha256(dst), 'build/level.exe']
    print('Native build:', sha256(dst), flush=True)
    movies = root / 'modding/movies'
    movies.mkdir(parents=True)
    if visible:
        # Exercise the direct path without even a fallback level.
        movie = movies / 'movie00.fmv'
        copyfile(Path('modding/movies')/movie.name, movie)
        log = run(root, '--movie', '0')
        print(log.strip())
        assert re.search(r'Movie 0: \d+/94 frames, last 94, visible 1, audio finished, result 1', log)
        with movie.open('r+b') as short:
            short.truncate(HEADER.size)
        assert 'Cannot read' in run(root, '--movie', '0', expected=1)
        movie.unlink()
        assert 'unavailable' in run(root, '--movie', '0', expected=1)
    originals = excerpts(movies)
    files = [p.relative_to(Path.cwd()) for p in pack_files('FEDSHIP')]
    assert set(files) == {Path('modding/extracted') / f'FEDSHIP.{ext}' for ext in ('LVL', 'VRM', 'VRJ')}
    files += [Path('disc/SLES_020.34')]
    files += [Path('modding/extracted')/name for name in ('FRONT.VRM','ETITLE.VRM','TPAGE1.BTP')]
    for src in files:
        (root/src).parent.mkdir(parents=True, exist_ok=True)
        copyfile(src, root/src)
    log = run(root, '--test-cinema')
    assert 'Movie menu, input release, credits and close passed' in log
    assert sorted(map(int, re.findall(r'Movie (\d+): .* result 2', log))) == list(range(12))
    assert 'Credits returned to a fresh FEDSHIP title' in run(root, '--credits', '--test-cinema')
    assert not (root / 'PhantomMenaceNative').exists() and not dst.with_name('menu-test.sav').exists()
    if pictures:
        pictures.mkdir(mode=0o700)
    for name in ('title', 'movies', 'credits', 'cast', 'reel', 'ending'):
        with Image.open(dst.with_name(name+'.bmp')) as shot:
            if pictures:
                shot.save(pictures/(name+'.png'))
            assert max(ImageStat.Stat(shot).stddev) > 15, name
            if name not in ('reel', 'ending'):
                continue
            src = originals[11 if name=='reel' else 10]
            scale = min(shot.width/320, shot.height/240)
            w, h = round(src.width*scale), round(src.height*scale/(2 if src.height>240 else 1))
            x, y = (shot.width-w)//2, (shot.height-h)//2
            view = shot.crop((x,y,x+w,y+h))
            target = src.resize((w,h), getattr(Image, 'Resampling', Image).NEAREST)
            error = ImageStat.Stat(ImageChops.difference(target,view)).mean
            assert max(error)<12, (name, error)
    print('12 disc headers and sound lengths, menu playback, input, credits, frames and title return passed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--visible', action='store_true')
    parser.add_argument('--pictures', type=Path, help='new folder for menu and movie captures')
    args = parser.parse_args()
    with TemporaryDirectory(dir='native/build', prefix='cinema-') as tmp:
        check(Path(tmp).resolve(), args.visible, args.pictures)
