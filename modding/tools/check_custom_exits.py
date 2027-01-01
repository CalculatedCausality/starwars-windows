"""After native/build.sh: nice -n 10 python3 -IB modding/tools/check_custom_exits.py"""
from pathlib import Path
import re
from shutil import copyfile
from struct import unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from save_version import SAVE_VERSION
from check_population import EXE, MAP, benchmark_env, snapshot
from edit_mission import apply_overrides, generate, keep
from native_fixture import rebuild_world


def assets():
    for name in ('CANYON', 'RELAY'):
        for ext in ('LVL', 'VRM', 'VRJ', 'MIS'):
            yield MAP.with_name(f'{name}.{ext}')
    for name in ('BATTLE512.LVL', 'BATTLE1024.LVL', 'BATTLE2048.LVL'):
        yield MAP.with_name(name)


def external_paths(root, invoke):
    # These spellings point to the same loose map, outside the built pack.
    folder = root / 'modding/local'
    folder.mkdir()
    for ext in ('LVL', 'VRM', 'VRJ', 'MIS'):
        name = f'CANYON.{ext}'
        copyfile(MAP.with_name(name), folder / name)
    for path in ('modding/local/CANYON', 'modding/extracted/../local/CANYON'):
        code, log = invoke(path, '--capture')
        assert code == 0 and f'Mission {path}: ' in log, log
        for ext in ('LVL', 'VRM', 'VRJ'):
            assert f'Loading {path}.{ext}' in log, log
        assert 'Loading modding/extracted/FRONT.VRM' in log, log


