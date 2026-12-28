"""Check Geonosis model selection without renaming a player's files.

Run from the project root with the native executable and pack built.
"""
import os
from pathlib import Path
import re
from shutil import copyfile
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from creatures import COMBAT
from level import Level
from scripts import Level as Decoded


def run(exe, *args, expected=0):
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith('TPM_')}
    env.update(LOCALAPPDATA='.', WSLENV='LOCALAPPDATA/w')
    result = subprocess.run([str(exe), *args], env=env, timeout=90, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    print(*args, 'exit', result.returncode, flush=True)
    if result.returncode != expected or 'Mechanics test:' in result.stdout:
        raise RuntimeError(result.stdout[-2000:])
    return result.stdout


def snapshot(folder):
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

    return folder / 'native/build/level.exe', folder / pack / 'GEONOSIS.LVL'


def model_check(folder):
    exe, path = snapshot(folder)
    pack = Path('modding/built')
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


def encounter_check(folder):
    exe, path = snapshot(folder)
    copyfile('modding/built/assault.unit', path.parent / 'assault.unit')
    level = Level(path.read_bytes())
    lines = Path('native/routes/GEONOSIS.txt').read_text().splitlines()
    trial = folder / 'route.txt'
    # Trace both fights at the regular 30-tick interval. Preserve all inputs.
    start = next(i for i, row in enumerate(lines) if row.startswith('45 ')) - 1
    end = next(i for i, row in enumerate(lines) if row.startswith('46 ')) + 2
    trial.write_text('\n'.join(row + ('TG' if start <= i <= end else '')
                               for i, row in enumerate(lines)) + '\n')
    log = run(exe, 'modding/built/GEONOSIS', '--route', 'route.txt')
    assert 'back to the checkpoint' not in log and 'Route won GEONOSIS' in log
    events = ['floor is giving way', 'north pen', 'south pen', 'marked lift',
              'Ride up', 'Destroy the AT-AT', 'transport is down', 'Route won']
    offsets = [log.index(event) for event in events]
    assert offsets == sorted(offsets)
    for index, name in ((45, 'tatcrit'), (46, 'bigguy')):
        stats = COMBAT[name]
        actor = level.actors[index]
        assert actor['name'] == name and not actor['flags'] & 1
        samples = [(int(hp), int(clip)) for hp, clip in re.findall(
            fr'^Actor {index} .*? health (-?\d+) .*? anim (\d+)', log, re.M)]
        assert samples[0][0] == stats['hp'] and samples[-1][0] <= 0
        assert {stats['swipe'], stats['backhand']} <= {clip for hp, clip in samples if hp > 0}
        assert samples[-1][1] == stats['death']
        print(name, 'health', samples[0][0], 'to', samples[-1][0], 'both attacks and death seen')
    print(next(line for line in log.splitlines() if line.startswith('Route won')))

    # Stop on the first planks instead of running all the way across.
    crossing = next(i for i, row in enumerate(lines) if row.startswith('2048 0 '))
    trial.write_text('\n'.join(lines[:crossing] + ['620 0 65 200 R', '0 0 0 190 T']) + '\n')
    log = run(exe, 'GEONOSIS', '--route', 'route.txt', '--route-frame', '1370')
    assert log.count('back to the checkpoint') == 1 and 'PLAYER_ACT arrived -1024,0,-24576' in log
    assert 'ground 0' in log
    print('Bridge fall returned the player to the gorge checkpoint')


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='geo-check-') as root:
        if sys.argv[1:] == ['--encounters']:
            encounter_check(Path(root))
        elif not sys.argv[1:]:
            model_check(Path(root))
        else:
            raise SystemExit('usage: check_geonosis.py [--encounters]')
