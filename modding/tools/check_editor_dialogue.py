"""Linux: python3 -B modding/tools/check_editor_dialogue.py. All edits are in memory."""
import ctypes as c
import os
from pathlib import Path
from struct import iter_unpack, pack, pack_into, unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from level_names import BATTLE_VARIANTS, CAMPAIGN, CUSTOM, PACKED_CAMPAIGN

ROOT = Path(__file__).resolve().parents[2]
MOD = ROOT / "modding"
IDS = c.c_int * 9


class Reply(c.Structure):
    _fields_ = [(key, c.c_int) for key in ("step", "text", "then")]


class Talk(c.Structure):
    _fields_ = [(key, c.c_int) for key in ("script", "step", "text", "fallback", "count")]
    _fields_ += [("replies", Reply * 9)]


def build(folder):
    lib = Path(folder) / "dialogue.so"
    subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-O1", "-Wall", "-Wextra",
                    "-Werror", "-Wno-unused-function", "-fPIC", "-shared", "-fsanitize=undefined",
                    "-fno-sanitize-recover=all", "-I", ROOT / "native", "-x", "c", "-",
                    "-lm", "-o", lib], cwd=folder, env=dict(os.environ, TMPDIR=folder),
                   check=True, text=True, input=r'''
#include <strings.h>
#define _stricmp strcasecmp
#include "editor/dialogue.h"
static EdDoc d;
static char name[32];
static char error[160];
const char *message(void){return error;}
void finish(void){edDocumentFree(&d);}
int load(const char *level,const uint8_t *b,size_t n,const char *mis){
    finish();
    snprintf(name,sizeof name,"%s",level);
    d.name=name;
    d.city=!strcmp(name,"BIGCITY");
    d.now.lvl=malloc(n);
    d.now.mis=malloc(strlen(mis)+1);
    if(!d.now.lvl || !d.now.mis)return 0;
    d.now.size=n;
    memcpy(d.now.lvl,b,n);
    strcpy(d.now.mis,mis);
    return edViewVersion(&d,&d.now,error);
}
int line(int i,int *speech,char *s,size_t n){return edLine(&d.now,i,speech,s,n);}
int talks(int i,EdTalk **out){return edTalks(&d.now,i,out,error);}
void release(EdTalk *t){free(t);}
int change(EdTalk *t,int prompt,const int *ids){return edTalkSet(&d,t,prompt,ids,error);}
int history(int undo){return edHistory(&d,undo,error);}
int same(const uint8_t *b,size_t n,const char *mis,int cursor,int total){
    return d.now.size==n && !memcmp(b,d.now.lvl,n) && !strcmp(mis,d.now.mis) &&
           d.cursor==cursor && d.total==total;
}
''')
    api = c.CDLL(str(lib))
    api.message.restype = c.c_char_p
    api.load.argtypes = [c.c_char_p, c.c_char_p, c.c_size_t, c.c_char_p]
    api.same.argtypes = [c.c_char_p, c.c_size_t, c.c_char_p, c.c_int, c.c_int]
    api.line.argtypes = [c.c_int, c.POINTER(c.c_int), c.c_char_p, c.c_size_t]
    api.talks.argtypes = [c.c_int, c.POINTER(c.POINTER(Talk))]
    api.change.argtypes = [c.POINTER(Talk), c.c_int, IDS]
    api.release.argtypes = [c.POINTER(Talk)]
    api.release.restype = api.finish.restype = None
    return api


def directory(b):
    count, table = unpack_from("<II", b, 32)
    return unpack_from(f"<{count}I", b, table)


def interpret(b, script):
    """Read raw instructions like actor1.c:talk, otherStep and runActorScript."""
    start = directory(b)[script]
    count, _, _, pool = unpack_from("<HHII", b, start)
    first = start + 12
    code = list(iter_unpack("<BBH", b[first:first + 4 * count]))

    def other(i):
        offset = code[i][0]
        return None if offset in (0, 255) else i + offset

    def destination(i):
        return -1 if i is None or code[i][1] == 138 else i

    for i, (_, op, data) in enumerate(code):
        if op != 56:
            continue
        address = pool + 2 * data + 4
        prompt, = unpack_from("<h", b, address)
        answers = []
        s = i + 1
        while s is not None and code[s][1] & 127 == 57:
            answers.append((s, code[s][2]))
            s = other(s)
        # wasDialogAnswerChosen is keyed by text ID, and talk keeps scanning.
        branches = [(s, text, destination(max(j for j, t in answers if t == text) + 1))
                    for s, text in answers]
        yield (script, i, prompt, destination(other(i)), branches), address, first


