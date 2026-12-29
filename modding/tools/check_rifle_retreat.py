"""Exercise the FEDSHIP firing turn, then replay both old and new inputs."""
from pathlib import Path
import re
from struct import pack
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_menu_load import fingerprint
from check_story import EXE, HEADER_SIZE, benchmark_env, rating_entry, snapshot


def check(root):
    snapshot(root, ['FEDSHIP'])
    env = benchmark_env()
    env.update(TPM_SQUAD_TRACE='1', WSLENV='LOCALAPPDATA/w:TPM_SQUAD_TRACE')

    def run(*args):
        result = subprocess.run([str(root / EXE), *args], cwd=root, env=env,
                                capture_output=True, text=True, errors='replace', timeout=95)
        log = result.stdout + result.stderr
        print(*args, 'exit', result.returncode, flush=True)
        if result.returncode or 'Mechanics test:' in log or 'EU disc image unavailable' in log:
            raise RuntimeError(log[-1600:])
        return log

    # Run north past the first squad and stop in the corridor. At this point
    # the target is beyond squad sight but the script still has a clear shot.
    (root / 'retreat.txt').write_text('-1500 8050 100 1200 RE\n-1500 11500 120 400 R\n0 0 0 200 TG\n')
    ticks = 860
    log = run('FEDSHIP', '--route', 'retreat.txt', '--route-frame', str(ticks), '--test-route-save')
    trace = log.split('Trace 840 ')[1]
    x, y, z = map(int, trace.split()[:3])
    assert 1792**2 <= (x+1627)**2 + (y-9514)**2 + (z+22016)**2 <= 2048**2
    assert re.search(r'^Actor 1 -1627 9514 -22016 .* label 2 .* anim 4 ', trace, re.M)
    active = re.search(r'^squad 840 id=1 .* order=fire .* anim=4 .*', log, re.M)[0]
    slot = root / EXE.with_name('menu-test.sav')
    data = slot.read_bytes()
    assert len(data) == HEADER_SIZE + 8*ticks + 4
    assert rating_entry(slot, 0)
    # Frame zero contains the rating tag. Only 835 through 856 have a burst.
    header, frames = data[:HEADER_SIZE], bytearray(data[HEADER_SIZE:-4])
    assert frames[15::8] == bytes(834) + bytes([1])*22 + bytes(3)
    restored = run('--test-load')
    assert active in restored and 'Restored 860 ticks:' in restored and slot.read_bytes() == data
    assert 'Rating entry 0: skill 4 deaths 0 loads 1' in restored

    # The earlier game wrote zero after the first frame. The same controls
    # and player position must restore the original walk during this turn.
    frames[15::8] = bytes(ticks-1)
    legacy = header + frames + pack('<I', fingerprint(header) ^ fingerprint(frames))
    slot.write_bytes(legacy)
    old = run('--test-load')
    assert re.search(r'^squad 840 id=1 .* order=(search|reinforce) .* anim=2 ', old, re.M)
    assert 'Restored 860 ticks:' in old and slot.read_bytes() == legacy
    assert 'Rating entry 0: skill 10 deaths 0 loads 1' in old
    print('FEDSHIP: uninterrupted burst at range, old steering and both replays passed')


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='rifle-') as folder:
        check(Path(folder).resolve())
