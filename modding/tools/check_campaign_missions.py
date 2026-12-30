"""Check the campaign detours and astromech from fresh starts in a private pack.

Pass RACE, MAUL, BIGCITY or FINAL to exercise just those encounters and saves.
"""
import argparse
import os
from pathlib import Path
import re
from shutil import copyfile
from struct import unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_pack as b
from check_native_run import run
from check_menu_load import fingerprint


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


def verify_astromech(log):
    before, after = log.split('Route 4 tick ')
    assert 'Actor 154 ' not in before
    assert re.search(r'Actor 155 .* label 1 ', before)
    settled = after.split('Route 5 tick ')[1]
    assert 'Actor 154 -1750 6900 -22016' in settled
    assert re.search(r'Actor 155 .* label 2 ', settled)
    assert 'talk 1' not in settled
    print('FEDSHIP astromech waited for E and called supplies without dialogue')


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


def verify_guards(log):
    # The two guards wait at waypoint 1 during the detour. Once the player
    # turns east, both must cross the former lift site and round the corner.
    for guard in (41, 45):
        tracks = [tuple(map(int, m)) for m in re.findall(
            rf'^Actor {guard} (-?\d+) (-?\d+) (-?\d+) health [1-9]\d* .* place (\d+) ', log, re.M)]
        assert any(x < -17216 and y < -17664 and place == 1 for x, y, z, place in tracks)
        assert any(x > -16864 and y > -16000 and z == -22272 and place == 3
                   for x, y, z, place in tracks), (guard, tracks[-5:])


def verify_hoist(log):
    assert 'Mission ASSAULT: 8 pieces, 1 switches, 4 rules' in log
    assert 'Mechanics test:' not in log and 'back to the checkpoint' not in log
    rows = re.findall(r'Route (\d+) tick \d+ at (-?\d+) (-?\d+) (-?\d+) heading -?\d+ hp (\d+)', log)
    assert [int(row[0]) for row in rows] == list(range(1, 14))
    assert all(row[-1] == '100' for row in rows)
    assert rows[0][1:4] == ('-16640', '-18432', '-22272')
    assert rows[3][3] == '-22240' and all(row[3] == '-22112' for row in rows[4:10])
    before, landing = log.split('Route 6 tick ')
    reveal, pickup = landing.split('Route 7 tick ')
    assert 'button 62 ' in before and 'Actor 271 ' not in before
    assert 'Actor 271 -17856 -17848 -22112 health 99 ' in reveal
    assert 'ammo 1 0 0 0 ' in reveal and 'ammo 1 0 0 5 ' not in before + reveal
    assert 'Actor 45 -18071 -17862 -22272 health 10 state 1 label 2 place 1' in pickup
    assert 'Actor 271 ' not in pickup.split('Route 8 tick ')[1]
    assert 'ammo 1 0 0 5 ' in pickup.split('Route 12 tick ')[1]
    for row, target in zip(rows[10:12], (-18432, -15750)):
        x, y, z = map(int, row[1:4])
        assert (x+16640)**2 + (y-target)**2 <= 115**2 and z == -22272
    verify_guards(log)
    print('ASSAULT: five rockets, both guards through, returned to the escort at full health')


def check_before_overlay(folder, name, level, script):
    """Load an LVL-only save after installing a new mission on the same LVL."""
    exe = (folder / 'native/build/level.exe').resolve()
    save = exe.with_name('menu-test.sav')
    original = script.read_bytes()
    script.unlink()
    assert f'Mission {name}:' not in run(exe, name, '--test-menu')
    plain = save.read_bytes()
    assert unpack_from('<I', plain, 20)[0] == fingerprint(level)
    script.write_bytes(original)
    old = run(exe, '--test-load')
    assert 'Restored 100 ticks' in old and f'Mission {name}:' not in old and save.read_bytes() == plain


