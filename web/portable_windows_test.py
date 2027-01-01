"""python3 -IB web/portable_windows_test.py. All inputs are synthetic."""
from hashlib import sha256
from io import StringIO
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

BAD_SCRIPTS = (b"PS-X EXE\n", b"overlay\n\x00", b"x" * 511 + b"\n", b"x" * 512)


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
               ("BATTLE.MIS", "CANYON.MIS", "RELAY.MIS", "RIVERBANK.MIS", "CHANNEL.MIS")},
        })
        self.files["modding/built/BATTLE.MIS"] = b"floor 1\r"
        self.files["modding/built/CANYON.MIS"] = b"\n\n\t\xff\x01\x7f\r\n" + b"x" * 511
        self.files["modding/built/RELAY.MIS"] = (b"\t" * 510 + b"\n") * 2053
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

    def test_legacy_world_unpack_only(self):
        old = b"previous world"
        with patch.object(records, "LEGACY_WORLD", sha256(old).hexdigest()):
            self.reject(archive(self.files | {"refs/game.tpr": old}))
            self.reject(archive(self.files | {"refs/world.tpr": old + b"x"}))
            self.pack.write_bytes(archive(self.files | {"refs/world.tpr": old}))
            portable.windows(self.pack, self.target)
            self.assertEqual((self.target / "refs/world.tpr").read_bytes(), old)
            self.pack.unlink()
            with self.assertRaises(ValueError):
                self.export_windows()
            self.assertFalse(self.pack.exists())

    def test_three_script_pack(self):
        files = {k:v for k,v in self.files.items() if not k.endswith(("CHANNEL.MIS","RIVERBANK.MIS"))}
        self.reject(archive(files))
        old = b"release three"
        with patch.object(records, "RELEASE3_WORLD", sha256(old).hexdigest(), create=True):
            files["refs/world.tpr"] = old
            self.reject(archive(files | {"modding/built/CHANNEL.MIS": b"partial"}))
            self.reject(archive(files | {"refs/world.tpr": old+b"x"}))
            self.pack.write_bytes(archive(files))
            portable.windows(self.pack, self.target)
            self.assertEqual((self.target/"refs/world.tpr").read_bytes(),old)
            self.pack.unlink()
            self.export_windows()
            self.assertEqual(self.pack.read_bytes(),archive(files))

    def test_no_disc_or_movies(self):
        self.pack.write_bytes(archive(self.files))
        portable.windows(self.pack, self.target)
        self.assertFalse((self.target / "disc").exists())
        self.assertFalse((self.target / "modding/movies").exists())
        self.assertEqual((self.target / "refs/game.tpr").read_bytes(), b"game.tpr")

    def export_windows(self, *options, output=None):
        args = ["portable.py", "data", str(output or self.pack), "--from-windows", str(self.target), *options]
        with patch.object(sys, "argv", args):
            portable.main()

    def test_export_windows_game(self):
        self.files["modding/built/CANYON.MIS"] = b"overlay\n# private local change\n"
        self.pack.write_bytes(archive(self.files | {self.movie: self.clip}))
        portable.windows(self.pack, self.target)
        self.pack.unlink()
        for name in ("saves/game.sav", "modding/built/FEDSHIP.MIS", "modding/edited/BATTLE.MIS",
                     "modding/mission-overrides/BATTLE.json", "modding/movies/movie12.fmv"):
            path = self.target / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"keep private")
        # Neither a browser build nor any conversion inputs exist.
        self.export_windows()
        self.assertEqual(self.pack.read_bytes(), archive(self.files))
        self.pack.unlink()
        (self.target / "refs").rename(self.target / "native/build/assets")
        (self.target / "refs").mkdir()
        (self.target / "refs/FILE.001").write_bytes(b"unused")
        self.export_windows("--movies")
        self.assertEqual(self.pack.read_bytes(), archive(self.files | {self.movie: self.clip}))
        with self.assertRaises(FileExistsError):
            self.export_windows()
        self.assertEqual(self.pack.read_bytes(), archive(self.files | {self.movie: self.clip}))
        with patch("sys.stderr", new=StringIO()), self.assertRaises(SystemExit):
            self.export_windows(output=self.target / "private.tpm")
        self.assertFalse((self.target / "private.tpm").exists())

    def test_private_and_public_sources_stay_separate(self):
        for name, path in serve.inventory()[0].items():
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(self.files[name])
        private = self.files | {"modding/built/BATTLE.MIS": b"my script"}
        self.pack.write_bytes(archive(private))
        portable.windows(self.pack, self.target)
        self.pack.unlink()
        with patch.object(serve, "ROOT", self.target):
            self.export_windows()
            self.assertEqual(self.pack.read_bytes(), archive(private))
            self.assertEqual(serve.assets(), serve.inventory()[0])
            self.pack.unlink()
            with self.pack.open("xb") as out:
                portable.data(out, False)
            self.assertEqual(self.pack.read_bytes(), archive(self.files))
            self.pack.unlink()
            script = self.target / "modding/built/BATTLE.MIS"
            script.unlink()
            with self.assertRaises((ValueError, FileNotFoundError)):
                self.export_windows()
            self.assertFalse(self.pack.exists())
            script.symlink_to(serve.BUILD / "pack/BATTLE.MIS")
            with self.assertRaises(ValueError):
                self.export_windows()
            self.assertFalse(self.pack.exists())
            script.unlink()
            script.hardlink_to(serve.BUILD / "pack/BATTLE.MIS")
            with self.assertRaises(ValueError):
                self.export_windows()
            self.assertFalse(self.pack.exists())

    def test_select_one_windows_layout(self):
        self.pack.write_bytes(archive(self.files))
        portable.windows(self.pack, self.target)
        self.pack.unlink()
        installed = self.target / "native/build/assets"
        installed.mkdir()
        self.export_windows()
        self.assertEqual(self.pack.read_bytes(), archive(self.files))
        self.pack.unlink()
        (installed / "game.tpr").write_bytes(b"game.tpr")
        with self.assertRaises(FileNotFoundError):
            self.export_windows()
        self.assertFalse(self.pack.exists())
        for name in records.RECORDS:
            (installed / name).write_bytes(name.encode())
        (self.target / "refs/game.tpr").write_bytes(b"old data")
        self.export_windows()
        self.assertEqual(self.pack.read_bytes(), archive(self.files))

    def test_changed_script_during_movie_export(self):
        self.pack.write_bytes(archive(self.files | {self.movie: self.clip}))
        portable.windows(self.pack, self.target)
        self.pack.unlink()
        script = self.target / "modding/built/BATTLE.MIS"

        def edit(header, size):
            script.write_bytes(b"updated")

        with patch.object(portable, "check_movie", edit), self.assertRaisesRegex(ValueError, "BATTLE.MIS changed"):
            self.export_windows("--movies")
        self.assertEqual(script.read_bytes(), b"updated")
        self.assertFalse(self.pack.exists())

    def test_reject_incomplete_windows_game(self):
        self.pack.write_bytes(archive(self.files | {self.movie: self.clip}))
        portable.windows(self.pack, self.target)
        self.pack.unlink()
        (self.target / self.movie).write_bytes(b"bad movie")
        with self.assertRaises(ValueError):
            self.export_windows("--movies")
        self.assertFalse(self.pack.exists())
        game = self.target / "refs/game.tpr"
        game.write_bytes(b"wrong!!!")
        with self.assertRaises(ValueError):
            self.export_windows()
        self.assertFalse(self.pack.exists())
        game.unlink()
        with self.assertRaises(FileNotFoundError):
            self.export_windows()
        self.assertFalse(self.pack.exists())

    def test_reject_script_unpack(self):
        for script in BAD_SCRIPTS:
            self.reject(archive(self.files | {"modding/built/CANYON.MIS": script}))

    def test_reject_script_export(self):
        self.pack.write_bytes(archive(self.files))
        portable.windows(self.pack, self.target)
        self.pack.unlink()
        for script in BAD_SCRIPTS:
            (self.target / "modding/built/RELAY.MIS").write_bytes(script)
            with self.assertRaisesRegex(ValueError, "RELAY.MIS"):
                self.export_windows()
            self.assertFalse(self.pack.exists())

    def test_failed_export_preserves_replacement(self):
        def replace(out, movies, source):
            self.pack.rename(self.base / "partial")
            self.pack.write_bytes(b"keep")
            raise OSError("write failed")

        self.target.mkdir()
        with patch.object(portable, "data", replace), self.assertRaises(OSError):
            self.export_windows()
        self.assertEqual(self.pack.read_bytes(), b"keep")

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
