"""Exercise the C11 event bindings against the local, read-only mission pack."""
import ctypes as c
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from level_names import CAMPAIGN, CUSTOM

ROOT = Path(__file__).resolve().parents[2]
WRAPPER = r'''
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
#define near
#define far
#include "events.h"
#include "terrain.h"
#include "validate_mis.h"
int parse(const char *p,size_t n,EdEvent **out){return edEvents(p,n,out);}
char *edit(const char *p,size_t n,const EdEvent *e,char *err){return edEventEdit(p,n,e,err);}
int moveEvent(EdEvent *e,int x,int y,int z){return edEventMove(e,x,y,z);}
int preserved(const char *a,const char *b){return edEventsPreserved(a,b);}
void release(void *p){free(p);}
int validateShip(const char *p,const uint8_t *level,size_t size,char *error){
    EdTerrain terrain={0};
    (void)edGround;
    if(!edTerrainRead(&terrain,level,size,0,error))return 0;
    int ok=edValidateMis(p,strlen(p),level,size,terrain.materials,terrain.movers,"FEDSHIP",error);
    edTerrainFree(&terrain);
    return ok;
}
int validate(const char *p){
    uint8_t level[0x154]={0};
    char error[160];
    return edValidateMis(p,strlen(p),level,sizeof level,0,41,"RELAY",error);
}
'''


class Event(c.Structure):
    _fields_ = [(k, c.c_int) for k in ('line', 'rule', 'fields')] + [
        ('labels', c.c_char_p * 12), ('values', c.c_char * 128 * 12),
        ('title', c.c_char * 96),
    ] + [(k, c.c_int) for k in ('shape', 'x', 'y', 'z', 'x2', 'y2', 'z2')]


