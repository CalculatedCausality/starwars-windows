"""Linux: python3 -B modding/tools/check_actor_info.py. No listings leave memory."""
from ctypes import CDLL, c_int, c_size_t, c_void_p, string_at
from pathlib import Path
import os
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from scripts import Level, OPS


ROOT = Path(__file__).resolve().parents[2]
HARNESS = r'''
#include <stdlib.h>
static int fail;
static void *allocate(size_t n){return fail?NULL:malloc(n);}
#define malloc allocate
#define near
#define far
#define min(a,b) forbidden
#define max(a,b) forbidden
#include "actor_info.h"
char *inspect(const uint8_t *b,size_t n,int id){return edActorInfo(b,n,id);}
void release(char *p){free(p);}
void fail_alloc(int on){fail=on;}
'''


def display(b):
    return ''.join(f'\\x{x:02X}' if x < 32 else chr(x)
                   for x in b.replace(b'\r\n', b'\r').replace(b'\r', b' / ').replace(b'\n', b' / '))


def check_level(inspect, path):
    data = path.read_bytes()
    level = Level(data)
    steps = [level.steps(i) for i in range(len(level.scripts))]
    total = dialogue = 0
    incoming = [[] for _ in level.spawns]
    for actor, at in enumerate(level.spawns):
        for slot, target in enumerate(data[at+36:at+48]):
            if 0 < target < len(incoming):
                incoming[target].append(f'Actor {actor}, other[{slot}]')
        for j in range(struct.unpack_from('<H', data, at+96)[0]):
            target = struct.unpack_from('<H', data, at+80+2*j)[0]
            if target < len(incoming):
                incoming[target].append(f'Enabled on death of actor {actor}')
    assigned = [data[at+64] for at in level.spawns]
    if path.stem == 'FINAL':
        # These two droids walk to their next waypoint during the palace entry.
        for actor in (152, 153):
            script = assigned[actor]
            expected = 'GO? to next waypoint anim 2 within 128'
            assert expected in level.show(script, level.spawns[actor]), actor
            assert expected in level.show(script), script
    # Also exercise scripts that are only reached through MAKE or are unused.
    # Change just the default script byte on a private copy of actor zero.
    extra = sorted(set(range(len(steps))) - set(assigned))
    for actor, script in list(enumerate(assigned)) + [(0, n) for n in extra]:
        at = level.spawns[actor]
        if script == assigned[actor]:
            result = inspect(data, actor)
        else:
            copy = bytearray(data)
            copy[at+64] = script
            result = inspect(bytes(copy), actor)
        context = path.name, actor, script
        assert result and '[Listing clipped' not in result, context
        model = data[at+65]
        name = struct.unpack_from('<I', data, level.h[7]+4*model)[0]
        assert result.startswith(f'Actor {actor}  |  Model {model}: '+display(data[name:data.index(0, name)])), context
        header, body = result.split('Script steps (start at 1 each frame)\r\n')
        forward, reverse = header.split(f'Links to actor {actor}\r\n')
        assert all(link in reverse for link in incoming[actor]), context
        for slot, target in enumerate(data[at+36:at+48]):
            if target:
                assert f'other[{slot}] -> actor {target}' in forward, context
        for j, target in enumerate(data[at+28:at+36]):
            if target:
                kind = 'trigger' if j >= 4 else 'emitter'
                assert f'{kind}[{j%4}] -> {target}' in forward, context
        for j, target in enumerate(data[at+48:at+52]):
            assert f'other[{12+j}] -> waypoint {target}' in forward, context
        records, labels = steps[script]
        assert f'Script {script}  |  {len(records)} steps' in header, context
        for j, pos in enumerate(labels):
            assert f'State {j}  label at {pos}' in header, context
        lines = body.split('\r\n')
        assert len(lines) == len(records)+1 and not lines[-1], context
        for (i, jump, op, args), line in zip(records, lines):
            total += 1
            context = path.name, actor, script, i, op
            name, count, question = OPS.get(op, ('start', 0, False))
            prefix = f'{i:5}  {name}' + ('?' if question else '')
            if op == 1:
                prefix += ' "'+display(args.encode('latin1'))+'"'
            elif count:
                prefix += ''.join(f' {n}' for n in args[:count])
            assert line.startswith(prefix), context
            if op == 16 and args[0] in (5, 6):
                assert f'choice counter {jump}' in line, context
            elif op == 57:
                # talk() scans alternatives using other, then runs the chosen
                # answer's following instruction unless it is an inline END.
                after = level.scripts[script] + 12 + 4*(i+1)
                stop = i+1 == len(records) or data[after+1] == 138
                selected = 'selected: stop this frame' if stop else f'selected -> {i+1}'
                assert line.endswith('  '+selected), context
                if 0 < jump < 255:
                    assert f'-> {i+jump}  ' in line, context
                    if records[i+jump][2] == 57:
                        assert f'next reply -> {i+jump}  ' in line, context
                    else:
                        assert f'end of replies -> {i+jump}  ' in line, context
                else:
                    assert 'next reply ->' not in line, context
            elif (question or op == 17) and 0 < jump < 255:
                assert f'-> {i+jump}' in line, context
            elif question:
                assert line.endswith('else stop'), context
            if op == 2 and not 0 <= args[0] < len(labels):
                assert '[invalid state]' in line, context
            if op == 3:
                goal = args[0]
                if 5 <= goal <= 8:
                    assert f'waypoint {data[at+48+goal-5]}' in line, context
                elif 9 <= goal <= 20:
                    assert f'other[{goal-9}] -> actor {data[at+36+goal-9]}' in line, context
                elif 0 <= goal < 5:
                    assert ('home','next waypoint','nearest waypoint','PLAYER','nearest side 2')[goal] in line, context
            if op == 66:
                assert f'actor {data[at+36+args[0]]}, script {args[1]}' in line, context
            if op == 49:
                assert f'{args[1]/64:.3f} s' in line, context
            if op == 54 and args[0] == 1:
                assert 'LEVEL WON' in line, context
            if op in (56, 57, 59):
                dialogue += 1
                ref = args[count-1]
                if 0 <= ref < len(level.texts):
                    text = display(level.texts[ref].encode('latin1'))
                    assert f'#{ref} "{text}"' in line, context
                else:
                    assert f'#{ref} [missing text]' in line, context
    return len(level.spawns), len(steps), total, dialogue


