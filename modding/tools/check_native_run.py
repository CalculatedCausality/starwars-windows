"""Run the native checks against a private copy of the game."""
import os
import subprocess


def run(exe, *args, expected=0):
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith('TPM_')}
    env.update(LOCALAPPDATA='.', WSLENV='LOCALAPPDATA/w')
    result = subprocess.run([str(exe), *args], env=env, timeout=90, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    print(*args, 'exit', result.returncode, flush=True)
    if result.returncode != expected or 'Mechanics test:' in result.stdout:
        raise RuntimeError(result.stdout[-2000:])
    return result.stdout


def legacy_tools(root, archive, digest):
    """Exercise all three installed-data paths, stopping before any process launch."""
    from unittest.mock import patch
    from unittest import TestCase
    import benchmark_native as bench
    import native_fixture as fixture
    import record_route as route
    import edit_mission

    class Verified(Exception):
        pass

    check = TestCase()
    exe = root / route.EXE
    assets = root / fixture.ASSETS
    assets.mkdir(parents=True)
    archive.rename(assets / archive.name)
    (assets / "game.tpr").write_bytes(b"host fixture")
    mission = root / "modding/built/CANYON.MIS"
    assert edit_mission.packed_editor_level(mission) == records.installed_level(
        assets / archive.name, "CANYON", bonus=True)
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
                    assert records.checksum(folder / archive.name) == digest


if __name__ == '__main__':
    from pathlib import Path
    from tempfile import TemporaryDirectory
    import sys
    sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "web"))
    import records
    import loading_test

    source = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else records.ROOT
    loading_test.main(source, Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None, legacy_tools)
