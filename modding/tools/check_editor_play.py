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
from level_names import BATTLE_VARIANTS, CUSTOM
from native_fixture import ASSETS, installed_level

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
    receipt_label = 'Base' if base else 'Expanded'
    folder = root / EDITED / receipt_label.lower() / name
    folder.mkdir(parents=True)
    level = bytearray(installed_level(root / ASSETS / 'world.tpr', name, bonus=not base))
    mission = b'' if base else (root / BUILT / f'{art}.MIS').read_bytes()
    if not base:
        (folder / f'{name}.MIS').write_bytes(mission)
    before, script = checksum(level), checksum(mission)
    # Move the player's start so loading an unedited source is observable.
    x, y, z = struct.unpack_from('<3h', level, 0x2c)
    x += 1 if base else 2
    struct.pack_into('<h', level, 0x2c, x)
    (folder / f'{name}.LVL').write_bytes(level)
    receipt = (f'{receipt_label} {name}\nSource {before} {script}\n'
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
    for directory, files in (
        (DISC, 'FEDSHIP.LVL FEDSHIP.VRJ FEDSHIP.VRM BIGCITY.LVL BIGCITY.VRJ BIGCITY.VRM'),
        (BUILT, 'BATTLE512.LVL BATTLE1024.LVL BATTLE2048.LVL BATTLE.MIS '
                'CANYON.LVL CANYON.MIS CANYON.VRJ CANYON.VRM RELAY.LVL RELAY.MIS RELAY.VRJ RELAY.VRM'),
        (Path('native/routes'), 'FEDSHIP.txt BIGCITY.txt BATTLE.txt CANYON.txt RELAY.txt'),
    ):
        (root / directory).mkdir(parents=True, exist_ok=True)
        for file in files.split():
            shutil.copyfile(directory / file, root / directory / file)

    # A stale campaign publication and its recovery marker must never affect Base.
    folder = root / EDITED / 'expanded'
    (folder / 'FEDSHIP.pending').mkdir(parents=True)
    (folder / 'FEDSHIP').mkdir()
    stale = folder / 'FEDSHIP/source.txt'
    stale.write_bytes(b'Expanded FEDSHIP\n')
    sources = {p: sha256(p) for d in (DISC, BUILT, ASSETS) for p in (root / d).iterdir()}
    sources[stale] = sha256(stale)
    run(root, 'Base', 'FEDSHIP', 'FEDSHIP', 'missing Base copy with a legacy copy present')
    run(root, 'Bonus', 'CANYON', 'CANYON', 'missing Bonus copy')
    for name in ['FEDSHIP', 'BIGCITY', *CUSTOM, *BATTLE_VARIANTS]:
        edition = 'Bonus' if name in CUSTOM + BATTLE_VARIANTS else 'Base'
        art = 'BATTLE' if name in BATTLE_VARIANTS else name
        start = make_copy(root, edition, name, art)
        log = run(root, edition, name, art)
        if not re.search(rf'^Start .+ at {start} angle ', log, re.M):
            raise RuntimeError(f'{edition} {name}: expected edited start {start}')
        for ext in ('VRJ', 'VRM'):
            directory = BUILT if edition == 'Bonus' else DISC
            expected = f'Loading {directory.as_posix()}/{art}.{ext}'
            if expected not in log.splitlines():
                raise RuntimeError(f'{name}: expected {expected}')
        if bool(re.search(r'^Mission .+: \d+ pieces,', log, re.M)) != (edition == 'Bonus'):
            raise RuntimeError(f'{edition} {name}: unexpected mission load')
        print(f'{edition} {name}: start {start}, artwork and mission OK')

    run(root, 'Bonus', 'modding/built/CANYON', 'CANYON', 'explicit path')
    run(root, 'Base', 'CANYON', 'CANYON', 'Bonus map with --original')
    (folder / 'CANYON/source.txt').write_bytes(b'invalid\n')
    run(root, 'Bonus', 'CANYON', 'CANYON', 'invalid receipt')
    shutil.copyfile(root / BUILT / 'CANYON.MIS', folder / 'RELAY/RELAY.MIS')
    run(root, 'Bonus', 'RELAY', 'RELAY', 'mismatched Bonus mission')
    for path, digest in sources.items():
        if sha256(path) != digest:
            raise RuntimeError(f'Source changed: {path.relative_to(root)}')


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='editor-play-') as sandbox:
        check(Path(sandbox))
