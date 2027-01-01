"""Serve the browser program and read-only local game files on loopback."""
import argparse
import base64
import hashlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import re
import sys
from urllib.parse import urlsplit

WEB = Path(__file__).resolve().parent
ROOT = WEB.parent
BUILD = ROOT / "native/build/web"
sys.path.insert(0, str(WEB))
sys.path.insert(0, str(ROOT / "modding/tools"))
import records
from level_names import CUSTOM, FIXED


def inventory():
    # An explicit list keeps private maps, editor overrides, routes and
    # unrelated files out of every export. Never use the installed pack.
    result = {"refs/" + name: BUILD / name for name in records.RECORDS}
    result.update({f"modding/built/{name}.MIS": BUILD / "pack" / f"{name}.MIS" for name in CUSTOM + FIXED})
    return result, [f"modding/movies/movie{i:02}.fmv" for i in range(12)]


def assets(movies=False, *, allow_legacy=False):
    result, optional = inventory()
    for name in records.RECORDS:
        records.check(result["refs/" + name], allow_legacy=allow_legacy)
    if movies:
        for name in optional:
            if (ROOT / name).is_file():
                result[name] = ROOT / name
    for name, path in result.items():
        if not path.is_file() or path.resolve() != path or not path.stat().st_size:
            raise FileNotFoundError(f"Missing {name}. Prepare the browser files first (README.md).")
    return result


def program():
    files = {"/" + name: WEB / name for name in
             ("compat.js", "main.js", "worker.js", "gpu.js", "gl.js", "renderer.js", "audio.js", "editor.js", "editor_actions.js",
              "editor.css", "editor_actions.css", "touch.js", "touch.css", "main.css")}
    files["/"] = WEB / "index.html"
    sums = (BUILD / "program.sha256").read_text().splitlines()
    for name in ("game.js", "game.wasm"):
        path = BUILD / name
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        if f"{digest}  native/build/web/{name}" not in sums:
            raise ValueError(f"Rebuild {name} with bash web/build.sh")
        files["/" + name] = path
    return files


class Game(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def do_GET(self):
        host = self.headers.get("Host")
        if (host not in self.server.hosts or self.headers.get_all("Host") != [host] or
                self.headers.get("Sec-Fetch-Site") not in (None, "none", "same-origin") or
                self.headers.get("Origin") not in (None, "https://" + host, "http://" + host)):
            return self.send_error(403)
        path = urlsplit(self.path).path
        if path == "/assets":
            return self.send_bytes(self.server.manifest, "application/json")
        if path == "/healthz":
            return self.send_bytes(b"ok", "text/plain")
        if path == "/favicon.ico":
            return self.send_bytes(b"", "image/x-icon")
        file = self.server.files.get(path)
        if not file or file.resolve() != file or not file.is_file():
            return self.send_error(404)
        mime = {".js": "text/javascript", ".css": "text/css", ".html": "text/html",
                ".wasm": "application/wasm"}.get(file.suffix, "application/octet-stream")
        size = file.stat().st_size
        header = self.headers.get("Range")
        start, end = 0, size - 1
        if header:
            match = re.fullmatch(r"bytes=(\d{1,10})-(\d{1,10})", header)
            if not match:
                return self.send_error(416)
            start, end = map(int, match.groups())
            if not 0 <= start <= end < size:
                return self.send_error(416)
        if path.startswith("/data/") and end - start >= 2**20:
            return self.send_error(416)
        with file.open("rb") as stream:
            stream.seek(start)
            self.send_bytes(stream.read(end - start + 1), mime,
                            f"bytes {start}-{end}/{size}" if header else None)

    def send_bytes(self, data, mime, span=None):
        self.send_response(206 if span else 200)
        if span:
            self.send_header("Content-Range", span)
        self.send_header("Content-Type", mime)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Cross-Origin-Resource-Policy", "same-origin")
        self.send_header("Content-Security-Policy",
                         "default-src 'self'; script-src 'self' 'wasm-unsafe-eval'; "
                         "style-src 'self' 'unsafe-inline'; frame-ancestors 'none'; object-src 'none'")
        self.end_headers()
        try:
            self.wfile.write(data)
        except (BrokenPipeError, ConnectionResetError):
            self.close_connection = True

    def log_request(self, code="-", size="-"):
        if isinstance(code, int) and code >= 400:
            super().log_request(code, size)


def stream_directory(name, block):
    if name not in ("refs/music.tpa", "refs/speech.tpa"):
        return []
    count = int.from_bytes(block[8:12], "little")
    return [base64.b64encode(block[:16 + 12 * count]).decode()]


def open_server(port):
    files = program()
    resources = assets(movies=True, allow_legacy=True)
    manifest = {}
    for i, (name, path) in enumerate(resources.items()):
        url = f"data/{i}"
        files["/" + url] = path
        manifest[name] = [url, path.stat().st_size]
        if name in ("refs/music.tpa", "refs/speech.tpa"):
            with path.open("rb") as stream:
                manifest[name].extend(stream_directory(name, stream.read(32768)))
    server = ThreadingHTTPServer(("127.0.0.1", port), Game)
    server.files = files
    server.hosts = {f"{h}:{server.server_port}" for h in ("127.0.0.1", "localhost")}
    server.manifest = json.dumps(manifest).encode()
    return server


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8234)
    args = parser.parse_args()
    try:
        with open_server(args.port) as http:
            print(f"Open http://127.0.0.1:{http.server_port}/   Ctrl+C to close.", flush=True)
            http.serve_forever()
    except KeyboardInterrupt:
        pass
    except (OSError, ValueError) as error:
        sys.exit(str(error))
