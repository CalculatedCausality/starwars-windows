"""After rebuilding the pack and native viewer, from the project root:
nice -n 10 python3 -IB modding/tools/check_battle_orders.py
"""
from pathlib import Path
import re
from shutil import copyfile
from struct import unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from save_version import SAVE_VERSION
from check_population import EXE, MAP, benchmark_env, snapshot


DEFEATS = ((17, 5, 5), (259, 15, 3), (260, 15, 3))
ORDERS = {'north': ('northTank', 260, 36), 'south': ('southTank', 259, 36),
          'forward': ('carrier', 17, 60)}


def witnesses(*targets):
    return [arg for target in targets for arg in ('--require-defeat', *map(str, target))]


def events(log):
    return [line for line in log.splitlines() if line.startswith(('Plate ', 'Signal ', 'Salvo '))]


def replay_events(log, before=None):
    """Include the pose fingerprints, even for parts still in flight at save time."""
    rows = ('Plate ', 'Signal ', 'Salvo ', 'Break ', 'Wreck ')
    return [line for line in log.splitlines() if line.startswith(rows)
            and (before is None or int(re.search(r'\d+', line)[0]) < before)]


def wrecks(log, deaths, finish):
    # Wreck is logged only after native code has checked each transformed
    # mesh against the grass and checked that detached barrels lie flat.
    assert log.count('\nWreck ') == 3, log
    for actor in deaths:
        kind, count = ('mtt', 18) if actor == 17 else ('tank', 8)
        start = re.findall(rf'^Break (\d+) actor {actor} {kind}\.baf parts {count} '
                           r'sound \w+ pose ([0-9a-f]{8})$', log, re.M)
        assert len(start) == 1, (actor, start)
        born, pose = start[0]
        assert deaths[actor]-1 <= int(born) <= deaths[actor]+30, start
        landed = re.search(rf'^Wreck (\d+) {kind}\.baf from {born} grounded {count}/{count} '
                           r'hull 1 up (-?\d+) floor -24576$', log, re.M)
        assert landed and 4000 <= int(landed[2]) <= 4100, (actor, log)
        assert int(born)+8 < int(landed[1]) < finish, landed[0]
        moving = re.search(rf'^Break {int(born)+8} from {born} flat \d+/{count} moving 1 pose (\w+)$', log, re.M)
        final = re.search(rf'^Break {landed[1]} from {born} flat {count}/{count} moving 0 pose (\w+)$', log, re.M)
        assert moving and final and len({pose, moving[1], final[1]}) == 3, (actor, start, landed)


def victory(name, log, first='north', second='south'):
    won = re.search(rf'Route won {name} at tick (\d+) health (\d+)', log)
    assert won and int(won[2]) > 0, log
    deaths = {}
    for match in re.findall(r'Defeated actor (\d+) script (\d+) label (\d+): health (\d+) '
                            r'at tick (\d+) to (-?\d+) at tick (\d+)', log):
        actor, script, label, hp, start, left, end = map(int, match)
        assert (actor, script, label) in DEFEATS and actor not in deaths, match
        assert hp > 0 >= left and start < end <= int(won[1]), match
        deaths[actor] = end
    assert len(deaths) == log.count('Defeated actor ') == 3, log
    wrecks(log, deaths, int(won[1]))
    assert f'Mission {max(deaths.values())-1}: Both tanks and the carrier destroyed' in log, log
    assert int(won[1]) == max(deaths.values()) + 60, won[0]
    print(won[0], flush=True)

    expected = []
    marked = {}
    holds = {}
    for plate in (first, second, 'forward'):
        target, actor, duration = ORDERS[plate]
        start = int(re.search(rf'Plate {plate} started at (\d+)', log)[1])
        end = start + duration - 1
        holds[plate] = (start + end) // 2
        marked[actor] = end
        expected.extend([f'Plate {plate} started at {start} for {duration} ticks',
                         f'Plate {plate} completed at {end}',
                         f'Signal {end}: catapults targeting {target}'])
    assert [e for e in events(log) if not e.startswith('Salvo ')] == expected, log

    # A shot can miss. Each damaging impact must match that sling's latest
    # order after the three-tick release and 36 ticks of flight.
    pending = {}
    flights = {}
    for line in events(log):
        if not line.startswith('Salvo '):
            continue
        aim = re.fullmatch(r'Salvo (\d+): sling (\d+) aimed at (\d+)', line)
        if aim:
            tick, sling, actor = map(int, aim.groups())
            assert marked[actor] <= tick < deaths[actor], line
            pending[sling] = actor, tick
        else:
            hit = re.fullmatch(r'Salvo (\d+): sling (\d+) hit (\d+) health (\d+) to (-?\d+)', line)
            assert hit, line
            tick, sling, actor, hp, left = map(int, hit.groups())
            assert pending.pop(sling, None) == (actor, tick - 39), line
            assert hp > 0 and left < hp and tick < deaths[actor], line
            flights.setdefault(actor, tick - 18)
    assert flights.keys() == deaths.keys(), log
    return holds, flights, deaths


