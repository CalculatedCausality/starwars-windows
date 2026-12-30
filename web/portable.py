"""Export a standalone browser program or, separately, private local game data."""
import argparse
from base64 import b64encode
import json
import os
from pathlib import Path
import re
import shutil
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))  # Also support python -I.
import serve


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


def data(out, movies):
    files = {name: path for name, path in serve.assets().items()
             if movies or not name.startswith("modding/movies/")}
    for name in ("refs/EU.DAT", "refs/FILE.001", "modding/extracted/ETITLE.VRM",
                 "modding/extracted/FEDSHIP.LVL"):
        if name not in files:
            raise ValueError(f"Missing {name}. Prepare the disc files first (README.md).")
    sizes = {name: path.stat().st_size for name, path in files.items()}
    header = json.dumps(list(sizes.items())).encode()
    if len(header) > 1024 * 1024:
        raise ValueError("Game file index is too large")
    out.write(b"TPM1" + len(header).to_bytes(4, "little") + header)
    for name, path in files.items():
        with path.open("rb") as src:
            shutil.copyfileobj(src, out, 1024 * 1024)
            if src.tell() != sizes[name]:
                raise ValueError(f"{name} changed during export")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="mode", required=True)
    commands.add_parser("program").add_argument("output", type=Path, metavar="PLAYER.html")
    private = commands.add_parser("data")
    private.add_argument("output", type=Path, metavar="PRIVATE.tpm")
    private.add_argument("--movies", action="store_true", help="include optional converted movies")
    args = parser.parse_args()
    if args.mode == "data" and serve.ROOT in args.output.resolve().parents:
        parser.error("Choose a private location outside the repository for your game data.")
    with open(args.output, "xb", opener=lambda p, flags: os.open(p, flags, 0o600)) as out:
        try:
            if args.mode == "program":
                out.write(program())
            else:
                data(out, args.movies)
            out.flush()
        except BaseException:
            out.close()
            args.output.unlink()
            raise


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError) as error:
        sys.exit(str(error))