def malformed(inspect, api):
    b = bytearray(680)
    for word, offset in [(6,440), (8,444), (83,448)]:
        struct.pack_into('<II', b, word*4, 1, offset)
    struct.pack_into('<III', b, 440, 452, 560, 456)
    struct.pack_into('<HHII', b, 560, 3, 1, 600, 610)
    struct.pack_into('<BBHBBH', b, 576, 254, 3, 0, 255, 130, 0)
    struct.pack_into('<H', b, 600, 65535)
    result = inspect(bytes(b), 0)
    assert '[invalid label]' in result and 'else -> 255 [outside script]' in result
    # Long CHOICE and ANSWER still use the instruction word, not pool contents.
    raw = b.copy()
    struct.pack_into('<BBHBBH', raw, 576, 0, 17, 0, 255, 57, 1)
    struct.pack_into('<hh', raw, 610, 31, 42)
    listing = inspect(bytes(raw), 0)
    assert 'CHOICE 0 ' in listing or 'CHOICE 0\r\n' in listing
    assert 'ANSWER 1 ' in listing and '#1 [missing text]  selected: stop this frame' in listing
    api.fail_alloc(1)
    assert inspect(bytes(b), 0) is None
    api.fail_alloc(0)
    for actor in (-1, 1):
        assert inspect(bytes(b), actor) is None
    for end in range(616):
        assert inspect(bytes(b[:end]), 0) is None, end
    for offset in (24, 28, 32, 36, 332, 336, 440, 444, 448, 564, 568):
        bad = b.copy()
        struct.pack_into('<I', bad, offset, 0xffffffff)
        assert inspect(bytes(bad), 0) is None, offset
    b[577] = 131
    assert inspect(bytes(b), 0) is None
    b[577] = 127
    assert 'unknown opcode 127' in inspect(bytes(b), 0)
    b.extend(bytes(4*65535))
    struct.pack_into('<H', b, 560, 65535)
    assert '[Listing clipped' in inspect(bytes(b), 0)


def main():
    with tempfile.TemporaryDirectory() as tmp:
        lib = Path(tmp)/'actor.so'
        subprocess.run([os.getenv('CC', 'cc'), '-std=c11', '-Wall', '-Wextra', '-Werror',
                        '-pedantic', '-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all',
                        '-I', ROOT/'native/editor', '-shared', '-fPIC', '-x', 'c', '-', '-o', lib],
                       input=HARNESS, text=True, check=True)
        api = CDLL(str(lib))
        api.inspect.argtypes = (c_void_p, c_size_t, c_int)
        api.inspect.restype = c_void_p
        api.release.argtypes = (c_void_p,)
        api.release.restype = None

        def inspect(data, actor):
            ptr = api.inspect(data, len(data), actor)
            if not ptr:
                return None
            try:
                out = string_at(ptr)
                flat = out.replace(b'\r\n', b'')
                assert len(out) < 262144 and b'\r' not in flat and b'\n' not in flat
                return out.decode('latin1')
            finally:
                api.release(ptr)

        api.fail_alloc.argtypes = (c_int,)
        api.fail_alloc.restype = None
        malformed(inspect, api)
        for folder in ('extracted', 'built'):
            paths = sorted((ROOT/'modding'/folder).glob('*.LVL'))
            assert paths, folder
            counts = [check_level(inspect, p) for p in paths]
            actors, scripts, steps, refs = map(sum, zip(*counts))
            print(f'{folder}: {len(paths)} levels, {actors} actors, {scripts} scripts, {steps} steps, {refs} dialogue references')


if __name__ == '__main__':
    main()
