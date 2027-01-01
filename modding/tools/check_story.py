"""Play connected campaign routes with the real state from each Windows handoff.

Run from the repository root. The executable, packed resources and test save
live in a temporary fixture. Use --through LEVEL to stop after a particular win.
--entries DIR keeps each verified handoff, the route logs and the adjusted
ASSAULT inputs for record_route.py.
"""
import argparse
import hashlib
from pathlib import Path
import re
from shutil import copyfile
from struct import pack, unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from save_version import SAVE_VERSION
from benchmark_native import pack_files, sha256
from check_menu_load import fingerprint
from check_population import EXE, benchmark_env
from level_names import CAMPAIGN
from native_fixture import ASSETS, PROJECT, installed_level, stage_assets, world_data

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


def snapshot(root, levels):
    references = {path.relative_to(Path.cwd()) for level in levels for path in pack_files(level)}
    for level in levels:
        if level in CAMPAIGN:
            for ext in ('LVL', 'VRJ', 'VRM'):
                if Path('modding/extracted', f'{level}.{ext}') not in references:
                    raise ValueError(f'Missing Base file {level}.{ext}')
    stage_assets(root, audio=True)
    sources = {EXE}
    sources.update(Path('native/routes') / f'{level}.txt' for level in levels)
    for src in sorted(sources):
        dst = root / src
        dst.parent.mkdir(parents=True, exist_ok=True)
        copyfile(src, dst)
    digest = sha256(root / EXE)
    if EXE.with_suffix('.exe.sha256').read_text().split() != [digest, 'build/level.exe']:
        raise ValueError('Build receipt does not match the executable')
    print('Native build:', digest, flush=True)


def entry(slot, index, *, check_level=False, level_data=None, current=False):
    # The child saved after playing 100 ticks. Resume testing from that
    # level's entry, not the child's later position or remaining inventory.
    if not 0 < index < len(CAMPAIGN):
        raise ValueError('Expected a campaign destination after FEDSHIP')
    with slot.open('rb') as src:
        raw = src.read(ENTRY_SIZE + 1)
    # record_route can still use archived v2 entrances. New handoffs must
    # come from today's writer.
    versions = (SAVE_VERSION,) if current else (0x504d0002, SAVE_VERSION)
    if (len(raw) != ENTRY_SIZE or unpack_from('<I', raw)[0] not in versions or
            unpack_from('<4I', raw, 4) != (index, 1, 0, 100) or
            unpack_from('<I', raw, 52)[0] != index or
            unpack_from('<I', raw, len(raw)-4)[0] != (fingerprint(raw[:HEADER_SIZE]) ^ fingerprint(raw[HEADER_SIZE:-4]))):
        raise ValueError(f'Bad campaign test save for {CAMPAIGN[index]}')
    if check_level or level_data is not None:
        name = CAMPAIGN[index]
        if level_data is None:
            # Standalone checks against a loose, supplied level.
            files = {p.suffix: p for p in pack_files(name)}
            if '.LVL' not in files:
                raise ValueError(f'Missing level file for {name}')
            level_data = files['.LVL'].read_bytes()
        expected = fingerprint(level_data)
        if unpack_from('<I', raw, 20)[0] != expected:
            raise ValueError(f'Campaign entry does not match the current {name} level')
    return raw[52:HEADER_SIZE]


