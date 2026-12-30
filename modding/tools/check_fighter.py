"""Play the Theed fighter routes in a private Windows battle and save slot."""
from pathlib import Path
import re
from shutil import copyfile
from struct import pack, unpack_from
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_battle_orders import DEFEATS, witnesses
from check_menu_load import fingerprint
from check_population import EXE, MAP, snapshot
from check_shocks import HEADER_SIZE, runner
from level_names import BATTLE_VARIANTS


def trace(log):
    return [row for row in log.splitlines() if row.startswith('Fighter ')]


def flight(log):
    states = {}
    for row in trace(log):
        if row.startswith('Fighter hit '):
            continue
        _, tick, _, mode, _, x, y, z, _, yaw, _, pitch, _, speed, _, shots, _, hits, _, kills = row.split()
        x, y, z = int(x), int(y), int(z)
        assert -10300 <= x <= 4140 and -15400 <= y <= -5060 and -24576 <= z <= -21600, row
        assert int(shots) % 2 == 0 and int(kills) <= int(hits) <= int(shots), row
        states[int(tick)] = (int(mode), (x, y, z), float(yaw), float(pitch), float(speed))
    return states


def check(root):
    run = runner(root, 'TPM_FIGHTER_TRACE')
    slot = root / EXE.with_name('menu-test.sav')
    for name in ('FIGHTER', 'FIGHTER-siege'):
        copyfile(f'native/routes/{name}.txt', root / f'{name}.txt')
    route = ('--route', 'FIGHTER.txt', '--route-frame')
    for level in ('BATTLE', *BATTLE_VARIANTS):
        end = '750' if level == 'BATTLE' else '238'
        log = run(level, *route, end)
        assert f'Frame {end} ' in log and 'Naboo fighter:' not in log
        s = flight(log)
        assert [s[t][0] for t in (8, 16, 52, 163, 217, 224, 235, 237)] == [1, 2, 0, 3, 1, 4, 1, 2]
        assert s[52][1][2] > s[8][1][2]+800 and s[121][2] < s[52][2] and s[121][3] > 0
        assert s[136][4] > s[121][4] > s[163][4] and s[136][3] < s[121][3]
        assert s[217][1] == s[235][1] != s[8][1] and s[224][1] != s[217][1]
        assert re.search(r'^Fighter hit \d+ actor 17 damage 50 hp 550$', log, re.M)
        if level == 'BATTLE':
            # Brake, abort an approach, boost, bounce at both edges, descend and walk.
            assert [s[t][0] for t in (287, 297, 333, 658, 712, 729)] == [3, 2, 0, 3, 1, 4]
            assert s[376][4] > 8 and s[376][1][2] == -21600
            assert s[376][2] < 1 < s[391][2] and s[436][2] < 0
            assert s[646][3] < 0 and s[646][1][2] < s[376][1][2]
            pos = re.search(r'Battle position (-?\d+) (-?\d+) (-?\d+) ground (-?\d+)', log)
            x, y, z, ground = map(int, pos.groups())
            # Walk uphill from the dismount. The ground distance is in whole units.
            dx, dy, dz = s[729][1]
            assert x < dx-100 and y > dy+100 and dz < z < dz+30 and abs(ground) <= 1

    # Face the closer loaded catapult inside both Use ranges. Once it has
    # fired, pressing Use again at the same spot should board the fighter.
    (root / 'cradle.txt').write_text(
        '-5510 -10900 40 160 R\n-5170 -10900 235 75 -\n0 0 0 25 -\n'
        '0 0 0 1 O\n0 0 0 9 -\n0 0 0 1 O\n0 0 0 8 -\n')
    log = run('BATTLE', '--route', 'cradle.txt', '--route-frame', '118')
    assert 'Manual sling 0 at tick 102' in log and log.count('Manual sling ') == 1
    assert trace(log)[0].startswith('Fighter 113 mode 1 ')

    for level in ('BATTLE', '--plains'):
        log = run(level, '--route', 'FIGHTER-siege.txt', *witnesses(*DEFEATS))
        assert 'Route won BATTLE' in log and 'Signal ' not in log and 'Plate ' not in log
        for actor, script, label in DEFEATS:
            assert f'Defeated actor {actor} script {script} label {label}:' in log
            assert f'actor {actor} damage 50 hp 0' in log
        assert flight(log)[226][4] == 0
        assert 'shots 4 hits 0' in log  # The first pair must travel to the carrier.

    # Save while turning under boost. The live and replayed hit order, stick
    # directions, throttle and physical positions must agree after resuming.
    live = run('BATTLE', *route, '129', '--test-route-save')
    saved = slot.read_bytes()
    assert unpack_from('<5I', saved) == (0x504d0002, 3, 0, 1, 129)
    assert len(saved) == HEADER_SIZE+8*129+4
    assert [i for i, b in enumerate(saved[HEADER_SIZE+5:-4:8]) if b & 1] == [7]
    assert unpack_from('<bb', saved, HEADER_SIZE+8*113) == (-100, 100)
    resumed = run('--test-resume')
    before, after = resumed.split('Restored 129 ticks:')
    assert trace(before) == trace(live) and 'Resaved 229 ticks' in after
    both = slot.read_bytes()
    assert both[HEADER_SIZE:len(saved)-4] == saved[HEADER_SIZE:-4]
    restored, _ = run('--test-load').split('Restored 229 ticks:')
    assert trace(restored) == trace(resumed) and slot.read_bytes() == both

    # A pre-fighter Use at the very same spot must still stay on foot.
    run('BATTLE', '--route', 'FIGHTER-siege.txt', '--route-frame', '8', '--test-route-save')
    data = slot.read_bytes()
    header, inputs = data[:HEADER_SIZE], bytearray(data[HEADER_SIZE:-4])
    inputs[-6] |= 4  # ACTION_USE, without BUTTON_SELECT
    slot.write_bytes(header + inputs + pack('<I', fingerprint(header) ^ fingerprint(inputs)))
    legacy, _ = run('--test-load').split('Restored 8 ticks:')
    assert not trace(legacy)
    print('Fighter: four deployments, landing, reboarding, combat, both victories and replay passed')


if __name__ == '__main__':
    with TemporaryDirectory(dir=EXE.parent, prefix='fighter-') as tmp:
        root = Path(tmp).resolve()
        snapshot(root)
        for ext in ('LVL', 'VRM'):
            path = Path('modding/extracted', 'QUEEN.' + ext)
            copyfile(path, root / path)
        for name in ['BATTLE.MIS', *(level + '.LVL' for level in BATTLE_VARIANTS)]:
            copyfile(MAP.with_name(name), root / MAP.with_name(name))
        check(root)
