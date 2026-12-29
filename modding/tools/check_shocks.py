"""Exercise shock contacts, active effects on load and old/new input in one Windows save."""
from pathlib import Path
import re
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


def verify_markers(data, rows, count):
    assert len(data) == HEADER_SIZE + 8*count + 4
    assert unpack_from('<5I', data) == (0x504d0002, 3, 0, 1, count)
    assert unpack_from('<I', data, len(data)-4)[0] == fingerprint(data[:HEADER_SIZE]) ^ fingerprint(data[HEADER_SIZE:-4])
    flags = data[HEADER_SIZE+6:-4:8]
    assert all(not flag & ~(1 | 64 | 128) for flag in flags)
    starts = {int(row.split()[1]) for row in rows if ' start ' in row}
    assert starts == {tick for tick, flag in enumerate(flags) if flag & 128}
    return starts


def runner(root):
    env = benchmark_env()
    env.update(TPM_SHOCK_TRACE='1', WSLENV='LOCALAPPDATA/w:TPM_SHOCK_TRACE')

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
    assert 'ten pulses, overlapping hits and cleanup passed' in run('FEDSHIP', '--test-shields')
    slot = root / EXE.with_name('menu-test.sav')
    fresh = events(run('BATTLE', '--test-menu'))
    new = slot.read_bytes()
    starts = verify_markers(new, fresh, 100)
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
        marked = verify_markers(both, events(continued), 200)
        assert any(t >= 100 for t in marked)
        assert any(t < 100 for t in marked) == bool(original)
        if original:
            # At least one earlier slot is still pulsing after control returns.
            assert any(row.startswith(f'Shock {first+60} slot 0 pulse ') for row in events(after))
        restored = run('--test-load')
        prefix, _ = restored.split('Restored 200 ticks:')
        assert events(prefix) == events(continued) and slot.read_bytes() == both
    print('BATTLE: active shock, pre-shock inputs, mixed save and full replay matched')


def check_final(root):
    # The opening firefight uses the Queen's weapon against several guards.
    # The first one she hits need not be susceptible to the stun.
    run = runner(root)
    slot = root / EXE.with_name('menu-test.sav')
    log = run('FINAL', '--route', 'native/routes/FINAL.txt', '--route-frame', '1800', '--test-route-save')
    assert 'Saved route at tick 1800' in log
    assert re.search(r'^Shock .* pulse actor \d+ hp [1-9]\d* state 15$', log, re.M), events(log)[-12:]
    data = slot.read_bytes()
    assert any(v & 128 for v in data[HEADER_SIZE+6:-4:8])
    restored, _ = run('--test-load').split('Restored 1800 ticks:')
    assert events(restored) == events(log) and data == slot.read_bytes()
    print('FINAL: the Queen stunned a living droid, then every contact replayed')


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='shocks-') as tmp:
        folder = Path(tmp).resolve()
        battle.snapshot(folder)
        snapshot(folder, ['FEDSHIP', 'FINAL'])
        check_battle(folder)
        check_final(folder)
