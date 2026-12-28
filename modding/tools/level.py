"""A level file we can make longer: add characters, lines of text and scripts.
Tables that grow are written again at the end and the header is pointed at them; everything else stays where it was."""
import struct
from characters import actors
from script_compiler import compile_script

SILENT = 223  # the game's shortest recording, as good as silent


class Level:
    def __init__(s, data):
        s.g = bytearray(data)
        s.actors = actors(bytes(data))  # the records as they were
        n, t = struct.unpack('<2I', s.g[83 * 4:83 * 4 + 8])
        s.table = list(struct.unpack(f'<{n}I', s.g[t:t + 4 * n]))
        s.text_end = s.u32(5)  # where the block of lines ends; the header's own word stays, other data starts there

    def u32(s, word):
        return struct.unpack('<I', s.g[4 * word:4 * word + 4])[0]

    def pad(s):
        while len(s.g) % 4:
            s.g.append(0)

    def texts(s):
        """(id, text) for every line, in the order scripts number them."""
        n, t, x = s.u32(2), s.u32(3), s.u32(4)
        out = []
        for i in range(n):
            id_, o = struct.unpack('<HH', s.g[t + 4 * i:t + 4 * i + 4])
            out.append((id_, s.g[x + o + 1:s.g.index(0, x + o + 1)].decode('latin1')))
        return out

    def add_texts(s, lines):
        """Append plain (silent) strings or (disc speech ID, text) pairs as returned by texts()."""
        n, t, x, end = s.u32(2), s.u32(3), s.u32(4), s.text_end
        tab = bytearray(s.g[t:t + 4 * n])
        blob = bytearray(s.g[x:end]).rstrip(b'\0') + b'\0'
        for entry in lines:
            speech, line = (SILENT, entry) if isinstance(entry, str) else entry
            rows = line.split('\r')
            assert len(rows) <= 3 and all(len(r) <= 53 for r in rows), line
            tab += struct.pack('<HH', speech, len(blob))
            blob += bytes([len(rows)]) + line.encode('latin1') + b'\0'
        assert len(blob) < 65536
        s.pad()
        struct.pack_into('<I', s.g, 12, len(s.g))
        s.g.extend(tab)
        struct.pack_into('<I', s.g, 16, len(s.g))
        s.g.extend(blob)
        s.text_end = len(s.g)
        s.pad()
        struct.pack_into('<I', s.g, 8, n + len(lines))
        return range(n, n + len(lines))

    def add_script(s, source, names):
        n, t = s.u32(8), s.u32(9)
        tab = list(struct.unpack(f'<{n}I', s.g[t:t + 4 * n]))
        s.pad()
        at = len(s.g)
        s.g.extend(compile_script(source, names)(at))
        tab.append(at)
        s.pad()
        struct.pack_into('<2I', s.g, 32, len(tab), len(s.g))
        s.g.extend(struct.pack(f'<{len(tab)}I', *tab))
        assert len(tab) <= 256  # a script's number is one byte
        return n

    def record(s, i):
        return s.table[i]

    def set_script(s, i, script):
        s.g[s.table[i] + 0x40] = script

    def waypoints(s, i):
        q = s.table[i]
        n = struct.unpack('<H', s.g[q + 0x62:q + 0x64])[0]
        return [struct.unpack('<3h', s.g[q + 0x64 + 8 * k:q + 0x6a + 8 * k]) for k in range(n)]

    def add(s, src, route, script=None, others=(), here=True, facing=None, health=None):
        """Copy character `src` to the first point of `route`. here: comes when the player is near (else a script MAKEs it)."""
        r = bytearray(s.g[s.table[src]:s.table[src] + 100])
        flags = struct.unpack('<I', r[:4])[0]
        struct.pack_into('<I', r, 0, flags | 1 if here else flags & ~1)
        struct.pack_into('<3h', r, 0x44, *route[0])
        struct.pack_into('<H', r, 0x60, 0)  # its death starts nothing
        struct.pack_into('<H', r, 0x62, len(route))
        if script is not None:
            r[0x40] = script
        for k, o in enumerate(others):
            r[0x24 + k] = o
        if facing is not None:
            struct.pack_into('<h', r, 0x12, facing)
        if health is not None:
            struct.pack_into('<h', r, 6, health)
        s.pad()
        s.table.append(len(s.g))
        s.g.extend(r)
        for w in route:
            s.g.extend(struct.pack('<4h', *w, 0))
        return len(s.table) - 1

    def finish(s):
        """Append the spawn table and return the native level file."""
        s.pad()
        struct.pack_into('<2I', s.g, 83 * 4, len(s.table), len(s.g))
        s.g.extend(struct.pack(f'<{len(s.table)}I', *s.table))
        return bytes(s.g)
