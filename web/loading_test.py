"""Host test: python3 -IB web/loading_test.py [disc data root] [bonus pack directory]."""
from pathlib import Path
from struct import pack, pack_into
import subprocess
import sys
from tempfile import TemporaryDirectory
from unittest.mock import patch
from unittest import TestCase

sys.path.insert(0, str(Path(__file__).resolve().parent))
import records
import world_data


def legacy_tools(root, archive, digest):
    """Exercise all three installed-data paths, stopping before any process launch."""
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


def restart_slots(tmp, supplied):
    from check_menu_load import fingerprint
    from save_version import SAVE_VERSION
    slots = {}
    for i, data in enumerate(supplied.values()):
        if i not in (6, 8, 10):
            continue
        for version in range(1, (SAVE_VERSION & 0xffff)+1):
            slot = tmp / f"{i}-{version}.sav"
            header = bytearray(52 if version == 1 else 1612)
            pack_into("<6I", header, 0, 0x504d0000+version, i, 1, 0, 1, fingerprint(data))
            if version >= 2:
                pack_into("<3I", header, 52, i, 73, 50)
                header[80], header[124] = 37, 8  # ammo[2], items[0]
            frame = bytes(7) + b"\x05"
            check = fingerprint(header) ^ fingerprint(frame)
            slots[slot] = header + frame + pack("<I", check)
            if version >= 2:
                history = pack("<8I", 0x52540001, 5, check, i, i, 10, 2, 3) + bytes(88)
                slots[slot.with_suffix(".sav.rating")] = history + pack("<I", fingerprint(history))
    for path, data in slots.items():
        path.write_bytes(data)
    return slots


def main(root, pack=None):
    from level_names import CAMPAIGN
    files = records.world_inputs(root / "modding/extracted", pack or root / "modding/built")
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
        # Compile the real slot and companion readers without Windows writers.
        with (Path(tmp) / "restart_input.h").open("w") as out:
            for file, start, end in (
                ("include/player.h", "typedef struct", "AT(NativeStatus"),
                ("carry.h", "typedef struct", "enum { itemOffset"),
                ("carry.h", "static int validCarry", "static CampaignCarry captureCarry"),
                ("rating.h", "enum { FIRST_SKILL", "static CampaignRating resultRating"),
                ("save.h", "#include <stddef.h>", "static void saveLocation"),
                ("save.h", "static unsigned extendFingerprint", '#include "rating_save.h"'),
                ("rating_save.h", "typedef struct", "static u8 nextRatingTag"),
                ("save.h", "static int readSaveChecked", "static void checkRestartEntry"),
            ):
                text = (records.ROOT / "native" / file).read_text()
                print(text[text.index(start):text.index(end)], file=out)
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
        legacy_tools(Path(tmp) / "original", archive, records.LEGACY_WORLD)

        world_data.convert(files, archive)
        assert records.check(archive, allow_legacy=True) == records.PICTURE_WORLD
        with TestCase().assertRaises(ValueError):
            records.check(archive)
        supplied = {name: records.installed_level(archive, name) for name in CAMPAIGN}
        for name, data in supplied.items():
            assert data == files[f"modding/extracted/{name}.LVL"].read_bytes()
        legacy_tools(Path(tmp) / "pictures", archive, records.PICTURE_WORLD)

        world_data.convert(dict(reversed(files.items())), archive, campaign=True)
        records.check(archive)
        records.check_browser_record(archive)
        changed = set()
        for name, data in supplied.items():
            installed = records.installed_level(archive, name)
            if installed != data:
                changed.add(name)
                assert installed == world_data.campaign_level(name, data)
                with TestCase().assertRaises(ValueError):
                    world_data.campaign_level(name, installed)
        assert changed == {"RACE", "BIGCITY", "FINAL"}
        slots = restart_slots(Path(tmp), supplied)
        for answer in ("No", "Yes"):
            subprocess.run([exe, archive, root / "modding/extracted", answer], cwd=tmp, check=True)
            for path, data in slots.items():
                assert path.read_bytes() == data, (path, answer)
        assert first == records.installed_level(archive, "FEDSHIP")
        frames = subprocess.check_output([exe, archive, *pictures])
        assert frames == b"".join(p.read_bytes() for p in pictures.values())
        print(f"{len(pictures)} frames: {len(frames)} RGB bytes, {archive.stat().st_size-old} added including restorations")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else records.ROOT,
         Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else None)