def check_hoist(folder):
    exe = (folder / 'native/build/level.exe').resolve()
    save = exe.with_name('menu-test.sav')
    script = folder / 'modding/built/ASSAULT.MIS'
    original = script.read_bytes()
    level = script.with_suffix('.LVL').read_bytes()
    assert len(b.Level(level).table) == 271
    assert original.splitlines()[0] == b'overlay'
    assert original.splitlines()[10:12] == [b'pickup 271 186 -17856 -17848 -22100', b'group rockets 271']
    check_before_overlay(folder, 'ASSAULT', level, script)

    # Keep speech timing enabled, including when leaving the room normally.
    copyfile('native/routes/ASSAULT-hoist.txt', folder / 'route.txt')
    log = run(exe, 'ASSAULT', '--route', 'route.txt', '--route-frame', '871', '--test-route-save')
    verify_hoist(log)
    assert 'Saved route at tick 871' in log and 'EU disc image unavailable' not in log
    slot = save.read_bytes()
    assert unpack_from('<I', slot, 20)[0] == fingerprint(level + original)
    restored = run(exe, '--test-load')
    assert 'Mission ASSAULT:' in restored and 'ammo 1 0 0 5 ' in restored.split('Restored 871 ticks:')[1]
    for changed in (original + b'\n', original.split(b'\n', 1)[1], None):
        if changed is None:
            script.unlink()
        else:
            script.write_bytes(changed)
        failure = run(exe, '--test-load', expected=1)
        assert 'mission script has changed' in failure and 'Restored' not in failure
        assert save.read_bytes() == slot
    # Exercise the other platform's line endings too.
    script.write_bytes(original.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n'))
    opening = Path('native/routes/ASSAULT.txt').read_text().splitlines()[:3]
    route = folder / 'bypass.txt'
    route.write_text(''.join(line + 'TG\n' for line in opening))
    bypass = play(folder, 'ASSAULT', route, 486)
    assert 'Mission ASSAULT: 8 pieces, 1 switches, 4 rules' in bypass
    assert 'Actor 271 ' not in bypass and 'Route 3 tick 321 at -15227 -15765 -22272' in bypass
    assert 'Frame 486 scripted 1 camera 15 talk 1' in bypass
    verify_guards(bypass)
    print('ASSAULT: old save, pickup replay, changed script rejection and dialogue bypass passed')


def stage_overlay(folder, name):
    for suffix in ('LVL', 'VRJ', 'VRM'):
        asset = b.ext / f'{name}.{suffix}'
        copyfile(asset, folder / 'modding/extracted' / asset.name)
    level = (folder / 'modding/extracted' / f'{name}.LVL').read_bytes()
    built = folder / 'modding/built'
    b.campaign_script(name, b.Level(level), built)
    script = (built / f'{name}.MIS').read_bytes()
    assert not (built / f'{name}.LVL').exists()
    return level, script


def check_fan(folder):
    stage_overlay(folder, 'GUNGA')
    log = play(folder, 'GUNGA', Path('native/routes/GUNGA-fan.txt'), 1150)
    assert 'Mission GUNGA: 13 pieces, 2 switches, 3 rules' in log
    assert 'back to the checkpoint' not in log and 'EU disc image unavailable' not in log
    rows = re.findall(r'^Route (\d+) tick \d+ at (-?\d+) (-?\d+) (-?\d+) heading -?\d+ hp (\d+)', log, re.M)
    assert [int(r[0]) for r in rows] == list(range(1, 18))
    assert all(r[4] == '100' for r in rows)
    assert re.search(r'^tick 100 at .* talk 1$', log, re.M)
    assert re.search(r'^tick 400 at .* talk 0$', log, re.M)
    events = re.findall(r'^Switch pair ebb flood (\w+) at (\d+)$', log, re.M)
    assert [e for e, _ in events] == ['armed', 'expired', 'armed', 'completed']
    first, expired, retry, done = (int(t) for _, t in events)
    assert first > 400 and expired-first == 165 and expired < retry < done <= retry+165
    assert rows[5][3] == '-20072'
    out, back = log.split('Route 13 tick ')
    for z in (-20040, -20008):
        assert re.search(fr'^Ground \d+ at -\d+ -\d+ {z} flags 10080000 distance 0 ', out, re.M)
    assert 'button 55 ' in out and 'button 56 ' in out
    assert all(r[3] == '-19976' for r in rows[9:14])
    assert re.search(r'^Ground \d+ at -15\d{3} -64\d\d -19976 flags 10080000 distance 0 ', back, re.M)
    x, y, z = map(int, rows[-1][1:4])
    assert (x+12160)**2 + (y+6016)**2 <= 170**2 and z == -20096
    assert 'Frame 1150 scripted 0 camera 0 talk 0' in log
    print('GUNGA: timeout, retry, level return and next room at full health', first, expired, retry, done)


def check_freight(folder):
    exe = (folder / 'native/build/level.exe').resolve()
    level, script = stage_overlay(folder, 'ESPA')
    # Observe the normal campaign route through the escape. Q reports the
    # surface underfoot; T samples nearby actors and moving gates.
    lines = Path('native/routes/ESPA.txt').read_text().splitlines()
    board = lines.index('-3450 -8800 65 155 R')
    land = lines.index('-5632 -9188 290 220 R')
    fight = lines.index('73 180 0 1750 RC')
    exit_gate = lines.index('-2180 -10685 90 210 RB')
    route = folder / 'route.txt'
    route.write_text(''.join(line + ('Q' if board <= i <= land else 'T' if fight <= i <= exit_gate else '') + '\n'
                             for i, line in enumerate(lines)))
    log = run(exe, 'ESPA', '--route', 'route.txt', '--route-frame', '7560',
              '--require-defeat', '73', '62', '16', '--test-route-save')
    assert 'Mission ESPA: 5 pieces, 0 switches, 1 rules' in log and 'EU disc image unavailable' not in log
    assert 'back to the checkpoint' not in log and 'Defeated actor 73 script 62 label 16' in log
    ground = [tuple(map(int, m)) for m in re.findall(
        r'^Ground \d+ at (-?\d+) (-?\d+) (-?\d+) flags 10080000 ', log, re.M)]
    ride = [z for x, y, z in ground if x == -3456 and y == -8804]
    assert ride[0] == -25704 and ride[-1] == -25056 and len(set(ride)) > 30
    assert any(-3968 < x < -3584 and z == -25056 for x, y, z in ground)
    assert any(x < -4700 and z == -25032 for x, y, z in ground)
    assert re.search(rf'Route {land+2} tick \d+ at -\d+ -\d+ -26112 heading \d+ hp 40 ', log)
    _, escape = log.split('Defeated actor 73 ')
    guard, healed = escape.split(' -> 0 0 ET\n', 1)
    assert re.search(r'Actor 109 .* health 6 .* label 2 ', guard)
    assert re.search(r'Actor 109 .* health -\d+ .* label 4 ', guard)
    assert 'Actor 249 -3968 -9856 -25728' in guard and 'Actor 249 ' not in healed
    assert ' hp 1 -> -3968 -9856 REBT' in guard and guard.endswith(' hp 100')
    before, after = healed.split(' -> 64 480 CT\n')
    assert ' 15:' not in before and re.search(r'Actor 64 .* health 5 ', after)
    assert re.search(r'Actor 64 .* health -\d+ .* label 1 ', after)
    assert re.search(r'Trace \d+ -30\d\d -10\d{3} -26112 .* 15:\w+', after)
    assert 'Saved route at tick 7560' in after
    slot = exe.with_name('menu-test.sav').read_bytes()
    assert unpack_from('<I', slot, 20)[0] == fingerprint(level + script)
    x, y, z = unpack_from('<3h', slot, 24)
    assert (x+2180)**2 + (y+10685)**2 <= 90**2 and z == -26112
    replay = run(exe, '--test-load')
    assert 'Mission ESPA:' in replay and f'Restored 7560 ticks: {x},{y},{z} health 100 ' in replay
    print('ESPA: rode the lift, crossed the walkway, defeated the creature and guard, healed and replayed past gate 15')


def ground(log):
    """Allow the two units of rounding seen on the sled's vertical climb."""
    return [tuple(map(int, m)) for m in re.findall(
        r'^Ground \d+ at (-?\d+) (-?\d+) (-?\d+) flags 10080000 distance -?[0-2] crate -1$', log, re.M)]


def verify_trench(log, *, connected):
    assert 'Mission RACE: 5 pieces, 0 switches, 5 rules' in log
    inward, healed = log.split('Route 59 tick ')
    assert 'Actor 222 -13568 -13556 -26368 ' in inward and 'Actor 222 ' not in healed
    assert re.search(r'Route 58 tick .* hp 91 ', inward) and ' hp 100 ' in healed.splitlines()[0]
    path = ground(inward)
    for edge in (-12608, -12800, -12992):
        assert any(edge-192 <= y < edge and z == -26336 for x, y, z in path)
    ride = healed.split('Route 60 tick ')[1].split('Route 61 tick ')[0]
    assert ' -> 0 0 BTQ' in ride
    points = ground(ride)
    assert points[0][2] == -26336 and points[-1][2] == -26208
    assert all(a[1] <= b[1] for a, b in zip(points, points[1:]))
    # The deck moves 1,104 then 2,456 units north. The rider shifts slightly
    # on it near actor 145 during the climb. Check both legs at every tick,
    # including the full second leg after contact has ended.
    def ease(t):
        t = min(1, max(0, t))
        return t*t*(3-2*t)

    assert points[0] == (-13570, -13340, -26336)
    assert points[44] == (-13571, -12244, -26208)
    for i, (x, y, z) in enumerate(points):
        climb, run = ease((i-8)/36), ease((i-45)/56)
        assert -1 <= x - points[0][0] + round(90*run) <= 0
        assert -8 <= y - points[0][1] - round(1104*climb + 2456*run) <= 0
        assert -26338 <= z <= -26206
    if connected:
        assert len(points) == 102 and points[-1][1]-points[44][1] == 2456
        assert points[-1] == (-13661, -9788, -26208)
        assert re.search(r'Route 61 tick \d+ at -13661 -9788 -26208 heading \d+ hp 97 ', healed)
        assert re.search(r'Route 63 tick \d+ at -10438 -7386 -25797 heading \d+ hp 88 ', healed)
    else:
        assert len(points) == 74 and points[-1][1]-points[0][1] == 2324
        assert points[-1] == (-13616, -11016, -26208)


def verify_rockfall(log):
    assert 'Mission MAUL: 10 pieces, 0 switches, 2 rules' in log
    approach, passed = log.split('Route 2 tick ')
    puffs = [tuple(map(int, m)) for m in re.findall(
        r'^Dust (\d+) at (-?\d+) (-?\d+) (-?\d+) size (\d+)$', approach, re.M)]
    assert len(puffs) == 8 and 'Dust ' not in passed
    for start, group in [((-124, 8636), puffs[:4]), ((1220, 9756), puffs[4:])]:
        assert group[0][1:3] == start
        assert [(tick-group[0][0], size) for tick, x, y, z, size in group] == [
            (0, 344), (12, 410), (17, 375), (22, 438)]
    assert puffs[3][0] < puffs[4][0]
    assert re.match(r'\d+ at 339 10019 -26880 heading \d+ hp [1-9]', passed)


def verify_tram(log, *, connected):
    assert 'Mission BIGCITY: 35 pieces, 1 switches, 2 rules' in log
    before, use = log.split('Route 8 tick ')
    opened, after = use.split('Route 10 tick ')
    assert 'Actor 201 ' not in before + after and 'button 74 ' in opened
    assert 'Actor 201 -14432 -11232 -8896 ' in opened
    # The tram supplies five rounds in slot 7. Check the return to the tram
    # before any later pickups, including the unchanged slot 8 scatter ammo.
    assert 'Weapon 0 ammo 0 0 0 0 0 0 0 12 0 200 0 0' in before.splitlines()
    assert 'Weapon 7 ammo 0 0 0 0 0 0 5 12 0 200 0 0' in after.split('Route 11 tick ', 1)[0].splitlines()
    assert 'Ground 2280 at -13143 -11519 -8973 flags 10080000 distance 0 ' in before
    assert 'Ground 2600 at -13083 -11522 -8979 flags 10080000 distance 0 ' in after
    if connected:
        assert 'Junction ' not in log  # Walking the full corner needs no recovery.
        assert re.search(r'Route 14 tick \d+ at -112\d\d -115\d\d -9240 heading \d+ hp 100 ', after)
        fight = after.split('Route 24 tick ')[1].split('Route 29 tick ')[0]
        for actor, label in ((16, 7), (17, 7), (18, 7), (5, 8)):
            assert re.search(fr'^Actor {actor} .* health [1-9]', fight, re.M)
            assert re.search(fr'^Actor {actor} .* health 0 .* label {label} ', fight, re.M)
        escort = after.split('Route 42 tick ')[1]
        for cue in ('Speech 900:', 'Actor 49 -1575 -9417 -9216 health ', 'Actor 49 -185 -10860 -9216 health ',
                    'Speech 940:', 'Speech 944:', 'Actor 79 6629 -18226 -27642 health 100 '):
            assert cue in escort, cue
            escort = escort.split(cue, 1)[1]


def check_escort(folder, exe, script):
    # Cut east before the Queen has rounded the raised edge. With a point
    # sight check alone she can see the player but never clear the corner.
    lines = (folder / 'route.txt').read_text().splitlines()
    bend = lines.index('-1536 -9650 70 210 RTG')
    assert lines[bend+1] == '0 0 0 85 TG'
    lines[bend:bend+2] = ['-1536 -9472 120 210 R']
    (folder / 'run-ahead.txt').write_text('\n'.join(lines)+'\n')
    assert script.read_bytes().splitlines()[:2] == [b'overlay', b'cityEscort']
    log = run(exe, 'BIGCITY', '--route', 'run-ahead.txt', '--route-frame', '8500', '--test-route-save')
    assert 'Saved route at tick 8500' in log and 'EU disc image unavailable' not in log
    before, after = log.split('Junction ')
    assert 'Speech 900:' in before and ' via -1536 -9472 to ' in after.splitlines()[0]
    assert re.search(r'^Actor 49 -1\d\d -108\d\d -9216 health [1-9]\d* state 1 label 17 ', after, re.M)
    assert 'Speech 951:' in after
    replay = run(exe, '--test-load')
    assert 'Restored 8500 ticks:' in replay
    assert re.findall(r'^Junction .*', replay, re.M) == re.findall(r'^Junction .*', log, re.M)
    print('BIGCITY: Queen rounded the corner after the player ran ahead, including on replay')


def verify_generator(log, *, connected):
    assert 'Mission FINAL: 9 pieces, 2 switches, 4 rules' in log and 'Speech 904:' in log
    events = re.findall(r'^Switch pair charge ground (\w+) at (\d+)$', log, re.M)
    assert [e for e, t in events] == ['armed', 'completed']
    assert 0 < int(events[1][1]) - int(events[0][1]) <= 180
    before, opened = log.split('Switch pair charge ground completed')
    reveal, taken = opened.split('Route 10 tick ')
    assert 'Actor 274 ' not in before + taken and 'Actor 274 2912 5456 -22272 ' in reveal
    assert 'ammo 0 0 0 0 0 ' in reveal
    approach, attack = taken.split('Route 14 tick ')
    assert 'Weapon 5 ammo 0 0 0 0 1 ' in approach and 'Weapon 5 ammo 0 0 0 0 0 ' in attack
    assert re.search(r'Actor 247 .* health 6 ', taken)
    assert re.search(r'Actor 247 .* health -19 .* label 6 ', attack)
    if connected:
        # Later the Jedi leaves the main walkway to replenish his health.
        # Confirm the actual return to the walkway before the final fight.
        assert 'Campaign entry 10 character 3 health 100 force 100' in before
        locker = attack.split('Route 224 tick ')[1]
        injured, back = locker.split('Route 228 tick ')
        assert re.match(r'\d+ at -15744 1664 -21632 heading \d+ hp [1-9]\d? ', injured)
        # Match the actual locker and walkway arrival discs. Blocking a shot
        # changes the last stride, even when the same health pack is taken.
        pickup = re.match(r'\d+ at (-?\d+) (-?\d+) -21632 heading \d+ hp 100 -> -16512 1664 R\n', back)
        assert pickup and (int(pickup[1])+16512)**2 + (int(pickup[2])-2176)**2 <= 65**2
        bridge = re.search(r'^Route 230 tick \d+ at (-?\d+) (-?\d+) -21632 heading \d+ hp [1-9]', back, re.M)
        assert bridge and (int(bridge[1])+14144)**2 + (int(bridge[2])-1664)**2 <= 55**2


def verify_encounter(name, log, *, connected):
    assert 'back to the checkpoint' not in log and 'EU disc image unavailable' not in log
    if name == 'RACE':
        verify_trench(log, connected=connected)
    elif name == 'MAUL':
        verify_rockfall(log)
    elif name == 'BIGCITY':
        verify_tram(log, connected=connected)
    elif name == 'FINAL':
        verify_generator(log, connected=connected)


# Save in motion on the sled and the return tram; after both rockfalls;
# and just after throwing the thermal detonator in the generator corridor.
STOPS = {'RACE': 12353, 'MAUL': 1550, 'BIGCITY': 2601, 'FINAL': 1250}


def check_encounter(folder, name):
    exe = (folder / 'native/build/level.exe').resolve()
    save = exe.with_name('menu-test.sav')
    script = folder / 'modding/built' / f'{name}.MIS'
    if name in b.PACKED_CAMPAIGN:
        level = script.with_suffix('.LVL').read_bytes()
        assert script.read_bytes().splitlines()[0] == b'overlay'
    else:
        level, _ = stage_overlay(folder, name)
    check_before_overlay(folder, name, level, script)
    stop = STOPS[name]
    copyfile(f'native/routes/{name}.txt', folder / 'route.txt')
    target = {'RACE': (32, 34, 8), 'FINAL': (247, 135, 6)}.get(name)
    defeat = ['--require-defeat', *map(str, target)] if target else []
    log = run(exe, name, '--route', 'route.txt', '--route-frame', str(stop), '--test-route-save', *defeat)
    assert f'Saved route at tick {stop}' in log
    verify_encounter(name, log, connected=False)
    slot = save.read_bytes()
    raw = script.read_bytes()
    assert unpack_from('<II', slot, 16) == (stop, fingerprint(level + raw))
    x, y, z = unpack_from('<3h', slot, 24)
    replay = run(exe, '--test-load')
    assert f'Mission {name}:' in replay and f'Restored {stop} ticks: {x},{y},{z} ' in replay
    assert re.findall(r'^Weapon .*', log, re.M)[-1:] == re.findall(r'^Weapon .*', replay, re.M) != []
    script.write_bytes(raw + b'\n')
    assert 'mission script has changed' in run(exe, '--test-load', expected=1)
    assert save.read_bytes() == slot
    script.write_bytes(raw)
    print(name, 'encounter, earlier save, replay and script mismatch passed')
    if name == 'BIGCITY':
        check_escort(folder, exe, script)


def verify_balcony(log, retry):
    assert 'Mission QUEEN: 3 pieces, 2 switches' in log and 'back to the checkpoint' not in log
    events = re.findall(r'^Switch pair east north (\w+) at (\d+)$', log, re.M)
    order = ['armed', 'expired', 'armed', 'completed'] if retry else ['armed', 'completed']
    assert [event for event, _ in events] == order, events
    moments = [int(t) for _, t in events]
    if retry:
        # North was used first. It cannot count towards the next attempt.
        assert log.index('button 57 ') < log.index('Switch pair east north armed') < log.index('button 56 ')
        assert moments[1] - moments[0] == 150 and moments[2] > moments[1]
    assert 0 < moments[-1] - moments[-2] <= 150
    before, after = log.split('Switch pair east north completed')
    assert 'Actor 302 ' not in before and 'Actor 303 ' not in before
    assert 'ammo 1 0 0 0 ' in before
    assert 'Actor 302 -5528 20416 ' in after and 'Actor 303 -5200 20416 ' in after
    if retry:
        # The player took fire during the failed attempt. The bacta must
        # actually increase health, even with the rockets already collected.
        to_bacta = after.split(' -> -5200 20416 RT\n', 1)
        hurt = int(to_bacta[0].rsplit(' hp ', 1)[1])
        healed = int(re.search(r'^Route .*? hp (\d+) ->', to_bacta[1], re.M)[1])
        assert healed == min(100, hurt + 25) and hurt < healed
        assert 'ammo 1 0 0 5 ' in to_bacta[0]
    returned = after.rsplit('\nRoute ', 1)[1]
    assert 'ammo 1 0 0 5 ' in returned
    x, y, z, hp = map(int, re.search(
        r'^\d+ tick \d+ at (-?\d+) (-?\d+) (-?\d+) heading \d+ hp (\d+)', returned).groups())
    assert (x+5235)**2 + (y-18816)**2 <= 135**2 and z == -21760 and hp > 0
    print('QUEEN balcony', 'after a timeout' if retry else 'first try', events,
          'returned with five rockets, health', hp)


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


def check(folder, selected=None):
    exe = Path('native/build/level.exe')
    extracted = Path('modding/extracted')
    out = folder / 'modding/built'
    out.mkdir(parents=True)
    for src in (exe, Path('disc/SLES_020.34'), extracted / 'FRONT.VRM',
                extracted / 'TPAGE1.BTP', extracted / 'ETITLE.VRM'):
        (folder / src).parent.mkdir(parents=True, exist_ok=True)
        copyfile(src, folder / src)
    for name in b.PACKED_CAMPAIGN:
        if selected and name not in selected:
            continue
        original = (b.ext / f'{name}.LVL').read_bytes()
        b.campaign_level(name, original, b.droids.brain_source(b.pack), out)
        lines = b.Level(original).texts()
        added = b.Level((out / f'{name}.LVL').read_bytes()).texts()
        assert added[:len(lines)] == lines
        assert all(line in b.droids.BARKS.values() for line in added[len(lines):])
        for ext in ('VRM', 'VRJ'):
            copyfile(b.ext / f'{name}.{ext}', out / f'{name}.{ext}')
    image = Path('disc/Star Wars - Episode I - The Phantom Menace (Europe).bin')
    if selected:
        copyfile(image, folder / image)
        for name in selected:
            check_encounter(folder, name)
        return
    for name, room, stop in [('FEDSHIP', 'security', 1550), ('SWAMP', 'shoal', 1030), ('GARDEN', 'pier', 1300)]:
        route = Path('native/routes') / f'{name}-{room}.txt'
        # Stop in the final hold: these detours return to play without a level win.
        verify(name, play(folder, name, route, stop))

    verify_relay(play(folder, 'FEDSHIP', Path('native/routes/FEDSHIP-relay.txt'), 1800))

    # Release E after the intro, approach and wait, then press it repeatedly.
    verify_astromech(play(folder, 'FEDSHIP', Path('native/routes/FEDSHIP-supplies.txt'), 1200))

    # Speech timing affects the heading on the collapsing bridge jump.
    # Keep the previous routes in their original silent fixture.
    copyfile(image, folder / image)
    check_hoist(folder)
    check_fan(folder)
    check_freight(folder)
    verify_sluice(play(folder, 'GARDEN', Path('native/routes/GARDEN-sluice.txt'), 1480))
    route = Path('native/routes/QUEEN-balcony.txt')
    shot = 'do 0 camera -5320 20110 -21260 -5368 20572 -21685 55'
    assert (out / 'QUEEN.MIS').read_text().splitlines()[-2:] == ['do 22 wake supplies', shot]
    verify_balcony(play(folder, 'QUEEN', route, 2460), False)
    retry = folder / 'retry.txt'
    # Try the wrong switch, then let the five seconds elapse at the first.
    # On the return, collect both supplies and rejoin the escort.
    lines = route.read_text().splitlines()
    lines[2:2] = ['-5368 20210 58 220 RT', '-5368 20644 84 100 RT',
                  '-5520 20896 150 120 ET', '0 0 0 55 ET', '-5368 20644 84 130 RT',
                  '-5368 20170 60 170 RT', '-5195 20100 52 100 RT']
    start = lines.index('0 0 0 38 ET') + 1
    lines[start:start] = ['0 0 0 185 T', '0 0 0 45 ET']
    lines[-2:-2] = ['-5200 20416 52 135 RT', '0 0 0 22 T']
    retry.write_text('\n'.join(lines) + '\n')
    verify_balcony(play(folder, 'QUEEN', retry, 2950), True)
    for name in STOPS:
        check_encounter(folder, name)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('levels', nargs='*', metavar='LEVEL')
    args = parser.parse_args()
    if set(args.levels) - STOPS.keys():
        parser.error('Choose from ' + ', '.join(STOPS))
    with TemporaryDirectory(dir='native/build', prefix='campaign-check-') as root:
        check(Path(root), dict.fromkeys(args.levels))
