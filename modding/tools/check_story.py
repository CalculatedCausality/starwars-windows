"""Play connected campaign routes with the real state from each Windows handoff.

Run from the repository root. The executable, disc audio, pack and test save
live in a temporary fixture. Use --through LEVEL to stop after a particular win.
"""
import argparse
from pathlib import Path
import re
from shutil import copyfile
from struct import unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from benchmark_native import pack_files, sha256
from campaign_missions import AUTHORS
from check_menu_load import fingerprint
from check_population import EXE, benchmark_env
from level_names import CAMPAIGN, PACKED_CAMPAIGN


def snapshot(root, levels):
    sources = {path.relative_to(Path.cwd()) for level in levels for path in pack_files(level)
               if path.suffix != '.unit'}
    for level in levels:
        if level in PACKED_CAMPAIGN and Path('modding/built', level + '.LVL') not in sources:
            raise ValueError(f'Missing built {level}.LVL. Rebuild the pack first.')
        if level in AUTHORS and Path('modding/built', level + '.MIS') not in sources:
            raise ValueError(f'Missing built {level}.MIS. Rebuild the pack first.')
    sources.update((EXE, Path('disc/SLES_020.34'),
                    Path('disc/Star Wars - Episode I - The Phantom Menace (Europe).bin')))
    sources.update(Path('modding/extracted') / name for name in ('FRONT.VRM', 'ETITLE.VRM', 'TPAGE1.BTP'))
    sources.update(Path('native/routes') / f'{level}.txt' for level in levels)
    for src in sorted(sources):
        dst = root / src
        dst.parent.mkdir(parents=True, exist_ok=True)
        copyfile(src, dst)
    digest = sha256(root / EXE)
    if EXE.with_suffix('.exe.sha256').read_text().split() != [digest, 'build/level.exe']:
        raise ValueError('Build receipt does not match the executable')
    print('Native build:', digest, flush=True)


def entry(slot, index):
    # The child saved after playing 100 ticks. Resume testing from that
    # level's entry, not the child's later position or remaining inventory.
    raw = slot.read_bytes()
    if (len(raw) != 1612 + 100*8 + 4 or
            unpack_from('<5I', raw) != (0x504d0002, index, 0, 0, 100) or
            unpack_from('<I', raw, 52)[0] != index or
            unpack_from('<I', raw, len(raw)-4)[0] != (fingerprint(raw[:1612]) ^ fingerprint(raw[1612:-4]))):
        raise ValueError(f'Bad campaign test save for {CAMPAIGN[index]}')
    return raw[52:1612]


def play(root, levels):
    slot = root / EXE.with_name('menu-test.sav')
    carry = None
    for index, level in enumerate(levels):
        cmd = [str(root / EXE), level, '--route', f'native/routes/{level}.txt']
        if carry is not None:
            cmd.append('--carry=' + carry.hex())
        advance = index + 1 < len(levels)
        if advance:
            cmd.append('--test-transition')
        source = 'built' if level in PACKED_CAMPAIGN else 'extracted'
        path = f'modding/{source}/{level}.LVL'
        script = root / 'modding/built' / (level + '.MIS')
        print(level, 'LVL', sha256(root / path), 'MIS', sha256(script) if script.exists() else 'none',
              'route', sha256(root / cmd[3]), flush=True)
        result = subprocess.run(cmd, cwd=root, env=benchmark_env(), timeout=240,
                                text=True, errors='replace', stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        log = result.stdout
        win = re.search(rf'^Route won {level} at tick (\d+) health ([1-9]\d*)$', log, re.M)
        print(level, 'exit', result.returncode, win[0] if win else 'no win', flush=True)
        if (result.returncode or not win or f'Loading {path}' not in log[:win.start()] or
                (level in AUTHORS and f'Mission {level}:' not in log[:win.start()]) or
                'Mechanics test:' in log or
                'EU disc image unavailable' in log or 'Failed line ' in log or
                (index and f'Campaign entry {index} ' not in log[:win.start()])):
            raise RuntimeError(log[-2200:])
        if advance:
            after = log[win.end():]
            for message in (f'Campaign entry {index+1} ', 'Restored 100 ticks:',
                            'Restart matched saved campaign entry', 'Campaign transition, save and replay passed'):
                if message not in after:
                    raise RuntimeError(f'Missing {message!r} after {level}\n{after[-1600:]}')
            carry = entry(slot, index+1)
            print('  ', next(line for line in after.splitlines() if line.startswith('Campaign entry ')),
                  'save, replay and restart passed', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--through', choices=CAMPAIGN, default=CAMPAIGN[-1])
    args = parser.parse_args()
    levels = CAMPAIGN[:CAMPAIGN.index(args.through)+1]
    with TemporaryDirectory(dir='native/build', prefix='story-') as tmp:
        root = Path(tmp).resolve()
        snapshot(root, levels)
        play(root, levels)
