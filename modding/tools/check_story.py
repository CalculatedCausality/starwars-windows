"""Play connected campaign routes with the real state from each Windows handoff.

Run from the repository root. The executable, disc audio, pack and test save
live in a temporary fixture. Use --through LEVEL to stop after a particular win.
--entries DIR keeps each verified handoff for record_route.py and the route logs.
The full run also tests the direct route to the ending from the same FINAL entry.
"""
import argparse
from pathlib import Path
import re
from shutil import copyfile
from struct import pack, unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from benchmark_native import pack_files, sha256
from campaign_missions import AUTHORS
from check_menu_load import fingerprint
from check_population import EXE, benchmark_env
from level_names import CAMPAIGN, PACKED_CAMPAIGN

# Spawn, original script and its STEP_DEAD destination, starting health.
DEFEATS = {
    'FEDSHIP': (29, 14, 1, 15),  # The power unit in the lower corridor.
    'ESPA': (73, 62, 16, 200),
    'RACE': (32, 34, 8, 180),
    'FINAL': (132, 86, 42, 300),
}
# SaveHeader (including CampaignCarry), 100 InputFrames, checksum.
HEADER_SIZE = 1612
ENTRY_SIZE = HEADER_SIZE + 100*8 + 4
# Arriving from the previous mission changes ammunition, health and the
# timing of the escort. Keep the fresh-start routes independently playable.
CARRIED_ROUTES = ('ASSAULT', 'FINAL', 'FINAL-bypass')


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
    for route in CARRIED_ROUTES:
        if route.split('-')[0] in levels:
            sources.update(Path('native/routes') / f'{route}{suffix}.txt' for suffix in ('', '_story'))
    for src in sorted(sources):
        dst = root / src
        dst.parent.mkdir(parents=True, exist_ok=True)
        copyfile(src, dst)
    digest = sha256(root / EXE)
    if EXE.with_suffix('.exe.sha256').read_text().split() != [digest, 'build/level.exe']:
        raise ValueError('Build receipt does not match the executable')
    print('Native build:', digest, flush=True)


def entry(slot, index, *, check_level=False):
    # The child saved after playing 100 ticks. Resume testing from that
    # level's entry, not the child's later position or remaining inventory.
    if not 0 < index < len(CAMPAIGN):
        raise ValueError('Expected a campaign destination after FEDSHIP')
    with slot.open('rb') as src:
        raw = src.read(ENTRY_SIZE + 1)
    if (len(raw) != ENTRY_SIZE or
            unpack_from('<5I', raw) != (0x504d0002, index, 0, 0, 100) or
            unpack_from('<I', raw, 52)[0] != index or
            unpack_from('<I', raw, len(raw)-4)[0] != (fingerprint(raw[:HEADER_SIZE]) ^ fingerprint(raw[HEADER_SIZE:-4]))):
        raise ValueError(f'Bad campaign test save for {CAMPAIGN[index]}')
    if check_level:
        name = CAMPAIGN[index]
        files = {p.suffix: p for p in pack_files(name)}
        if '.LVL' not in files:
            raise ValueError(f'Missing level file for {name}')
        level = files['.LVL'].read_bytes()
        expected = fingerprint(level)
        script = files['.MIS'].read_bytes() if '.MIS' in files else b''
        # Match missionOpen(): extracted scripts and marked pack overlays.
        if script and (name not in PACKED_CAMPAIGN or script.startswith((b'overlay\n', b'overlay\r\n'))):
            hashed = fingerprint(level + script)
            expected = hashed if hashed != expected else expected ^ 0xffffffff
        if unpack_from('<I', raw, 20)[0] != expected:
            raise ValueError(f'Campaign entry does not match the current {name} level')
    return raw[52:HEADER_SIZE]


def rating_entry(slot, index):
    """Read the optional rating attached to a version 2 campaign test save."""
    raw = slot.read_bytes()
    record = slot.with_suffix('.sav.rating').read_bytes()
    if (len(raw) < HEADER_SIZE+12 or unpack_from('<4I', raw) != (0x504d0002, index, 0, 0) or
            len(raw) != HEADER_SIZE + 8*unpack_from('<I', raw, 16)[0] + 4 or
            unpack_from('<I', raw, len(raw)-4)[0] != (fingerprint(raw[:HEADER_SIZE]) ^ fingerprint(raw[HEADER_SIZE:-4])) or
            len(record) != 124 or not raw[HEADER_SIZE+7] or
            unpack_from('<2I', record) != (0x52540001, raw[HEADER_SIZE+7]) or
            record[8:12] != raw[-4:] or unpack_from('<I', record, 16)[0] != index or
            unpack_from('<I', record, 120)[0] != fingerprint(record[:120])):
        raise ValueError(f'Bad campaign rating for {CAMPAIGN[index]}')
    return record[12:120]


def defeat_args(target):
    return ['--require-defeat', *map(str, target[:3])]


def verify_defeat(target, log, finish):
    actor, script, label, health = target
    death = re.search(rf'^Defeated actor {actor} script {script} label {label}: '
                      rf'health {health} at tick (\d+) to (-?\d+) at tick (\d+)$', log, re.M)
    if not death or int(death[2]) > 0 or not 0 < int(death[1]) < int(death[3]) <= finish:
        raise ValueError(f'Missing live actor and scripted defeat for spawn {actor}')
    print('  ', death[0], flush=True)


