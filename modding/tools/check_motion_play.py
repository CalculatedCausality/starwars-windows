"""After native/build.sh: nice -n 10 python3 -IB modding/tools/check_motion_play.py"""
from pathlib import Path
from collections import namedtuple
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_editor_play import BUILT, EDITED, checksum
from check_population import EXE, benchmark_env, sha256, snapshot

View = namedtuple('View', 'tick line x y z heading button pressing health')
FLOOR, TOP = -24576, -24541


DRIVER = r'''
#include "motion_rules.h"
static EdDoc doc;
static char error[160];

int main(int argc,char **argv){
    if(argc!=2)return 1;
    FILE *f=fopen("modding/built/CANYON.LVL","rb");
    if(!f || fseek(f,0,SEEK_END))return 1;
    long size=ftell(f);
    if(size<=0 || fseek(f,0,SEEK_SET))return 1;
    doc.name="CANYON";
    doc.now.size=size;
    doc.now.lvl=malloc(size);
    if(!doc.now.lvl || fread(doc.now.lvl,1,size,f)!=(size_t)size || fclose(f))return 1;
    doc.now.mis=calloc(ED_MAX_MIS+1,1);
    if(!doc.now.mis || !fread(doc.now.mis,1,ED_MAX_MIS,stdin) || !feof(stdin))return 1;
    if(!edViewVersion(&doc,&doc.now,error))goto fail;
    int ids[192],n=edMotionChoices(&doc,0,ids);
    for(int i=0;i<n;i++){
        if(strcmp(doc.events[ids[i]].values[0],"deck"))continue;
        EdMotion m={.platform=ids[i],.serial=doc.now.serial,
                    .button=-1,.x=-2912,.y=0,.z=-24541,
                    .dz=360,.period=45,.pause=15,.margin=320,.delay=30};
        if(!strcmp(argv[1],"lift"))m.kind=ED_MOTION_SHUTTLE;
        else if(!strcmp(argv[1],"approach"))m.kind=ED_MOTION_ENTER;
        else if(!strcmp(argv[1],"stand"))m.kind=ED_MOTION_STAND;
        else return 1;
        if(!edMotionApply(&doc,&m,error))goto fail;
        fputs(doc.now.mis,stdout);
        edDocumentFree(&doc);
        return 0;
    }
fail:
    fprintf(stderr,"CANYON deck: %s\n",error);
    return 1;
}
'''


def prepare(root, helper, kind):
    folder = root / EDITED / 'expanded/CANYON'
    folder.mkdir(parents=True, exist_ok=True)
    level = (root / BUILT / 'CANYON.LVL').read_bytes()
    source = (root / BUILT / 'CANYON.MIS').read_bytes()
    nl = b'\r\n' if b'\r\n' in source else b'\n'
    # A 35-unit step lets the rider land exactly on the original canyon
    # floor after the falling deck moves down 14 then 21 units underfoot.
    deck = b'piece deck -3520 -2624 -224 224 -24576 -24541 36 32 0 0 0'
    fixture = source.replace(nl + b'when', nl + deck + nl + b'when', 1)
    edited = subprocess.run([helper, kind], input=fixture, cwd=root,
                            stdout=subprocess.PIPE, check=True).stdout
    (folder / 'CANYON.LVL').write_bytes(level)
    (folder / 'CANYON.MIS').write_bytes(edited)
    receipt = (f'Expanded CANYON\nSource {checksum(level)} {checksum(source)}\n'
               f'Edited {checksum(level)} {checksum(edited)}\n')
    (folder / 'source.txt').write_bytes(receipt.encode('ascii'))


def play(root, kind, steps):
    # I only traces the player after each tick. W walks, E uses the switch.
    (root / 'route.txt').write_text(''.join(f'0 0 0 {duration} {keys}I\n'
                                            for duration, keys in steps))
    ticks = sum(duration for duration, _ in steps)
    proc = subprocess.run([str((root / EXE).resolve()), 'CANYON', '--play-edited',
                           '--route', 'route.txt', '--route-frame', str(ticks)],
                          cwd=root, env=benchmark_env(), capture_output=True,
                          text=True, errors='replace', timeout=60)
    log = proc.stdout + proc.stderr
    if (proc.returncode or 'Playing edited Expanded CANYON' not in log.splitlines()
            or 'Mechanics test:' in log or 'back to the checkpoint' in log
            or (root / 'PhantomMenaceNative').exists() or any(root.rglob('*.sav'))):
        raise RuntimeError(f'{kind}: exit {proc.returncode}\n{log[-1400:]}')
    views = [View(*map(int, line.split()[1:10])) for line in log.splitlines()
             if line.startswith('View ')]
    if [v.tick for v in views] != list(range(1, ticks+1)) or min(v.health for v in views) <= 0:
        raise RuntimeError(f'{kind}: incomplete live route')
    return views


