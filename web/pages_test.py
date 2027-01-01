"""python3 -IB web/pages_test.py. No built game or private pack required."""
from hashlib import sha256
from base64 import b64decode
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pages


class Pages(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name).resolve()
        self.target = root / "export"
        index = root / "index.html"
        index.write_text("<head></head>", encoding="utf-8")
        self.originals = {
            f"modding/built/{name}.MIS": f"overlay\nwhen\nif start\ndo 0 say {name}\n".encode()
            for name in ("BATTLE", "CANYON", "RELAY", "RIVERBANK", "CHANNEL")
        }
        self.assertEqual(self.originals.keys(), pages.PUBLIC_SCRIPTS.keys())
        hashes = {name: sha256(data).hexdigest() for name, data in self.originals.items()}
        self.assets = {}
        for name, data in self.originals.items():
            path = root / Path(name).name
            path.write_bytes(data)
            self.assets[name] = path
        for mock in (patch.object(pages, "PUBLIC_SCRIPTS", hashes),
                     patch.object(pages.serve, "assets", return_value=self.assets),
                     patch.object(pages.serve, "program", return_value={"/": index})):
            mock.start()
            self.addCleanup(mock.stop)

    def reject(self):
        with self.assertRaises(ValueError):
            pages.build(self.target)
        self.assertFalse(any(self.target.iterdir()))

    def test_corrupt_private_and_swapped(self):
        battle, canyon, relay, *_ = self.assets.values()
        original = relay.read_bytes()
        for edit in (original[:-1], original.replace(b"RELAY", b"Local"), original + b"# private\n"):
            with self.subTest(edit=edit):
                relay.write_bytes(edit)
                self.reject()
        relay.write_bytes(original)
        battle_data = battle.read_bytes()
        battle.write_bytes(canyon.read_bytes())
        canyon.write_bytes(battle_data)
        self.reject()

    def test_symlink_even_to_original(self):
        name = "modding/built/RELAY.MIS"
        path = self.assets[name]
        link = path.with_suffix(".link")
        link.symlink_to(path)
        self.assets[name] = link
        self.reject()

    def test_missing_or_extra(self):
        self.assets["modding/built/EXTRA.MIS"] = self.assets["modding/built/BATTLE.MIS"]
        self.reject()
        del self.assets["modding/built/EXTRA.MIS"]
        del self.assets["modding/built/BATTLE.MIS"]
        self.reject()

    def test_export_uses_checked_bytes(self):
        write = pages.write_part

        def edit_during_export(folder, data, suffix):
            path = self.assets["modding/built/RELAY.MIS"]
            path.write_bytes(path.read_bytes().replace(b"RELAY", b"Local"))
            return write(folder, data, suffix)

        with patch.object(pages, "write_part", edit_during_export):
            pages.build(self.target)
        manifest = next(self.target.glob("game-*/assets"))
        entries = json.loads(manifest.read_bytes())
        self.assertEqual(list(entries), list(self.originals))
        for name, data in self.originals.items():
            url = "../data/" + sha256(data).hexdigest() + ".dat"
            self.assertEqual(entries[name], [[url], len(data)])
            self.assertEqual((manifest.parent / url).read_bytes(), data)

    def test_stream_directory(self):
        name = "refs/speech.tpa"
        path = self.target.parent / "speech.tpa"
        header = b"TPA1SPCH" + (1).to_bytes(4, "little") + bytes(16)
        path.write_bytes(header + bytes(32))
        with patch.dict(pages.serve.records.RECORDS, {path.name: sha256(path.read_bytes()).hexdigest()}):
            self.assets[name] = path
            pages.build(self.target)
        manifest = next(self.target.glob("game-*/assets"))
        urls, size, directory = json.loads(manifest.read_bytes())[name]
        self.assertEqual(b64decode(directory), header)
        self.assertEqual(size, path.stat().st_size)
        self.assertEqual((manifest.parent / urls[0]).read_bytes(), path.read_bytes())


if __name__ == "__main__":
    unittest.main()