def run(lib):
    ptr = c.POINTER(Event)
    lib.parse.argtypes = [c.c_char_p, c.c_size_t, c.POINTER(ptr)]
    lib.edit.argtypes = [c.c_char_p, c.c_size_t, ptr, c.c_char_p]
    lib.edit.restype = c.c_void_p
    lib.release.argtypes = [c.c_void_p]
    lib.release.restype = None
    lib.moveEvent.argtypes = [ptr, c.c_int, c.c_int, c.c_int]
    lib.preserved.argtypes = [c.c_char_p, c.c_char_p]
    lib.validate.argtypes = [c.c_char_p]
    lib.validateShip.argtypes = [c.c_char_p, c.c_char_p, c.c_size_t, c.c_char_p]

    def parse(raw, valid=True):
        out = ptr()
        n = lib.parse(raw, len(raw), c.byref(out))
        try:
            if not valid:
                assert n == -1 and not out
                return
            assert n >= 0
            return [Event.from_buffer_copy(out[i]) for i in range(n)]
        finally:
            lib.release(out)

    def edit(raw, row, valid=True):
        error = c.create_string_buffer(160)
        out = lib.edit(raw, len(raw), c.byref(row), error)
        try:
            if not valid:
                assert not out and error.value
                return
            assert out and not error.value, (row.line, row.title, error.value)
            result = c.string_at(out)
            assert lib.preserved(raw, result)
            return result
        finally:
            lib.release(out)

    records = edits = moves = 0
    protected = []
    for name in CAMPAIGN + CUSTOM:
        raw = (ROOT / 'modding/built' / (name + '.MIS')).read_bytes()
        if name == 'FEDSHIP':
            level = (ROOT / 'modding/built/FEDSHIP.LVL').read_bytes()
            error = c.create_string_buffer(160)
            assert lib.validateShip(raw, level, len(level), error), error.value
            lines = raw.splitlines()
            assert lines.count(b'retain') == lines.count(b'endretain') == 2
            logs = [line for line in lines if re.match(rb'do \d+ log ', line)]
            assert len(logs) == 12
            assert lib.preserved(raw, b'\r\n'.join(lines))
            for line in [b'retain', b'endretain', *logs]:
                i = lines.index(line)
                for replacement in ([], [line, line], [line + b' ']):
                    changed = b'\n'.join(lines[:i] + replacement + lines[i+1:])
                    assert not lib.preserved(raw, changed), line
            assert not lib.preserved(raw, raw.replace(b'do 24 log', b'do 25 log', 1))
            pickup = next(line for line in lines if line.startswith(b'pickup '))
            script = b'overlay\n' + pickup + b'\n'
            assert lib.validateShip(script, level, len(level), error), error.value
            table, = struct.unpack_from('<I', level, 0x150)
            source, = struct.unpack_from('<I', level, table + 4 * int(pickup.split()[2]))
            assert level[source + 0x40] == 2
            # Exercise edMisSpawn's exclusive script and model count bounds.
            for fmt, offset, value in (('<I', 0x20, 2), ('<I', 0x18, level[source + 0x41]),
                                       ('B', source + 0x40, 0)):
                bad = bytearray(level)
                struct.pack_into(fmt, bad, offset, value)
                assert not lib.validateShip(script, bytes(bad), len(bad), error)
                assert b'pickup' in error.value, error.value
        rows = iter(parse(raw))
        offset = rule = 0
        for number, line in enumerate(raw.splitlines(True), 1):
            start = offset
            offset += len(line)
            tokens = list(re.finditer(rb'\S+', line))
            if not tokens:
                continue
            words = line.split()
            verb = {b'do': 2, b'if': 1}.get(words[0], 0)
            cmd = words[verb]
            rule += cmd == b'when'
            row = next(rows)
            records += 1
            assert row.line == number and row.rule == (rule if verb or cmd == b'when' else 0)
            assert cmd in row.title
            if cmd in (b'overlay', b'cityEscort', b'say', b'log', b'retain', b'endretain'):
                protected.append(line.rstrip(b'\r\n'))
                assert not row.shape and not lib.moveEvent(row, 1, 2, 3)
            spans = [m.span() for m in tokens[verb + 1:]]
            if cmd in (b'say', b'log'):
                spans = []
            elif verb == 2:
                spans.insert(0, tokens[1].span())
            elif cmd == b'pickup':
                spans.pop(0)
            elif cmd == b'embers':
                spans.pop(4)
            elif cmd == b'group':
                spans = [spans[0], (spans[1][0] if len(spans) > 1 else spans[0][1], spans[-1][1])]
            assert row.fields == len(spans)
            if not spans:
                edit(raw, row, False)
                continue
            assert edit(raw, row) == raw
            for i, (a, b) in enumerate(spans):
                old = line[a:b]
                assert row.values[i].value == old and 0 < len(row.labels[i]) <= 20
                new = b'1' if old != b'1' else b'2'
                row.values[i].value = new
                expected = raw[:start+a] + (b' ' if a == b else b'') + new + raw[start+b:]
                assert edit(raw, row) == expected
                edits += 1
                row.values[i].value = old
            if row.shape:
                assert lib.moveEvent(row, 1, 2, 3)
                assert edit(raw, row) != raw
                moves += 1
            else:
                assert not lib.moveEvent(row, 1, 2, 3)
        assert next(rows, None) is None

    say = next(s for s in protected if re.match(rb'do\s+\d+\s+say\s', s))
    locked = b'overlay\ncityEscort\n' + say
    assert lib.preserved(locked, locked.replace(b'\n', b'\r\n\n') + b'\r\n')
    for bad in (locked + b' ', locked + b'\n' + say, b'overlay\n' + say,
                say + b'\noverlay\ncityEscort', locked.replace(b'overlay', b' overlay')):
        assert not lib.preserved(locked, bad)

    signal = b'overlay\nwhen\nif start\ndo 0 signal 41'
    row = parse(signal)[-1]
    assert row.title == b'do signal 41' and row.fields == 2 and not row.shape
    assert lib.validate(signal) and not lib.validate(signal[len(b'overlay\n'):])
    row.values[0].value = b'2147483647'
    row.values[1].value = b'1'
    changed = edit(signal, row)
    assert changed.endswith(b'do 2147483647 signal 1') and lib.validate(changed)
    for bad in (b'0 signal', b'0 signal 1 2', b'0 signal 0', b'0 signal 42',
                b'0 signal -1', b'0 signal +1', b'0 signal 1.5', b'-0 signal 1',
                b'+1 signal 1', b'1.5 signal 1', b'2147483648 signal 1'):
        assert not lib.validate(b'overlay\nwhen\nif start\ndo ' + bad), bad

    # Locked rows are opaque to the event binder; script validation checks their syntax.
    prefix = b'when\nif start\ndo 0 log '
    fields = [b'T'*31] + [b'X'*33]*8
    payload = b'|'.join(fields)
    assert lib.validate(prefix + payload)
    assert lib.validate(prefix + b'T|B|||||||')
    longest = b'do 0 log'.ljust(509 - len(payload)) + payload
    assert parse(longest)[0].title == b'do log'
    parse(b' ' + longest, False)
    for i in range(len(fields)):
        too_long = fields.copy()
        too_long[i] += b'X'
        assert not lib.validate(prefix + b'|'.join(too_long)), i
    for bad in (b'', b'|B|||||||', b'T||||||||', b'T|B||||||', b'T|B||||||||',
                b'T|B\tC|||||||', b'T|B|||||||\x80'):
        assert not lib.validate(prefix + bad), bad
    rule = prefix + payload + b'\n'
    assert lib.validate(b'overlay\nretain\n' + rule + b'endretain\n')
    opening = b'overlay\nretain\n'
    closing = b'endretain\n'
    first = b'when\nif start\ndo 0 shake 2\n'
    second = b'when\nif enter 1 2 3 4\ndo 0 shake 3\n'
    log = b'do 0 log ' + payload + b'\n'
    original = opening + first + log + second + closing
    edited = opening + b'group extra\n' + first + log + second + closing + first
    assert lib.validate(edited) and lib.preserved(original, edited)
    for moved in (opening + first + second + log + closing,
                  opening + first + log + closing + second):
        assert lib.validate(moved) and not lib.preserved(original, moved)
    sections = opening + closing + b'retain\n' + first + second + closing
    moved = opening + closing + first + b'retain\n' + second + closing
    assert lib.validate(moved) and not lib.preserved(sections, moved)
    late = original.replace(b'overlay\n', b'overlay\n\n')
    assert not lib.preserved(original, late) and not lib.validate(late)
    for split in (b'when\n', b'when\nif start\n', first):
        assert not lib.validate(opening + split + closing + (first + log)[len(split):])
    for bad in (b'retain\nendretain\n', b'overlay\nretain\n', b'overlay\nendretain\n',
                b'overlay\nretain\nretain\nendretain\nendretain\n',
                b'overlay\nretain x\nendretain\n', b'overlay\nretain\nendretain \n',
                b'overlay\nretain\nendretain'):
        assert not lib.validate(bad), bad

    raw = b'\tgroup  07-X\t \r\n\ngroup z 01\t  2\nsmoke 001 2 3 4 5 0XabCd'
    empty, group, smoke = parse(raw)
    empty.values[1].value = b'12 13'
    assert edit(raw, empty) == raw.replace(b'07-X', b'07-X 12 13')
    group.values[0].value = b'001'
    assert edit(raw, group) == raw.replace(b' z ', b' 001 ')
    group.values[1].value = b''
    assert b'group 001 \n' in edit(raw, group)
    for bad in (b'1\nwhen', b'1 x', b'1\r2'):
        group.values[1].value = bad
        edit(raw, group, False)
    assert lib.moveEvent(smoke, 0, 1, 0)
    assert edit(raw, smoke) == raw.replace(b'001 2', b'001 3')
    for bad in (b'', b'1 2', b'1\t2', b'1\nwhen', b'1\r', b'\x7f'):
        smoke.values[0].value = bad
        edit(raw, smoke, False)
    smoke.values[0].value = b'1'
    smoke.title = b'embers'
    edit(raw, smoke, False)
    for bad in (b'unknown', b'do 2', b'if', b'group a\0', b'group ' + b'x'*128,
                b'pit 1 2 3 4', b'do 1 blast 0 1 32768', b'floor 1 2'):
        parse(b'\nwhen\n' + bad, False)
    assert parse(b'') == parse(b'\t \n\r\n') == []
    raw = b'item 80 1 2 3\r\nlock console 80'
    item, lock = parse(raw)
    assert item.title == b'item White Key (Coruscant)'
    assert lock.title == b'lock console: White Key (Coruscant)' and not lock.shape
    assert lib.moveEvent(item, 3, -4, 1) and edit(raw, item) == raw.replace(b'1 2 3', b'4 -2 4')
    lock.values[1].value = b'84'
    assert edit(raw, lock) == raw[:-2] + b'84'
    parse(b'item 50 1 2 3', False)
    parse(b'lock gate 85', False)
    for original, expected, shape, coords in [
        (b'if enter 1 2 3 4', b'if enter 2 3 5 6', 2, (2, 5, 0, 3, 6, 0)),
        (b'pit 1 2 3 4 5', b'pit 2 3 5 6 8', 2, (2, 5, 8, 3, 6, 0)),
        (b'piece p 1 2 3 4 5 6 7 8 0 0 1', b'piece p 2 3 5 6 8 9 7 8 0 0 1', 4, (2, 5, 8, 3, 6, 9)),
        (b'do 0 camera 1 2 3 4 5 6 7', b'do 0 camera 2 4 6 5 7 9 7', 3, (2, 4, 6, 5, 7, 9)),
        (b'do 0 checkpoint 1 2 3', b'do 0 checkpoint 2 4 3', 1, (2, 4, 0, 0, 0, 0)),
        (b'do 0 checkpoint3 1 2 3 4', b'do 0 checkpoint3 2 4 6 4', 1, (2, 4, 6, 0, 0, 0)),
    ]:
        row, = parse(original)
        assert row.shape == shape and lib.moveEvent(row, 1, 2, 3)
        assert (row.x, row.y, row.z, row.x2, row.y2, row.z2) == coords
        assert edit(original, row) == expected
        snapshot = bytes(row)
        assert not lib.moveEvent(row, -2147483648, 0, 0) and bytes(row) == snapshot
    row, = parse(b'do 0 camera 1 2 3 4 5 32767 7')
    snapshot = bytes(row)
    assert not lib.moveEvent(row, 1, 2, 1) and bytes(row) == snapshot
    raw = b'when\nif enter 0 1 0 1\ndo 2 exit BATTLE'
    row = parse(raw)[-1]
    row.values[1].value = b'CANYON'
    assert lib.validate(edit(raw, row))
    row.values[1].value = b'RELAY'
    assert not lib.validate(edit(raw, row))
    print(f'{len(CAMPAIGN + CUSTOM)} scripts, {records} records, {edits} field edits, {moves} moves; negatives passed')


if __name__ == '__main__':
    with TemporaryDirectory() as tmp:
        so = Path(tmp) / 'events.so'
        subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-Wall', '-Wextra', '-Werror',
                        '-pedantic', '-O2', '-fPIC', '-shared', '-I', str(ROOT / 'native/editor'),
                        '-o', str(so), '-x', 'c', '-'], input=WRAPPER.encode(), check=True)
        run(c.CDLL(str(so)))
