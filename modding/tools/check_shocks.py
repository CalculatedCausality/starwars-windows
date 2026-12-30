"""Exercise shocks, droid breakup and active effects across Windows saves."""
from pathlib import Path
import re
from shutil import copyfile
from struct import pack, unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_population as battle
from check_menu_load import fingerprint
from check_story import EXE, HEADER_SIZE, benchmark_env, snapshot


def events(log):
    return [line for line in log.splitlines() if line.startswith('Shock ')]


def pieces(log):
    return [line for line in log.splitlines() if line.startswith('Break ')]


def verify_markers(data, rows, count, *, fresh_start):
    assert len(data) == HEADER_SIZE + 8*count + 4
    assert unpack_from('<5I', data) == (0x504d0002, 3, 0, 1, count)
    assert unpack_from('<I', data, len(data)-4)[0] == fingerprint(data[:HEADER_SIZE]) ^ fingerprint(data[HEADER_SIZE:-4])
    flags = data[HEADER_SIZE+6:-4:8]
    # Only a fresh battle grants scatter ammo and records the
    # opening squad shout. A legacy prefix must keep both fields clear.
    assert all(not flag & ~(1 | 4 | 32 | 64 | 128) for flag in flags)
    assert [i for i, flag in enumerate(flags) if flag & 4] == ([0] if fresh_start else [])
    assert any(flag & 32 for flag in flags[:100]) == fresh_start
    starts = {int(row.split()[1]) for row in rows if ' start ' in row}
    assert starts == {tick for tick, flag in enumerate(flags) if flag & 128}
    return starts


