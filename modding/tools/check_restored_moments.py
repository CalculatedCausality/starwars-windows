"""TMPDIR=/tmp/opencode nice -n 12 python3 -IB modding/tools/check_restored_moments.py /path/to/repo

Linux host check. Only the temporary executable goes to disk. The native
interpreter reads expanded script records from the generated LVL in memory.
"""
from collections import defaultdict
from hashlib import sha256
import math
from pathlib import Path
from struct import pack, pack_into, unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
from level import Level as Records
from restored_moments import restore_bigcity, restore_finale
from scripts import Level, OPS


# Deterministic outputs for the near crossing and story shot.
APPROVED = {
    restore_bigcity: '5670edb7f2ebdd61972e5069da1268a30c9125d4d74cc7c1a8b8a05a2033d60b',
    restore_finale: '93880255757471e7db56410230658e24194792f6df76c8bcbc4cbad20bc5ae07',
}
CAPTIONS = {224: 'Qui-Gon is now one with the Force.',
            225: 'I must honor his memory by teaching Anakin.'}
MS = {224: 1788, 225: 2438}


def durations(exe):
    ticks = []
    for key in range(2624):
        size, = unpack_from('<I', exe, 0x627d8 + 8 * key)
        assert size and not size % 2048
        frames = size // 16 * 28
        if key in MS:
            assert round(frames * 1000 / 22050) == MS[key]
        ticks.append(math.ceil(frames * 30 / 22050))
    return ticks


def verify(data, author):
    out = author(data)
    assert out == author(data)
    assert sha256(out).hexdigest() == APPROVED[author]
    for wrong in (data[:-1], data[:-1] + bytes([data[-1] ^ 1]), out):
        try:
            author(wrong)
        except ValueError:
            continue
        raise AssertionError('accepted wrong source')

    old, new = Level(data), Level(out)
    fly = author is restore_bigcity
    extra = [] if fly else [224, 225]
    hooks = {74: {16: 38}} if fly else {88: {120: 11}, 130: {79: 5}}
    assert len(new.scripts) == len(old.scripts) + fly <= 256
    assert len(new.spawns) == len(old.spawns) + fly <= 256
    assert new.spawns[:len(old.spawns)] == old.spawns
    assert len(out) % 4 == 0

    # Compare all original bytes including padding and unrecognised tables.
    restored = bytearray(out[:len(data)])
    if extra:
        restored[8:20] = data[8:20]
    if fly:
        for word in (8, 9, 83, 84):
            restored[4*word:4*word+4] = data[4*word:4*word+4]
        ref = old.spawns[49] + 0x2e
        assert data[ref] == 0 and out[ref] == 201
        restored[ref] = 0
    else:
        for script in hooks:
            p = old.h[9] + 4 * script
            restored[p:p+4] = data[p:p+4]
    assert restored == data
    for i, p in enumerate(old.scripts):
        if i not in hooks:
            assert new.scripts[i] == p and new.steps(i) == old.steps(i)
            continue
        before, labels = old.steps(i)
        after, updated = new.steps(i)
        assert updated[:len(labels)] == labels
        assert all(after[j][2] == 1 for j in updated)
        for j, label in hooks[i].items():
            if not fly:
                assert before[j][2:] == (54, [1, 0, 0])
                before[j+1] = (j+1, 255, 9, [0])
            before[j] = (j, 255, 2, [label])
        assert before == after[:len(before)]
        for pc, branch, op, args in after[len(before):]:
            assert op in OPS
            if branch != 255:
                assert 0 < branch and pc + branch < len(after)
            if op == 2:
                assert 0 <= args[0] < len(updated)
    records = Records(out)
    assert records.texts()[:old.h[2]] == Records(data).texts()
    added = records.texts()[old.h[2]:]
    assert [(k, text.replace('\r', ' ')) for k, text in added] == [(k, CAPTIONS[k]) for k in extra]
    assert all(len(row) <= 53 for _, text in added for row in text.split('\r'))
    assert out[new.h[3]:new.h[3]+4*old.h[2]] == data[old.h[3]:old.h[3]+4*old.h[2]]
    for i, (_, text) in enumerate(records.texts()):
        q, = unpack_from('<H', out, new.h[3] + 4*i + 2)
        assert q + 2 + len(text) <= 65535
        assert out[new.h[4] + q] == 1 + text.count('\r')
    for a in records.actors:
        assert a['script'] < len(new.scripts) and a['model'] < new.h[6]
        assert a['at'] + 100 + 8*a['way'] <= len(out)
    print(len(data), '->', len(out), 'bytes;', len(new.scripts), 'scripts;',
          len(new.spawns), 'actors;', len(new.texts), 'lines; approved bytes match')
    return new


