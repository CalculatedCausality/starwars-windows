"""Convert verified EU data into indexed, little-endian mixer resources.

TPA1 header: magic, four-byte kind, entry count, total bytes. Stream rows
contain byte offset, byte length and signed loop frame (-1 for no override).
Music stores the left channel followed by the right, with no sector padding.
Mono keeps its original 16-byte ADPCM blocks including loop flags.
Effects rows contain a 12-byte bank name, tone count and tone table offset.
Tone rows point straight into one shared sample pool: offset, length, Hz.
"""
from io import BytesIO
from struct import Struct, unpack_from

HEADER = Struct("<4s4sII")
STREAM = Struct("<IIi")
BANK = Struct("<12sII")
TONE = Struct("<III")


def sections(source: bytes) -> dict[str, bytes]:
    # Six work-area starts and 32 tap/gain registers per preset.
    presets = bytearray()
    for mode in range(1, 7):
        start = 0x6DF80 + mode * 4
        regs = 0x6DFB4 + mode * 68
        presets.extend(source[start:start + 4])
        presets.extend(source[regs:regs + 64])
    if len(presets) != 408:
        raise ValueError("Incomplete reverb presets")
    return {"ARVB": bytes(presets)}


def _member(source, pos, image, extract, first, end):
    m, s, f, length = unpack_from("<3BxI", source, pos)
    m, s, f = (int(f"{x:x}") for x in (m, s, f))
    sector = first + (60 * m + s) * 75 + f - 150
    count = (length + 2047) // 2048
    if s >= 60 or f >= 75 or sector < first or sector + count > end or not 0 < length <= 16000000:
        raise ValueError(f"Invalid sound entry at {pos:#x}")
    output = BytesIO()
    extract(image, sector, count, output)
    if output.tell() != count * 2048:
        raise ValueError("Incomplete sound data")
    return output.getvalue()[:length]


def _tones(data, pitches):
    count = unpack_from("<I", data, 4)[0]
    table = 8 + 24 * count
    samples, size = unpack_from("<II", data, table)
    start = table + 8 + 2 * (samples + samples % 2)
    if samples > 256 or start + size != len(data):
        raise ValueError("Invalid sample pool")
    offsets = [start]
    for units in unpack_from(f"<{samples}H", data, table + 8):
        if not units or units % 2:
            raise ValueError("Invalid ADPCM sample")
        offsets.append(offsets[-1] + units * 8)
    if offsets[-1] != len(data):
        raise ValueError("Incorrect sample lengths")
    for i in range(count):
        base, note, sample = unpack_from("<10xB3xB7xH", data, 8 + 24 * i)
        # Some EU tones point one past the pool. Preserve their silent IDs.
        if sample >= samples:
            yield b"", 0
            continue
        pitch = pitches[max(0, min(127, 104 + note - base))]
        yield data[offsets[sample]:offsets[sample + 1]], (44100 * pitch + 2048) // 4096


def _effects(source, image, extract, out):
    pitches = unpack_from("<128H", source, 0x68184)
    banks = {}
    for pos in range(0x61DE4, 0x627D4, 24):
        name = source[pos + 8:pos + 24].rstrip(b"\0")
        if name.endswith(b".PCV"):
            data = _member(source, pos, image, extract, 23, 17110)
            banks[name[:-4]] = list(_tones(data, pitches))
    if len(banks) != 17 or b"STATIC" not in banks:
        raise ValueError("Incomplete effects banks")
    offset = HEADER.size + BANK.size * len(banks)
    directory = bytearray()
    for name, tones in banks.items():
        directory.extend(BANK.pack(name, len(tones), offset))
        offset += len(tones) * TONE.size
    pool = {}
    for tones in banks.values():
        for sample, rate in tones:
            if sample and sample not in pool:
                pool[sample] = offset
                offset += len(sample)
            directory.extend(TONE.pack(pool.get(sample, 0), len(sample), rate))
    out.write(HEADER.pack(b"TPA1", b"EFCT", len(banks), offset))
    out.write(directory)
    out.writelines(pool)


def _music(data):
    # Match the mixer's truncation to complete stereo block pairs, including
    # one-shot tracks whose end and repeat positions are both zero.
    end, again = unpack_from("<II", data, 4)
    blocks = (len(data) - 2048) // 4096 * 128
    loop = -1
    if end and end <= len(data) - 2048 and again < end:
        if end // 32 > blocks or again // 32 >= end // 32:
            raise ValueError("Invalid music loop")
        blocks = end // 32
        loop = again // 32 * 28
    if blocks <= 0:
        raise ValueError("Empty music track")
    planes = []
    for start in (2048, 4096):
        plane = b"".join(data[p:p + 2048] for p in range(start, len(data), 4096))
        planes.append(plane[:blocks * 16])
    return b"".join(planes), loop


def _streams(source, image, extract, out, music):
    if music:
        kind, table, count, first, end = b"MUSC", 0x679D4, 168, 64753, 164563
    else:
        kind, table, count, first, end = b"SPCH", 0x627D4, 2624, 17110, 64753
    out.seek(HEADER.size + STREAM.size * count)
    index = bytearray()
    for i in range(count):
        data = _member(source, table + i * 8, image, extract, first, end)
        loop = -1
        if music:
            data, loop = _music(data)
        elif len(data) % 16:
            raise ValueError("Incomplete speech block")
        index.extend(STREAM.pack(out.tell(), len(data), loop))
        out.write(data)
    size = out.tell()
    out.seek(0)
    out.write(HEADER.pack(b"TPA1", kind, count, size))
    out.write(index)


def convert(source, image, stage, extract):
    with (stage / "effects.tpa").open("wb") as out:
        _effects(source, image, extract, out)
    for music, name in enumerate(("speech.tpa", "music.tpa")):
        with (stage / name).open("wb") as out:
            _streams(source, image, extract, out, music)
