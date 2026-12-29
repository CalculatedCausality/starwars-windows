"""After native/build.sh: nice -n 10 python3 -IB modding/tools/check_editor_play.py"""
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_population import EXE, benchmark_env, sha256, snapshot
from level_names import BATTLE_VARIANTS, EXTRACTED_CAMPAIGN

BUILT = Path('modding/built')
DISC = Path('modding/extracted')
EDITED = Path('modding/edited')


def checksum(data):
    # native/editor/storage.h: edCheck, including the empty Base mission.
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return f'{value:08x}'


def make_copy(root, edition, name, art):
    base = edition == 'Base'
    folder = root / EDITED / edition.lower() / name
    folder.mkdir(parents=True)
    source = DISC if base or name in EXTRACTED_CAMPAIGN else BUILT
    level = bytearray((root / source / f'{name}.LVL').read_bytes())
    mission = b'' if base else (root / BUILT / f'{art}.MIS').read_bytes()
    if not base:
        (folder / f'{name}.MIS').write_bytes(mission)
    before, script = checksum(level), checksum(mission)
    # Level.cameraAt is the player's start. Distinguish the two FEDSHIP copies.
    x, y, z = struct.unpack_from('<3h', level, 0x2c)
    x += 1 if base else 2
    struct.pack_into('<h', level, 0x2c, x)
    (folder / f'{name}.LVL').write_bytes(level)
    receipt = (f'{edition} {name}\nSource {before} {script}\n'
               f'Edited {checksum(level)} {script}\n')
    (folder / 'source.txt').write_bytes(receipt.encode('ascii'))
    return f'{x} {y} {z}'


def run(root, edition, name, route, reject=None):
    args = [str((root / EXE).resolve()), name]
    if edition == 'Base':
        args.append('--original')
    args.extend(['--play-edited', '--route', f'native/routes/{route}.txt', '--route-frame', '1'])
    proc = subprocess.run(args, cwd=root, env=benchmark_env(), timeout=60,
                          capture_output=True, text=True, errors='replace')
    log = proc.stdout + proc.stderr
    if (root / 'PhantomMenaceNative').exists():
        raise RuntimeError(f'{name}: ordinary save directory created')
    if reject:
        if not proc.returncode or 'Playing edited ' in log or 'Start ' in log:
            raise RuntimeError(f'{name}: expected refusal for {reject}, exit {proc.returncode}')
        print(f'Refused {reject}')
    elif proc.returncode or f'Playing edited {edition} {name}' not in log.splitlines():
        raise RuntimeError(f'{edition} {name}: edited launch failed, exit {proc.returncode}')
    return log


def check(root):
    snapshot(root)
    # Keep both GARDEN textures available so choosing the wrong one is observable.
    for directory, files in (
        (DISC, 'FEDSHIP.LVL FEDSHIP.VRJ FEDSHIP.VRM BIGCITY.LVL BIGCITY.VRJ BIGCITY.VRM GARDEN.VRJ GARDEN.VRM'),
        (BUILT, 'FEDSHIP.LVL FEDSHIP.MIS BIGCITY.MIS BATTLE1024.LVL BATTLE2048.LVL BATTLE.MIS '
                'GARDEN.LVL GARDEN.MIS GARDEN.VRM'),
        (Path('native/routes'), 'FEDSHIP.txt BIGCITY.txt BATTLE.txt GARDEN.txt'),
    ):
        (root / directory).mkdir(parents=True, exist_ok=True)
        for file in files.split():
            shutil.copyfile(directory / file, root / directory / file)

    sources = {p: sha256(p) for d in (DISC, BUILT, Path('disc')) for p in (root / d).iterdir()}
    for edition, name in (('Base', 'FEDSHIP'), ('Expanded', 'FEDSHIP'), ('Expanded', 'BIGCITY'),
                          ('Expanded', 'BATTLE1024'), ('Expanded', 'BATTLE2048'), ('Expanded', 'GARDEN')):
        art = 'BATTLE' if name in BATTLE_VARIANTS else name
        if edition == 'Expanded' and name == 'FEDSHIP':
            run(root, edition, name, art, 'missing Expanded copy with Base present')
        start = make_copy(root, edition, name, art)
        log = run(root, edition, name, art)
        if not re.search(rf'^Start .+ at {start} angle ', log, re.M):
            raise RuntimeError(f'{edition} {name}: expected edited start {start}')
        for ext in ('VRJ', 'VRM'):
            directory = BUILT if art == 'BATTLE' or (art, ext) == ('GARDEN', 'VRM') else DISC
            expected = f'Loading {directory.as_posix()}/{art}.{ext}'
            if expected not in log.splitlines():
                raise RuntimeError(f'{name}: expected {expected}')
        if bool(re.search(r'^Mission .+: \d+ pieces,', log, re.M)) != (edition == 'Expanded'):
            raise RuntimeError(f'{edition} {name}: unexpected mission load')
        print(f'{edition} {name}: start {start}, artwork and mission OK')

    run(root, 'Expanded', 'modding/built/FEDSHIP', 'FEDSHIP', 'explicit path')
    folder = root / EDITED / 'expanded'
    (folder / 'FEDSHIP/source.txt').write_bytes(b'invalid\n')
    run(root, 'Expanded', 'FEDSHIP', 'FEDSHIP', 'invalid receipt')
    shutil.copyfile(root / BUILT / 'FEDSHIP.MIS', folder / 'BIGCITY/BIGCITY.MIS')
    run(root, 'Expanded', 'BIGCITY', 'BIGCITY', 'mismatched campaign mission')
    for path, digest in sources.items():
        if sha256(path) != digest:
            raise RuntimeError(f'Source changed: {path.relative_to(root)}')


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='editor-play-') as sandbox:
        check(Path(sandbox))
