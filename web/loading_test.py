"""Host test: python3 -IB web/loading_test.py [disc data root] [bonus pack directory]."""
from pathlib import Path
from struct import pack, pack_into
import subprocess
import sys
from tempfile import TemporaryDirectory
from unittest import TestCase

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(1, str(Path(__file__).resolve().parents[1] / "modding/tools"))
from save_version import SAVE_VERSION
import records
import world_data


def fingerprint(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


def restart_slots(tmp, supplied):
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


def main(root, pack=None, check_installed=None):
    from level_names import CAMPAIGN, FIXED
    files = records.world_inputs(root / "modding/extracted", pack or root / "modding/built")
    legacy = {k:v for k,v in files.items() if Path(k).stem not in FIXED}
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
                ("rating.h", "enum { FIRST_SKILL", "static unsigned retrySnapshot"),
                ("save.h", "#include <stddef.h>", "static void saveLocation"),
                ("save.h", "static unsigned extendFingerprint", '#include "rating_save.h"'),
                ("rating_save.h", "typedef struct", "static u8 nextRatingTag"),
                ("save.h", "static int readSaveChecked", "static void checkRestartEntry"),
            ):
                text = (records.ROOT / "native" / file).read_text()
                print(text[text.index(start):text.index(end)], file=out)
        subprocess.run(["cc", "-std=c11", "-Inative", "-I", tmp, "web/loading.test.c", "-lm", "-o", exe],
                       cwd=records.ROOT, check=True)
        world_data.convert({k: v for k, v in legacy.items() if k not in pictures}, archive)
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
        if check_installed:
            check_installed(Path(tmp) / "original", archive, records.LEGACY_WORLD)

        world_data.convert(legacy, archive)
        assert records.check(archive, allow_legacy=True) == records.PICTURE_WORLD
        with TestCase().assertRaises(ValueError):
            records.check(archive)
        supplied = {name: records.installed_level(archive, name) for name in CAMPAIGN}
        for name, data in supplied.items():
            assert data == files[f"modding/extracted/{name}.LVL"].read_bytes()
        if check_installed:
            check_installed(Path(tmp) / "pictures", archive, records.PICTURE_WORLD)

        world_data.convert(legacy, archive, campaign=True)
        assert records.check(archive, allow_legacy=True) == records.RELEASE3_WORLD
        assert records.installed_level(archive, "FEDSHIP") == first
        with TestCase().assertRaises(ValueError):
            records.check(archive)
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
