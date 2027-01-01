"""Host test: python3 -IB web/loading_test.py [folder with supplied disc data]."""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from unittest.mock import patch
from unittest import TestCase

sys.path.insert(0, str(Path(__file__).resolve().parent))
import records
import world_data


def legacy_tools(root, archive):
    """Exercise all three installed-data paths, stopping before any process launch."""
    import benchmark_native as bench
    import native_fixture as fixture
    import record_route as route

    class Verified(Exception):
        pass

    check = TestCase()
    exe = root / route.EXE
    assets = root / fixture.ASSETS
    assets.mkdir(parents=True)
    archive.rename(assets / archive.name)
    exe.write_bytes(b"host fixture")
    exe.with_suffix(".exe.sha256").write_text(f"{records.checksum(exe)}  build/level.exe\n")
    with (patch.object(records, "RECORDS", {"world.tpr": records.RECORDS["world.tpr"]}),
          patch.object(fixture, "PROJECT", root), patch.object(route, "ROOT", root),
          patch.object(bench, "ROOT", root), patch.object(bench, "EXE", exe),
          patch.object(sys, "argv", ["benchmark", "FEDSHIP", "--out", "unused"]),
          patch.object(bench, "script_hashes", side_effect=Verified),
          patch.object(route.shutil, "which", return_value="unused"),
          patch.object(subprocess, "Popen", side_effect=Verified)):
        for damaged in (False, True):
            if damaged:
                (assets / archive.name).write_bytes(b"damaged")
            with check.assertRaises(ValueError if damaged else Verified):
                bench.main()
            with check.assertRaises(ValueError if damaged else Verified):
                route.record(None, None, 1, 1, root / "unused.mp4", podrace=True)
            with TemporaryDirectory(dir=root) as scratch:
                if damaged:
                    with check.assertRaises(ValueError):
                        fixture._stage(scratch, ["world.tpr"])
                else:
                    folder = fixture._stage(scratch, ["world.tpr"])
                    assert records.checksum(folder / archive.name) == records.LEGACY_WORLD


def main(root):
    files = records.world_inputs(root / "modding/extracted", root / "modding/built")
    pictures = {key: path for key, path in files.items() if key.endswith(".RGB")}
    assert len(pictures) == 30
    with TemporaryDirectory() as tmp:
        exe = Path(tmp) / "loading"
        archive = Path(tmp) / "world.tpr"
        # Compile the production input paths without the video/audio decoders.
        with (Path(tmp) / "movie_input.h").open("w") as out:
            for file, end in [("web/pad.h", "EM_JS("), ("native/gamepad.h", "static void gamepadInput("),
                              ("native/movies.h", "static void movieDraw(")]:
                text = (records.ROOT / file).read_text()
                print(text[:text.index(end)], file=out)
                if file != "native/gamepad.h":
                    print("#endif", file=out)
        subprocess.run(["cc", "-std=c11", "-Inative", "-I", tmp, "web/loading.test.c", "-lm", "-o", exe],
                       cwd=records.ROOT, check=True)
        world_data.convert({k: v for k, v in files.items() if k not in pictures}, archive)
        assert records.check(archive, allow_legacy=True) == records.LEGACY_WORLD
        try:
            records.check(archive)
        except ValueError:
            pass
        else:
            raise AssertionError("New exports require pictures")
        old = archive.stat().st_size
        first = records.installed_level(archive, "FEDSHIP")
        subprocess.run([exe, archive], check=True)
        legacy_tools(Path(tmp), archive)

        world_data.convert(files, archive)
        records.check(archive)
        records.check_browser_record(archive)
        assert first == records.installed_level(archive, "FEDSHIP")
        frames = subprocess.check_output([exe, archive, *pictures])
        assert frames == b"".join(p.read_bytes() for p in pictures.values())
        print(f"{len(pictures)} frames: {len(frames)} RGB bytes, {archive.stat().st_size-old} added")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else records.ROOT)
