"""Test the first ASSAULT character change and the FEDSHIP handoff on Windows.

The original ship has no corridor teleport. ASSAULT uses the same PLAYER_ACT
fade when control passes from Obi-Wan to the Queen.
"""
from pathlib import Path
from struct import pack, unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
from save_version import SAVE_VERSION
from check_population import EXE, benchmark_env
from check_story import HEADER_SIZE, entry, fingerprint, play_route, rating_entry, snapshot

SLOT = EXE.with_name('menu-test.sav')
START, ARRIVAL = 823, 842
ROUTE = ('ASSAULT', '--route', 'native/routes/ASSAULT.txt', '--route-frame')


def run(root, *args):
    env = benchmark_env()
    env.update(TPM_DIALOG_TRACE='1', WSLENV='LOCALAPPDATA/w:TPM_DIALOG_TRACE/w')
    proc = subprocess.run([str(root / EXE), *args], cwd=root, env=env, timeout=90,
                          capture_output=True, text=True, errors='replace')
    log = proc.stdout + proc.stderr
    if (proc.returncode or 'audio disabled' in log or 'Speech 315:' not in log or
            'Mission ASSAULT:' in log or 'Loading modding/extracted/ASSAULT.LVL' not in log):
        raise RuntimeError(f'{args} exit {proc.returncode}\n{log[-1200:]}')
    return log


def transfer(log, last, timed=True):
    # TalkInput sees the incoming mode; Fade sees the end of the same tick.
    rows = [s.split() for s in log.splitlines() if s.startswith('TalkInput ')]
    trace = [s.split() for s in log.splitlines() if s.startswith('Fade ')]
    for samples in (rows, trace):
        if [int(s[1]) for s in samples] != list(range(1, last+1)):
            raise ValueError('Incomplete player trace')
    arrival = ARRIVAL if timed else START
    if int(rows[START-1][13]) != 4 or log.count('PLAYER_ACT arrived') != int(last >= arrival):
        raise ValueError('Wrong number or timing of transfers')
    for t, f in enumerate(trace, 1):
        mode, direction, light, hold, x, y, z = (int(f[i]) for i in (3, 5, 7, 9, 11, 12, 13))
        if timed and t >= START:
            outgoing = t < arrival
            i = t - (START if outgoing else arrival)
            dark = max(0, 30 - 2*i)
            sign = int(i < 18)
            expected = (3, -sign, dark) if outgoing else (1, sign, 32-dark)
            if ((mode, direction, light) != expected or hold != min(3, max(0, i-15))
                    or (outgoing and (x, y, z) != (-13835, -15357, -22272))):
                raise ValueError(f'Wrong fade at {t}: {f}')
        elif (direction, light, hold) != (0, 32, 0):
            raise ValueError(f'Unexpected dimming at {t}: {f}')
        if t == arrival and (mode, x, y, z) != (1, -17280, -11648, -22272):
            raise ValueError(f'Wrong arrival at {t}: {f}')
        if t < last and int(rows[t][13]) != mode:
            raise ValueError(f'Player mode changed between ticks {t} and {t+1}')
    return trace, rows


def gate_replay(root, last):
    log = run(root, *ROUTE, str(last), '--test-route-save')
    fades = transfer(log, last)
    slot = root / SLOT
    data = slot.read_bytes()
    if (len(data) != HEADER_SIZE + last*8 + 4 or
            unpack_from('<5I', data) != (SAVE_VERSION, 9, 1, 0, last)):
        raise ValueError('Expected a Base ASSAULT replay')
    combo = data[HEADER_SIZE+6:-4:8]
    if [t for t, flags in enumerate(combo, 1) if flags & 8] != [START]:
        raise ValueError('Wrong fade marker')
    loaded = run(root, '--test-load')
    if (f'Restored {last} ticks:' not in loaded or slot.read_bytes() != data or
            transfer(loaded, last) != fades):
        raise ValueError('Gate replay changed the slot, dialogue, fade or input ownership')
    if last >= ARRIVAL:
        # Unmarked recordings switched immediately. This route holds still
        # until both histories have converged, so the final state is identical.
        header, frames = data[:HEADER_SIZE], bytearray(data[HEADER_SIZE:-4])
        frames[(START-1)*8+6] &= ~8
        old = header + frames + pack('<I', fingerprint(header) ^ fingerprint(frames))
        slot.write_bytes(old)
        log = run(root, '--test-load')
        transfer(log, last, timed=False)
        if f'Restored {last} ticks:' not in log or slot.read_bytes() != old:
            raise ValueError('Legacy transfer changed on replay')


def brightness(root):
    bmp = root / EXE.with_suffix('.bmp')
    for tick, light in ((822, 32), (830, 16), (838, 0), (841, 0), (842, 2), (857, 32)):
        bmp.unlink(missing_ok=True)
        log = run(root, *ROUTE, str(tick))
        if f'Frame {tick} scripted ' not in log:
            raise ValueError(f'Missing capture at {tick}')
        with Image.open(bmp) as image:
            peak = max(high for low, high in image.convert('RGB').getextrema())
        print('Capture', tick, 'light', light, 'peak', peak)
        if peak > min(255, 8*light)+1 or bool(peak) != bool(light) or (light == 32 and peak < 200):
            raise ValueError(f'Unexpected shade at {tick}')


def check(root):
    snapshot(root, ['FEDSHIP', 'SWAMP', 'ASSAULT'])
    gate_replay(root, START + 2)
    gate_replay(root, ARRIVAL + 18)
    brightness(root)
    log, _, after = play_route(root, 'FEDSHIP', None, None, True, None)
    if 'Speech 543:' not in log or 'Campaign transition, save and replay passed' not in after:
        raise ValueError('Missing voiced campaign transition')
    entry(root / SLOT, 1, check_level=True)
    rating_entry(root / SLOT, 1)
    print('SWAMP carry and rating verified')
    (root / EXE.parent / 'assets/speech.tpa').unlink()
    for flags in (['--original'], []):
        proc = subprocess.run([str(root / EXE), 'FEDSHIP', '--route', 'native/routes/FEDSHIP.txt', *flags],
                              cwd=root, env=benchmark_env(), timeout=120, text=True,
                              errors='replace', capture_output=True)
        print('Silent', flags, 'exit', proc.returncode)
        if (proc.returncode or 'Route won FEDSHIP' not in proc.stdout
                or 'Loading modding/extracted/FEDSHIP.LVL' not in proc.stdout or 'Mission FEDSHIP:' in proc.stdout
                or 'audio disabled' not in proc.stderr or 'Mechanics test:' in proc.stdout):
            raise RuntimeError(proc.stdout[-500:] + proc.stderr[-500:])


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='gate-') as folder:
        check(Path(folder).resolve())
