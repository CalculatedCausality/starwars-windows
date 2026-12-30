"""Play both Base patrols with ordinary health and the EU disc mix.

From the project root in WSL:
  nice -n 10 python3 -IB modding/tools/check_spiders.py [--clips NEW_DIRECTORY]
"""
import argparse
from collections import namedtuple
from pathlib import Path
import re
from struct import pack_into, unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_bridge_collapse import editor_copy, prepare as garden_assets, require
from check_dialogue_play import DISC, SAVE
from check_population import EXE, benchmark_env, sha256, snapshot
from check_ship_lifts import prepare as ship_assets
from check_story import CAMPAIGN, HEADER_SIZE, fingerprint
from level import Level

Patrol = namedtuple('Patrol', 'name actor script turn weapon first last')
PATROLS = (Patrol('FEDSHIP', 131, 56, 4, 2, 7701, 8060),
           Patrol('GARDEN', 193, 70, 5, 0, 681, 1040))
Pose = namedtuple('Pose', 'tick actor x y z yaw hp label anim px py pz health')
SPEECH = {
    'FEDSHIP': [27, 540, 28, 541, 29, 542, 543, 1429, 1425, 2276, 516, 2276,
                2275, 2273, 2271, 226, 2271, 533, 533, 534],
    'GARDEN': [545, 546, 1261, 547, 1260],
}


def patrol_route(name):
    # Keep the normal campaign routes intact. The ship's older approach
    # spends most of the player's health before getting on the lift.
    lines = Path(f'native/routes/{name}.txt').read_text(encoding='ascii').splitlines()
    if name == 'FEDSHIP':
        lines[63] = '0 0 0 12 E'
        lines[66:68] = ['0 0 0 1 A', '0 0 0 10 S']
        lines[75] = '2176 6528 90 160 RKA'
        lines[70:78] = [s+'TG' for s in lines[70:78]]  # Observe all three launches.
        lines[96:96] = ['131 1010 0 300 RCT', '0 0 0 45 -']
    else:
        lines[7:7] = ['-8640 -6910 120 200 RK', '193 307 0 360 RCT', '0 0 0 42 -']
    return '\n'.join(lines)+'\n'


def originals(root, name):
    level = Level((root/DISC/f'{name}.LVL').read_bytes())
    actors = {a['id']: a['script'] for a in level.actors if a['name'] == 'drdfitr'}
    if name == 'FEDSHIP':
        require(actors == {32: 25, 33: 26, 34: 27, **dict.fromkeys((64, 65, 81, 82, 101, 102), 31)},
                'launch or flyby scripts changed')
    else:
        at = level.actors[151]['at']
        require(actors == {151: 55} and level.g[at+32:at+34] == bytes((15, 16))
                and level.g[at+36] == 152 and level.actors[152]['script'] == 56,
                'Garden wreck triggers or linked actor changed')


def play(root, *args):
    env = benchmark_env()
    env.update(TPM_SPIDER_TRACE='1', TPM_BREAK_TRACE='1')
    env['WSLENV'] += ':TPM_SPIDER_TRACE/w:TPM_BREAK_TRACE/w'
    result = subprocess.run([str((root/EXE).resolve()), *args], cwd=root, env=env,
                            capture_output=True, text=True, errors='replace', timeout=180)
    log = result.stdout+result.stderr
    require(not result.returncode and 'Mechanics test:' not in log,
            f'{args} exit {result.returncode}\n{log[-900:]}')
    require('EU disc image unavailable' not in log and
            re.search(r'non-silent blocks [1-9]\d*/[1-9]\d*/[1-9]\d*', log),
            f'{args}: missing music, speech or effects\n{log[-400:]}')
    return log.splitlines()


def launches(lines):
    for actor in (32, 33, 34):
        rows = [s.split() for s in lines if s.startswith(f'Actor {actor} ')]
        anim = [int(r[14]) for r in rows]
        sequence = iter(anim)
        require(all(n in sequence for n in (0, 1, 3, 6, 7))
                and int(rows[0][3]) > 5000 and int(rows[-1][3]) < 0
                and all(int(r[6]) == 100 for r in rows), f'launch {actor}: {anim}')


def fight(p, lines):
    require([s for s in lines if s.startswith('Spider post ')] ==
            [f'Spider post {p.actor} script {p.script} model drdfitr.baf'], 'wrong patrol')
    require([int(s.split()[1][:-1]) for s in lines if s.startswith('Speech ')] == SPEECH[p.name],
            f'{p.name}: original speech changed')
    if p.name == 'FEDSHIP':
        launches(lines)
    poses = [Pose(*map(int, re.findall(r'-?\d+', s))) for s in lines if re.match(r'Spider \d+ ', s)]
    require(poses and all(a.actor == p.actor and a.tick == poses[0].tick+i
                          for i, a in enumerate(poses)), 'missing or repeated patrol')
    start, end = poses[0], poses[-1]
    require(start.hp == 12 and start.anim == 1 and end.y > start.y and start.yaw != end.yaw
            and end.hp <= 0 and end.label == 3 and 0 < end.health < start.health
            and any(0 < a.hp < 12 for a in poses), 'movement, hit, player damage or death missing')
    sequence = iter(a.anim for a in poses)
    require(all(anim in sequence for anim in (1, 3, p.turn, 8, 2)), 'missing animation')
    killed = next(a.tick for a in poses if a.label == 3)
    bolts = [s.split() for s in lines if s.startswith('Spider bolt ')]
    require(bolts and all(b[3:7] == ['kind', '13', 'side', '2'] and
                          start.tick < int(b[2]) < killed for b in bolts), 'wrong patrol fire')
    require(int(bolts[0][2]) >= next(a.tick for a in poses if a.anim == 8)+8, 'no aiming delay')
    require(any(s.startswith('Trace ') and start.tick < int(s.split()[1]) < killed
                and lines[i+1].startswith(f'Weapon {p.weapon} ammo ') for i, s in enumerate(lines)),
            'wrong player weapon')
    require(f'Defeated actor {p.actor} script {p.script} label 3: health 12 at tick {start.tick} '
            f'to {end.hp} at tick {killed}' in lines, 'missing defeat witness')
    require(sum(s.startswith(f'Break {end.tick} actor {p.actor} drdfitr.baf parts 17 ') for s in lines) == 1
            and any(f' from {end.tick} flat 0/17 moving 1 ' in s for s in lines)
            and any(f' from {end.tick} flat 17/17 moving 0 ' in s for s in lines), 'incomplete breakup')
    win = next(s for s in lines if s.startswith(f'Route won {p.name} '))
    require(p.first < start.tick < killed < end.tick < p.last < int(win.split()[5])
            and int(win.split()[-1]) > 0, f'fight outside clip or no win: {win}')
    print(f'{win}; woke {start.tick}, defeated {killed}, broke apart {end.tick}', flush=True)
    return start.tick