def over_deck(v):
    return -3520 <= v.x < -2624 and -224 <= v.y < 224


def lift(root, helper):
    prepare(root, helper, 'lift')
    walk = [(30, ''), (65, 'W'), (20, '')]
    idle = play(root, 'no press', walk + [(140, '')])
    if any(v.pressing or not over_deck(v) or v.z != TOP for v in idle[95:]):
        raise RuntimeError('Lift control: expected stationary rider without Use')
    ride = play(root, 'lift', walk + [(30, 'E'), (110, '')])
    press = next((v for v in ride if v.pressing and v.button), None)
    if not press or press.line != 4 or any(v.z != TOP for v in ride[95:press.tick]):
        raise RuntimeError('Expected a switch press on the stationary deck')
    heights = [v.z for v in ride[press.tick:]]
    # Integer ground contacts can overshoot either endpoint by one unit.
    # Check both 45-tick legs and the 15-tick pause against missionTick.
    start = next(i for i, z in enumerate(heights) if z > TOP + 180) - 23
    def expected(i):
        t = max(0, min(1, i / 45, (105 - i) / 45))
        return TOP + 360 * t*t*(3 - 2*t)

    if (start < 0 or heights[-1] != TOP or any(not over_deck(v) for v in ride[95:])
            or any(abs(z - expected(i-start)) > 2 for i, z in enumerate(heights))):
        raise RuntimeError('Expected continuous 360-unit ascent and return with rider')
    print(f'Lift: stationary without Use; pressed at {press.tick}, carried up 360 and back')


def collapse(root, helper):
    # Same 30-tick delay for both rules. Wait longer than that inside
    # the approach box, outside the deck, then walk across its edge.
    wait = [(30, ''), (21, 'W'), (50, ''), (27, 'W'), (45, '')]
    for kind in ('stand', 'approach'):
        prepare(root, helper, kind)
        route = play(root, kind, wait)
        if (any(not (-3840 <= v.x < -3520 and abs(v.y) < 224 and v.z == FLOOR)
                for v in route[51:101]) or not all(over_deck(v) for v in route[128:])):
            raise RuntimeError(f'{kind}: missed approach or deck')
        if kind == 'stand':
            check_drop(route, kind, next(v for v in route if v.z == TOP))
        else:
            if any(v.z != FLOOR for v in route):
                raise RuntimeError('Approach: deck still present after waiting beside it')
            # Without the pause we can board before it falls. This also
            # rules out a missing deck or a timer started at spawn.
            fast = play(root, kind, [(30, ''), (48, 'W'), (45, '')])
            entry = next(v for v in fast if v.x >= -3840)
            check_drop(fast, kind, entry)


def check_drop(route, kind, trigger):
    board = next(v for v in route if v.z == TOP)
    drop = next(v for v in route[board.tick:] if v.z < TOP)
    if (drop.tick - trigger.tick not in range(31, 35)
            or not all(over_deck(v) for v in route[board.tick-1:])
            or not FLOOR < drop.z < TOP or any(v.z != FLOOR for v in route[drop.tick:])):
        raise RuntimeError(f'{kind}: expected delayed drop onto canyon floor under rider')
    print(f'{kind}: trigger {trigger.tick}, boarded {board.tick}, dropped {drop.tick}')


def check(root):
    print('Windows build', sha256(root / EXE))
    for unit in BUILT.glob('*.unit'):
        shutil.copyfile(unit, root / unit)
    for ext in ('LVL', 'MIS', 'VRJ', 'VRM'):
        asset = BUILT / f'CANYON.{ext}'
        shutil.copyfile(asset, root / asset)
    sources = {p: sha256(p) for p in (root / BUILT).glob('CANYON.*')}
    helper = root.resolve() / 'motion'
    subprocess.run(['cc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror',
                    '-Wno-unused-function', '-Inative/editor', '-x', 'c', '-',
                    '-lm', '-o', helper], input=DRIVER.encode(), check=True)
    lift(root, helper)
    collapse(root, helper)
    for p, digest in sources.items():
        if sha256(p) != digest or sha256(p.relative_to(root)) != digest:
            raise RuntimeError(f'Source changed: {p.name}')


if __name__ == '__main__':
    with TemporaryDirectory(dir='native/build', prefix='motion-play-') as sandbox:
        root = Path(sandbox)
        snapshot(root)
        check(root)
