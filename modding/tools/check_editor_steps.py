"""Linux: python3 -B modding/tools/check_editor_steps.py. Edits stay in memory."""
import ctypes as c
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import scripts
from level_names import BATTLE_VARIANTS, CAMPAIGN, CUSTOM

ROOT = Path(__file__).resolve().parents[2]
TEMP = Path("/tmp/opencode/show/phantom/native-editor/steps")
Ints = c.c_int * 5


class Step(c.Structure):
    _fields_ = [(k, c.c_int) for k in "op count question target steps labels".split()] + [
        ("name", c.c_char_p), ("fields", c.c_char_p * 5),
        ("args", Ints), ("low", Ints), ("high", Ints), ("editable", c.c_uint)]


def compile_reader(folder):
    lib = Path(folder) / "steps.so"
    cc = ["cc", "-std=c11", "-pedantic", "-Wall", "-Wextra", "-Werror",
          "-O2", "-I", str(ROOT / "native/editor"), "-x", "c", "-"]
    options = dict(cwd=folder, check=True, env={**os.environ, "TMPDIR": folder}, text=True)
    subprocess.run(cc + ["-c", "-o", os.devnull], **options, input=r'''
#include "actor_info.h"
char *listing(const uint8_t *b,size_t n,int i) { return edActorInfo(b,n,i); }
''')
    subprocess.run(cc + ["-fPIC", "-shared", "-fsanitize=undefined",
                         "-fno-sanitize-recover=all", "-o", str(lib)], **options, input=r'''
#include "steps.h"
int read_steps(const uint8_t *b,size_t n,int s,EdStep **rows) {
    return edStepsRead(b,n,s,rows);
}
void free_steps(EdStep *rows) { free(rows); }
int read_step(uint8_t *b,size_t n,int s,int i,EdStep *out) {
    return edStepRead(b,n,s,i,out);
}
int set_step(uint8_t *b,size_t n,int s,int i,const int *a,char *err) {
    return edStepSet(b,n,s,i,a,err);
}
const EdStepOp *operation(int i) { return &edStepOps[i]; }
''')
    api = c.CDLL(str(lib))
    common = [c.c_void_p, c.c_size_t, c.c_int, c.c_int]
    api.read_steps.argtypes = common[:3] + [c.POINTER(c.POINTER(Step))]
    api.free_steps.argtypes = [c.POINTER(Step)]
    api.free_steps.restype = None
    api.read_step.argtypes = common + [c.POINTER(Step)]
    api.set_step.argtypes = common + [Ints, c.c_char_p]

    class Op(c.Structure):
        _fields_ = [("name", c.c_char_p), ("count", c.c_int), ("question", c.c_int),
                    ("fields", c.c_char_p * 5)]

    api.operation.restype = c.POINTER(Op)
    for number, expected in scripts.OPS.items():
        cmd = api.operation(number).contents
        assert (cmd.name.decode(), cmd.count, cmd.question) == expected, number
        assert all(0 < len(k) <= 21 for k in cmd.fields[:cmd.count]), number
    for op, label in ((56, b"Prompt line"), (57, b"Reply line"), (59, b"Spoken line")):
        cmd = api.operation(op).contents
        assert cmd.fields[cmd.count-1] == label, op
    return api


def reject(api, b, script, index, values, size=None):
    buf = (c.c_ubyte * len(b)).from_buffer(b)
    before = bytes(b)
    error = c.create_string_buffer(160)
    assert not api.set_step(buf, len(b) if size is None else size, script, index,
                            Ints(*values), error), (script, index)
    assert error.value and before == b


def reject_rows(api, b, script, size=None):
    buf = (c.c_ubyte * len(b)).from_buffer(b)
    rows = c.pointer(Step())  # Failure must clear a previously non-null output.
    assert api.read_steps(buf, len(b) if size is None else size, script, c.byref(rows)) == 0
    assert not rows