def check(root):
    snapshot(root)
    for filename in ('BATTLE.MIS', 'BATTLE512.LVL', 'BATTLE1024.LVL', 'BATTLE2048.LVL'):
        copyfile(MAP.with_name(filename), root / MAP.with_name(filename))
    route = root / 'BATTLE.txt'
    copyfile('native/routes/BATTLE.txt', route)
    exe = (root / EXE).resolve()
    save = exe.with_name('menu-test.sav')
    env = benchmark_env()
    if env['LOCALAPPDATA'] != '.' or env['WSLENV'] != 'LOCALAPPDATA/w' or 'TPM_ROUTE_SAFE' in env:
        raise RuntimeError('Expected private saves and ordinary player health')
    env['TPM_BREAK_TRACE'] = '1'
    env['WSLENV'] += ':TPM_BREAK_TRACE'

    def run(*args, expected=0):
        result = subprocess.run([str(exe), *args], cwd=root, env=env, timeout=150,
                                text=True, errors='replace', capture_output=True)
        log = result.stdout + result.stderr
        print(*args, 'exit', result.returncode, flush=True)
        assert result.returncode == expected and 'Mechanics test:' not in log, log
        assert not list(root.rglob('game.sav')), log
        return log

    base = ('BATTLE', '--route', route.name)
    for args, marker in (
            (('modding/built/BATTLE', '--route', route.name, '--route-frame', '1', '--test-route-save'), 'base==name'),
            (('battle512', '--route', route.name, '--route-frame', '1', '--test-route-save'), 'customLevelName'),
            ((*base, '--route-frame', '1x', '--test-route-save'), 'strspn'),
            ((*base, '--route-frame', '1', '--route-frame', '2', '--test-route-save'), '!routeFrame'),
            ((*base, '--battle', '--route-frame', '1', '--test-route-save'), '!name')):
        log = run(*args, expected=1)
        assert 'Failed line ' in log and marker in log and not save.exists(), log
    for targets, marker in (((DEFEATS[0], (17, 5, 4)), 'defeats[i].id!=d->id'),
                            ((*DEFEATS, (261, 15, 3)), 'defeatCount<maxDefeats')):
        log = run(*base, *witnesses(*targets), expected=1)
        assert 'Failed line ' in log and marker in log, log

    # Spread the checkpoints across deployments. Compare the actual input
    # replay with the winning run up to (but excluding) the next input tick.
    for name, deployment in (('BATTLE', 1), ('BATTLE512', 5), ('BATTLE1024', 6), ('BATTLE2048', 7)):
        # The extra ranks block a straight run to the forward plate.
        # Jump from the front line on Maximum; keep the same hold and targets.
        path = route
        if name == 'BATTLE2048':
            path = root / 'BATTLE2048.txt'
            copyfile('native/routes/BATTLE2048.txt', path)
        cmd = (name, '--route', path.name)
        log = run(*cmd, *witnesses(*DEFEATS), '--test-transition')
        assert 'Custom level complete' in log and 'Custom offer:' not in log, log
        holds, flights, deaths = victory(name, log)
        if deployment == 1:
            # Use a real kill with the wrong death label, stopping immediately
            # after its script ran instead of repeating the whole battle.
            stop = deaths[260] + 1
            bad = run(*cmd, '--route-frame', str(stop), *witnesses((260, 15, 4)), expected=1)
            assert f'No confirmed defeat for actor 260 script 15 label 4 by tick {stop}' in bad, bad
            assert 'Defeated actor ' not in bad, bad
            frames = [holds['north']]
        elif deployment == 5:
            frames = [holds['forward'], deaths[17]+10, deaths[17]+55]
        else:
            frames = [flights[17]]
        for frame in frames:
            prefix = replay_events(log, frame)
            save.unlink(missing_ok=True)
            partial = run(*cmd, '--route-frame', str(frame), '--test-route-save')
            assert f'Saved route at tick {frame}' in partial and replay_events(partial) == prefix, partial
            data = save.read_bytes()
            assert unpack_from('<5I', data) == (SAVE_VERSION, 3, 0, deployment, frame), name
            replay, restored, child = run('--test-load').partition(f'Restored {frame} ticks:')
            assert restored and replay_events(replay) == prefix, replay
            assert f'Campaign child passed: {name} --capture' in child, child
            assert save.read_bytes() == data, name

    lines = route.read_text(encoding='ascii').splitlines()
    north, south, approach = lines[:2], lines[2:4], lines[4:7]

    def trial(inputs, win=False):
        (root / 'trial.txt').write_text('\n'.join(inputs) + '\n', encoding='ascii')
        cmd = ('BATTLE', '--route', 'trial.txt')
        if win:
            return run(*cmd, *witnesses(*DEFEATS))
        log = run(*cmd, expected=1)
        assert f'Route exhausted after waypoint {len(inputs)} at tick ' in log, log
        assert 'without a win' in log and 'Route won ' not in log, log
        return log

    assert not events(trial(['0 0 0 1200 -']))
    # With only the south tank marked, reach the forward pad and stay on
    # its raised surface for longer than the normal carrier hold.
    early = trial(south + approach)
    assert 'Plate south completed' in early and 'Plate forward' not in early, early
    assert re.findall(r'catapults targeting (\w+)', early) == ['southTank'], early
    position = re.search(r'position (-?\d+) (-?\d+) -24560 without a win', early)
    assert position and -3376 <= int(position[1]) <= -2928 and -10464 <= int(position[2]) <= -10016, early
    # Continue straight across the pad to avoid spending the hold turning.
    for movement in ('0 0 0 24 RW', '0 0 0 18 J'):
        log = trial([north[0], '0 0 0 8 -', movement])
        assert re.search(r'Plate north started at \d+ for 36 ticks', log), log
        assert 'Plate north released at ' in log and 'completed at ' not in log, log
        assert 'Signal ' not in log, log
    victory('BATTLE', trial(south + north + lines[4:], win=True), 'south', 'north')
    print('Battle orders, defeats, grounded wrecks, interruptions and deployment replays passed')


if __name__ == '__main__':
    with TemporaryDirectory(dir=EXE.parent, prefix='orders-') as folder:
        check(Path(folder))