def replay(root, p, args, wake):
    # During deployment the stationary droid has not touched the player.
    # Model an old replay at that point by removing just its activation
    # and the extra actor from the private fixture's expected actor count.
    tick = wake+56
    slot = root/SAVE
    saved = play(root, *args, '--route-frame', str(tick), '--test-route-save')
    raw = slot.read_bytes()

    def check_file(data, count, activation):
        require(len(data) == HEADER_SIZE+8*count+4 and unpack_from('<5I', data) ==
                (0x504d0002, CAMPAIGN.index(p.name), 1, 0, count), 'incorrect save header')
        require([i+1 for i, b in enumerate(data[HEADER_SIZE+6:-4:8]) if b & 2] == [activation],
                'expected a single patrol activation')

    def trace(lines):
        return [s for s in lines if s.startswith(('Spider ', 'Speech ', 'Break '))]

    check_file(raw, tick, wake)
    require(f'Saved route at tick {tick}' in saved, 'missing save')
    for legacy in (False, True):
        data = bytearray(raw)
        if legacy:
            data[HEADER_SIZE+(wake-1)*8+6] &= ~2
            pack_into('<i', data, 36, unpack_from('<i', data, 36)[0]-1)
            pack_into('<I', data, len(data)-4, fingerprint(data[:HEADER_SIZE]) ^ fingerprint(data[HEADER_SIZE:-4]))
            slot.write_bytes(data)
        live = play(root, '--test-resume')
        require(any(s.startswith(f'Restored {tick} ticks:') for s in live)
                and f'Resaved {tick+100} ticks' in live, 'resume failed')
        activation = tick+1 if legacy else wake
        require(next(s for s in live if re.match(r'Spider \d+ ', s)).startswith(f'Spider {activation} '),
                'patrol appeared at the wrong tick')
        if not legacy:
            require(trace(live)[:len(trace(saved))] == trace(saved), 'deployment replay changed')
        more = slot.read_bytes()
        check_file(more, tick+100, activation)
        # The first input's pad byte stores the new rating tag.
        require(more[52:HEADER_SIZE+7] == data[52:HEADER_SIZE+7] and
                more[HEADER_SIZE+8:len(data)-4] == data[HEADER_SIZE+8:-4], 'old inputs changed')
        loaded = play(root, '--test-load')
        require(any(s.startswith(f'Restored {tick+100} ticks:') for s in loaded)
                and trace(loaded) == trace(live) and slot.read_bytes() == more, 'reload differs')


def check(root, clips=None):
    print('level.exe SHA256:', sha256(root/EXE), flush=True)
    for p in PATROLS:
        originals(root, p.name)
        route = root/f'{p.name}.txt'
        route.write_text(patrol_route(p.name), encoding='ascii')
        args = [p.name, '--original', '--route', route.name]
        lines = play(root, *args, '--require-defeat', str(p.actor), str(p.script), '3')
        wake = fight(p, lines)
        replay(root, p, args, wake)
        saved = (root/SAVE).read_bytes()
        # Let the introductory conversation finish and the first effects
        # play, stopping before a route could target the Base-only actor.
        stop = '1600' if p.name == 'FEDSHIP' else '860'
        for edition, edited in (('Base', True), ('Expanded', False), ('Expanded', True)):
            options = ['--original'] if edition == 'Base' else []
            if edited:
                editor_copy(root, edition, p.name)
                options.append('--play-edited')
            other = play(root, p.name, *options, '--route', route.name, '--route-frame', stop)
            require(any(s.startswith(f'Frame {stop} ') for s in other)
                    and (f'Playing edited {edition} {p.name}' in other) == edited
                    and any(s.startswith(f'Mission {p.name}:') for s in other) == (edition == 'Expanded')
                    and not any(s.startswith('Spider ') for s in other)
                    and (root/SAVE).read_bytes() == saved, f'{edition} edited={edited}: isolation')
        print(f'{p.name}: current and legacy inputs, reload, Expanded and editor passed', flush=True)
        if clips:
            from record_route import record
            require(sha256(EXE) == sha256(root/EXE), 'build changed before recording')
            record(p.name, route, p.first, p.last, clips/f'{p.name}.mp4', original=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--clips', type=Path)
    options = parser.parse_args()
    if options.clips:
        options.clips.mkdir(parents=True)
    with TemporaryDirectory(dir='native/build', prefix='spiders-') as tmp:
        folder = Path(tmp)
        snapshot(folder)
        garden_assets(folder)
        ship_assets(folder)
        check(folder, options.clips)