def rating_entry(slot, index):
    """Read the optional rating attached to the campaign test save."""
    raw = slot.read_bytes()
    record = slot.with_suffix('.sav.rating').read_bytes()
    if (len(raw) < HEADER_SIZE+12 or unpack_from('<I', raw)[0] not in (0x504d0002, SAVE_VERSION) or
            unpack_from('<3I', raw, 4) != (index, 1, 0) or
            len(raw) != HEADER_SIZE + 8*unpack_from('<I', raw, 16)[0] + 4 or
            unpack_from('<I', raw, len(raw)-4)[0] != (fingerprint(raw[:HEADER_SIZE]) ^ fingerprint(raw[HEADER_SIZE:-4])) or
            len(record) != 124 or not raw[HEADER_SIZE+7] or
            unpack_from('<2I', record) != (0x52540001, raw[HEADER_SIZE+7]) or
            record[8:12] != raw[-4:] or unpack_from('<H', record, 16)[0] != index or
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


def carried_assault(route):
    # Obi-Wan reaches the first duel with the health he had leaving Theed.
    # Picking up the medpack changes his approach and the escort timing.
    # Keep the rest of the inputs shared with the level-select run.
    lines = route.read_text(encoding='ascii').splitlines()
    first = lines.index('164 395 300 2400 C')
    lines[first-1:first+1] = ['0 0 0 55 B', '164 415 300 2400 C']
    lines[lines.index('0 0 0 155 -', first)] = '0 0 0 322 -'
    turn = lines.index('-13300 4664 125 180 RK')
    reply = lines.index('0 0 0 1 D', turn)
    lines[turn:reply] = ['-12961 4664 125 180 RK', '0 0 0 55 -']
    second = lines.index('167 395 200 2800 C')
    lines[second-3:second] = ['0 0 0 450 -', '-10112 -11802 95 1000 RKA', '0 0 0 30 B']
    return ('\n'.join(lines) + '\n').encode('ascii')


def verify_vine(log):
    """Follow the east edge of the SWAMP vine across the cell joins."""
    frames = [tuple(map(int, line.split()[1:])) for line in log.splitlines() if line.startswith('Grip ')]
    start = next((i for i, (_, x, y, _, _, hang, anim, _) in enumerate(frames)
                  if hang and anim == 51 and x == -10783 and 8448 <= y < 8704), None)
    if start is None:
        raise ValueError('Missed the SWAMP vine')
    previous, _, last_y, *_ = frames[start]
    for tick, x, y, z, angle, hang, anim, stick in frames[start+1:]:
        if tick != previous+1:
            break
        if not hang:
            if anim == 53 and last_y == y == 9854:
                print(f'   SWAMP vine: grabbed at {frames[start][0]}, climbed at {tick}', flush=True)
                return
            break
        if ((x, z, angle, anim, stick) != (-10783, -26611, 1024, 52, -4096)
                or not 0 <= y-last_y <= 5):
            raise ValueError(f'Lost alignment on the vine at tick {tick}')
        previous, last_y = tick, y
    raise ValueError('Did not climb from the far end of the SWAMP vine')


def play_route(root, level, carry, history, transition, entries):
    """Verify one Base campaign win and return its logs and timing."""
    index = CAMPAIGN.index(level)
    path = f'modding/extracted/{level}.LVL'
    staged = installed_level(root / ASSETS / 'world.tpr', level)
    supplied = (PROJECT / path).read_bytes()
    if staged != supplied and staged != world_data.campaign_level(level, supplied):
        raise ValueError(f'Staged world.tpr differs from {path}')
    cmd = [str(root / EXE), level, '--route', f'native/routes/{level}.txt']
    if carry is not None:
        if level == 'ASSAULT':
            route = carried_assault(root / cmd[3])
            cmd[3] = 'ASSAULT.txt'
            (root / cmd[3]).write_bytes(route)
            if entries is not None:
                with (entries / cmd[3]).open('xb') as out:
                    out.write(route)
        cmd.extend(('--carry=' + carry.hex(), '--rating=' + history.hex()))
    if level in DEFEATS:
        cmd.extend(defeat_args(DEFEATS[level]))
    if transition:
        cmd.append('--test-transition')
    print(level, 'LVL', hashlib.sha256(staged).hexdigest(), 'route', sha256(root / cmd[3]), flush=True)
    env = benchmark_env()
    if level == 'SWAMP':
        env['TPM_MOVER_TRACE'] = '8000:9500'
        env['WSLENV'] += ':TPM_MOVER_TRACE/w'
    result = subprocess.run(cmd, cwd=root, env=env, timeout=240,
                            text=True, errors='replace', stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    log = result.stdout
    if entries is not None:
        with (entries / (level+'.log')).open('x', encoding='utf-8') as out:
            out.write(log)
    win = re.search(rf'^Route won {level} at tick (\d+) health ([1-9]\d*)$', log, re.M)
    print(level, 'exit', result.returncode, win[0] if win else 'no win', flush=True)
    if (result.returncode or not win or f'Loading {path}' not in log[:win.start()] or
            'Loading modding/built/' in log or f'Mission {level}:' in log or
            'Mechanics test:' in log or 'back to the checkpoint' in log or
            'audio disabled' in log or 'Failed line ' in log or
            (index and f'Campaign entry {index} ' not in log[:win.start()])):
        raise RuntimeError(log[-2200:])
    if level in DEFEATS:
        verify_defeat(DEFEATS[level], log[:win.start()], int(win[1]))
    if level == 'SWAMP':
        verify_vine(log[:win.start()])
    return log[:win.start()], int(win[1]), log[win.end():]


def play(root, levels, entries=None):
    slot = root / EXE.with_name('menu-test.sav')
    carry = history = None
    times = []
    for index, level in enumerate(levels):
        advance = index + 1 < len(levels)
        if advance:
            slot.unlink(missing_ok=True)
            slot.with_suffix('.sav.rating').unlink(missing_ok=True)
        _, tick, after = play_route(root, level, carry, history, advance or level == CAMPAIGN[-1], entries)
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
        if advance:
            for message in (f'Campaign entry {index+1} ', 'Restored 100 ticks:',
                            'Restart matched saved campaign entry', 'Campaign transition, save and replay passed'):
                if message not in after:
                    raise RuntimeError(f'Missing {message!r} after {level}\n{after[-1600:]}')
            destination = installed_level(root / ASSETS / 'world.tpr', levels[index+1])
            carry = entry(slot, index+1, level_data=destination, current=True)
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
