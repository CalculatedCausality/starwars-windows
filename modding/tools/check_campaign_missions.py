"""Check the campaign detours and astromech from fresh starts in a private pack."""
import os
from pathlib import Path
import re
from shutil import copyfile
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_pack as b


def verify(name, log):
    assert 'Mechanics test:' not in log and 'back to the checkpoint' not in log
    assert f'Mission {name}:' in log
    routes = re.findall(r'Route (\d+) tick \d+ at (-?\d+) (-?\d+) (-?\d+) heading -?\d+ hp (\d+)', log)
    assert [int(row[0]) for row in routes] == list(range(1, 13 if name == 'SWAMP' else 14))
    assert routes[0][-1] == '100'
    _, x, y, z, hp = map(int, routes[-1])
    assert hp > 0
    if name == 'FEDSHIP':
        assert (x+1500)**2 + (y-8870)**2 <= 100**2 and z == -22016
        before, fight = log.split('Route 6 tick ')
        combat, locker = fight.split('Route 8 tick ')
        for guard in (161, 162):
            assert re.search(fr'Actor {guard} .* health [1-9]', combat)
        assert 'Actor 163 ' not in before + combat
        assert 'Actor 163 -3464 9336 -22016' in locker
        assert int(routes[8][-1]) < int(routes[10][-1]) == 100
    elif name == 'SWAMP':
        assert all(row[-1] == '100' for row in routes)
        assert int(routes[1][3]) < int(routes[2][3]) == -25696
        before, landing = log.split('Route 6 tick ')
        assert re.search(r'Trace \d+ 131\d\d -15\d{3} -25696 ', before)
        assert 'Actor 259 ' not in before and 'ammo 1 0 0 0 0 0 ' in before
        assert 'Actor 259 13152 -14512 -25696 ' in landing
        assert 'ammo 1 0 0 0 0 4 ' in landing.split('Route 12 tick ')[1]
        assert (x-11776)**2 + (y+16128)**2 <= 70**2 and z == -25856
    else:
        assert name == 'GARDEN'
        assert (x+7424)**2 + (y+9856)**2 <= 90**2 and z == -24576
        before, crossing = log.split('Route 9 tick ')
        bridge, cache = crossing.split('Route 10 tick ')
        assert re.search(r'Trace \d+ -9\d{3} -\d+ -24448 ', bridge)
        for item in (228, 229):
            assert f'Actor {item} ' not in before + bridge
            assert f'Actor {item} ' in cache
        assert 'ammo 1 0 0 0 ' in before
        assert 'ammo 1 0 0 5 ' in cache.split('Route 13 tick ')[1]
    print(name, 'returned at', x, y, z, 'health', hp)


def verify_relay(log):
    assert 'Mission FEDSHIP:' in log and 'back to the checkpoint' not in log
    assert not re.search(r'Actor 16[123] ', log)  # Security lockers stayed closed.
    assert re.search(r'Route 1 tick 0 at -1460 6272 -22016 heading \d+ hp 100 ', log)
    approach, lift = log.split('Route 5 tick ')
    raised, breaker = lift.split('Route 6 tick ')
    first, relay = breaker.split('Route 9 tick ')
    exposed, collected = relay.split('Route 13 tick ')
    assert re.search(r'Trace \d+ -37\d\d 88\d\d -22016 ', approach)
    assert re.search(r'Trace \d+ -37\d\d 85\d\d -21892 ', raised)
    assert 'button 62 ' in first and 'button 63 ' in exposed
    assert 'Actor 164 ' not in approach + raised + first
    assert 'Actor 164 -3760 8272 -21892' in exposed and 'ammo 1 0 0 0 ' in exposed
    assert 'ammo 1 0 0 5 ' in collected.split('Route 16 tick ')[1]
    x, y, z, hp = map(int, re.search(
        r'Route 16 tick \d+ at (-?\d+) (-?\d+) (-?\d+) heading \d+ hp (\d+)', collected).groups())
    assert (x+1500)**2 + (y-8870)**2 <= 100**2 and z == -22016 and hp > 0
    print('FEDSHIP relay returned with five rockets at', x, y, z, 'health', hp)


