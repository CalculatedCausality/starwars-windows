"""Build the shared Windows and WebAssembly resources from the supplied EU data."""
import argparse
from hashlib import sha256
import os
from pathlib import Path
import re
from struct import pack
import sys
import tempfile
from zlib import adler32

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "native/build/web"
INSTALLED = ROOT / "native/build/assets"
IMAGE = ROOT / "disc/Star Wars - Episode I - The Phantom Menace (Europe).bin"
sys.path[:0] = [str(ROOT / "web"), str(ROOT / "modding/tools")]

# The standalone exporters need only this inventory, never the conversion
# tools, raw image, extracted maps or an installed Windows game.
LEGACY_WORLD = "f020db894ab4ed2ef457112a43106236bd1d5f703cde56964cb031d30fbcdeb9"
PICTURE_WORLD = "b004d8369d123a46d3f3a8737ef415d94c1db9ab237623c052128a8180dbbeea"
RELEASE3_WORLD = "254e04c185529b9f58b1125663b0a69b4ce32b709d00c96baa014e20d19cb4ea"
RELEASE3_BROWSER = (20473356, "fef84201a37694d84bb3b66f9bbc7602348fca03dbbbf365b0b57e66cbf456ad")
RECORDS = {
    "game.tpr": "30e5f7ed90501a89d7994bbd03cd5264343dfddf5f50d476bfd32c080d6b1f8a",
    "world.tpr": "75a5e10a3918f1bed3b0261e6781d89009419e1a5dc98b53c1856827e7b043df",
    "effects.tpa": "7ea7058d164adb7011ff3b6cd26e85ec055a35b4bc784aa73e44070332eac93b",
    "speech.tpa": "e20de279f1053b8c9c66b3b1462f26fe80866489f2c132a15774aed9a42be327",
    "music.tpa": "be1e1ee6ec5ca4a82f5257539ef7c4755c304476655a5b836403f705a7233b14",
}

# Web Crypto hashes one buffer at a time. The offline player checks the byte
# length and SHA-256 of the ordered, binary SHA-256 digests of 1 MiB blocks.
# Check these values against the same files as the whole-file pins on export.
BROWSER_RECORDS = {
    "game.tpr": (29317, "5ff8e6df4bbf8eca90d120eb8503e47c7e603f800ef2c2d967100514ff88c4e7"),
    "world.tpr": (20979228, "197ec19e7f815fbbf3b9684a94475f5ed8f82255aa0b036e90eb67d8be73fedc"),
    "effects.tpa": (2716812, "ce93be35a9722804d826885311d36e4a88c2eada802b6ea6a5b31cda76bb6159"),
    "speech.tpa": (97604368, "0858eba55e04122942c1435559690fdf3ad9cd147811d46a91262e5cbc132a5d"),
    "music.tpa": (199529104, "481caf51013abff6ea70b717ba1ea382e2a9e790876cc3eb06189b875c171918"),
}


def game_data(source: bytes) -> bytes:
    """TPR1: sorted four-letter keys and length-prefixed little-endian records."""
    import combat_data
    import effect_data
    import scene_data
    import sound_data

    sections = {
        "HICO": source[0x6B330:0x6B348],
        "HBAR": source[0x6B348:0x6B358],
        "WAVE": source[0x72F40:0x73040],
        "TGRP": source[0x712F8:0x71300] + source[0x6A8CC:0x6A8D5],
    }
    # Combat checks the revision before interpreting any source pointers.
    for module in (combat_data, effect_data, scene_data, sound_data):
        for tag, data in module.sections(source).items():
            if not re.fullmatch("[A-Z]{4}", tag) or tag in sections or not data:
                raise ValueError(f"Invalid or duplicate game record: {tag}")
            sections[tag] = data
    body = b"".join(pack("<4sI", tag.encode("ascii"), len(data)) + data
                    for tag, data in sorted(sections.items()))
    if len(sections) > 96 or 12 + len(body) > 65536:
        raise ValueError("Game records exceed the native reader limits")
    return pack("<4sII", b"TPR1", len(sections), adler32(body)) + body


def world_inputs(extracted: Path, pack: Path) -> dict[str, Path]:
    """Logical names are stable across platforms, including BATTLE variants."""
    from level_names import CAMPAIGN, CUSTOM, FIXED, BATTLE_VARIANTS, PICTURE_COUNTS

    original = ["ETITLE.VRM", "FRONT.VRM", "TPAGE1.BTP"]
    original.extend(f"{name}{i}.RGB" for name, count in
                    zip(CAMPAIGN, PICTURE_COUNTS, strict=True)
                    for i in range(1, count + 1))
    original.extend(f"{name}.{ext}" for name in CAMPAIGN for ext in ("LVL", "VRJ", "VRM"))
    bonus = [f"{name}.LVL" for name in BATTLE_VARIANTS]
    bonus.extend(f"{name}.{ext}" for name in CUSTOM
                 for ext in ("LVL", "VRJ", "VRM", "TRIPOD.VRM", "TPD"))
    bonus.extend(f"{name}.{ext}" for name in FIXED for ext in ("LVL", "VRJ", "VRM"))
    files = {f"modding/extracted/{name}": extracted / name for name in original}
    files.update({f"modding/built/{name}": pack / name for name in bonus})
    return files


