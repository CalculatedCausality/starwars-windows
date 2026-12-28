"""Split EU FILE.003 into STRs, or make local Windows playback files with FFmpeg.

python3 modding/tools/movies.py IMAGE.bin modding/movies --native --only 0 1
Omit --only for all twelve (~4 GB). Omit --native for raw STRs.
"""
import argparse
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

START, END = 164563, 164563 + 220948480 // 2048
SECTOR = 2352


def scan(image):
    segments = []
    last = None
    for sector in range(START, END):
        image.seek(sector * SECTOR)
        header = image.read(56)
        if len(header) != 56:
            raise ValueError("Short disc image")
        if header[24:28] == b'\x60\x01\x01\x80':
            frame, width, height = struct.unpack_from('<I4xHH', header, 32)
            if last is None or frame < last:
                segments.append([sector, frame, width, height])
            segments[-1][1] = last = frame
    if len(segments) != 12:
        raise ValueError("Expected twelve movies in the EU raw BIN")
    return segments


def convert(folder, frames, width, height):
    # PSX STR timestamps are unreliable. Keep every frame and clock at 15 fps.
    raw, sound = folder / 'frames.rgb', folder / 'audio.pcm'
    subprocess.run([
        'ffmpeg', '-nostdin', '-v', 'error', '-f', 'psxstr', '-i', folder / 'clip.str',
        '-map', '0:v:0', '-vf', 'vflip', '-pix_fmt', 'rgb24', '-vsync', '0',
        '-f', 'rawvideo', raw, '-map', '0:a:0', '-ac', '2', '-ar', '44100',
        '-f', 's16le', sound,
    ], check=True)
    size = sound.stat().st_size
    if raw.stat().st_size != frames * width * height * 3 or not size or size % 4:
        raise ValueError("Incomplete movie decode")
    result = folder / 'clip.fmv'
    with result.open('wb') as out, raw.open('rb') as video, sound.open('rb') as audio:
        out.write(struct.pack('<4s4I', b'FMV1', width, height, frames, size))
        shutil.copyfileobj(video, out)
        shutil.copyfileobj(audio, out)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--native', action='store_true')
    parser.add_argument('--only', type=int, choices=range(12), nargs='+')
    args = parser.parse_args()
    if args.native and not shutil.which('ffmpeg'):
        parser.error('Install FFmpeg with psxstr support first')
    with args.image.open('rb') as image:
        segments = scan(image)
        args.out.mkdir(parents=True, exist_ok=True)
        for k, (start, frames, width, height) in enumerate(segments):
            if args.only and k not in args.only:
                continue
            end = segments[k + 1][0] if k + 1 < len(segments) else END
            print(k, 'sector', start, 'sectors', end-start, 'frames', frames,
                  f'{width}x{height}', flush=True)
            with tempfile.TemporaryDirectory(dir=args.out) as tmp:
                clip = Path(tmp) / 'clip.str'
                image.seek(start * SECTOR)
                data = image.read((end-start) * SECTOR)
                if len(data) != (end-start) * SECTOR:
                    raise ValueError("Truncated STR")
                clip.write_bytes(data)
                del data
                if args.native:
                    clip = convert(Path(tmp), frames, width, height)
                clip.replace(args.out / f'movie{k:02}{clip.suffix}')


if __name__ == '__main__':
    main()
