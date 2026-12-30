"""Export the built program and its private-time game data for a static site.

The generated files are deployment artifacts, never source. The raw disc
image, saves, build tools and the original console executable are not copied.
Only EU records consumed by the engine and converted game assets are served.
"""
import argparse
import json
from pathlib import Path
import shutil
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import serve


def build(target, movies=False):
    target.mkdir(parents=True, exist_ok=True)
    server = serve.open_server(0)
    server.server_close()
    files = dict(server.files)
    if not movies:
        files = {k: v for k, v in files.items()
                 if not any(part in ("modding/movies",) for part in v.parts)}
    manifest = json.loads(server.manifest)
    if not movies:
        manifest = {name: value for name, value in manifest.items()
                    if not name.startswith("modding/movies/")}
    # Bytes only: no source checkout or writable game installation is exposed.
    known = {"/" + value[0] for value in manifest.values()}
    copied = 0
    for url, path in sorted(files.items()):
        if not path or (url.startswith("/data/") and url not in known):
            continue
        name = "index.html" if url == "/" else url.lstrip("/")
        destination = target / name
        destination.parent.mkdir(parents=True, exist_ok=True)
        size = path.stat().st_size
        with path.open("rb") as src, destination.open("wb") as dst:
            shutil.copyfileobj(src, dst, 1024 * 1024)
        if size != destination.stat().st_size or path.stat().st_size != size:
            raise ValueError(f"{path.name} changed during export")
        copied += 1
    (target / "assets").write_text(json.dumps(manifest), encoding="utf-8")
    (target / ".nojekyll").write_text("", encoding="utf-8")
    print(f"{copied} files, {sum(size for _, size in manifest.values())} asset bytes, {len(manifest)} assets")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", type=Path)
    parser.add_argument("--movies", action="store_true")
    args = parser.parse_args()
    target = args.target.resolve()
    if target == serve.ROOT or serve.ROOT in target.parents:
        parser.error("Choose a staging folder outside the repository.")
    build(target, args.movies)


if __name__ == "__main__":
    main()
