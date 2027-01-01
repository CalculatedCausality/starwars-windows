"""Host only: pass the supplied repo as argument. No level is written."""
import math
from pathlib import Path
from struct import pack, unpack_from
import subprocess
import sys
from unittest.mock import patch
from tempfile import TemporaryDirectory

tools = Path(__file__).resolve().parent
sys.path.insert(0, str(tools))
from restored_mos_espa import CAPTIONS, Level, Scripts, OPS, restore_race
from mos_espa_ground import reachable


def placements(stock, out):
    level = Level(out)
    sites = reachable(stock)
    # Walk from the market street and the approach to the lounge, then
    # stand east of each speaker, inside both TALK and frog pickup range.
    for actor, corner in ((255, (10176, -3968)), (256, (5760, 0))):
        x, y, z = level.waypoints(actor)[0]
        assert level.waypoints(actor-2) == [(x+192, y, z)]
        sx, sy = corner
        assert all((X, sy, z) in sites for X in range(min(sx, x+128), max(sx, x+128)+1, 64))
        assert all((x+128, Y, z) in sites for Y in range(min(sy, y), max(sy, y)+1, 64))

    # Individually break each record, including a real but disconnected
    # patch of paving and the two former, unsupported speaker coordinates.
    add = Level.add
    for target, bad in enumerate(((2432, -11136, -23040), (3456, -5248, -25088),
                                  (10592, -6240, -22784), (2144, -3800, -25088)), 253):
        def misplaced(self, src, route, **kwargs):
            return add(self, src, [bad] if len(self.table) == target else route, **kwargs)
        with patch.object(Level, 'add', misplaced):
            try:
                restore_race(stock)
            except ValueError as exc:
                assert f'RACE spawn {target} unreachable or unsafe' in str(exc), exc
            else:
                raise AssertionError(f'accepted bad placement for {target}')


def verify(stock, out):
    assert restore_race(stock) == out
    placements(stock, out)
    for bad in (stock[:-1], out, stock[:-1]+bytes([stock[-1]^1])):
        try:
            restore_race(bad)
        except ValueError:
            continue
        raise AssertionError('wrong source accepted')
    a, b = Scripts(stock), Scripts(out)
    prefix = bytearray(out[:len(stock)])
    for i in (2, 3, 4, 8, 9, 83, 84):
        prefix[4*i:4*i+4] = stock[4*i:4*i+4]
    assert prefix == stock and len(out)%4 == 0
    assert b.spawns[:253] == a.spawns and len(b.spawns) == 257
    assert len(b.scripts) == 153 and len(b.texts) == 643
    assert out[b.h[3]:b.h[3]+4*620] == stock[a.h[3]:a.h[4]]
    assert out[b.h[4]:b.h[4]+a.h[5]-a.h[4]] == stock[a.h[4]:a.h[5]]
    assert [(k,s.replace('\r',' ')) for k,s in Level(out).texts()[620:]] == list(CAPTIONS.items())
    for n, off in enumerate(a.scripts):
        if n != 112:
            assert b.scripts[n] == off and b.steps(n) == a.steps(n)
    before, labels = a.steps(112)
    after, extended = b.steps(112)
    shift = extended[8]-labels[8]
    def move(i):
        return i + shift*(i>=115)
    assert list(map(move, labels)) == extended[:len(labels)]
    for i, jump, op, args in before[1:]:
        j, delta, what, values = after[move(i)]
        assert (what,values)==(op,args)
        if i == 90:
            assert after[j+delta][2:] == (57,[145])
        elif jump not in (0,255):
            assert j+delta == move(i+jump)
        else:
            assert delta in (0,255)
    for n in [112,149,150,151,152]:
        steps, labels = b.steps(n)
        for i, jump, op, args in steps[1:]:
            assert op in OPS and (jump in (0,255) or i+jump<len(steps))
            if op==2: assert 0<=args[0]<len(labels)
            if op in (56,57,59): assert 0<=args[-1]<len(b.texts)
            if n==112 and (i<115 or 115+shift<=i<len(before)+shift): continue
            assert op not in (18,20,46,64,65)
            if op in (60,72,73):
                assert args[0] in ({62,63,453,454} if n==112 else range(973,979))
    print('Original records, dialogue, branches and writes checked:', len(out), 'bytes')


