"""Run python3 -IB web/movies.py after modding/tools/movies.py --native."""
import json
import os
from pathlib import Path
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / 'native/build/web/movies'
HEADER = struct.Struct('<4s4I')


def verify(path, width, height, frames, samples):
    probe = subprocess.check_output([
        'ffprobe', '-v', 'error', '-threads', '3', '-count_frames',
        '-show_streams', '-of', 'json', path,
    ])
    video, audio = json.loads(probe)['streams']
    size = path.stat().st_size
    if not (video['codec_name'] == 'h264' and video['pix_fmt'] == 'yuv420p'
            and (video['width'], video['height']) == (width, height)
            and video['avg_frame_rate'] == '15/1'
            and int(video['nb_read_frames']) == frames
            and video['start_pts'] == audio['start_pts'] == 0
            and audio['codec_name'] == 'aac' and audio['channels'] == 2
            and audio['sample_rate'] == '44100' and audio['time_base'] == '1/44100'
            # MP4 edit lists use millisecond precision on older FFmpeg.
            and abs(audio['duration_ts'] - samples) <= 45
            and int(audio['nb_read_frames']) == (samples + 1023) // 1024
            and size <= 48 * 1024**2):
        raise ValueError(f'{path}: unexpected streams or size ({size} bytes)')
    print(path.name, f'{width}x{height}', frames, 'frames,', samples,
          'stereo samples,', size, 'bytes', flush=True)
    return size


def convert(source):
    with source.open('rb') as f:
        magic, w, h, frames, sound = HEADER.unpack(f.read(HEADER.size))
    offset = HEADER.size + w * h * 3 * frames
    if (magic != b'FMV1' or not (0 < w <= 320 and 0 < h <= 400)
            or w % 4 or h % 2 or not 0 < frames <= 4000 or not sound or sound % 4
            or offset + sound != source.stat().st_size):
        raise ValueError(f'{source}: invalid FMV1 movie')

    # Bound each input separately: audio can outlast video and vice versa.
    target = OUTPUT / source.with_suffix('.mp4').name
    if os.getloadavg()[0] >= 24:
        raise SystemExit(f'High load; stopped before {source.name}')
    subprocess.run([
        'ffmpeg', '-nostdin', '-v', 'error', '-xerror', '-y', '-filter_threads', '1',
        '-f', 'rawvideo', '-pixel_format', 'rgb24', '-video_size', f'{w}x{h}',
        '-framerate', '15', '-threads', '1',
        '-i', f'subfile,,start,{HEADER.size},end,{offset},,:{source}',
        '-f', 's16le', '-ar', '44100', '-ac', '2', '-threads', '1',
        '-i', f'subfile,,start,{offset},,:{source}',
        '-vf', 'vflip,scale=out_color_matrix=bt709:out_range=tv',
        '-colorspace', 'bt709', '-color_range', 'tv', '-pix_fmt', 'yuv420p',
        '-c:v', 'libx264', '-threads:v', '3', '-preset', 'fast', '-crf', '18',
        '-maxrate', '1250k', '-bufsize', '2500k',
        '-c:a', 'aac', '-b:a', '160k',
        '-movflags', '+faststart', target,
    ], check=True)
    return verify(target, w, h, frames, sound // 4)


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    total = sum(convert(ROOT / f'modding/movies/movie{i:02}.fmv') for i in range(12))
    if total >= 450_000_000:
        raise ValueError(f'Movie budget exceeded: {total} bytes')
    print(f'12 movies verified: {total} bytes')


if __name__ == '__main__':
    main()
