"""Windows, from repo root: python -IB modding/tools/check_ship_saves.py [built-directory]

Check both optional paths, the original escape and old and new replay saves.
Only the private copy sees the old mission or the deliberately changed script.
"""
from hashlib import sha256
from pathlib import Path
import re
from shutil import copyfile
from struct import unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_campaign_missions import verify, verify_astromech, verify_relay
from check_menu_load import fingerprint
from check_population import EXE, benchmark_env
from check_story import DEFEATS, defeat_args, verify_defeat
from check_vent_camera import check_duct

OLD = 'b475b0393e3a254a991eb2d355d54f0ec62d63b03347e7c644ad434f9dda11bd'
FREIGHT = '57e5689596377b1b2807ca56987a76b961ee6e83806b3d7884e73207494c7e95'
GUNS = '88cfe4dab0a8c95a39a35c082b990aaad7ad960b9c3578a453a6acde97d58b74'
FREIGHT_COUNTS = 'Mission FEDSHIP: 57 pieces, 6 switches, 18 rules'
RELAY = 'Mission FEDSHIP: 9 pieces, 3 switches, 5 rules'
ROUTES = Path('native/routes')


def scripts(raw):
    overlay = raw.replace(b'\r\n', b'\n')
    assert overlay.startswith(b'overlay\nretain\n')
    sections = re.findall(rb'^retain\n(.*?)^endretain\n', overlay, re.M | re.S)
    original = b''.join(sections)
    assert len(sections) == 2 and sha256(original).hexdigest() == OLD
    assert not re.search(rb'^(?:if (?:hold|sequence) |do \d+ say )', overlay, re.M)
    # The recorder text also contains "gun log reached".
    assert len(re.findall(rb'^do \d+ log ', overlay, re.M)) == 12
    assert overlay.count(b' signal 41\n') == 1
    return original, overlay


def freight_script(overlay):
    """Undo the gun additions in memory and verify the exact 1cdbd94 fixture."""
    assert sha256(overlay).hexdigest() == GUNS
    previous = b''.join(line for line in overlay.splitlines(keepends=True)
                        if b'hangarGuns' not in line and b'gunSocket' not in line)
    previous = previous.replace(b'Lower hangar guns switched to|local control.',
                                b'Receipt confirmed by Naboo|flight control.')
    assert sha256(previous).hexdigest() == FREIGHT
    return previous


# Rejoin the original route in the vent and again at the lower lift. T and I
# only observe actors, inventory and the camera. Idle inputs set combat timing.
UPPER = """\
3850 11450 54 110 RT
3884 11072 164 120 ET
0 0 0 60 ET
3850 11894 48 100 RT
5500 11900 70 300 RTI
7400 11900 70 300 RTI
8312 11895 40 210 RTI
8560 11904 158 95 ET
0 0 0 22 ET
0 0 0 109 T
7300 11900 65 200 RTI
6770 11900 140 140 RT
""".splitlines()
LOWER = """\
3712 -2944 45 180 RT
3712 928 40 420 RT
3712 1950 60 170 RT
3712 2084 165 70 ET
0 0 0 45 ET
3712 2084 60 140 RT
3712 -2944 45 490 RT
2688 -2944 45 160 RT
""".splitlines()


def freight_route(upper, lower):
    steps = (ROUTES / 'FEDSHIP.txt').read_text(encoding='ascii').splitlines()
    if lower:
        steps[97:97] = LOWER
    if upper:
        steps[30:32] = UPPER
    return '\n'.join(steps) + '\n'


def records(log):
    return re.findall(r'^Ship log (\d+): (.+)$', log, re.M)


def check_bridge(log):
    views = [line.split() for line in log.splitlines() if line.startswith('View ')]
    check_duct(views)
    # The view reports X after the step; ground height follows the previous X.
    crossing = [v for prev, v in zip(views, views[1:])
                if 6400 <= int(prev[3]) < 6912 and prev[2] == v[2] == '36']
    assert 15 <= len(crossing) <= 21 and all(v[5] == '-22004' for v in crossing)
    under = [v for v in views if 7264 <= float(v[11]) <= 7584 and v[2] == '37']
    assert len(under) >= 9 and all(float(v[13]) < -21760 for v in under), under
    pickup = log.split('Route 40 tick ')[1].split('Route 42 tick ')[0]
    assert 'hp 43 ' in pickup and 'Actor 165 8080 11904 -22016 ' in pickup
    assert re.search(r'Route 42 tick \d+ at .* hp 68 ', log)