def main(root):
    stock = (root/'modding/extracted/RACE.LVL').read_bytes()
    out = restore_race(stock)
    verify(stock,out)
    exe = (root/'disc/SLES_020.34').read_bytes()
    ticks = [math.ceil(unpack_from('<I',exe,0x627d8+8*i)[0]*28*30/(16*22050)) for i in range(2624)]
    with TemporaryDirectory() as work:
        binary = Path(work)/'test'
        # Use the real contact dispatch and scans with the fixture's bodies and bones.
        physics = (tools.parents[1]/'native/clones/body_physics.c').read_text()
        contacts = Path(work)/'contacts.c'
        contacts.write_text(physics[:physics.index('Body *createBody(')] +
                            physics[physics.index('static Model *bodyModel'):physics.index('s32 findBodyBoneByKind')] +
                            's32 getBoneBoundingSphere(Body *,s32,SVec *);\n' +
                            physics[physics.index('static int dispatchContact'):physics.index('static int walkerInPath')] +
                            physics[physics.index('static int sweepBall'):])
        modules = ['actor_lifecycle','actor_conditions','player_actions','actor_movement','player_controls']
        subprocess.run(['cc','-DM2CTX','-DNON_MATCHING','-std=c11','-O1','-no-pie','-fwrapv',
                        '-fno-strict-aliasing','-ffunction-sections','-fdata-sections',
                        '-Wl,--gc-sections,--wrap=beginOrRefreshDialogLine,--wrap=equipPendingPlayerWeapon',
                        '-Wl,--wrap=selectPlayerWeapon,--wrap=playActorSaberBlockEffects','-fno-builtin',
                        '-Wno-pointer-to-int-cast','-Inative','-Inative/include',
                        '-DWEAPON_SCATTER=8','-DACTION_SCATTER=256','-DfireScatter(a,b,c)=((void)0)',
                        Path(__file__).with_suffix('.c'),*(f'native/clones/{m}.c' for m in modules),
                        contacts,'-lm','-o',binary],cwd=tools.parents[1],check=True)
        prefix = pack('<2624H',*ticks)
        import restored_mos_espa as author
        porter = author._porter
        with patch.object(author, '_porter', lambda *a: porter(*a).replace('DONE 457','DONE 64')):
            mutant = restore_race(stock)
        assert mutant != out
        bad = subprocess.run([binary,'8','normal'], input=prefix+mutant, capture_output=True,
                             cwd=work,timeout=4)
        assert bad.returncode < 0 and b'postWager' in bad.stderr, bad.stderr
        for sound in ['normal','skip','muted','missing']:
            for mode in range(8):
                def play(data):
                    return subprocess.run([binary,str(mode),sound],check=True,timeout=4,cwd=work,
                                          input=prefix+data,stdout=subprocess.PIPE).stdout
                trace = play(out)
                if mode<5: assert trace == play(stock)
                if mode==5:
                    assert all(f'line {n} '.encode() in trace for n in [277,283,284]),trace
                if mode==6:
                    sequence = [2358,2244] if sound=='missing' else [2358,2244,2245,2246]
                    assert all(trace.count(f'line {n} '.encode())==1 for n in sequence),trace
                if mode==7 or sound=='missing':
                    assert b'line 2245 ' not in trace and b'line 2246 ' not in trace
                if mode==7:
                    assert trace.count(b'line 2358 ')==1 and trace.count(b'line 2352 ')==1
            subprocess.run([binary,'8',sound],input=prefix+out,cwd=work,timeout=4,
                           stdout=subprocess.PIPE,check=True)
            print(sound, 'passed')


if __name__ == '__main__':
    main(Path(sys.argv[1]))