def projected(level, x, y, z):
    """Nominal camera 8 after settling. Check the 320x180 crop, not occlusion."""
    px, py, pz = unpack_from('<3h', level.b, 44)
    facing, = unpack_from('<h', level.b, 54)
    flags, up, around, side, offset, height, _ = unpack_from('<I6h', level.b, 76+16*8)
    assert flags == side == 0
    yaw = -(facing + around) * math.tau/4096
    pitch = up * math.tau/4096
    dx, dy, dz = x-px, y-py, z-pz-height
    ahead = dx*math.sin(yaw) + dy*math.cos(yaw)
    ahead -= offset*math.cos(pitch)
    depth = ahead*math.cos(pitch) + dz*math.sin(pitch)
    assert 0 < depth < 4096  # in front of camera 8, on the near side of the pad
    return (256*(dx*math.cos(yaw) - dy*math.sin(yaw))/depth,
            256*(dz*math.cos(pitch) - ahead*math.sin(pitch))/depth)


def build(binary):
    modules = ['actor_lifecycle', 'actor_conditions', 'player_actions', 'actor_movement']
    subprocess.run([
        'cc', '-DM2CTX', '-DNON_MATCHING', '-std=c11', '-O1', '-no-pie',
        '-fwrapv', '-fno-strict-aliasing', '-ffunction-sections', '-fdata-sections',
        '-Wl,--gc-sections,--wrap=beginOrRefreshDialogLine', '-fno-builtin',
        '-Wno-pointer-to-int-cast', '-Inative', '-Inative/include',
        Path(__file__).with_suffix('.c'), *(f'native/clones/{m}.c' for m in modules),
        '-lm', '-o', binary], cwd=TOOLS.parents[1], check=True)


def events(trace):
    out = defaultdict(list)
    for row in trace.splitlines():
        key, *fields = row.split()
        out[key].append(tuple(map(int, fields)))
    return out


def flight(level, e, mode):
    assert e['line'] == [(838, 50, 8)]
    assert all(sound == 377 for sound, _ in e['sound'])
    assert not (e['shot'] or e['draw'] or e['break'])
    assert [a for _, _, op, a in level.steps(121)[0] if op == 27] == [[0]]*3
    if mode == 'full':
        assert e['full'] == [(1,), (1,)] and not e['at']
        return
    end = {'cancel': 9, 'stuck': 51}.get(mode, 49)
    assert e['defer'] == [(201, end)] and e['remove'] == [(201, end+1)]
    assert [row[0] for row in e['at']] == list(range(2, end+2))
    assert all(row[-1] == 8 for row in e['at'])
    if mode != 'normal':
        return
    records = Records(level.b)
    a = records.actors[201]
    assert (a['model'], a['script'], a['flags'], a['way']) == (37, 121, 0x800, 2)
    p = a['at']
    assert level.b[p+5] == 5 and level.b[p+24] == 0 and not level.b[p+96]
    start, target = records.waypoints(201)
    assert a['pos'] == start and math.dist(target, e['at'][-1][1:4]) <= 258
    path = [projected(level, *row[1:4]) for row in e['at'][:-2]]
    assert path[0][0] < -160 and path[-1][0] > 160
    assert all(left[0] < right[0] for left, right in zip(path, path[1:]))
    assert all(abs(v) < 90 for u, v in path if abs(u) <= 160)


def compare(stock, restored, scene, mode):
    assert stock['denied'] == restored['denied'] and stock['other'] == restored['other']
    assert [row for row in restored['line'] if row[0] not in CAPTIONS] == stock['line']
    if scene == 'flight':
        assert stock['line'] == restored['line'] and not stock['at']
        return
    played = [(key, t, length) for key, t, length in restored['play'] if key in CAPTIONS]
    if mode == 'full':
        assert stock['full'] == restored['full'] == [(98,), (98,)]
        assert stock['result'] == restored['result'] == [(2, 2400)]
        assert not stock['win'] and not restored['win'] and not played
        return
    expected = [224, 225]
    if mode in ('busy', 'race', 'atLine', 'speech', 'missing', 'muted', 'skip'):
        expected = []
    elif mode in ('second', 'race2', 'speech2', 'missing2', 'cut1'):
        expected = [224]
    assert [k for k, _, _ in played] == expected, (mode, played)
    assert restored['result'] == [(3, 2400)] and len(restored['win']) == 1
    assert restored['bound'] == stock['bound'] and len(restored['bound']) == 1
    assert restored['deathEnd'][:1] == stock['deathEnd'][:1]
    assert all(cam == (14 if key in CAPTIONS else 15) for key, _, cam in restored['line'][3:])
    if mode == 'together':
        assert restored['boss'] == [(72, 3)] and restored['fallen'] == [(72,)]
    if mode == 'busy':
        assert restored['denied'] == [(1687,)] and stock['win'][0] == (1689,)
    if mode in ('missing', 'missing2'):
        assert restored['missing'] == [(224 if mode == 'missing' else 225,)]
    original, = stock['win'][0]
    end, = restored['win'][0]
    if played:
        assert played[0][1] == restored['deathEnd'][0][0]+5+(mode == 'reverse')
    # Do not credit the unplayed tail of a recording replaced by another
    # speaker. The 90-tick allowance includes the animation beat.
    heard = 0
    for _, start, length in played:
        until = min([end, start+length] + [t for t, _ in restored['other'] if t > start])
        heard += until-start
    extra = end-original-heard
    assert 0 <= extra <= 90, (mode, original, heard, end)
    if mode in ('cut1', 'cut2'):
        cut, completion = restored['other'][0]
        assert cut == played[-1][1]+1 < end < completion
        assert end-cut <= 90
    if mode in ('busy', 'skip', 'muted', 'speech'):
        assert end == original
    print('Final', mode, original, '->', end, 'heard', heard, 'extra', extra)