def check(root, built, exe=EXE):
    (root / EXE).parent.mkdir(parents=True)
    copyfile(exe, root / EXE)
    digest = sha256((root / EXE).read_bytes()).hexdigest()
    assert exe.with_suffix('.exe.sha256').read_text().split() == [digest, 'build/level.exe']
    print('Native build:', digest, flush=True)
    for asset in (Path('disc/SLES_020.34'), *(Path('modding/extracted') / n for n in
                  ('FRONT.VRM', 'TPAGE1.BTP', 'ETITLE.VRM', 'FEDSHIP.VRJ', 'FEDSHIP.VRM', 'FEDSHIP.LVL',
                   'ASSAULT.LVL', 'ASSAULT.VRM'))):
        (root / asset).parent.mkdir(parents=True, exist_ok=True)
        copyfile(asset, root / asset)
    script = root / 'modding/built/FEDSHIP.MIS'
    script.parent.mkdir(parents=True)
    original, overlay = scripts((built / script.name).read_bytes())
    level = (built / 'FEDSHIP.LVL').read_bytes()
    script.with_suffix('.LVL').write_bytes(level)
    slot = root / EXE.with_name('menu-test.sav')
    route = root / 'route.txt'

    def run(*args, expected=0, menu=False):
        env = benchmark_env()
        if menu:
            env.update(TPM_ITEM_TRACE='1', WSLENV=env['WSLENV'] + ':TPM_ITEM_TRACE/w')
        proc = subprocess.run([str(root / EXE), *args], cwd=root, env=env,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=150,
                              text=True, errors='replace',
                              creationflags=getattr(subprocess, 'BELOW_NORMAL_PRIORITY_CLASS', 0))
        if proc.returncode != expected or 'Mechanics test:' in proc.stdout or 'back to the checkpoint' in proc.stdout:
            raise RuntimeError(f'{args} exit {proc.returncode}: {proc.stdout[-1600:]}')
        return proc.stdout

    def save(tick, data, menu=False):
        log = run('FEDSHIP', '--route', route.name, '--route-frame', str(tick), '--test-route-save', menu=menu)
        assert f'Saved route at tick {tick}' in log
        saved = slot.read_bytes()
        assert unpack_from('<I', saved, 20)[0] == fingerprint(data)
        return log, saved

    # These three encounters use the silent campaign fixtures. Walk the
    # relay's first bend so a 30-tick trace samples the lift approach.
    copyfile(ROUTES / 'FEDSHIP-relay.txt', route)
    script.write_bytes(original)
    log, old = save(1800, level)
    assert RELAY in log
    verify_relay(log)
    for newline in (b'\n', b'\r\n'):
        script.write_bytes(overlay.replace(b'\n', newline))
        replay = run('--test-load')
        assert RELAY in replay and 'Ship log ' not in replay and slot.read_bytes() == old
        assert 'ammo 1 0 0 5 ' in replay.split('Restored 1800 ticks:')[1]
    print('LVL-only relay save: five rockets restored with LF and CRLF overlays')

    script.write_bytes(overlay)
    for name, stop, title in [('security', 1550, 'Two sets of seals'), ('relay', 1800, 'Gunnery circuit')]:
        copyfile(ROUTES / f'FEDSHIP-{name}.txt', route)
        log = run('FEDSHIP', '--route', route.name, '--route-frame', str(stop))
        if name == 'security':
            verify('FEDSHIP', log)
        else:
            verify_relay(log)
        assert [t for _, t in records(log)] == ['Customs seizure 314', title]

    # Supplies arrive by tick 990. Release E after 100 ticks and observe
    # the settled droid before the next conversation starts after tick 1200.
    copyfile(ROUTES / 'FEDSHIP-supplies.txt', route)
    log = run('FEDSHIP', '--route', route.name, '--route-frame', '1200')
    assert 'Frame 1200 ' in log
    verify_astromech(log)

    # Full speech timing for the campaign opening. Save after collecting bacta.
    image = Path('disc/Star Wars - Episode I - The Phantom Menace (Europe).bin')
    copyfile(image, root / image)
    route.write_text(freight_route(True, False), encoding='ascii')
    log, new = save(3255, level + overlay, menu=True)
    assert 'EU disc image unavailable' not in log
    assert 'Ship log: newest first, paging, inventory, pause and resume passed' in log
    check_bridge(log)
    entries = records(log)
    assert [title for _, title in entries] == [
        'Customs seizure 314', 'Inspection bay', 'Bridge extended', 'A false bottom',
        'Loading order amended']
    replay = run('--test-load')
    assert re.search(r'Restored 3255 ticks: .* health 68 actors ', replay)
    assert records(replay) == entries
    script.write_bytes(script.read_bytes().replace(b'Customs seizure 314', b'Customs seizure 315'))
    failure = run('--test-load', expected=1)
    assert 'mission script has changed' in failure and 'Restored' not in failure
    assert slot.read_bytes() == new
    print('Freight save: five log entries and bacta restored; changed script rejected')

    previous = freight_script(overlay)
    script.write_bytes(previous)
    log, freight = save(3255, level + previous)
    assert FREIGHT_COUNTS in log and records(log) == entries
    # Even a change confined to a piece the old replay skips must fail.
    script.write_bytes(overlay.replace(b'piece gunSocket 3620', b'piece gunSocket 3621'))
    failure = run('--test-load', expected=1)
    assert 'mission script has changed' in failure and 'Restored' not in failure
    assert slot.read_bytes() == freight
    script.write_bytes(overlay)
    resume = run('--test-resume')
    assert FREIGHT_COUNTS in resume and 'Resaved 3355 ticks' in resume
    resumed = slot.read_bytes()
    assert unpack_from('<I', resumed)[0] == 0x504d0002
    assert unpack_from('<II', resumed, 16) == (3355, fingerprint(level + previous))
    replay = run('--test-load')
    assert FREIGHT_COUNTS in replay and 'Restored 3355 ticks:' in replay
    assert records(replay) == entries and slot.read_bytes() == resumed
    print('1cdbd94 freight save: edited socket rejected; resumed and reloaded without gun pieces')

    target = DEFEATS['FEDSHIP']
    for upper, lower in [(False, False), (True, False), (False, True), (True, True)]:
        route.write_text(freight_route(upper, lower), encoding='ascii')
        log = run('FEDSHIP', '--route', route.name, *defeat_args(target))
        win = re.search(r'Route won FEDSHIP at tick (\d+) health ([1-9]\d*)', log)
        assert win and 'EU disc image unavailable' not in log and 'Plate ' not in log and 'Hangar gun console' not in log
        verify_defeat(target, log, int(win[1]))
        expected = ['Customs seizure 314', 'Inspection bay']
        if upper:
            expected += ['Bridge extended', 'A false bottom', 'Loading order amended']
            check_bridge(log)
        expected.append('Departure register')
        if lower:
            expected += ['Berth recorder', 'Firing record sent']
            assert 'ammo 1 250 0 0 1 ' in log
            if upper:
                expected += ['Flight control check', 'Flight 314 is clear']
        assert ('ammo 1 250 0 5 1 ' in log) == (upper and lower)
        assert [title for _, title in records(log)] == expected, records(log)
        print(f'Freight {upper}, recorder {lower}: {win[0]}, {len(expected)} entries', flush=True)

    # Approach the second hand after the transmitter recedes. Only an
    # explicit Use launches the gun room. Its waves never enter the save.
    steps = freight_route(True, True).splitlines()
    i = steps.index('3712 -2944 45 490 RT')
    steps[i:i] = ['0 0 0 5 TI', '0 0 0 40 ETI']
    route.write_text('\n'.join(steps) + '\n', encoding='ascii')
    log, visit = save(9180, level + overlay)
    assert log.count('Hangar gun console at tick ') == 1
    assert 'Hangar controls, waves and rendering passed' in log
    replay = run('--test-load')
    assert 'Restored 9180 ticks:' in replay and slot.read_bytes() == visit
    assert 'Hangar controls' not in replay and records(replay) == records(log)
    win = run('FEDSHIP', '--route', route.name, *defeat_args(target))
    assert 'Route won FEDSHIP' in win and win.count('Hangar gun console at tick ') == 1
    print('Gun room entered once; ship save restored without restarting it; escape clear')


if __name__ == '__main__':
    with TemporaryDirectory(prefix='ship-saves-') as folder:
        check(Path(folder).resolve(), Path(sys.argv[1] if len(sys.argv) > 1 else 'modding/built'))