def check_level(api, path, tested, restored=False):
    original = path.read_bytes()
    if restored:
        from world_data import campaign_level
        original = campaign_level(path.stem, original)
    level = scripts.Level(original)
    b = bytearray(original)
    buf = (c.c_ubyte * len(b)).from_buffer(b)
    total = editable = 0
    for script, q in enumerate(level.scripts):
        steps, labels = level.steps(script)
        rows = c.POINTER(Step)()
        assert api.read_steps(buf, len(b), script, c.byref(rows)) == len(steps) and rows
        pool, = struct.unpack_from("<I", b, q+8)
        words = 0
        for i, other, op, args in steps:
            total += 1
            key = path.name, script, i
            s = rows[i]
            single = Step()
            assert api.read_step(buf, len(b), script, i, single), key
            assert (s.op, s.count, s.question, s.target, s.steps, s.labels, s.name, s.editable) == (
                single.op, single.count, single.question, single.target, single.steps,
                single.labels, single.name, single.editable), key
            assert (s.fields[:], s.args[:], s.low[:], s.high[:]) == (
                single.fields[:], single.args[:], single.low[:], single.high[:]), key
            name, count, question = scripts.OPS.get(op, ("start", 0, 0))
            assert (s.op, s.name.decode(), s.count, s.question) == (op, name, count, question), key
            assert (s.steps, s.labels) == (len(steps), len(labels)), key
            assert not count or s.args[:count] == args[:count], key
            branch = (question or op in (17, 57)) and 0 < other < 255
            if op == 16 and args[0] in (5, 6):
                branch = False
            assert s.target == (i + other if branch else -1), key
            assert s.editable < (1 << count), key
            if op in (60, 61, 72, 73):
                inventory = 51 <= args[0] <= 84 and (op != 60 or args[1] in (0, 1))
                assert bool(s.editable & 1) == inventory, key
                if inventory:
                    assert (s.low[0], s.high[0]) == (51, 84), key
            if op == 54 and args[0] == 18:
                bounds = next(((lo, hi) for lo, hi in ((28, 35), (150, 182))
                               if lo <= args[1] <= hi and args[2] == 0), None)
                assert s.editable == (2 if bounds else 0), key
                if bounds:
                    assert (s.low[1], s.high[1]) == bounds, key
            if op in (16, 17, 56, 57, 59, 63, 65, 66) or (op == 2 and not labels):
                assert not s.editable, key
            at = q + 14 + 4*i
            direct = bool(b[at-1] & 128)
            if count and not direct:
                if restored and key in (("FINAL.LVL", 88, 130), ("FINAL.LVL", 130, 88)):
                    assert struct.unpack_from("<3h", b, pool+2*words) == (1, 0, 0)
                    words += 3
                assert struct.unpack_from("<H", b, at)[0] == words, key
                at = pool + 2*words
                words += count
            editable += bool(s.editable)
            for j in range(count):
                allowed = bool(s.editable & (1 << j))
                if allowed:
                    assert -32768 <= s.low[j] <= s.args[j] <= s.high[j] <= 32767, key
                case = op, j, allowed, direct, s.low[j], s.high[j]
                if case in tested:
                    continue
                tested.add(case)
                values = list(s.args)
                if not allowed:
                    values[j] += 1
                    reject(api, b, script, i, values)
                    continue
                for bad in (s.low[j]-1, s.high[j]+1):
                    values[j] = bad
                    reject(api, b, script, i, values)
                values[j] = s.low[j] if s.args[j] != s.low[j] else s.high[j]
                error = c.create_string_buffer(160)
                assert api.set_step(buf, len(b), script, i, Ints(*values), error), (key, error.value)
                assert not error.value
                assert scripts.Level(bytes(b)).steps(script)[0][i][3][:count] == values[:count], key
                pos = at + 2*j
                b[pos:pos+2] = original[pos:pos+2]
                assert b == original, key
        api.free_steps(rows)
    return len(level.scripts), total, editable


def inventory_steps(api):
    # One pooled instruction, including cases absent from the local campaign.
    for op, args, replacement, valid in (
            (60, (50, 1), (51, 1), False), (60, (51, 2), (52, 1), False),
            (60, (51, 1), (84, 0), True), (61, (85,), (84,), False),
            (72, (0,), (51,), False), (73, (50,), (51,), False),
            (54, (18, 28, 0), (18, 35, 0), True),
            (54, (18, 35, 0), (18, 150, 0), False),
            (54, (18, 150, 0), (18, 28, 0), False),
            (54, (18, 12, 0), (18, 150, 0), False),
            (54, (18, 151, 1), (18, 152, 1), False)):
        b = bytearray(468 + 2*len(args))
        struct.pack_into("<II", b, 32, 1, 440)
        struct.pack_into("<I", b, 440, 448)
        struct.pack_into("<HHII", b, 448, 2, 0, 0, 468)
        b[465] = op
        fmt = "<" + "h"*len(args)
        struct.pack_into(fmt, b, 468, *args)
        if valid:
            buf = (c.c_ubyte * len(b)).from_buffer(b)
            error = c.create_string_buffer(160)
            assert api.set_step(buf, len(b), 0, 1, Ints(*replacement), error), error.value
            assert struct.unpack_from(fmt, b, 468) == replacement
        else:
            reject(api, b, 0, 1, replacement)


