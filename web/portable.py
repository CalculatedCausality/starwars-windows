"""Export a browser player or private game data, or prepare a Windows game folder."""
import argparse
from base64 import b64encode
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shutil
import stat
import struct
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))  # Also support python -I.
import records
import serve

FIXED_SCRIPTS = {f"modding/built/{name}.MIS" for name in serve.FIXED}


def encode(data):
    return b64encode(data).decode("ascii")


def program():
    files = serve.program()  # Includes the build receipt check.

    def source(name):
        return files["/" + name].read_text(encoding="utf-8")

    # Combine classic worker scripts in import order. Relative imports can't
    # resolve against a blob: URL and file: origins may be opaque.
    worker = source("worker.js")
    imports = re.search(r'^importScripts\(([^)]+)\);', worker, re.M)
    if not imports:
        raise ValueError("Expected classic worker imports in worker.js")
    dependencies = json.loads("[" + imports[1] + "]")
    worker = worker.replace(imports[0], "\n;\n".join(map(source, dependencies)) + "\n;")
    wasm = encode(files["/game.wasm"].read_bytes())
    loader = (serve.WEB / "portable.js").read_text(encoding="utf-8")
    required, optional = serve.inventory()
    if records.BROWSER_RECORDS.keys() != records.RECORDS.keys():
        raise ValueError("Incomplete offline resource checks")
    loader = loader.replace("__TPM_INVENTORY__", json.dumps({
        "required": list(required), "optional": optional,
        "fixed": sorted(FIXED_SCRIPTS), "release3": records.RELEASE3_BROWSER,
        "checks": {"refs/" + name: check for name, check in records.BROWSER_RECORDS.items()},
    }))
    bootstrap = f'"use strict";\nself.tpmWasm = "{wasm}";\n{loader}\n{worker}'

    # Data URLs preserve defer order and keep HTML end tags inside JS strings
    # inert. The worker source is a JS string, never interpolated into markup.
    def script(js):
        return f'<script defer src="data:text/javascript;charset=utf-8;base64,{encode(js.encode())}"></script>'

    policy = ("default-src 'none'; script-src data: 'wasm-unsafe-eval'; "
              "worker-src blob:; style-src 'unsafe-inline'; base-uri 'none'; form-action 'none'")
    html = files["/"].read_text(encoding="utf-8")
    html = html.replace("<head>", f'<head>\n  <meta http-equiv="Content-Security-Policy" content="{policy}">')
    html = re.sub(r'<link rel="stylesheet" href="([\w.-]+\.css)">',
                  lambda m: "<style>" + source(m[1]).replace("</", r"<\/") + "</style>", html)
    html = re.sub(r'<script defer src="([\w.-]+\.js)"></script>', lambda m: script(source(m[1])), html)
    if "<link " in html or re.search(r'<script [^>]*src="(?!data:)', html):
        raise ValueError("Unrecognised external resources in index.html")
    quoted = json.dumps(bootstrap).replace("<", r"\u003c")
    init = f'<script id="worker-source" type="application/json">{quoted}</script>\n  ' + script(loader)
    return html.replace("<script ", init + "\n  <script ", 1).encode()


def windows_files(root, movies):
    # Only an explicit private export may include the installed mission scripts.
    assets = records.windows_assets(root)
    required, optional = serve.inventory()
    files = {name: assets / path.name if name.startswith("refs/") else root / name
             for name, path in required.items()}
    if all(not os.path.lexists(files[name]) for name in FIXED_SCRIPTS):
        for name in FIXED_SCRIPTS:
            del files[name]
    if movies:
        files.update((name, root / name) for name in optional if os.path.lexists(root / name))
    return files


def read_block(src, name, left, size):
    if name.endswith(".MIS"):
        # native/mission.h counts the newline in its 511-byte line limit.
        line = src.readline(min(left, 512))
        if (left == size and line.startswith(b"PS-X EXE")) or b"\0" in line or len(line) > 511:
            raise ValueError(f"Invalid mission text: {name}")
        return line
    block = src.read(min(left, 1024 * 1024))
    if left == size and name.endswith(".fmv"):
        check_movie(block[:20], size)
    return block


def data(out, movies, source=None):
    files = serve.assets(movies=movies) if source is None else windows_files(source, movies)

    def snapshot(path):
        info = path.stat()
        if path.resolve() != path or not stat.S_ISREG(info.st_mode) or (source is not None and info.st_nlink != 1):
            raise ValueError(f"Expected a regular game file: {path}")
        if not 0 < info.st_size <= 0x7fffffff:
            raise ValueError(f"Invalid game file size: {path}")
        return info

    snapshots = {name: snapshot(path) for name, path in files.items()}
    sizes = {name: info.st_size for name, info in snapshots.items()}
    header = json.dumps(list(sizes.items())).encode()
    if len(header) > 1024 * 1024:
        raise ValueError("Game file index is too large")
    out.write(b"TPM1" + len(header).to_bytes(4, "little") + header)
    for name, path in files.items():
        with path.open("rb") as src:
            before = snapshots[name]
            if not os.path.samestat(before, os.fstat(src.fileno())):
                raise ValueError(f"{name} changed before export")
            digest = sha256() if name.startswith("refs/") else None
            left = sizes[name]
            while left:
                block = read_block(src, name, left, sizes[name])
                if not block:
                    raise ValueError(f"{name} ended during export")
                if digest is not None:
                    digest.update(block)
                out.write(block)
                left -= len(block)
            earlier = name == "refs/world.tpr" and FIXED_SCRIPTS.isdisjoint(files)
            expected = records.RELEASE3_WORLD if earlier else records.RECORDS.get(path.name)
            if digest is not None and digest.hexdigest() != expected:
                raise ValueError(f"Incorrect game data: {name}")
            if src.read(1):
                raise ValueError(f"{name} changed during export")
    # A script may have been edited while the remaining movies were copying.
    for name, path in files.items():
        before, after = snapshots[name], snapshot(path)
        if (not os.path.samestat(before, after) or before.st_mtime_ns != after.st_mtime_ns
                or before.st_size != after.st_size):
            raise ValueError(f"{name} changed during export")