def runner(root, trace='TPM_SHOCK_TRACE'):
    env = benchmark_env()
    env[trace] = '1'
    env['WSLENV'] += ':' + trace

    def run(*args):
        p = subprocess.run([str(root/EXE), *args], cwd=root, env=env, timeout=180,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        print(*args, 'exit', p.returncode, flush=True)
        if p.returncode or 'Mechanics test:' in p.stdout or 'Failed line ' in p.stdout:
            raise RuntimeError(p.stdout[-1300:])
        return p.stdout

    return run


def check_battle(root, earlier=None):
    run = runner(root)
    controls = run('FEDSHIP', '--test-shields')
    assert 'ten pulses, overlapping hits and cleanup passed' in controls
    assert 'visibility, pose, bounce, random stream and reassignment passed' in controls
    slot = root / EXE.with_name('menu-test.sav')
    fresh = events(run('BATTLE', '--test-menu'))
    new = slot.read_bytes()
    starts = verify_markers(new, fresh, 100, fresh_start=True)
    assert min(starts) > 0 and len(starts) > 16
    first = min(starts)
    for t in range(first, 100, 15):
        assert any(row.startswith(f'Shock {t} slot 0 pulse ') for row in fresh)

    # The early battle has identical player and actor totals without shocks.
    # An archived pre-change save, when supplied, must match this reconstruction.
    header = new[:HEADER_SIZE]
    frames = bytearray(new[HEADER_SIZE:-4])
    frames[6::8] = bytes(flag & 1 for flag in frames[6::8])
    legacy = header + frames + pack('<I', fingerprint(header) ^ fingerprint(frames))
    if earlier is not None:
        assert earlier == legacy
        legacy = earlier
    for seed, original in ((new, fresh), (legacy, [])):
        slot.write_bytes(seed)
        continued = run('--test-resume')
        before, after = continued.split('Restored 100 ticks:')
        assert events(before) == original and 'Resaved 200 ticks' in after
        both = slot.read_bytes()
        assert both[HEADER_SIZE:HEADER_SIZE+800] == seed[HEADER_SIZE:-4]
        marked = verify_markers(both, events(continued), 200, fresh_start=bool(original))
        assert any(t >= 100 for t in marked)
        assert any(t < 100 for t in marked) == bool(original)
        if original:
            # At least one earlier slot is still pulsing after control returns.
            assert any(row.startswith(f'Shock {first+60} slot 0 pulse ') for row in events(after))
        restored = run('--test-load')
        prefix, _ = restored.split('Restored 200 ticks:')
        assert events(prefix) == events(continued) and slot.read_bytes() == both
    print('BATTLE: active shock, pre-shock inputs, mixed save and full replay matched')


def check_battle_rifles(root):
    # Idle at the ordinary starting position, including the 100 resumed ticks.
    run = runner(root, 'TPM_BREAK_TRACE')
    slot = root / EXE.with_name('menu-test.sav')
    route = root / 'battle-idle.txt'
    route.write_bytes(b'0 0 0 901 -\n')

    def check_recording(rows, count):
        data = slot.read_bytes()
        assert unpack_from('<5I', data) == (0x504d0002, 3, 0, 1, count)
        pads = data[HEADER_SIZE+7:-4:8]
        assert len(pads) == count and pads[0] == 0  # Reserved for campaign ratings.
        launches = set()
        models = set()
        audible = False
        for row in rows:
            fields = row.split()
            if fields[2] == 'actor' and fields[4] in ('baron.baf', 'baroncom.baf'):
                # Distant casualties and a full mixer can both be silent.
                assert fields[5:8] == ['parts', '19', 'sound'] and fields[8] in ('8116', '0000'), row
                audible |= fields[8] == '8116'
                launches.add(int(fields[1]))
                models.add(fields[4])
        assert audible
        # Several soldiers can break on the same tick; other pad bits are independent.
        assert launches == {i for i, pad in enumerate(pads) if pad & 2}
        return data, models

    flight = run('BATTLE', '--route', route.name, '--route-frame', '800', '--test-route-save')
    assert 'Saved route at tick 800' in flight
    original = pieces(flight)
    saved, models = check_recording(original, 800)
    assert 'baron.baf' in models
    continued = run('--test-resume')
    before, after = continued.split('Restored 800 ticks:')
    assert pieces(before) == original and 'Resaved 900 ticks' in after
    history = pieces(continued)
    both, models = check_recording(history, 900)
    assert models == {'baron.baf', 'baroncom.baf'}, models
    assert both[HEADER_SIZE:len(saved)-4] == saved[HEADER_SIZE:-4]
    restored, _ = run('--test-load').split('Restored 900 ticks:')
    assert pieces(restored) == history and slot.read_bytes() == both
    print('BATTLE: rifle and officer breakups, replay markers and all poses matched')


def check_final(root):
    # Script 105 walks two droids up to the window, then removes them as
    # they enter the last waypoint's 128-unit arrival zone.
    run = runner(root)
    slot = root / EXE.with_name('menu-test.sav')
    log = run('FINAL', '--route', 'native/routes/FINAL.txt', '--route-frame', '3240', '--test-route-save')
    assert 'Saved route at tick 3240' in log and 'Loading modding/extracted/FINAL.LVL' in log
    samples = {int(t): lines for t, lines in re.findall(r'^Trace (\d+) (.*?)(?=^Trace |\Z)', log, re.M | re.S)}
    for actor, ys in ((152, [3670, 3820, 3970, 4120]), (153, [3798, 3948])):
        for frame, y in enumerate(ys, 1):
            assert re.search(rf'^Actor {actor} \d+ {y} -23040 health 1 state 1 .* anim 2 ', samples[frame*30], re.M)
        assert not re.search(rf'^Actor {actor} ', samples[(len(ys)+1)*30], re.M)
    # Guard 28 has the original held-by-shock flag. Several earlier
    # targets take damage but can still move during the discharge.
    assert re.search(r'^Shock .* pulse actor 28 hp [1-9]\d* state 15$', log, re.M), events(log)[-12:]
    data = slot.read_bytes()
    assert any(v & 128 for v in data[HEADER_SIZE+6:-4:8])
    restored, _ = run('--test-load').split('Restored 3240 ticks:')
    assert events(restored) == events(log) and data == slot.read_bytes()
    print('FINAL: both window paths, a living guard stunned and every contact replayed')


def check_breakup(root):
    """Leave the controls alone for 100 ticks after a mid-air save."""
    route = Path('native/routes/ASSAULT-crossfire.txt')
    copyfile(route, root / route)
    run = runner(root, 'TPM_BREAK_TRACE')
    slot = root / EXE.with_name('menu-test.sav')
    cmd = ['ASSAULT', '--route', route.as_posix(), '--route-frame']

    # On this EU route actor 48 falls intact. Save with both sets of
    # parts moving, before the second one hits the floor.
    live = run(*cmd, '2174')
    assert 'Frame 2174 ' in live and 'EU disc image unavailable' not in live
    assert re.search(r'^Actor 48 .* health -2 state 1 label 7 ', live, re.M)
    assert not any(' actor 48 ' in row for row in pieces(live))
    for actor, start, rest in ((92, 2039, 2123), (88, 2065, 2154)):
        assert re.search(rf'^Actor {actor} .* health [1-9]\d* state ', live, re.M)
        assert f'Break {start} actor {actor} baron.baf parts 19 sound 8116 ' in live
        assert f'Break {start+8} from {start} flat 0/19 moving 1 ' in live
        assert f'Break {start+30} from {start} flat 19/19 moving 1 ' in live
        assert f'Break {rest} from {start} flat 19/19 moving 0 ' in live
        poses = [row.rsplit(' ', 1)[1] for row in pieces(live) if f'from {start} ' in row]
        assert len(poses) == len(set(poses)) == 3

    flight = run(*cmd, '2074', '--test-route-save')
    assert 'Saved route at tick 2074' in flight
    assert pieces(flight) == pieces(live)[:5]
    saved = slot.read_bytes()
    assert unpack_from('<5I', saved) == (0x504d0002, 9, 1, 0, 2074)
    assert unpack_from('<3h', saved, 24) == (-17792, -7678, -22016)
    assert unpack_from('<3i', saved, 32) == (85, 13, 0)
    continued = run('--test-resume')
    before, after = continued.split('Restored 2074 ticks:')
    assert pieces(before) == pieces(flight) and 'Resaved 2174 ticks' in after
    assert pieces(continued) == pieces(live)
    both = slot.read_bytes()
    # Only the rating tag at byte 7 in the first frame can change on save.
    assert both[HEADER_SIZE:HEADER_SIZE+7] == saved[HEADER_SIZE:HEADER_SIZE+7]
    assert both[HEADER_SIZE+8:len(saved)-4] == saved[HEADER_SIZE+8:-4]
    restored, _ = run('--test-load').split('Restored 2174 ticks:')
    assert pieces(restored) == pieces(live) and slot.read_bytes() == both
    print('ASSAULT: both sets of 19 droid parts matched through launch, save, bounce and rest')


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='shocks-') as tmp:
        folder = Path(tmp).resolve()
        battle.snapshot(folder)
        snapshot(folder, ['FEDSHIP', 'FINAL', 'ASSAULT'])
        check_battle(folder)
        check_battle_rifles(folder)
        check_final(folder)
        check_breakup(folder)