def read(api, script, invalid=False):
    initial = Talk()
    rows = c.pointer(initial)
    n = api.talks(script, c.byref(rows))
    if invalid:
        assert n == -1 and not rows and api.message()
        return
    assert n >= 0 and bool(rows) == bool(n), (script, api.message())
    result = [Talk.from_buffer_copy(rows[i]) for i in range(n)]
    api.release(rows)
    return result


def mapping(t):
    return (t.script, t.step, t.text, t.fallback,
            [(r.step, r.text, r.then) for r in t.replies[:t.count]])


def check_lines(api, b):
    n, table, base = unpack_from("<III", b, 8)
    out = c.create_string_buffer(1024)
    speech = c.c_int()
    for i in range(n):
        voice, offset = unpack_from("<HH", b, table + 4 * i)
        at = base + offset + 1
        text = b[at:b.index(0, at)].replace(b"\r", b" ").replace(b"\n", b" ")
        assert api.line(i, c.byref(speech), out, len(out))
        assert (speech.value, out.value) == (voice, text)
        assert api.line(i, None, out, 4) and out.value == text[:3]
    for i in (-1, n):
        assert not api.line(i, None, out, len(out)) and not out.value
    return n


def reject(api, t, prompt, ids):
    assert not api.change(c.byref(t), prompt, IDS(*ids)) and api.message()


def exercise(api, b, mis, t, address, first, lines, total):
    ids = [r.text for r in t.replies[:t.count]]
    prompt = next(i for i in range(lines) if i not in [t.text, *ids])
    new = ids[1:] + ids[:1] if len(ids) > 1 else [t.text] * len(ids)
    assert api.change(c.byref(t), t.text, IDS(*ids)), api.message()
    reject(api, t, -1, ids)
    reject(api, t, lines, ids)
    if ids:
        reject(api, t, prompt, [lines, *ids[1:]])
        reject(api, t, prompt, [prompt, *ids[1:]])
        stale = Talk.from_buffer_copy(t)
        stale.replies[0].then += 1
        reject(api, stale, prompt, new)
    if len(ids) > 1:
        reject(api, t, prompt, [ids[1], *ids[1:]])
    assert api.same(b, len(b), mis, 0, total)
    expected = bytearray(b)
    pack_into("<h", expected, address, prompt)
    for r, text in zip(t.replies, new):
        pack_into("<h", expected, first + 4 * r.step + 2, text)
    expected = bytes(expected)
    assert api.change(c.byref(t), prompt, IDS(*new)), api.message()
    reject(api, t, prompt, new)  # pre-edit snapshot
    assert api.same(expected, len(b), mis, 1, 1)
    actual = next(m for m, _, _ in interpret(expected, t.script) if m[1] == t.step)
    assert actual == (t.script, t.step, prompt, t.fallback,
                      [(r.step, text, r.then) for r, text in zip(t.replies, new)])
    assert api.history(1) and api.same(b, len(b), mis, 0, 1)
    assert api.history(0) and api.same(expected, len(b), mis, 1, 1)
    assert api.history(1) and api.same(b, len(b), mis, 0, 1)


