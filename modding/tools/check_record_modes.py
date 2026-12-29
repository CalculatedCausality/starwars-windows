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
        route = 'native/routes/GEONOSIS.txt'
        cases = [
            (['GEONOSIS', route], ['GEONOSIS', '--route', route]),
            (['--podrace'], ['--podrace']),
            (['--space'], ['--space']),
            (['--space', '--debris'], ['--space', '--debris']),
            (['--space', '--federation'], ['--space', '--federation']),
            (['--space', '--federation', '--debris'], ['--space', '--debris', '--federation']),
        ]
        with patch.object(recorder.shutil, 'which', return_value='ffmpeg'), \
                patch.object(Path, 'read_text', return_value='hash build/level.exe'), \
                patch.object(recorder, 'sha256', return_value='hash'), \
                patch.object(recorder, 'benchmark_env', return_value={}), \
                patch.object(recorder.subprocess, 'Popen') as launch:
            for args, source in cases:
                with self.subTest(args=args):
                    launch.side_effect = [unittest.mock.MagicMock(), StopIteration]
                    with self.assertRaises(StopIteration):
                        recorder.main(args + self.clip)
                    self.assertEqual(launch.call_args.args[0], [
                        recorder.ROOT / recorder.EXE, *source, '--tour-clip', '31', '60'])

    def test_invalid_sources(self):
        route = ['GEONOSIS', 'native/routes/GEONOSIS.txt']
        with patch.object(recorder.subprocess, 'Popen') as launch, redirect_stderr(StringIO()):
            for args in ([], ['--space', '--podrace'], ['--podrace', '--debris'],
                         ['--space', '--entry', 'save'], route + ['--space'],
                         route + ['--federation'], route[:1]):
                with self.subTest(args=args), self.assertRaises(SystemExit):
                    recorder.main(args + self.clip)
            with self.assertRaises(ValueError):
                recorder.record(None, None, 31, 60, self.output, space=True, podrace=True)
            self.output.write_bytes(b'keep')
            with self.assertRaises(ValueError):
                recorder.record(None, None, 31, 60, self.output, space=True)
            self.assertEqual(self.output.read_bytes(), b'keep')
            launch.assert_not_called()


if __name__ == '__main__':
    unittest.main()