def verify_sluice(log):
    assert 'Mission GARDEN:' in log and 'back to the checkpoint' not in log
    assert 'Route 1 tick 0 at -7424 -15181 -25856 heading 3868 hp 100 ' in log
    approach, retreat = log.split('Route 11 tick ')
    ambush, combat = retreat.split('Route 12 tick ')
    fight, reward = combat.split('Route 14 tick ')
    assert not re.search(r'Actor 23[012] ', approach)
    assert 'Actor 232 ' not in ambush + fight
    # Backpedalling into the raised grille stops short of the parapet.
    assert re.search(r'^\d+ at -\d+ -76\d\d -24352 ', combat)
    for guard in (230, 231):
        assert re.search(fr'Actor {guard} .* health [1-9]', ambush)
        assert re.search(fr'Actor {guard} .* health (?:0|-\d+) ', fight + reward)
    assert 'Actor 232 -8672 -8624 -24352 ' in reward
    assert 'ammo 1 0 0 0 0 ' in fight
    returned = reward.split('Route 18 tick ')[1]
    assert 'ammo 1 0 0 0 1 ' in returned
    assert re.search(r'Trace \d+ -87\d\d -66\d\d -24576 ', returned)
    assert re.search(r'^\d+ at .* hp [1-9]\d* ', returned)
    print('GARDEN sluice cleared, thermal detonator collected, back in the courtyard')


def play(folder, name, route, stop):
    copyfile(route, folder / 'route.txt')
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith('TPM_')}
    # Some scenarios open the application data directory. Keep it private too.
    env.update(LOCALAPPDATA='.', WSLENV='LOCALAPPDATA/w')
    result = subprocess.run([str((folder / 'native/build/level.exe').resolve()), name,
                             '--route', 'route.txt', '--route-frame', str(stop)],
                            cwd=folder, env=env, timeout=90, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT)
    print(route.name, 'exit', result.returncode, flush=True)
    if result.returncode:
        print(result.stdout[-2000:])
        result.check_returncode()
    assert 'Mechanics test:' not in result.stdout and f'Frame {stop} ' in result.stdout
    return result.stdout


def check(folder):
    exe = Path('native/build/level.exe')
    extracted = Path('modding/extracted')
    out = folder / 'modding/built'
    out.mkdir(parents=True)
    for src in (exe, Path('disc/SLES_020.34'), extracted / 'FRONT.VRM',
                extracted / 'TPAGE1.BTP', extracted / 'ETITLE.VRM'):
        (folder / src).parent.mkdir(parents=True, exist_ok=True)
        copyfile(src, folder / src)
    for name, room, stop in [('FEDSHIP', 'security', 1300), ('SWAMP', 'shoal', 1030), ('GARDEN', 'pier', 1300)]:
        original = (b.ext / f'{name}.LVL').read_bytes()
        b.campaign_level(name, original, b.droids.brain_source(b.pack), out)
        lines = b.Level(original).texts()
        added = b.Level((out / f'{name}.LVL').read_bytes()).texts()
        assert added[:len(lines)] == lines
        assert all(line in b.droids.BARKS.values() for line in added[len(lines):])
        for ext in ('VRM', 'VRJ'):
            copyfile(b.ext / f'{name}.{ext}', out / f'{name}.{ext}')
        route = Path('native/routes') / f'{name}-{room}.txt'
        # Stop in the final hold: these detours return to play without a level win.
        verify(name, play(folder, name, route, stop))

    verify_relay(play(folder, 'FEDSHIP', Path('native/routes/FEDSHIP-relay.txt'), 1540))

    # Release E after the intro, approach and wait, then press it repeatedly.
    log = play(folder, 'FEDSHIP', Path('native/routes/FEDSHIP-supplies.txt'), 1040)
    before, after = log.split('Route 4 tick ')
    assert 'Actor 154 ' not in before
    assert re.search(r'Actor 155 .* label 1 ', before)
    settled = after.split('Route 5 tick ')[1]
    assert 'Actor 154 -1750 6900 -22016' in settled
    assert re.search(r'Actor 155 .* label 2 ', settled)
    assert 'talk 1' not in settled
    print('FEDSHIP astromech waited for E and called supplies without dialogue')

    # Speech timing affects the heading on the collapsing bridge jump.
    # Keep the previous routes in their original silent fixture.
    image = Path('disc/Star Wars - Episode I - The Phantom Menace (Europe).bin')
    copyfile(image, folder / image)
    verify_sluice(play(folder, 'GARDEN', Path('native/routes/GARDEN-sluice.txt'), 1480))


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='campaign-check-') as root:
        check(Path(root))
