"""From WSL: nice -n 10 python3 -IB modding/tools/check_record_route.py"""
from array import array
from io import BytesIO
import json
from math import sin, tau
from pathlib import Path
from struct import pack, pack_into
import subprocess
import sys
from tempfile import TemporaryDirectory, TemporaryFile
import unittest
from unittest.mock import patch

from PIL import Image, ImageChops, ImageStat

sys.path.insert(0, str(Path(__file__).resolve().parent))
from save_version import SAVE_VERSION
from record_route import ROOT, EXE, RGB_BYTES, PCM_BYTES, benchmark_env, mux_clip, record, split_frames
from check_story import CAMPAIGN, entry, fingerprint

ROUTE = Path('native/routes/CANYON.txt')
FIRST, LAST = 31, 60


class Recording(unittest.TestCase):
    def test_incomplete_audio_pack(self):
        with TemporaryDirectory() as tmp, patch('record_route.ROOT', Path(tmp)), \
                patch('record_route.shutil.which', return_value='ffmpeg'), \
                patch('record_route.subprocess.Popen') as launch, \
                patch('record_route.mux_clip') as mux:
            exe = Path(tmp) / EXE
            assets = exe.parent / 'assets'
            assets.mkdir(parents=True)
            exe.write_bytes(b'fixture')
            from record_route import records, sha256
            exe.with_suffix('.exe.sha256').write_text(f'{sha256(exe)} build/level.exe')
            out = Path(tmp) / 'clip.mp4'
            with patch.dict(records.RECORDS):
                for name in ('game.tpr', 'world.tpr', 'effects.tpa', 'speech.tpa', 'music.tpa'):
                    with self.assertRaisesRegex(ValueError, name):
                        record(None, None, 1, 1, out, space=True)
                    self.assertFalse(out.exists())
                    (assets / name).write_bytes(b'fixture')
                    records.RECORDS[name] = sha256(assets / name)
                for name in ('game.tpr', 'world.tpr'):
                    (assets / name).write_bytes(b'changed')
                    with self.assertRaisesRegex(ValueError, name):
                        record(None, None, 1, 1, out, space=True)
                    self.assertFalse(out.exists())
                    (assets / name).write_bytes(b'fixture')
            launch.assert_not_called()
            mux.assert_not_called()

    def test_stream(self):
        packet = bytes(RGB_BYTES + PCM_BYTES)
        for bad in (packet[:RGB_BYTES-1], packet[:-1], packet + b'x'):
            with self.assertRaises(ValueError):
                split_frames(BytesIO(bad), BytesIO(), BytesIO(), 1)

    def test_rejections(self):
        with TemporaryDirectory() as tmp:
            out = Path(tmp) / 'clip.mp4'
            for first, last in ((0, 1), (2, 1), (1, 180001)):
                with self.assertRaises(ValueError):
                    record('CANYON', ROOT / ROUTE, first, last, out)
                self.assertFalse(out.exists())
            out.write_bytes(b'keep')
            with self.assertRaises((ValueError, FileExistsError)):
                record('CANYON', ROOT / ROUTE, 1, 1, out)
            self.assertEqual(out.read_bytes(), b'keep')

    def test_entry(self):
        with TemporaryDirectory() as tmp:
            level, script, save, out = (Path(tmp) / name for name in
                                        ('RACE.LVL', 'RACE.MIS', 'RACE.sav', 'clip.mp4'))
            level.write_bytes(b'level')
            script.write_bytes(b'script')
            index = CAMPAIGN.index('RACE')
            header, frames = bytearray(1612), bytes(800)
            pack_into('<6I', header, 0, SAVE_VERSION, index, 1, 0, 100, fingerprint(b'level'))
            pack_into('<2I', header, 52, index, 63)
            raw = header + frames + pack('<I', fingerprint(header) ^ fingerprint(frames))
            save.write_bytes(raw)
            with patch('check_story.pack_files', return_value=[level, script]):
                self.assertEqual(entry(save, index, check_level=True), header[52:])
                script.write_bytes(b'edited')
                self.assertEqual(entry(save, index, check_level=True), header[52:])
                level.write_bytes(b'changed')
                with self.assertRaisesRegex(ValueError, 'current RACE'):
                    entry(save, index, check_level=True)
                with patch('record_route.installed_level', return_value=b'changed'), \
                        self.assertRaisesRegex(ValueError, 'current RACE'):
                    record('RACE', ROOT / 'native/routes/RACE.txt', 1, 2, out, entry_save=save)
                self.assertEqual(entry(save, index, level_data=b'level'), header[52:])
                with patch('record_route.installed_level', return_value=b'level') as installed, \
                        patch('record_route.shutil.which', return_value='ffmpeg'), \
                        patch.object(Path, 'read_text', return_value='hash build/level.exe'), \
                        patch('record_route.sha256', return_value='hash'), \
                        patch('record_route.records.check') as checked, \
                        patch('record_route.subprocess.Popen', side_effect=StopIteration), \
                        self.assertRaises(StopIteration):
                    record('RACE', ROOT / 'native/routes/RACE.txt', 1, 2, out, entry_save=save)
                assets = (ROOT / EXE).parent / 'assets'
                installed.assert_called_once_with(assets / 'world.tpr', 'RACE')
                self.assertCountEqual([call.args[0] for call in checked.call_args_list],
                                      [assets / name for name in ('game.tpr', 'speech.tpa',
                                                                  'music.tpa', 'effects.tpa')])
            for other in ('FEDSHIP', 'CANYON', 'FINAL'):
                with self.assertRaises(ValueError):
                    record(other, ROOT / ROUTE, 1, 2, out, entry_save=save)
            self.assertEqual(save.read_bytes(), raw)
            for bad in (raw[:-1], raw + b'x', raw[:52] + bytes(1560) + raw[1612:],
                        raw[:56] + b'\0' + raw[57:]):
                save.write_bytes(bad)
                with self.assertRaises(ValueError):
                    entry(save, index)
            self.assertFalse(out.exists())

    def test_base_entry_ignores_overrides(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            built, extracted = root / 'modding/built', root / 'modding/extracted'
            built.mkdir(parents=True)
            extracted.mkdir()
            save = root / 'ASSAULT.sav'
            index = CAMPAIGN.index('ASSAULT')
            (extracted / 'ASSAULT.LVL').write_bytes(b'level')
            (built / 'ASSAULT.LVL').write_bytes(b'override')
            (built / 'ASSAULT.MIS').write_bytes(b'overlay\nscript')
            header, frames = bytearray(1612), bytes(800)
            pack_into('<I', header, 52, index)
            with patch('benchmark_native.ROOT', root):
                for original, data in ((1, b'level'), (0, b'level'), (1, b'override'), (1, b'leveloverlay\nscript')):
                    pack_into('<6I', header, 0, SAVE_VERSION, index, original, 0, 100, fingerprint(data))
                    save.write_bytes(header + frames + pack('<I', fingerprint(header) ^ fingerprint(frames)))
                    if original and data == b'level':
                        self.assertEqual(entry(save, index, check_level=True), header[52:])
                    else:
                        with self.assertRaises(ValueError):
                            entry(save, index, check_level=True)

    def test_aac_headroom(self):
        # Different saturated tones exercise both channels at the PCM rails.
        source = array('h', (round(32767 * max(-1, min(1, 4 * sin(tau * f * t / 44100))))
                             for t in range(44100) for f in (440, 659)))
        encode = ['ffmpeg', '-nostdin', '-v', 'error', '-n']

        def decode(path):
            # Integer decoding would silently clamp the peaks under test.
            return array('f', subprocess.check_output([
                *encode, '-i', path, '-map', '0:a', '-f', 'f32le', '-']))

        with TemporaryDirectory() as tmp:
            video, audio, old, clip = (Path(tmp) / name for name in
                                       ('video.mp4', 'mix.pcm', 'old.mp4', 'clip.mp4'))
            audio.write_bytes(source.tobytes())
            subprocess.run([*encode, '-f', 'lavfi', '-i', 'color=s=16x16:r=30:d=1',
                            '-c:v', 'libx264', '-threads', '1', video], check=True)
            subprocess.run([*encode, '-i', video, '-f', 's16le', '-ar', '44100', '-ac', '2',
                            '-i', audio, '-c:v', 'copy', '-c:a', 'aac', '-b:a', '192k',
                            '-movflags', '+faststart', old], check=True)
            mux_clip(encode, video, audio, clip)
            before, after = decode(old), decode(clip)
        self.assertEqual(len(before), len(after))
        self.assertGreaterEqual(len(after), len(source))
        peaks = max(map(abs, before)), max(map(abs, after))
        self.assertGreater(peaks[0], 1)
        self.assertLess(peaks[1], 1)
        for channel in (0, 1):
            original = source[channel::2]
            mix = after[channel:len(source):2]  # ignore AAC padding
            error = sum((a-32768*b)**2 for a, b in zip(original, mix)) / sum(x*x for x in original)
            self.assertLess(error, .1)
            print(f'Channel {channel}: error energy {error:.2%} of original mix')
        print(f'Decoded AAC peak: {peaks[0]:.4f} -> {peaks[1]:.4f}')

    def test_clip(self):
        with TemporaryDirectory() as tmp:
            out = Path(tmp) / 'clip.mp4'
            record('CANYON', ROOT / ROUTE, FIRST, LAST, out)
            info = subprocess.check_output(['ffprobe', '-v', 'error', '-count_frames',
                                            '-show_streams', '-of', 'json', out])
            video, audio = json.loads(info)['streams']
            self.assertEqual((video['width'], video['height'], video['avg_frame_rate'],
                              int(video['nb_read_frames'])), (1280, 720, '30/1', LAST-FIRST+1))
            self.assertEqual((audio['channels'], audio['sample_rate']), (2, '44100'))
            self.assertAlmostEqual(float(audio['duration']), (LAST-FIRST+1)/30, delta=.001)
            decoded = subprocess.check_output(['ffmpeg', '-v', 'error', '-xerror', '-i',
                                               out, '-map', '0:a', '-f', 's16le', '-'])
            # Decode both ends of the requested interval. Checking the actual
            # frames catches wrong row order and clips starting at tick one.
            pictures = subprocess.check_output([
                'ffmpeg', '-v', 'error', '-xerror', '-i', out, '-map', '0:v',
                '-vf', f'select=eq(n\\,0)+eq(n\\,{LAST-FIRST})', '-vsync', '0',
                '-pix_fmt', 'rgb24', '-f', 'rawvideo', '-'])
            self.assertEqual(len(pictures), 2 * RGB_BYTES)

        # Independently play from tick one and slice the native mix before AAC.
        cmd = [ROOT / EXE, 'CANYON', '--route', ROUTE.as_posix(), '--tour-clip', '1', str(LAST)]
        source = array('h')
        with TemporaryFile() as diagnostics, subprocess.Popen(
                cmd, cwd=ROOT, env=benchmark_env(), stdout=subprocess.PIPE, stderr=diagnostics) as game:
            for tick in range(1, LAST+1):
                frame = game.stdout.read(RGB_BYTES)
                self.assertEqual(len(frame), RGB_BYTES)
                if tick in (FIRST, LAST):
                    offset = 0 if tick == FIRST else RGB_BYTES
                    raw = Image.frombytes('RGB', (1280, 720), frame, 'raw', 'RGB', 0, -1)
                    saved = Image.frombytes('RGB', raw.size, pictures[offset:offset+RGB_BYTES])
                    diff = ImageStat.Stat(ImageChops.difference(raw, saved))
                    self.assertLess(max(diff.mean), 10, f'Frame {tick} differs from the game')
                pcm = game.stdout.read(PCM_BYTES)
                self.assertEqual(len(pcm), PCM_BYTES)
                if tick >= FIRST:
                    source.frombytes(pcm)
            self.assertEqual(game.stdout.read(1), b'')
            self.assertEqual(game.wait(), 0)
            diagnostics.seek(0)
            self.assertNotIn(b'audio disabled', diagnostics.read())
        mix = array('h', decoded[:len(source)*2])  # ignore final AAC padding
        self.assertEqual(len(mix), len(source))
        for channel in (mix[::2], mix[1::2]):
            self.assertGreater(sum(x*x for x in channel), len(channel)*100**2)
        self.assertGreater(sum((l-r)**2 for l, r in zip(mix[::2], mix[1::2])), len(mix)*10**2)
        error = sum((a-b)**2 for a, b in zip(source, mix)) / sum(x*x for x in source)
        self.assertLess(error, .1)
        print(f'{FIRST}..{LAST}: decoded stereo error energy {error:.2%} of native mix')


if __name__ == '__main__':
    unittest.main()
