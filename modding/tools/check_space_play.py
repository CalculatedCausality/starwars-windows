"""Exercise both Windows flight modes and the loopback lobby in a private copy.

Run from the repository root with the EU disc image, after native/build.sh.
Pass --pictures DIR to keep the actual 720p game frames.
"""
import argparse
from pathlib import Path
import re
from shutil import copyfile
import sys
from tempfile import TemporaryDirectory

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_cinema import DISC, run
from check_population import EXE, sha256, snapshot


def check(root, pictures):
    snapshot(root)
    print('Native build:', sha256(root / EXE), flush=True)
    files = 'QUEEN.LVL QUEEN.VRM FEDSHIP.LVL FEDSHIP.VRM FEDSHIP.VRJ FRONT.VRM'.split()
    for name in files:
        src = Path('modding/extracted', name)
        copyfile(src, root / src)
    for name in files:
        path = root / 'modding/extracted' / name
        held = path.rename(path.with_suffix('.missing'))
        try:
            log = run(root, '--test-space', expected=1)
            assert 'Missing original space battle files' in log and 'Space battle:' not in log
        finally:
            held.rename(path)
    copyfile(DISC, root / DISC)
    log = run(root, '--test-space')
    for marker in ('Space battle: 24 fighters, 8 pilots, 60 reinforcements per side',
                   'Space LAN lobby, guest controls, rematch, disconnect and late join passed',
                   'Space controls, both teams, respawns, scores and exit passed',
                   'Fresh FEDSHIP title and first tick passed',
                   'Campaign child passed:  --title --test-cinema'):
        assert log.count(marker) == 1, log[-2200:]
    assert 'EU disc image unavailable' not in log and 'Failed line ' not in log
    assert not list(root.rglob('*.sav*'))
    for team in (0, 1):
        result = re.search(rf'^Space solo {team}: tick (\d+), deaths (\d+), respawns (\d+), '
                           r'lasers (\d+), missiles (\d+), tickets (\d+):(\d+)$', log, re.M)
        assert result and min(map(int, result.groups()[:5])) > 0 and '0' in result.groups()[5:]
        print(result[0])
        raid = re.search(rf'^Assault {team}: landed (\d+), fired (\d+), armed (\d+), '
                         r'destroyed (\d+), evacuated (\d+), result [012] at (\d+)$', log, re.M)
        assert raid, log[-1800:]
        phases = list(map(int, raid.groups()))
        assert 0 < phases[0] and all(a < b for a, b in zip(phases, phases[1:])), phases
        print(raid[0])
    lan = re.search(r'^Space LAN host and guest agreed at tick ([1-9]\d*), tickets (\d+):(\d+)$', log, re.M)
    assert lan and '0' in lan.groups()[1:]
    print(lan[0])
    if pictures:
        pictures.mkdir(parents=True, exist_ok=True)
    frames = set()
    stills = ('hangar droid battle field host join launch loss pause result scores captured control '
              'breaking blast fragments wreckage raid-score pad-help pad-launch line-up release').split()
    stills.extend(f'{stage}-{side}' for stage in ('dock', 'approach', 'landing', 'gunner', 'charge', 'escape')
                  for side in ('nab', 'fed'))
    for name in stills:
        path = (root / EXE).with_name('space-' + name + '.bmp')
        with Image.open(path) as im:
            assert im.size == (1280, 720) and im.mode == 'RGB'
            assert all(hi - lo > 80 for lo, hi in im.getextrema()), name
            if pictures:
                im.save(pictures / (path.stem + '.png'))
        digest = sha256(path)
        assert digest not in frames, name
        frames.add(digest)
    print('Space battle, lobby, title return, original audio and distinct frames passed')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pictures', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory(dir=EXE.parent, prefix='space-') as tmp:
        check(Path(tmp).resolve(), args.pictures)
