"""Export the browser build to a fresh, self-contained GitHub Pages tree."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import serve

BLOCK = 1024 * 1024
MAX_SITE = 1_000_000_000
# Pin public builder output (gungans.orders and fronts) independently of
# editable pack receipts. Review these when shipping new Bonus missions.
PUBLIC_SCRIPTS = {
    "modding/built/RIVERBANK.MIS": "1db4ae50c58a2aab47d4a5160015a4f2a327a7fd1ad07dac7d8809fc315ee6b3",
    "modding/built/CHANNEL.MIS": "c0e4cf66e438b625e3e15f63e7e1ae6e231a6f0c2b00d761f8adc686973be3bb",
    "modding/built/BATTLE.MIS": "9462b3a09654132eccc04ac698c368c426a8e35c09769694fe42f3b8d84a3a9e",
    "modding/built/CANYON.MIS": "c67d3e8dac28105427cfcc53b05adbd0c475dc4fb326fb53d5affcdb97f82852",
    "modding/built/RELAY.MIS": "c834e259bff28bf6c146f44f13e505d0bf8c6964c082e5fc939b7335d181e4a3",
}


def public_scripts(assets):
    names = {name for name in assets if name.lower().endswith(".mis")}
    if names != PUBLIC_SCRIPTS.keys():
        raise ValueError("Unexpected Pages Bonus script inventory")
    scripts = {}
    for name, expected in PUBLIC_SCRIPTS.items():
        path = assets[name]
        if path.resolve() != path or not path.is_file():
            raise ValueError(f"Invalid Bonus script: {name}")
        # Each original fits in one chunk. Keep the checked bytes so a
        # concurrent private edit cannot enter the export after validation.
        with path.open("rb") as stream:
            data = stream.read(BLOCK + 1)
        if len(data) > BLOCK or sha256(data).hexdigest() != expected:
            raise ValueError(f"Expected original Bonus script: {name}")
        scripts[name] = data
    return scripts


def write_part(folder, data, suffix):
    name = sha256(data).hexdigest() + suffix
    path = folder / name
    if not path.exists():
        path.write_bytes(data)
    return "../data/" + name


def parts(folder, name, path):
    directory = []
    size = path.stat().st_size
    if not size or path.resolve() != path or size > MAX_SITE:
        raise ValueError(f"Invalid game file: {name}")
    with path.open("rb") as stream:
        if name.endswith(".mp4"):
            if size > 48 * BLOCK or stream.read(8)[4:] != b"ftyp":
                raise ValueError(f"Invalid movie: {name}")
            stream.seek(0)
            url = write_part(folder, stream.read(), ".mp4")
        else:
            url = []
            digest = sha256()
            while block := stream.read(BLOCK):
                if not url:
                    # Keep durations available even when the first part is offline.
                    directory = serve.stream_directory(name, block)
                if not url and block.startswith(b"PS-X EXE"):
                    raise ValueError(f"Unexpected console executable: {name}")
                digest.update(block)
                url.append(write_part(folder, block, ".dat"))
            if name.startswith("refs/") and digest.hexdigest() != serve.records.RECORDS[path.name]:
                raise ValueError(f"Unexpected EU record: {name}")
        if stream.tell() != size or path.stat().st_size != size:
            raise ValueError(f"{name} changed during export")
    return [url, size, *directory]


def build(target, movies=False):
    target = target.resolve()
    if target == serve.ROOT or serve.ROOT in target.parents:
        raise ValueError("Choose a staging folder outside the repository.")
    target.mkdir(parents=True, exist_ok=True)
    if any(target.iterdir()):
        raise ValueError("Choose an empty staging folder to avoid stale deployment files.")
    files = serve.program()
    assets = serve.assets()
    if movies:
        for i in range(12):
            name = f"movie{i:02}.mp4"
            assets["modding/movies/" + name] = serve.BUILD / "movies" / name
    if sum(p.stat().st_size for p in (*files.values(), *assets.values())) > MAX_SITE:
        raise ValueError("GitHub Pages site exceeds 1 GB")
    scripts = public_scripts(assets)
    folder = target / "data"
    folder.mkdir()
    manifest = {}
    for name, path in assets.items():
        if name in scripts:
            data = scripts[name]
            manifest[name] = [[write_part(folder, data, ".dat")], len(data)]
        else:
            manifest[name] = parts(folder, name, path)
    # Version the host, worker, Wasm and manifest together. A cached page
    # cannot start last release's worker against this release's data layout.
    html = files.pop("/").read_text(encoding="utf-8")
    program = {key[1:]: path.read_bytes() for key, path in files.items()}
    program["assets"] = json.dumps(manifest, separators=(",", ":")).encode()
    version = "game-" + sha256(b"".join(program.values())).hexdigest()[:16]
    (target / version).mkdir()
    for name, content in program.items():
        (target / version / name).write_bytes(content)
    html = re.sub(r'((?:src|href)=")([\w.-]+\.(?:js|css))"', rf'\1{version}/\2"', html)
    html = html.replace("<head>", '<head>\n  <link rel="icon" href="data:,">')
    (target / "index.html").write_text(html, encoding="utf-8")
    (target / ".nojekyll").write_text("", encoding="utf-8")
    total = sum(p.stat().st_size for p in target.rglob("*") if p.is_file())
    if total > MAX_SITE:
        raise ValueError("GitHub Pages site exceeds 1 GB")
    print(f"{version}: {len(manifest)} assets, {total} bytes")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", type=Path)
    parser.add_argument("--movies", action="store_true")
    args = parser.parse_args()
    build(args.target, args.movies)


if __name__ == "__main__":
    main()
