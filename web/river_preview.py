"""Launch the private level on loopback without changing the exported game."""
import json
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
import serve


def preview(pages, tmp, swamp=False):
    port, level, archive = (8251,'CHANNEL','swamp.tpr') if swamp else (8250,'RIVERBANK','river3.tpr')
    files = serve.program()
    main = files['/main.js'].read_text()
    start = 'launch(["--title","--original"])'
    if main.count(start) != 1:
        raise ValueError('Check the browser startup call')
    files['/main.js'] = tmp / 'main.js'
    files['/main.js'].write_text(main.replace(start, f'launch(["{level}"])'))
    assets, = pages.glob('game-*/assets')
    manifest = json.loads(assets.read_bytes())
    mission = f'modding/built/{level}.MIS'
    for name, path in [('refs/world.tpr', serve.BUILD / archive),
                       (mission, serve.ROOT / mission)]:
        url = 'data/' + path.name
        files['/' + url] = path
        manifest[name] = [url, path.stat().st_size]
    for parts, *_ in manifest.values():
        if isinstance(parts, list):
            for part in parts:
                if not re.fullmatch(r'\.\./data/[0-9a-f]{64}\.dat', part):
                    raise ValueError(part)
                files[part[2:]] = pages / part[3:]
    server = serve.ThreadingHTTPServer(('127.0.0.1', port), serve.Game)
    server.hosts = {f'127.0.0.1:{port}'}
    server.manifest = json.dumps(manifest).encode()
    server.files = files
    return server


if __name__ == '__main__':
    with TemporaryDirectory() as tmp, preview(Path(sys.argv[1]).resolve(), Path(tmp), '--swamp' in sys.argv[2:]) as http:
        print(f'Open http://127.0.0.1:{http.server_port}/   Ctrl+C to close.', flush=True)
        try:
            http.serve_forever()
        except KeyboardInterrupt:
            pass
