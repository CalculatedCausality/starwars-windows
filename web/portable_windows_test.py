"""python3 -IB web/portable_windows_test.py. All inputs are synthetic."""
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import portable
import records
import serve


def archive(files, entries=None):
    if entries is None:
        entries = [[name, len(data)] for name, data in files.items()]
    header = json.dumps(entries).encode()
    return b"TPM1" + len(header).to_bytes(4, "little") + header + b"".join(files.values())


class Windows(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name).resolve()
        self.root = self.base / "source"
        self.build = self.root / "native/build"
        self.build.mkdir(parents=True)
        self.pack = self.base / "private.tpm"
        self.target = self.base / "new folder"
        self.movie = "modding/movies/movie11.fmv"
        self.clip = struct.pack("<4s4I", b"FMV1", 4, 2, 1, 4) + bytes(28)
        self.exe = self.build / "level.exe"
        self.exe.write_bytes(b"synthetic player")
        receipt = f"{records.checksum(self.exe)}  build/level.exe\n"
        self.exe.with_suffix(".exe.sha256").write_bytes(receipt.encode())
        for module, key, value in (
            (serve, "ROOT", self.root),
            (serve, "BUILD", self.build / "web"),
            (records, "RECORDS", {name: sha256(name.encode()).hexdigest() for name in records.RECORDS}),
        ):
            override = patch.object(module, key, value)
            override.start()
            self.addCleanup(override.stop)
        paths, _ = serve.inventory()
        self.files = {name: path.name.encode() for name, path in paths.items()}

    def reject(self, data):
        self.pack.write_bytes(data)
        with self.assertRaises((ValueError, OSError)):
            portable.windows(self.pack, self.target)
        self.assertEqual(set(self.base.iterdir()), {self.root, self.pack})

    def test_round_trip(self):
        paths, _ = serve.inventory()
        self.assertEqual(paths, {
            **{"refs/" + name: serve.BUILD / name for name in
               ("game.tpr", "world.tpr", "speech.tpa", "music.tpa", "effects.tpa")},
            **{"modding/built/" + name: serve.BUILD / "pack" / name for name in
               ("BATTLE.MIS", "CANYON.MIS", "RELAY.MIS")},
        })
        self.files["modding/built/RELAY.MIS"] = b"x" * (1024**2 + 7)
        for name, path in paths.items():
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(self.files[name])
        (serve.BUILD / "pack/FEDSHIP.MIS").write_bytes(b"excluded")
        (self.root / self.movie).parent.mkdir(parents=True)
        (self.root / self.movie).write_bytes(self.clip)
        with self.pack.open("xb") as out:
            portable.data(out, True)
        with patch.object(sys, "argv", ["portable.py", "windows", str(self.pack), str(self.target)]):
            portable.main()
        expected = self.files | {self.movie: self.clip}
        for name in ("level.exe", "level.exe.sha256"):
            expected["native/build/" + name] = (self.build / name).read_bytes()
        self.assertEqual({p.relative_to(self.target).as_posix(): p.read_bytes()
                          for p in self.target.rglob("*") if p.is_file()}, expected)

    def test_no_disc_or_movies(self):
        self.pack.write_bytes(archive(self.files))
        portable.windows(self.pack, self.target)
        self.assertFalse((self.target / "disc").exists())
        self.assertFalse((self.target / "modding/movies").exists())
        self.assertEqual((self.target / "refs/game.tpr").read_bytes(), b"game.tpr")

    def test_large_index(self):
        sizes = {name: len(data) for name, data in self.files.items()}
        for name in ("speech.tpa", "effects.tpa", "music.tpa"):
            sizes["refs/" + name] = 1500000000
        header = archive({}, list(sizes.items()))
        self.pack.write_bytes(header)
        with self.pack.open("rb") as src, patch("portable.os.fstat") as stat:
            stat.return_value.st_size = len(header) + sum(sizes.values())
            self.assertEqual(portable.windows_index(src), sizes)

    def test_invalid_data(self):
        good = archive(self.files)
        for data in (b"", b"TPM1\xff\xff\xff\xff", b"bad!" + good[4:], good[:-1], good + b"x"):
            self.reject(data)
        entries = [[name, len(data)] for name, data in self.files.items()]
        for bad in (["../escape", 1], ["modding/built/FEDSHIP.LVL", 1],
                    ["modding/mission-overrides/BATTLE.json", 1], [self.movie.upper(), 1],
                    ["refs/EU.DAT", 1], ["modding/extracted/FEDSHIP.LVL", 1], [None, 1],
                    [self.movie, True], [self.movie, -1], [self.movie, 0], [self.movie, 1.5],
                    [self.movie, 2**31], [self.movie, "1"], [self.movie, 1, 1], [self.movie], entries[0]):
            self.reject(archive(self.files, entries + [bad]) + b"x")
        missing = self.files.copy()
        del missing["modding/built/RELAY.MIS"]
        self.reject(archive(missing))
        for name in records.RECORDS:
            self.reject(archive(self.files | {"refs/" + name: b"x" * len(name)}))
        for clip in (b"mp4", b"ftyp" + self.clip[4:], self.clip[:-1],
                     struct.pack("<4s4I", b"FMV1", 4, 2, 60, 4) + bytes(1444)):
            self.reject(archive(self.files | {self.movie: clip}))
        self.exe.write_bytes(b"changed")
        self.reject(good)
        self.exe.with_suffix(".exe.sha256").unlink()
        self.reject(good)

    def test_preserve_destinations(self):
        self.pack.write_bytes(archive(self.files))
        self.target.mkdir()
        with self.assertRaises(FileExistsError):
            portable.windows(self.pack, self.target)
        self.assertFalse(list(self.target.iterdir()))
        marker = self.target / "game.sav"
        marker.write_bytes(b"keep")
        with self.assertRaises(FileExistsError):
            portable.windows(self.pack, self.target)
        self.assertEqual(marker.read_bytes(), b"keep")
        with self.assertRaises(ValueError):
            portable.windows(self.pack, self.root / "new")
        link = self.base / "link"
        link.symlink_to(self.base / "missing")
        with self.assertRaises(FileExistsError):
            portable.windows(self.pack, link)
        self.assertTrue(link.is_symlink())
        self.assertFalse(link.exists())


if __name__ == "__main__":
    unittest.main()
