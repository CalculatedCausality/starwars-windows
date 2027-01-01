"""Launch the private level on loopback without changing the exported game."""
import json
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
import serve


def preview(pages, tmp):
    files = serve.program()
    main = files['/main.js'].read_text()
    start = 'launch(["--title","--original"])'
    if main.count(start) != 1:
        raise ValueError('Check the browser startup call')
    files['/main.js'] = tmp / 'main.js'
    files['/main.js'].write_text(main.replace(start, 'launch(["RIVERBANK"])'))
    assets, = pages.glob('game-*/assets')
    manifest = json.loads(assets.read_bytes())
    for name, path in [('refs/world.tpr', serve.BUILD / 'river3.tpr'),
                       ('modding/built/RIVERBANK.MIS', serve.ROOT / 'modding/built/RIVERBANK.MIS')]:
        url = 'data/' + path.name
        files['/' + url] = path
        manifest[name] = [url, path.stat().st_size]
    for parts, *_ in manifest.values():
        if isinstance(parts, list):
            for part in parts:
                if not re.fullmatch(r'\.\./data/[0-9a-f]{64}\.dat', part):
                    raise ValueError(part)
                files[part[2:]] = pages / part[3:]
    server = serve.ThreadingHTTPServer(('127.0.0.1', 8248), serve.Game)
    server.hosts = {'127.0.0.1:8248'}
    server.manifest = json.dumps(manifest).encode()
    server.files = files
    return server


if __name__ == '__main__':
    with TemporaryDirectory() as tmp, preview(Path(sys.argv[1]).resolve(), Path(tmp)) as http:
        print('Across the river: http://127.0.0.1:8248/   Ctrl+C to close.', flush=True)
        try:
            http.serve_forever()
        except KeyboardInterrupt:
            pass
