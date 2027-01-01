"""Check recorder commands without starting the game or ffmpeg."""
from contextlib import redirect_stderr
from io import StringIO
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import record_route as recorder


class RecordingModes(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.output = Path(tmp.name) / 'clip.mp4'
        self.clip = ['31', '60', str(self.output)]

    def test_commands(self):
        route = 'native/routes/CANYON.txt'
        cases = [
            (['CANYON', route], ['CANYON', '--route', route]),
            (['SWAMP', 'native/routes/SWAMP.txt'], ['SWAMP', '--route', 'native/routes/SWAMP.txt']),
            (['--original', 'SWAMP', 'native/routes/SWAMP.txt'],
             ['SWAMP', '--route', 'native/routes/SWAMP.txt', '--original']),
            (['--podrace'], ['--podrace']),
            (['--defence'], ['--defence']),
            (['--hangar'], ['--hangar']),
            (['--catwalks'], ['--catwalks']),
            (['--space'], ['--space']),
            (['--space', '--debris'], ['--space', '--debris']),
            (['--space', '--federation'], ['--space', '--federation']),
            (['--space', '--federation', '--debris'], ['--space', '--debris', '--federation']),
            (['--space', '--assault'], ['--space', '--assault']),
            (['--space', '--assault', '--debris'], ['--space', '--debris', '--assault']),
            (['--space', '--federation', '--assault'], ['--space', '--federation', '--assault']),
            (['--space', '--assault', '--federation', '--debris'],
             ['--space', '--debris', '--federation', '--assault']),
        ]
        with patch.object(recorder.shutil, 'which', return_value='ffmpeg'), \
                patch.object(Path, 'read_text', return_value='hash build/level.exe'), \
                patch.object(recorder, 'sha256', return_value='hash'), \
                patch.object(recorder.records, 'check') as checked, \
                patch.object(recorder, 'benchmark_env', return_value={}) as isolated, \
                patch.object(recorder.subprocess, 'Popen') as launch:
            for args, source in cases:
                with self.subTest(args=args):
                    checked.reset_mock()
                    launch.side_effect = [unittest.mock.MagicMock(), StopIteration]
                    with self.assertRaises(StopIteration):
                        recorder.main(args + self.clip)
                    assets = (recorder.ROOT / recorder.EXE).parent / 'assets'
                    self.assertCountEqual([call.args[0] for call in checked.call_args_list],
                                          [assets / name for name in ('game.tpr', 'world.tpr',
                                           'speech.tpa', 'music.tpa', 'effects.tpa')])
                    self.assertEqual(launch.call_args.args[0], [
                        recorder.ROOT / recorder.EXE, *source, '--tour-clip', '31', '60'])
                    self.assertIs(launch.call_args.kwargs['env'], isolated.return_value)
                    self.assertEqual(launch.call_args.kwargs['cwd'], recorder.ROOT)

    def test_invalid_sources(self):
        route = ['CANYON', 'native/routes/CANYON.txt']
        campaign = ['SWAMP', 'native/routes/SWAMP.txt']
        with patch.object(recorder.shutil, 'which', side_effect=AssertionError('unexpected startup')), \
                patch.object(recorder.subprocess, 'Popen') as launch, redirect_stderr(StringIO()):
            for args in ([], ['--space', '--podrace'], ['--podrace', '--debris'],
                         ['--hangar', '--defence'], ['--defence', '--assault'], ['--space', '--hangar'],
                         ['--defence', '--entry', 'save'], ['--hangar', '--hangar'], route + ['--defence'],
                         ['--catwalks', '--catwalks'], ['--catwalks', '--entry', 'save'], route + ['--catwalks'],
                         *(['--catwalks', flag] for flag in ('--podrace', '--space', '--hangar', '--defence',
                                                            '--original', '--debris', '--federation', '--assault')),
                         ['--original'], ['--original', '--space'], ['--podrace', '--original'],
                         ['--original'] + route, ['--original', 'BATTLE2048', 'native/routes/BATTLE2048.txt'],
                         ['--original', '--original'] + campaign, ['--original', '--debris'] + campaign,
                         ['--space', '--entry', 'save'], route + ['--space'],
                         route + ['--federation'], route[:1], ['--assault'], route + ['--assault'],
                         ['--podrace', '--assault'], ['--debris', '--federation', '--assault'],
                         ['--space', '--assault', '--entry', 'save'], route + ['--space', '--assault'],
                         ['--space', '--ass'], ['--space', '--assault', '--assault']):
                with self.subTest(args=args), self.assertRaises(SystemExit):
                    recorder.main(args + self.clip)
            for flags in (['--original', '--entry', 'save'], ['--entry', 'one', '--entry', 'two']):
                with self.subTest(flags=flags), self.assertRaises(SystemExit), \
                        patch.object(Path, 'open', side_effect=AssertionError('unexpected save read')):
                    recorder.main(campaign + self.clip + flags)
            for count in range(len(self.clip)):
                with self.subTest(count=count), self.assertRaises(SystemExit):
                    recorder.main(['--space', '--assault'] + self.clip[:count])
            with self.assertRaises(ValueError):
                recorder.record(None, None, 31, 60, self.output, space=True, podrace=True)
            self.output.write_bytes(b'keep')
            with self.assertRaises(ValueError):
                recorder.record(None, None, 31, 60, self.output, space=True)
            with self.assertRaises(ValueError):
                recorder.record(None, None, 31, 60, self.output, space=True, assault=True)
            self.assertEqual(self.output.read_bytes(), b'keep')
            launch.assert_not_called()


if __name__ == '__main__':
    unittest.main()
