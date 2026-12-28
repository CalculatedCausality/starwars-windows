"""Check Geonosis model selection without renaming a player's files.

Run from the project root with the native executable and pack built.
"""
import os
from pathlib import Path
from shutil import copyfile
import subprocess
from tempfile import TemporaryDirectory

from level import Level
from scripts import Level as Decoded


def run(exe, *args, expected=0):
    env = os.environ.copy()
    env.pop('TPM_ROUTE_SAFE', None)
    result = subprocess.run([str(exe), *args], env=env, timeout=90, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    print(*args, 'exit', result.returncode, flush=True)
    if result.returncode != expected or 'Mechanics test:' in result.stdout:
        raise RuntimeError(result.stdout[-2000:])
    return result.stdout


def model_check(folder):
    # The executable resolves assets two directories above its own folder.
    # Only the test's private LVL is altered; no audio image is required.
    pack = Path('modding/built')
    for source in (Path('native/build/level.exe'), Path('disc/SLES_020.34'),
                   *(Path('modding/extracted') / name for name in ('FRONT.VRM', 'TPAGE1.BTP', 'ETITLE.VRM')),
                   *(pack / f'GEONOSIS.{ext}' for ext in ('LVL', 'MIS', 'VRJ', 'VRM')),
                   *(pack / f'{name}.unit' for name in ('rifleman', 'gunner', 'leader', 'atat', 'atst'))):
        dest = folder / source
        dest.parent.mkdir(parents=True, exist_ok=True)
        copyfile(source, dest)

    exe = folder / 'native/build/level.exe'
    path = folder / pack / 'GEONOSIS.LVL'
    raw = path.read_bytes()
    level, decoded = Level(raw), Decoded(raw)

    def is_heavy(a):
        steps, labels = decoded.steps(a['script'])
        return labels and steps[labels[0]][3] == 'b2'

    heavy = [a for a in level.actors if is_heavy(a)]
    assert len(heavy) == 4 and all(a['health'] == 56 and not a['flags'] & 1 for a in heavy)
    assert 'Missing unit models' in run(exe, 'GEONOSIS', '--capture', expected=1)
    # A script present in the table but unused by any spawn needs no model.
    for a in heavy:
        level.set_script(a['id'], level.actors[7]['script'])
    path.write_bytes(level.g)
    for name in ('GEONOSIS', 'modding/built/GEONOSIS'):
        log = run(exe, name, '--capture')
        assert 'AT-ST:' in log and 'B2 super battle droid:' not in log
    path.write_bytes(raw)
    copyfile(pack / 'assault.unit', folder / pack / 'assault.unit')
    assert 'B2 super battle droid:' in run(exe, 'GEONOSIS', '--capture')


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='geo-check-') as root:
        model_check(Path(root))