def edge_cases(api, original):
    # Append a script to a valid level so edCommit still rebuilds the real view.
    script = len(directory(original))

    def sample(code, extra=b"", invalid=False, mutate=None):
        b = bytearray(original)
        b.extend(bytes(-len(b) % 4))
        table = len(b)
        start = table + 4 * (script + 1)
        pack_into("<II", b, 32, script + 1, table)
        b.extend(pack(f"<{script+1}I", *directory(original), start))
        rows = [(0, 0, 0), *code]
        pool = start + 12 + len(rows) * 4
        b.extend(pack("<hhII", len(rows), 0, 0, pool))
        for row in rows:
            b.extend(pack("<BBh", *row))
        b.extend(pack("<hhh", -1, 0, 1) + extra)
        if mutate:
            mutate(b, pool)
        image = bytes(b)
        assert api.load(b"FEDSHIP", image, len(image), b""), api.message()
        result = read(api, script, invalid)
        if not invalid:
            assert [mapping(t) for t in result] == [m for m, _, _ in interpret(image, script)]
            return image, result[0]

    talk, ans, end = (0, 56, 0), (0, 185, 2), (255, 138, 0)
    for bad in ([talk], [talk, ans], [talk, (9, 185, 2), end],
                [(9, 56, 0), end], [talk, (0, 185, -1), end],
                [talk, (2, 185, 2), talk, ans, end],
                [talk, *[(1, 185, i+2) for i in range(10)], end]):
        sample(bad, invalid=True)
    for code in ([talk, end], [(255, 56, 0), ans, end],
                 [(2, 56, 0), (1, 185, 2), (0, 10, 0), end],
                 [talk, *[(1, 185, i+2) for i in range(9)], end]):
        b, t = sample(code)
        _, address, first = next(interpret(b, script))
        exercise(api, b, b"", t, address, first, check_lines(api, b), 0)
    b, t = sample([talk, (255, 57, 3), end], pack("<h", 12))
    assert t.replies[0].text == 3
    reject(api, t, 1, [12])  # would rewrite a pool index
    assert api.same(b, len(b), b"", 0, 0)

    def large_table(b, pool):
        table, = unpack_from("<I", b, 12)
        pack_into("<II", b, 8, 32769, len(b))
        b.extend(b[table:table+4] * 32769)

    b, t = sample([talk, ans, end], mutate=large_table)
    reject(api, t, 32768, [2])
    reject(api, t, 1, [32768])
    assert api.same(b, len(b), b"", 0, 0)
    sample([talk, ans, end], invalid=True,
           mutate=lambda b, _: pack_into("<I", b, 16, 0xffffffff))

    def alias(b, pool):
        pack_into("<I", b, 16, pool+3)
        pack_into("<II", b, 8, 4, len(b))
        b.extend(bytes(16))

    b, t = sample([talk, ans, end], mutate=alias)
    reject(api, t, 3, [2])
    assert api.same(b, len(b), b"", 0, 0)


def fixtures():
    base = MOD / "extracted"
    built = MOD / "built"
    originals = sorted(base.glob("*.LVL"))
    expanded = {p.stem: p for p in built.glob("*.LVL")}
    assert {p.stem for p in originals} == set(CAMPAIGN)
    assert set(expanded) == set(PACKED_CAMPAIGN + CUSTOM + BATTLE_VARIANTS)
    for path in originals:
        yield path, b""
    for name, path in sorted(({p.stem: p for p in originals} | expanded).items()):
        mission = "BATTLE" if name in BATTLE_VARIANTS else name
        yield path, (built / f"{mission}.MIS").read_bytes()


def main():
    with TemporaryDirectory(prefix='editor-dialogue-') as folder:
        api = build(folder)
        levels = talks = branches = 0
        for path, mis in fixtures():
            b = path.read_bytes()
            assert api.load(path.stem.encode(), b, len(b), mis), (path, api.message())
            lines = check_lines(api, b)
            total = 0
            for script in range(len(directory(b))):
                found = read(api, script)
                reference = list(interpret(b, script))
                assert [mapping(t) for t in found] == [m for m, _, _ in reference], (path, script)
                for t, (_, address, first) in zip(found, reference):
                    exercise(api, b, mis, t, address, first, lines, total)
                    total = 1
                    talks += 1
                    branches += t.count
            levels += 1
        assert levels == 2*len(CAMPAIGN) + len(CUSTOM) + len(BATTLE_VARIANTS) and talks and branches
        edge_cases(api, (MOD / "extracted/FEDSHIP.LVL").read_bytes())
        api.finish()
        print(f"Dialogue: {levels} levels, {talks} prompts, {branches} replies; "
              "mapping, exact edits, undo/redo and malformed inputs passed")


if __name__ == "__main__":
    main()
