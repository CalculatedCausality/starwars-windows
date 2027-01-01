"""Compare native combat resources and named dispatch with the supplied EU tables."""
from pathlib import Path
import re
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
NATIVE = ROOT / "native"
sys.path.insert(0, str(ROOT / "web"))
from combat_data import sections


def check_records(source, data):
    # Original loader positions and byte counts, independent of the converter.
    records = {
        "PSTR": (0x7A3A4, 28*32), "PHIT": (0x7AC78, 21*48),
        "PJMP": (0x7A7C4, 16), "PANI": (0x7A1F4, 6*24),
        "PHNG": (0x7A724, 16), "PBOO": (0x7A7B4, 16),
        "PAMM": (0x7AB58, 12*4), "PDIE": (0x7A744, 16),
        "PBRK": (0x7A754, 16), "PCRY": (0x7A764, 16),
        "PFST": (0x7A774, 4*8), "PCAM": (0x7A264, 4*8),
        "PMUZ": (0x79F08, 6*8),
    }
    assert set(data) == set(records) | {"PWEA", "PSHT"}
    for key, (address, size) in records.items():
        start = address - 0xF800
        assert data[key] == source[start:start+size], key
    assert struct.unpack("<8i", data["PFST"]) == (1, 1, 1, 1, 10, 200, 9, 1)
    assert len(data["PWEA"]) == 12*24 and len(data["PSHT"]) == 41*72
    for i, row in enumerate(struct.iter_unpack("<6I", data["PWEA"])):
        assert row[1] < 4
        restored = (row[0], 0x8007A1F4 + 24*row[1], *row[2:])
        assert restored == struct.unpack_from("<6I", source, 0x7A284-0xF800+i*24), i
    for i, row in enumerate(struct.iter_unpack("<18I", data["PSHT"])):
        original = list(struct.unpack_from("<18I", source, 0x79380-0xF800+i*72))
        original[1] = original[15] = 0
        if i == 34:
            assert original[2] == 0x8007FC54  # bubble.spr
            original[2] = 0
        assert list(row) == original, i
    for tag, payload in data.items():
        assert isinstance(payload, bytes) and re.fullmatch("P[A-Z]{3}", tag)
        assert all(not 0x80000000 <= n < 0x80200000 for n, in struct.iter_unpack("<I", payload)), tag


def check_dispatch(source):
    header = (NATIVE / "include/player.h").read_text()
    dispatch = (NATIVE / "clones/dispatch.h").read_text()
    ids = (NATIVE / "include/ids.h").read_text()
    values = {name: int(addr, 16) + 48 for name, addr in re.findall(r"#define ID_(\w+) (0x\w+)u", ids)}
    markers = {k: int(v) for k, v in re.findall(r"#define (\w+) \(\(PlayerFunc\)(\d)\)", header)}
    assert markers == {"USUAL": 0, "USUAL_ALL": 1, "NOTHING": 2}
    values.update(markers)
    aliases = dict(re.findall(r"#define (STATE_\w+) (D_800\w+)", header))
    rows = re.findall(r"RESET\((\w+),([^;]+?)\);", dispatch)
    assert len(rows) == 15 and {name for name, _ in rows} == set(aliases) | {"D_8007A7AC"}
    count = 0
    for name, body in rows:
        start = int(aliases.get(name, name)[5:], 16) + 44 - 0xF800
        slots = [values[step.strip()] for step in body.split(",")] + [markers["USUAL_ALL"]]
        assert slots == list(struct.unpack_from(f"<{len(slots)}I", source, start)), name
        count += len(slots)
    assert count == 155

    actions = {int(i): values[name] for i, name in re.findall(r"\[(\d+)\]\s*=\s*(\w+),", dispatch)}
    draw = {0x800256D4, 0x800264C8, 0x80026B68, 0x80026DB4, 0x800278BC, 0x80027AF0}
    assert len(actions) == 11
    for i in range(41):
        callback, = struct.unpack_from("<I", source, 0x79380-0xF800+i*72+60)
        assert actions.get(i, 0) == (0 if callback in draw else callback), i


def main():
    source = (ROOT / "disc/SLES_020.34").read_bytes()
    data = sections(source)
    check_records(source, data)
    check_dispatch(source)
    runtime = (NATIVE / "runtime.h").read_text()
    assert sorted(re.findall(r'assetRead\("(P[A-Z]{3})"', runtime)) == sorted(data)
    for invalid in (source[:-1], bytes([source[0] ^ 1]) + source[1:]):
        try:
            sections(invalid)
        except ValueError:
            continue
        raise AssertionError("Unverified source accepted")
    print(f"{len(data)} resources, {sum(map(len, data.values()))} bytes; 155 player and 41 shot slots matched")


if __name__ == "__main__":
    main()
