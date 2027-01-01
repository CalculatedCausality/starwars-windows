"""Focused TPA conversion checks. Add --eu to compare with the local EU image."""
from hashlib import sha256
from pathlib import Path
from struct import pack, unpack_from
from tempfile import TemporaryDirectory
import argparse
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "web"))
import sound_data


def presets(source):
    result = sound_data.sections(source)
    expected = b"".join(source[0x6DF84 + i*4:0x6DF88 + i*4] +
                        source[0x6DFF8 + i*68:0x6E038 + i*68] for i in range(6))
    assert len(expected) == 408 and result == {"ARVB": expected}
    return expected


def synthetic():
    presets(bytes(range(256)) * 1800)
    # Odd sample count, a loop flag, two extreme pitches and a silent tone.
    sample = b"\x0c\x04" + bytes(range(14))
    bank = pack("<II", 0, 3)
    bank += b"".join(pack("<10xB3xB7xH", *row) for row in
                     [(255, 0, 0), (0, 255, 0), (0, 0, 1)])
    bank += pack("<IIHH", 1, 16, 2, 0) + sample
    pitches = [2048] + [0] * 126 + [4096]
    assert list(sound_data._tones(bank, pitches)) == [(sample, 22050), (sample, 44100), (b"", 0)]
    # Last pair spans the next stereo page. Position units truncate to blocks.
    pages = [bytes([n]) * 2048 for n in range(1, 6)]
    body = b"".join(pages)
    header = pack("<4xII", 129 * 32 + 16, 127 * 32 + 16).ljust(2048, b"\0")
    left, right = pages[0] + pages[2], pages[1] + pages[3]
    assert sound_data._music(header + body) == (left[:2064] + right[:2064], 127 * 28)
    assert sound_data._music(bytes(2048) + body) == (left + right, -1)
    for fn, args in [(sound_data._music, (header + body[:6144],)),
                     (sound_data._tones, (bank[:-1], pitches)),
                     (sound_data.sections, (b"",))]:
        try:
            list(fn(*args))
        except ValueError:
            continue
        raise AssertionError(f"{fn.__name__} accepted truncated input")
    print("Synthetic bank, stereo boundaries, loop rounding, reverb and truncation passed")


def original(image, source, pos, base):
    m, s, f, length = unpack_from("<3BxI", source, pos)
    def bcd(x):
        return (x >> 4) * 10 + (x & 15)
    sector = base + bcd(m)*4500 + bcd(s)*75 + bcd(f) - 150
    image.seek(sector*2352)
    raw = image.read(((length+2047)//2048)*2352)
    return b"".join(raw[i+24:i+2072] for i in range(0, len(raw), 2352))[:length]


def header(path, kind, count):
    with path.open("rb") as fp:
        assert fp.read(16) == pack("<4s4sII", b"TPA1", kind, count, path.stat().st_size)
        fp.seek(0)
        digest = sha256()
        for chunk in iter(lambda: fp.read(1024*1024), b""):
            digest.update(chunk)
    print(path.name, path.stat().st_size, digest.hexdigest())


def effects(path, image, source):
    header(path, b"EFCT", 17)
    data = path.read_bytes()
    rows = {}
    cursor = 16 + 17*20
    for i in range(17):
        name, count, offset = unpack_from("<12sII", data, 16 + i*20)
        assert offset == cursor
        rows[name.rstrip(b"\0")] = (count, offset)
        cursor += 12*count
    samples = {}
    silent = tones = 0
    for pos in range(0x61DE4, 0x627D4, 24):
        name = source[pos+8:pos+24].rstrip(b"\0")
        if not name.endswith(b".PCV"):
            continue
        bank = original(image, source, pos, 23)
        count, offset = rows.pop(name[:-4])
        assert count == unpack_from("<I", bank, 4)[0]
        tones += count
        table = 8 + count*24
        n = unpack_from("<I", bank, table)[0]
        start = table + 8 + 4*((n+1)//2)
        pool = []
        for units in unpack_from(f"<{n}H", bank, table+8):
            pool.append(bank[start:start+units*8])
            start += units*8
        for i in range(count):
            tone = bank[8+i*24:32+i*24]
            sample = int.from_bytes(tone[22:], "little")
            at, size, hz = unpack_from("<III", data, offset+i*12)
            if sample >= n:
                assert (at, size, hz) == (0, 0, 0)
                silent += 1
                continue
            pitch = min(127, max(0, 104 + tone[14] - tone[10]))
            value = unpack_from("<H", source, 0x68184 + 2*pitch)[0]
            assert hz == (44100*value + 2048) >> 12
            assert data[at:at+size] == pool[sample]
            assert samples.setdefault(pool[sample], at) == at
    assert not rows and len(samples) == 704 and cursor + sum(map(len, samples)) == len(data)
    print("17 banks,", tones, "tones,", silent, "silent IDs,", len(samples), "unique samples")


def streams(path, image, source, stereo):
    count, table, base = (168, 0x679D4, 64753) if stereo else (2624, 0x627D4, 17110)
    header(path, b"MUSC" if stereo else b"SPCH", count)
    with path.open("rb") as fp:
        fp.seek(16)
        index = fp.read(12*count)
        for i in range(count):
            at, size, loop = unpack_from("<IIi", index, 12*i)
            assert at == fp.tell()
            actual = fp.read(size)
            raw = original(image, source, table + 8*i, base)
            if not stereo:
                assert actual == raw and loop == -1, i
                continue
            end, again = unpack_from("<II", raw, 4)
            repeats = 0 < end <= len(raw)-2048 and again < end
            blocks = end//32 if repeats else (len(raw)-2048)//4096*128
            assert size == blocks*32 and loop == (again//32*28 if repeats else -1), i
            # Compare every playable block in the old decoder's order.
            for ch in range(2):
                for j in range(0, blocks, 128):
                    old = (1 + j//128*2 + ch)*2048
                    new = (ch*blocks + j)*16
                    n = min(128, blocks-j)*16
                    assert actual[new:new+n] == raw[old:old+n], (i, ch, j)
        assert not fp.read(1)
    print(count, "stream IDs and all playable ADPCM bytes passed")


def real():
    from records import IMAGE, extract
    source = (ROOT / "disc/SLES_020.34").read_bytes()
    assert sha256(source).hexdigest() == "b6e30fc43988623c31eee487ceec75cd827ac1a9eb824490200582f3edbb4196"
    print("ARVB", sha256(presets(source)).hexdigest())
    with TemporaryDirectory() as temp, IMAGE.open("rb") as image:
        stage = Path(temp)
        sound_data.convert(source, image, stage, extract)
        effects(stage / "effects.tpa", image, source)
        streams(stage / "speech.tpa", image, source, False)
        streams(stage / "music.tpa", image, source, True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--eu", action="store_true")
    if not __debug__:
        parser.error("Assertions must be enabled")
    args = parser.parse_args()
    synthetic()
    if args.eu:
        real()
