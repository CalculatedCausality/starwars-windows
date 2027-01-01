"""Record a native Windows route or standalone tour with its original game mix.

Run from the repository root in WSL. Ticks start at 1 and include both ends.
Example: python3 -IB modding/tools/record_route.py CANYON native/routes/CANYON.txt 1 300 native/build/canyon.mp4
Campaign levels use Base by default. Use --entry FILE from
check_story.py --entries to resume with carried inventory.
Standalone: (--podrace | --defence | --hangar | --catwalks | --space [--debris] [--federation] [--assault]) FIRST LAST OUTPUT.mp4
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_population import EXE, benchmark_env, sha256
from level_names import BATTLE_VARIANTS, CAMPAIGN, CUSTOM
from native_fixture import installed_level, records

ROOT = Path(__file__).resolve().parents[2]
RGB_BYTES = 1280 * 720 * 3
PCM_BYTES = 44100 // 30 * 2 * 2
LEVELS = CAMPAIGN + CUSTOM + BATTLE_VARIANTS


def split_frames(stream, video, audio, count):
    """Never write the full uncompressed video to disk."""
    for i in range(count):
        frame = stream.read(RGB_BYTES)
        samples = stream.read(PCM_BYTES)
        if len(frame) != RGB_BYTES or len(samples) != PCM_BYTES:
            raise ValueError(f'Incomplete recording at frame {i+1} of {count}')
        video.write(frame)
        audio.write(samples)
    if stream.read(1):
        raise ValueError('Unexpected data after the last frame')


def mux_clip(encode, video, audio, clip):
    # AAC reconstruction can overshoot full-scale waveOut peaks. Leave both
    # channels the same headroom without changing timing or dynamics.
    subprocess.run([*encode, '-i', video, '-f', 's16le', '-ar', '44100', '-ac', '2',
                    '-i', audio, '-c:v', 'copy', '-af', 'volume=-2.5dB',
                    '-c:a', 'aac', '-b:a', '192k', '-movflags', '+faststart', clip], check=True)


def record(level, route, first, last, output, *, entry_save=None, podrace=False, defence=False, hangar=False,
           catwalks=False, space=False, debris=False, federation=False, assault=False, original=False):
    """For standalone tours pass None for both level and route and select one mode."""
    if not 1 <= first <= last <= 180000:
        raise ValueError('Expected 1 <= first <= last <= 180000')
    if output.suffix.lower() != '.mp4' or output.exists() or output.is_symlink():
        raise ValueError('Choose a new .mp4 file')
    modes = [flag for flag, active in (('--podrace', podrace), ('--space', space),
                                      ('--defence', defence), ('--hangar', hangar),
                                      ('--catwalks', catwalks)) if active]
    if len(modes) > 1:
        raise ValueError('Choose a single standalone mode')
    if original and (modes or level not in CAMPAIGN):
        raise ValueError('--original requires a campaign level')
    if (debris or federation or assault) and not space:
        raise ValueError('--debris, --federation and --assault require --space')
    if modes:
        if level is not None or route is not None or entry_save is not None:
            raise ValueError('Standalone tours cannot take a level, route or --entry')
        source = modes
        if debris:
            source.append('--debris')
        if federation:
            source.append('--federation')
        if assault:
            source.append('--assault')
    else:
        if level not in LEVELS:
            raise ValueError(f'Expected a known level or a standalone mode; got {level}')
        if route is None or not route.is_file():
            raise ValueError(f'Expected a route file: {route}')
        source = [level, '--route', route.resolve(strict=True).relative_to(ROOT).as_posix()]
        if original:
            source.append('--original')
    assets = (ROOT / EXE).parent / 'assets'
    carry = None
    if entry_save is not None:
        if level not in CAMPAIGN[1:]:
            raise ValueError('Only a campaign level after FEDSHIP can take a handoff')
        if not entry_save.is_file():
            raise ValueError(f'Expected a Base campaign save: {entry_save}')
        from check_story import entry
        data = installed_level(assets / 'world.tpr', level)
        carry = entry(entry_save, CAMPAIGN.index(level), level_data=data)
    ffmpeg = shutil.which('ffmpeg')
    if not ffmpeg:
        raise RuntimeError('ffmpeg is required for recording')
    exe = ROOT / EXE
    if exe.with_suffix('.exe.sha256').read_text().split() != [sha256(exe), 'build/level.exe']:
        raise ValueError('Rebuild the Windows executable with native/build.sh')
    # Prevent fallback to refs/ or a partial mix. For handoffs installed_level
    # already verified the world archive while reading the saved level.
    for name in records.RECORDS:
        if name == 'world.tpr' and entry_save is not None:
            continue
        records.check(assets / name, allow_legacy=True)
    command = [exe, *source, '--tour-clip', str(first), str(last)]
    if carry is not None:
        command.append('--carry=' + carry.hex())
    encode = [ffmpeg, '-nostdin', '-v', 'error', '-n']
    with TemporaryDirectory(dir=output.parent, prefix='route-') as tmp:
        video = Path(tmp) / 'video.mp4'
        audio = Path(tmp) / 'mix.pcm'
        clip = Path(tmp) / 'clip.mp4'
        encoder = [*encode, '-f', 'rawvideo', '-pixel_format', 'rgb24', '-s', '1280x720',
                   '-r', '30', '-i', 'pipe:0', '-vf', 'vflip', '-c:v', 'libx264',
                   '-threads', '3', '-preset', 'veryfast', '-crf', '17', '-pix_fmt', 'yuv420p', video]
        with subprocess.Popen(encoder, stdin=subprocess.PIPE) as writer:
            with subprocess.Popen(command, cwd=ROOT, env=benchmark_env(), stdout=subprocess.PIPE) as game:
                with audio.open('xb') as pcm:
                    split_frames(game.stdout, writer.stdin, pcm, last - first + 1)
            if game.returncode:
                raise subprocess.CalledProcessError(game.returncode, command)
        if writer.returncode:
            raise subprocess.CalledProcessError(writer.returncode, encoder)
        mux_clip(encode, video, audio, clip)
        # Publish a complete file only. A second recorder racing for the same
        # name must leave the first recording untouched.
        os.link(clip, output)
    print(f'{output}: {last-first+1} frames at 30 Hz, stereo 44.1 kHz')


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('level', nargs='?', choices=LEVELS)
    parser.add_argument('route', nargs='?', type=Path, help='route file inside the project')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--podrace', action='count', default=0)
    mode.add_argument('--space', action='count', default=0)
    mode.add_argument('--defence', action='count', default=0)
    mode.add_argument('--hangar', action='count', default=0)
    mode.add_argument('--catwalks', action='count', default=0)
    mode.add_argument('--original', action='count', default=0, help='Base campaign (default)')
    parser.add_argument('--debris', action='count', default=0, help='space only')
    parser.add_argument('--federation', action='count', default=0, help='space only')
    parser.add_argument('--assault', action='count', default=0, help='enable capital boarding in space')
    parser.add_argument('first', type=int)
    parser.add_argument('last', type=int)
    parser.add_argument('output', type=Path)
    parser.add_argument('--entry', type=Path, action='append', help='matching transition test save from check_story.py')
    args = parser.parse_args(argv)
    if args.entry and len(args.entry) > 1:
        parser.error('--entry may only be specified once')
    for flag in ('podrace', 'space', 'defence', 'hangar', 'catwalks', 'original', 'debris', 'federation', 'assault'):
        if getattr(args, flag) > 1:
            parser.error(f'--{flag} may only be specified once')
    try:
        record(args.level, args.route, args.first, args.last, args.output,
               entry_save=args.entry[0] if args.entry else None, original=args.original,
               podrace=args.podrace, space=args.space, debris=args.debris, federation=args.federation,
               assault=args.assault, defence=args.defence, hangar=args.hangar, catwalks=args.catwalks)
    except (ValueError, OSError, RuntimeError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f'Recording failed: {exc}\n')


if __name__ == '__main__':
    main()