def windows_index(src):
    prefix = src.read(8)
    length = int.from_bytes(prefix[4:], "little")
    if len(prefix) != 8 or prefix[:4] != b"TPM1" or not 0 < length <= 1024 * 1024:
        raise ValueError("Invalid TPM1 header")
    required, optional = serve.inventory()
    allowed = required.keys() | set(optional)
    entries = json.loads(src.read(length).decode("utf-8"))
    if not isinstance(entries, list) or len(entries) > len(allowed):
        raise ValueError("Invalid TPM1 index")
    sizes = {}
    for entry in entries:
        if not isinstance(entry, list) or len(entry) != 2:
            raise ValueError("Invalid TPM1 entry")
        name, size = entry
        if (not isinstance(name, str) or name not in allowed or name in sizes
                or type(size) is not int or not 0 < size <= 0x7fffffff):
            raise ValueError("Invalid TPM1 name or size")
        sizes[name] = size
    missing = required.keys() - sizes.keys()
    if (missing and missing != FIXED_SCRIPTS) or 8 + length + sum(sizes.values()) != os.fstat(src.fileno()).st_size:
        raise ValueError("Incomplete TPM1 data or trailing bytes")
    return sizes


def check_movie(header, size):
    # The optional offline movies use the Windows format in native/movies.h.
    if len(header) != 20:
        raise ValueError("Short FMV1 header")
    magic, w, h, frames, audio = struct.unpack("<4s4I", header)
    if (magic != b"FMV1" or not 0 < w <= 320 or w % 4 or not 0 < h <= 400
            or not 0 < frames <= 4000 or not 0 < audio <= 48 * 1024**2 or audio % 4
            or abs((frames * 1000 + 14) // 15 - (audio * 1000 + 176399) // 176400) > 3000
            or size != 20 + w * h * 3 * frames + audio):
        raise ValueError("Invalid FMV1 movie")


def windows(pack, target):
    parent = target.parent.resolve(strict=True)
    if not target.name or target.name == ".." or parent == serve.ROOT or serve.ROOT in parent.parents:
        raise ValueError("Choose a new private folder outside the repository.")
    target = parent / target.name
    if target.exists() or target.is_symlink():
        raise FileExistsError(f"Choose a new folder. {target} already exists.")
    with pack.open("rb") as src, tempfile.TemporaryDirectory(dir=parent) as temp:
        stage = Path(temp)
        sizes = windows_index(src)
        build = stage / "native/build"
        build.mkdir(parents=True)
        for name in ("level.exe", "level.exe.sha256"):
            source = serve.ROOT / "native/build" / name
            if source.resolve() != source or not source.is_file() or not source.stat().st_size:
                raise ValueError(f"Missing {name}. Run bash native/build.sh first.")
            shutil.copyfile(source, build / name)
        digest = records.checksum(build / "level.exe")
        if (build / "level.exe.sha256").read_bytes() != f"{digest}  build/level.exe\n".encode():
            raise ValueError("Windows build receipt mismatch. Run bash native/build.sh again.")
        (build / "level.exe").chmod(0o700)
        for name, size in sizes.items():
            path = stage / name
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as out:
                left = size
                while left:
                    block = read_block(src, name, left, size)
                    if not block:
                        raise ValueError("Truncated TPM1 data")
                    out.write(block)
                    left -= len(block)
            if name.startswith("refs/"):
                digest = records.check(path, allow_legacy=True)
                if name == "refs/world.tpr" and FIXED_SCRIPTS.isdisjoint(sizes) and digest == records.RECORDS[path.name]:
                    raise ValueError("Missing Lost mission scripts")
        if src.read(1):
            raise ValueError("Trailing TPM1 data")
        # Reserve exclusively even if another export finished during validation.
        # Move the player only after both data directories are in place.
        target.mkdir(mode=0o700)
        for folder in ("refs", "modding", "native"):
            (stage / folder).rename(target / folder)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="mode", required=True)
    commands.add_parser("program").add_argument("output", type=Path, metavar="PLAYER.html")
    private = commands.add_parser("data")
    private.add_argument("output", type=Path, metavar="PRIVATE.tpm")
    private.add_argument("--movies", action="store_true", help="include optional converted movies")
    private.add_argument("--from-windows", type=Path, metavar="GAME_FOLDER",
                         help="use an existing Windows game's resources and Bonus mission scripts")
    win = commands.add_parser("windows")
    win.add_argument("pack", type=Path, metavar="PRIVATE.tpm")
    win.add_argument("output", type=Path, metavar="NEW_FOLDER")
    args = parser.parse_args()
    if args.mode == "windows":
        return windows(args.pack, args.output)
    if args.mode == "data":
        source = args.from_windows.resolve(strict=True) if args.from_windows is not None else None
        if set(args.output.resolve().parents) & {serve.ROOT, source}:
            parser.error("Choose a private location outside the repository and game folder for your game data.")
    created = None
    try:
        with open(args.output, "xb", opener=lambda p, flags: os.open(p, flags, 0o600)) as out:
            created = os.fstat(out.fileno())
            if args.mode == "program":
                out.write(program())
            else:
                data(out, args.movies, source)
    except BaseException:
        if created and os.path.lexists(args.output) and os.path.samestat(created, args.output.lstat()):
            args.output.unlink()
        raise


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, RecursionError) as error:
        sys.exit(str(error))