def guards(level):
    # Obi-Wan shares the player's body, so even radius zero can match in
    # that scene. Check the encoded thresholds as well as the live NEARs.
    for script, first, expected in (
        (88, 124, [[0, 2, 32767]]),
        (130, 83, [[0, 2, 32767]]*3),
    ):
        assert [a for _, _, op, a in level.steps(script)[0][first:] if op == 5] == expected


def mutate(level, script, pc, operand, old, new):
    """Change a single encoded operand in a private copy, then decode it again."""
    data = bytearray(level.b)
    base = level.scripts[script]
    pos = base+14+4*pc
    if not data[pos-1] & 128:
        pos = unpack_from('<I', data, base+8)[0] + 2*(unpack_from('<H', data, pos)[0]+operand)
    else:
        assert operand == 0
    assert unpack_from('<h', data, pos)[0] == old
    pack_into('<h', data, pos, new)
    changed = Level(bytes(data))
    assert changed.steps(script)[0][pc][3][operand] == new
    return changed


def exercise(binary, ticks, city, final):
    clock = pack('<2624H', *ticks)
    supplied = {'flight': Level(city), 'final': Level(final)}
    last = verify(final, restore_finale)

    def run(level, scene, mode='normal', death=-1):
        result = subprocess.run([binary, scene, mode, str(death)], check=True,
                                input=clock+level.b, stdout=subprocess.PIPE, timeout=10)
        trace = result.stdout.decode()
        if death >= 0:
            loss, trace = trace.split('restart\n')
            return events(loss), events(trace)
        return events(trace)

    def pair(level, scene, mode='normal'):
        stock = run(supplied[scene], scene, mode)
        restored = run(level, scene, mode)
        compare(stock, restored, scene, mode)
        return restored

    assert restore_bigcity(city, flyby=False) == city
    landing = verify(city, restore_bigcity)
    for mode in ('normal', 'cancel', 'stuck', 'full'):
        flight(landing, pair(landing, 'flight', mode), mode)
    guards(last)
    normal = pair(last, 'final')
    for death in [1689, *(t for key, t, _ in normal['line'] if key in CAPTIONS), normal['win'][0][0]]:
        stock_loss, stock_restart = run(supplied['final'], 'final', death=death)
        loss, restarted = run(last, 'final', death=death)
        assert loss['loss'] == stock_loss['loss'] and len(loss['loss']) == 1
        assert loss['result'] == [(5, 2400)] and not loss['win']
        assert all(t < death for _, t, _ in loss['line'])
        compare(stock_restart, restarted, 'final', 'normal')
        assert restarted == normal
    for mode in ('reverse', 'together', 'full', 'busy', 'second', 'race', 'atLine', 'race2',
                 'speech', 'speech2', 'cut1', 'cut2', 'missing', 'missing2', 'skip', 'muted'):
        pair(last, 'final', mode)
    print('C comparisons passed. FINAL failed spawn: neither version wins within 2400 ticks.')

    for pc, mode in [(4, 'cancel'), (8, 'stuck'), (12, 'normal')]:
        changed = mutate(landing, 121, pc, 0, 0, 4)
        e = run(changed, 'flight', mode)
        assert len(e['draw']) == 3 and len(e['shot']) == 1
        try:
            flight(changed, e, mode)
        except AssertionError:
            continue
        raise AssertionError(f'accepted explosive DIE at {pc}')
    for args in [(88, 106, 2, 1024, 0), (130, 69, 0, 759, 761),
                 (130, 116, 0, 1, 8)]:
        e = run(mutate(last, *args), 'final')
        assert not e['win'] and e['result'] == [(2, 2400)], args
    for script, pc in [(88, 126), (130, 87)]:
        early = run(mutate(last, script, pc, 0, 760, 761), 'final')
        assert early['win'][0] < normal['win'][0]
    zero = mutate(last, 130, 122, 2, 32767, 0)
    try:
        guards(zero)
    except AssertionError:
        pass
    else:
        raise AssertionError('accepted zero-radius player guard')
    repeated = run(mutate(last, 130, 115, 0, 9, 8), 'final')
    assert len(repeated['win']) > 150
    print('Rejected 10 mutations: three DIE sites, two radii, 759, both ends of 760,',
          'absent and repeated victory')


def main(root):
    if not __debug__:
        raise RuntimeError('Run with assertions enabled')
    ticks = durations((root/'disc/SLES_020.34').read_bytes())
    city = (root/'modding/extracted/BIGCITY.LVL').read_bytes()
    last = (root/'modding/extracted/FINAL.LVL').read_bytes()
    with TemporaryDirectory() as directory:
        binary = Path(directory)/'moments'
        build(binary)
        exercise(binary, ticks, city, last)


if __name__ == '__main__':
    main(Path(sys.argv[1]) if len(sys.argv) > 1 else TOOLS.parents[1])