def check(root):
    snapshot(root)
    for source in assets():
        copyfile(source, root / source)
    built = root / MAP.parent
    slot = root / EXE.with_name('menu-test.sav')
    env = benchmark_env()
    if env['LOCALAPPDATA'] != '.' or env['WSLENV'] != 'LOCALAPPDATA/w':
        raise RuntimeError('Expected private save location')
    (root / 'idle.txt').write_text('0 0 0 20 -\n')

    def invoke(*args):
        result = subprocess.run([str((root / EXE).resolve()), *args], cwd=root, env=env,
                                timeout=60, text=True, errors='replace', capture_output=True)
        log = result.stdout + result.stderr
        assert 'Mechanics test:' not in log and not list(root.rglob('game.sav')), log
        return result.returncode, log

    def run(level, actions=None, *, transition=True, decline=False, reject=None, child=None):
        if actions is not None:
            script = built / (('BATTLE' if level.startswith('BATTLE') else level) + '.MIS')
            script.write_bytes(b'when\nif start\n' + actions.encode('ascii') + b'\n')
        args = [level, '--route', 'idle.txt' if actions is not None else level + '.txt']
        if transition:
            args.append('--test-transition')
        if decline:
            args.append('--decline-exit')
        slot.unlink(missing_ok=True)
        code, log = invoke(*args)
        if reject:
            assert code == 1 and 'Failed line ' in log and reject in log, log
        else:
            assert code == 0 and f'Route won {level} ' in log, log
        if child:
            name, number = child
            assert f'Custom child passed: {name} --test-menu' in log, log
            save = slot.read_bytes()
            assert unpack_from('<5I', save) == (SAVE_VERSION, 3, 0, number, 100)
            assert save[52:1612] == bytes(1560) and not slot.with_suffix('.sav.rating').exists()
            loaded, replay = invoke('--test-load')
            assert loaded == 0 and 'Restored 100 ticks:' in replay and 'Custom offer:' not in replay, replay
            assert slot.read_bytes() == save
        else:
            assert 'child passed:' not in log and not slot.exists(), log
        return log

    external_paths(root, invoke)
    # Exercise a real authored pressure plate from the entrance, then change
    # only its destination using the normal saved-edit and rebuild path.
    copyfile('native/routes/CANYON.txt', root / 'CANYON.txt')
    canyon = built / 'CANYON.MIS'
    editor = built / 'CANYON.html'
    export = root / 'choice.MIS'
    generate(canyon, editor, strict=True)
    base = canyon.read_bytes()
    assert base.count(b'do 0 win') == 1, 'Use an unedited CANYON build'
    export.write_bytes(base.replace(b'if stand exit', b'if hold exit 45').replace(b'do 0 win', b'do 0 exit BATTLE1024'))
    keep(canyon, editor, export)
    assert canyon.read_bytes() == base
    apply_overrides(built)
    assert canyon.read_bytes() == export.read_bytes()
    log = run('CANYON', child=('BATTLE1024', 6))
    first = int(re.search(r'Plate exit started at (\d+) for 45 ticks', log)[1])
    assert f'Plate exit completed at {first+44}' in log and f'Route won CANYON at tick {first+45} ' in log, log
    for line in ('Cross to the south gate switch', 'Reach the lit exit pad', 'Pass secured',
                 'Canyon assault complete. Play Gungan battle: Massive (1,024)?'):
        assert line in log, log
    print('Canyon switches, exit plate and a fresh BATTLE1024 save and replay passed', flush=True)

    assert 'Play Gungan battle: Maximum (2,048)?' in run(
        'RELAY', 'do 0 exit BATTLE2048', child=('BATTLE2048', 7))
    actions = 'do 8 win\ndo 2 exit BATTLE512\ndo 2 win\ndo 2 exit CANYON'
    assert 'Custom offer:' not in run('RELAY', actions, transition=False)
    assert 'Custom offer declined' in run('RELAY', actions, decline=True)
    assert 'at tick 3 ' in run('RELAY', actions, child=('BATTLE512', 5))
    # Older custom saves only fingerprint the LVL. A new exit reached during
    # replay must never open a child or confirm the replay to the old window.
    original = slot.read_bytes()
    (built / 'BATTLE.MIS').write_bytes(b'when\nif start\ndo 31 exit CANYON\n')
    code, replay = invoke('--test-load')
    assert code == 1 and 'Could not reproduce the saved game.' in replay, replay
    assert 'Custom offer:' not in replay and slot.read_bytes() == original
    # An exit coming due after health loss cannot replace the death menu.
    slot.unlink()
    code, failed = invoke('BATTLE512', '--test-failure', '5')
    assert code == 0 and 'Failure menu: outcome 5' in failed and 'Custom offer:' not in failed, failed
    assert not slot.exists()
    assert 'Custom level complete' in run('RELAY', 'do 0 win\ndo 0 exit CANYON')
    # Restore the destination's normal script before testing the historical offer.
    copyfile(MAP.with_name('RELAY.MIS'), built / 'RELAY.MIS')
    assert 'Canyon assault complete. Play Relay defence?' in run(
        'CANYON', 'do 0 win\ndo 0 exit BATTLE', child=('RELAY', 3))
    assert 'Play Relay defence?' in run('BATTLE1024', 'do 0 exit RELAY', decline=True)
    (built / 'CANYON.VRJ').unlink()
    rebuild_world(root)
    missing = run('RELAY', 'do 0 exit CANYON')
    assert 'Canyon assault files are missing' in missing, missing
    for dest in ('RELAY', 'FEDSHIP', 'UNKNOWN', 'canyon', '"CANYON"', 'CANYON extra', '../CANYON'):
        run('RELAY', 'do 0 exit ' + dest, reject='customLevelName')
    for bad, marker in (('do 0 exit', '*rest'), ('do -1 exit CANYON', 'strspn'),
                        ('do -0 exit CANYON', 'strspn'), ('do 0 exit CANYON' + ' '*511 + 'extra', 'ch &&'),
                        ('do 0exit CANYON', 'strspn'), ('do 999999999999 exit CANYON', 'errno'),
                        ('do 0 exit CANYON\0 extra', 'ch &&')):
        run('RELAY', bad, reject=marker)
    run('BATTLE512', 'do 0 exit BATTLE1024', reject='customMapId')
    run('BATTLE2048', 'do 0 exit BATTLE', reject='customMapId')
    # Campaign play must stay on the disc level with Bonus exits installed.
    for ext in ('LVL', 'VRJ', 'VRM'):
        source = Path('modding/extracted') / f'GARDEN.{ext}'
        copyfile(source, root / source)
    rebuild_world(root)
    code, garden = invoke('GARDEN', '--original', '--route', 'idle.txt', '--route-frame', '10')
    assert code == 0 and 'Frame 10 scripted ' in garden, garden
    assert 'Loading modding/extracted/GARDEN.LVL' in garden, garden
    assert 'Mission GARDEN:' not in garden and 'Custom offer:' not in garden and not slot.exists(), garden
    print('Custom exit routes, child saves, decline, missing pack and invalid scripts passed')


if __name__ == '__main__':
    with TemporaryDirectory(dir=EXE.parent, prefix='exits-') as folder:
        check(Path(folder))
