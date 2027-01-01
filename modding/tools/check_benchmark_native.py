"""Check mission script receipts without starting the native benchmark."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import benchmark_native as benchmark


class ScriptHashes(unittest.TestCase):
    def test_battle(self):
        with TemporaryDirectory() as tmp, patch.object(benchmark, 'ROOT', Path(tmp)):
            key = 'modding/built/BATTLE.MIS'
            path = Path(tmp) / key
            path.parent.mkdir(parents=True)
            levels = ['BATTLE', *benchmark.BATTLE_VARIANTS]
            for level in levels:
                with self.subTest(level=level):
                    self.assertEqual(benchmark.script_hashes([level]), {key: None})
            path.write_bytes(b'script')
            self.assertEqual(benchmark.script_hashes(levels), {key: benchmark.sha256(path)})

    def test_required_scripts(self):
        with TemporaryDirectory() as tmp, patch.object(benchmark, 'ROOT', Path(tmp)):
            for level in ('CANYON', 'RELAY'):
                with self.subTest(level=level), self.assertRaisesRegex(FileNotFoundError, level):
                    benchmark.script_hashes(['BATTLE', level])


if __name__ == '__main__':
    unittest.main()