def extract(image, first, count, output):
    # Mode 2 sectors: concatenate just the 2048-byte data payloads.
    image.seek(first * 2352)
    while count:
        n = min(512, count)
        sectors = image.read(n * 2352)
        if len(sectors) != n * 2352:
            raise ValueError("Incomplete EU disc image")
        output.write(b"".join(sectors[p+24:p+2072] for p in range(0, len(sectors), 2352)))
        count -= n


def checksum(path):
    digest = sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def check(path, *, allow_legacy=False):
    if path.name in RECORDS and not path.is_symlink() and path.is_file():
        digest = checksum(path)
        if digest == RECORDS[path.name] or (allow_legacy and path.name == "world.tpr"
                                            and digest in (LEGACY_WORLD, PICTURE_WORLD, RELEASE3_WORLD)):
            return digest
    option = " --windows" if path.parent.name == "assets" else ""
    raise ValueError(f"Missing or incorrect {path.name}. Run python3 -IB web/records.py{option}")


def windows_assets(root):
    """Select the same single resource directory as the Windows player."""
    assets = root / "native/build/assets"
    if not os.path.lexists(assets / "game.tpr"):
        assets = root / "refs"
        if not os.path.lexists(assets / "game.tpr"):
            raise FileNotFoundError(f"No Windows game data in {root}")
    if not assets.is_dir() or assets.resolve() != assets:
        raise ValueError("Choose a Windows game folder with converted files in native/build/assets/ or refs/.")
    return assets


def installed_level(archive, level, *, bonus=False):
    """Read a campaign or bonus level from the verified bytes, without unpacking files."""
    import world_data

    if archive.is_symlink() or not archive.is_file():
        raise ValueError(f"Missing {archive}. Restore the converted game files.")
    with archive.open("rb") as f:
        raw = f.read(BROWSER_RECORDS["world.tpr"][0] + 1)
    if sha256(raw).hexdigest() not in (RECORDS["world.tpr"], LEGACY_WORLD, PICTURE_WORLD, RELEASE3_WORLD):
        raise ValueError(f"Incorrect {archive}. Restore the converted game files.")
    folder = "built" if bonus else "extracted"
    key = f"modding/{folder}/{level}.LVL".encode()
    header, entry, ref = world_data.HEADER, world_data.ENTRY, world_data.REF
    _, _, _, count, _, _ = header.unpack_from(raw)
    base = header.size + count * entry.size
    for name, length, crc, first, n in entry.iter_unpack(raw[header.size:base]):
        if name.rstrip(b"\0") != key:
            continue
        # Only terrain textures need rearranging; level sections are in order.
        sections = raw[base + first * ref.size:base + (first + n) * ref.size]
        data = b"".join(raw[offset:offset+amount] for _, offset, amount in ref.iter_unpack(sections))
        if len(data) == length and world_data.crc32(data) == crc:
            return data
        break
    raise ValueError(f"Missing or damaged level in world.tpr: {level}")


def check_browser_record(path):
    parts = sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            parts.update(sha256(block).digest())
        if (stream.tell(), parts.hexdigest()) != BROWSER_RECORDS[path.name]:
            raise ValueError(f"Unexpected offline game data: {path.name}")


def prepare(windows=False):
    import sound_data
    import world_data
    from level_names import CUSTOM, FIXED

    source = (ROOT / "disc/SLES_020.34").read_bytes()
    data = game_data(source)
    dest = INSTALLED if windows else BUILD
    if dest.resolve() != dest:
        raise ValueError(f"Expected an ordinary build folder: {dest}")
    dest.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest) as temp:
        stage = Path(temp)
        if windows:
            # Leave mission overrides, edits and the Windows pack untouched.
            bonus = ROOT / "modding/built"
        else:
            # The public build must always use an independent, fresh pack.
            import build_pack
            bonus = stage / "pack"
            previous = build_pack.out
            try:
                build_pack.out = bonus
                build_pack.build()
            finally:
                build_pack.out = previous
        for name in CUSTOM + FIXED:
            mission = bonus / f"{name}.MIS"
            if not mission.is_file() or not mission.stat().st_size or mission.resolve() != mission:
                raise ValueError(f"Missing {mission}. Build the bonus maps first.")
        (stage / "game.tpr").write_bytes(data)
        world_data.convert(world_inputs(ROOT / "modding/extracted", bonus), stage / "world.tpr", campaign=True)
        with IMAGE.open("rb") as image:
            sound_data.convert(source, image, stage, extract)
        for name in RECORDS:
            check(stage / name)
            check_browser_record(stage / name)
        if not windows:
            # Keep the generated bonus inputs available to the modding tools.
            # Only the .MIS files are used directly by either player.
            target = dest / "pack"
            if target.resolve() != target:
                raise ValueError(f"Expected an ordinary pack folder: {target}")
            target.mkdir(exist_ok=True)
            for path in bonus.iterdir():
                if path.is_file():
                    path.replace(target / path.name)
        for name in RECORDS:
            (stage / name).replace(dest / name)
            print(f"{name}: {(dest / name).stat().st_size} bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--windows", action="store_true",
                        help="prepare native/build/assets from the Windows bonus pack")
    prepare(parser.parse_args().windows)