def play_route(root, level, route, carry, history, transition, entries):
    """Verify one win without counting alternate routes in the campaign record."""
    index = CAMPAIGN.index(level)
    inputs = route + '_story' if route in CARRIED_ROUTES and carry is not None else route
    cmd = [str(root / EXE), level, '--route', f'native/routes/{inputs}.txt']
    if carry is not None:
        cmd.extend(('--carry=' + carry.hex(), '--rating=' + history.hex()))
    if level in DEFEATS:
        cmd.extend(defeat_args(DEFEATS[level]))
    if transition:
        cmd.append('--test-transition')
    source = 'built' if level in PACKED_CAMPAIGN else 'extracted'
    path = f'modding/{source}/{level}.LVL'
    script = root / 'modding/built' / (level + '.MIS')
    print(route, 'LVL', sha256(root / path), 'MIS', sha256(script) if script.exists() else 'none',
          'route', sha256(root / cmd[3]), flush=True)
    result = subprocess.run(cmd, cwd=root, env=benchmark_env(), timeout=240,
                            text=True, errors='replace', stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    log = result.stdout
    if entries is not None:
        with (entries / (route+'.log')).open('x', encoding='utf-8') as out:
            out.write(log)
    win = re.search(rf'^Route won {level} at tick (\d+) health ([1-9]\d*)$', log, re.M)
    print(route, 'exit', result.returncode, win[0] if win else 'no win', flush=True)
    if (result.returncode or not win or f'Loading {path}' not in log[:win.start()] or
            (level in AUTHORS and f'Mission {level}:' not in log[:win.start()]) or
            'Mechanics test:' in log or 'back to the checkpoint' in log or
            'EU disc image unavailable' in log or 'Failed line ' in log or
            (index and f'Campaign entry {index} ' not in log[:win.start()])):
        raise RuntimeError(log[-2200:])
    if level in DEFEATS:
        verify_defeat(DEFEATS[level], log[:win.start()], int(win[1]))
    return log[:win.start()], int(win[1]), log[win.end():]


def play(root, levels, entries=None):
    from check_campaign_missions import verify_encounter

    slot = root / EXE.with_name('menu-test.sav')
    carry = history = None
    times = []
    for index, level in enumerate(levels):
        advance = index + 1 < len(levels)
        if advance:
            slot.unlink(missing_ok=True)
            slot.with_suffix('.sav.rating').unlink(missing_ok=True)
        log, tick, after = play_route(root, level, level, carry, history, advance or level == CAMPAIGN[-1], entries)
        if level in ('RACE', 'MAUL', 'BIGCITY', 'FINAL'):
            verify_encounter(level, log, connected=True)
            print('  ', level, 'encounter passed with carried inventory', flush=True)
        times.append(tick // 30)
        if level == CAMPAIGN[-1]:
            for message in (f'Campaign rating 9 seconds {sum(times)}\n',
                            'Credits returned to a fresh FEDSHIP title', 'Campaign ending returned to title'):
                if message not in after:
                    raise RuntimeError(f'Missing {message!r} after FINAL\n{after[-1600:]}')
            if entries is not None:
                with (entries / 'rating.bmp').open('xb') as out:
                    out.write((root / EXE.with_name('rating.bmp')).read_bytes())
            print(f'   Credits, rating 9 ({sum(times)} seconds), title and new game passed', flush=True)
            direct, _, _ = play_route(root, level, 'FINAL-bypass', carry, history, False, entries)
            if 'Switch pair charge ground' in direct or 'Mission FINAL: 9 pieces, 2 switches, 4 rules' not in direct:
                raise RuntimeError('The direct route must leave the installed generator alone')
            print('   Direct route won without using the generator', flush=True)
        if advance:
            for message in (f'Campaign entry {index+1} ', 'Restored 100 ticks:',
                            'Restart matched saved campaign entry', 'Campaign transition, save and replay passed'):
                if message not in after:
                    raise RuntimeError(f'Missing {message!r} after {level}\n{after[-1600:]}')
            carry = entry(slot, index+1, check_level=True)
            # CampaignCarry: destination, four 76-byte players, then GameFlags.
            # Test new handoffs here; old entry saves can contain active turns.
            if carry[4 + 4*76 + 970//8] & 0x0c:
                raise RuntimeError(f'Rifle firing turn carried over from {level}')
            history = rating_entry(slot, index+1)
            skills = [min(9, 4+i) for i in range(len(times))]
            empty = [0]*(len(CAMPAIGN)-len(times))
            # These routes never die. The isolated replay probe must not
            # inflate the load count in the carried campaign.
            if history != pack('<27I', 0, index+1, min(9, 5+index), 0, 0, *times, *empty, *skills, *empty):
                raise RuntimeError(f'Wrong rating after {level}: {unpack_from("<27I", history)}')
            if entries is not None:
                for suffix in ('.sav', '.sav.rating'):
                    with (entries / (levels[index+1]+suffix)).open('xb') as out:
                        out.write(slot.with_suffix(suffix).read_bytes())
            print('  ', next(line for line in after.splitlines() if line.startswith('Campaign entry ')),
                  'save, replay and restart passed', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--through', choices=CAMPAIGN, default=CAMPAIGN[-1])
    parser.add_argument('--entries', type=Path, help='new directory for verified transition test saves')
    args = parser.parse_args()
    levels = CAMPAIGN[:CAMPAIGN.index(args.through)+1]
    with TemporaryDirectory(dir='native/build', prefix='story-') as tmp:
        root = Path(tmp).resolve()
        snapshot(root, levels)
        if args.entries is not None:
            args.entries.mkdir(mode=0o700)
        play(root, levels, args.entries)
