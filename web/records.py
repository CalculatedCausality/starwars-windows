"""Prepare the browser's data tables, sound archives and standalone bonus maps."""
from hashlib import sha256
from pathlib import Path
from struct import unpack_from
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "native/build/web"
IMAGE = ROOT / "disc/Star Wars - Episode I - The Phantom Menace (Europe).bin"
EU_SHA256 = "b6e30fc43988623c31eee487ceec75cd827ac1a9eb824490200582f3edbb4196"

# The shared readers seek to offsets in SLES-02034. Start from zeroes and
# copy only their data, never the executable header, code or complete file.
# Half-open byte ranges in the original file, after EU relocation.
TABLES = (
    (0x47890, 0x47A78),  # haze.h: rooms and colours
    (0x61DE4, 0x67F14),  # banks.h and audio.h: file, speech and music indices
    (0x68184, 0x68284),  # pitches
    (0x683BC, 0x68410), (0x68DB8, 0x68EB8),  # captions
    (0x684A8, 0x684B3), (0x685A8, 0x68630),  # movies and item art
    (0x68844, 0x68BC4),  # menu and inventory string pointers
    (0x691E0, 0x69290), (0x69398, 0x695A8), (0x69600, 0x69810),  # level/impact sources
    (0x692D0, 0x692D2), (0x692D8, 0x692E0),  # missile smoke
    (0x69818, 0x69998), (0x69A44, 0x69A4E), (0x69AAC, 0x69AB4),  # particles
    (0x69B28, 0x6A8A8),  # ambient light, projectiles, meshes and curves
    (0x6A8CC, 0x6A8D5), (0x712F8, 0x71300),  # terrain groups
    (0x6A9F4, 0x6AF24),  # stances, blades, weapons and hits
    (0x6AF24, 0x6B244),  # player settings, inventory and state dispatch IDs
    (0x6B330, 0x6B474),  # HUD, steps and crates
    (0x6B478, 0x6B868), (0x6B868, 0x6BC68),  # player animations and particle sines
    (0x6DF84, 0x6DF9C), (0x6DFF8, 0x6E18C),  # reverb presets
    (0x72C80, 0x72D00), (0x72F00, 0x73040),  # light curves and waves
)


def tables(source):
    if sha256(source).hexdigest() != EU_SHA256:
        raise ValueError("Expected the unmodified European SLES_020.34")
    data = bytearray(max(end for _, end in TABLES))
    for start, end in TABLES:
        data[start:end] = source[start:end]
    for i in range(1, 224):
        pos = unpack_from("<I", source, 0x68844 + i * 4)[0] - 0x8000F800
        if not 0x6EEE4 <= pos <= 0x70298:
            raise ValueError("Bad EU string offset")
        end = source.index(0, pos, pos + 160) + 1
        data[pos:end] = source[pos:end]
    return data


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


def prepare():
    source = (ROOT / "disc/SLES_020.34").read_bytes()
    data = tables(source)
    BUILD.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=BUILD) as temp:
        stage = Path(temp)
        (stage / "EU.DAT").write_bytes(data)
        with IMAGE.open("rb") as image:
            # Only the PCV banks in FILE.000. Zero the gaps and omit the
            # remaining archive, which also contains all the original maps.
            with (stage / "FILE.000").open("wb") as out:
                for pos in range(0x61DE4, 0x627D4, 24):
                    m, s, f, length, name = unpack_from("<3BxI16s", source, pos)
                    if not name.rstrip(b"\0").endswith(b".PCV"):
                        continue
                    m, s, f = (int(f"{v:x}") for v in (m, s, f))
                    sector = (m * 60 + s) * 75 + f - 150
                    out.seek(sector * 2048)
                    extract(image, 23 + sector, (length + 2047) // 2048, out)
                    out.truncate(sector * 2048 + length)
            for i, (first, end) in enumerate(((17110, 64753), (64753, 164563)), 1):
                with (stage / f"FILE.00{i}").open("wb") as out:
                    extract(image, first, end - first, out)
        for name in RECORDS:
            check(stage / name)
        # Do not read or overwrite Windows editor overrides or installed packs.
        sys.path.insert(0, str(ROOT / "modding/tools"))
        import build_pack
        build_pack.out = stage / "pack"
        build_pack.build()
        for name in RECORDS:
            (stage / name).replace(BUILD / name)
        (BUILD / "pack").mkdir(exist_ok=True)
        for path in build_pack.out.iterdir():
            if path.is_file():
                path.replace(BUILD / "pack" / path.name)


def checksum(path):
    digest = sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def check(path):
    if path.is_symlink() or not path.is_file() or checksum(path) != RECORDS[path.name]:
        raise ValueError(f"Missing or incorrect {path.name}. Run python3 -IB web/records.py")


RECORDS = {
    "EU.DAT": "f8d14c7f0d90ab5c76d64d185da5e25f16340ba07de340ee035bec3e1dd13121",
    "FILE.000": "9750a866d1a5794c97076d258066f8cdce6d8a0a1363a937983f456a49370b78",
    "FILE.001": "0ae006d4ab8a48b3f87d4ce546890ce59eada6e8d4c9c91fbcf9c42f1276b997",
    "FILE.002": "7197db299035ae262025c43523439894489a854740531dccb1f218ef2274670f",
}

if __name__ == "__main__":
    prepare()