def malformed(api):
    # Two scripts. The first has a raw LABEL, inline STATE and two pooled CALCs.
    b = bytearray(524)
    struct.pack_into("<II", b, 32, 2, 440)
    struct.pack_into("<II", b, 440, 448, 500)
    struct.pack_into("<HHII", b, 448, 6, 1, 496, 484)
    for i, (cmd, data) in enumerate([(0, 0), (1, 65535), (130, 0), (51, 0), (51, 3), (138, 0)]):
        struct.pack_into("<BBH", b, 460+4*i, 0, cmd, data)
    struct.pack_into("<7h", b, 484, 0, 0, 10, 2, 3, 5, 1)
    struct.pack_into("<HHII", b, 500, 3, 0, 0, 524)
    b[517], b[521] = 160, 138
    buf = (c.c_ubyte * len(b)).from_buffer(b)
    assert api.read_step(buf, len(b), 0, 3, Step())
    # Two long forms consume packed words but use their raw data. The
    # ANSWER's other points to step 4; selecting it continues at step 3.
    raw = b.copy()
    struct.pack_into("<BBHBBHBBH", raw, 468, 2, 57, 0, 0, 17, 1, 255, 185, 8)
    struct.pack_into("<hh", raw, 484, 31, 42)
    rows = c.POINTER(Step)()
    assert api.read_steps(bytes(raw), len(raw), 0, c.byref(rows)) == 6
    for i, value, target in ((2, 0, 4), (3, 1, -1), (4, 8, -1)):
        assert (rows[i].args[0], rows[i].target, rows[i].editable) == (value, target, 0)
    api.free_steps(rows)
    assert not api.read_steps(buf, len(b), 0, None)
    for script in (-1, 2):
        reject_rows(api, b, script)
    for args in ((1, 3, -1), (1, 4, -2), (-1, 0, 0), (5, 0, 0), (1, 5, 0), (2, 1, 32768)):
        reject(api, b, 0, 3, args)
    reject(api, b, 0, 4, (1, 3, -1))
    for script, i in ((-1, 3), (2, 3), (0, -1), (0, 6), (0, 1), (0, 2)):
        reject(api, b, script, i, (-1,))
    for size in (0, 439, 440, 447, 459, 483, 495, 497, 523):
        reject_rows(api, b, 1 if size == 523 else 0, size)
        reject(api, b, 0, 3, (1, 1, 1), size)
    for pos, fmt, value in [(32, "I", 0xffffffff), (36, "I", 1), (440, "I", 0xffffffff),
                            (444, "I", 448), (448, "H", 65535), (452, "I", 490),
                            (456, "I", 462), (456, "I", 0xfffffffe), (473, "B", 179),
                            (473, "B", 71), (474, "H", 65535), (478, "H", 0),
                            (478, "H", 2), (496, "H", 5), (508, "I", 484),
                            (472, "BB", (20, 15))]:
        corrupt = b.copy()
        struct.pack_into("<"+fmt, corrupt, pos, *(value if isinstance(value, tuple) else (value,)))
        reject_rows(api, corrupt, 1 if pos == 508 else 0)
        reject(api, corrupt, 0, 3, (1, 1, 1))


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run without -O to enable the checks.")
    TEMP.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=TEMP) as folder:
        api = compile_reader(folder)
        malformed(api)
        inventory_steps(api)
        tested = set()
        for source, names in (("extracted", CAMPAIGN), ("built", CUSTOM + BATTLE_VARIANTS)):
            files = [ROOT / "modding" / source / f"{name}.LVL" for name in names]
            assert files, source
            totals = [check_level(api, path, tested) for path in files]
            scripts_n, steps, editable = map(sum, zip(*totals))
            print(f"{source}: {len(files)} levels, {scripts_n} scripts, {steps} steps, {editable} editable")
        sys.path.insert(0, str(ROOT / "web"))
        for name in ("RACE", "BIGCITY", "FINAL"):
            path = ROOT / "modding/extracted" / f"{name}.LVL"
            print(name, check_level(api, path, set(), restored=True))
        for op in (60, 61, 72, 73):
            assert any(case[:3] == (op, 0, True) and case[4:] == (51, 84) for case in tested), op
        print(f"{len(tested)} field and storage cases checked")
