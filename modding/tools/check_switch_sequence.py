"""Linux host: nice -n 10 python3 -IB modding/tools/check_switch_sequence.py"""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

header = (Path(__file__).resolve().parents[2] / 'native/mission.h').read_text()
source = r'''
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(test) do {if(!(test)){fprintf(stderr,"Rejected: %s\n",#test);exit(1);}} while(0)
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
typedef uintptr_t u32;
typedef unsigned char u8;
typedef struct {int x,y,z;} SVec;
typedef struct {int flags,blocks;} Face;
typedef struct {u32 face;int thing;SVec corner;} FaceHit;
typedef struct {int health;} Actor;
typedef struct {int flags,made;Actor *actor;} Spawn;
typedef struct {SVec at;struct {FaceHit under;} hero;int mode,dead,who;} Player;
static struct {unsigned spawnCount;Spawn **spawns;SVec cameraAt,unk34;} level,*D_8009A9A0=&level;
static u32 movers[1];
static u8 *D_8009A9A4=(u8*)movers;
static unsigned ticks;
static int D_800B6AD8;
#define PLAYER_PLAYS 0
#define spawnImpactEffectAtCoords(...) abort()
static void fxFlash(SVec *at,int size,int delay,int duration,u32 colour,int smoke){}
'''
# Keep the loader, conditions, action dispatch and tick loop. Skip file opening,
# drawing, particles and checkpoint recovery on this flat synthetic level.
source += header[header.index('enum { EMITTERS'):header.index('static FILE *missionOpen')]
source += header[header.index('static void missionLoad'):header.index('static void missionQuad')]
source += header[header.index('static void missionSequence'):header.index('void requestPlayerCharacterChange')]
source += '#define missionReturn(p) abort()\n#define missionAir(p) ((void)0)\n'
source += header[header.index('static int missionBelowFloor'):header.index('static int missionKeeps')]
source += r'''
int main(int argc,char **argv){
    Player player={0};
    missionLoad("test",stdin);
    if(argc==2 && !strcmp(argv[1],"camera")){
        // A rule fires after the level has begun. The renderer reads the
        // timer after missionTick, including on the frame of the cut.
        const int remaining[]={0,0,3,2,1,2,1,0};
        for(int i=0;i<8;i++){
            ticks=100+i;
            missionTick(&player);
            CHECK(mission.cameraTime==remaining[i]);
            if(remaining[i])CHECK(mission.camera[0]==(i<5?10:20));
        }
        // A maximum-length delay is valid even for a late trigger.
        ticks=100u+2147483647u;
        missionTick(&player);
        CHECK(mission.cameraTime==1 && mission.camera[0]==30);
        ticks++;
        missionTick(&player);
        CHECK(!mission.cameraTime);
        free(mission.states);
        return 0;
    }
    for(int i=1;i<argc;i+=4){
        // Feed fresh mover events through the same slots as the button faces.
        for(const char *s=argv[i];*s;s++){
            char name[]={*s,0};
            int button=mission.piece[missionPiece(name)].button;
            mission.states[mission.buttons[button].blocks-1]=1;
        }
        ticks++;
        missionTick(&player);
        int fired=0;
        for(int j=0;j<mission.rules;j++)fired|=mission.rule[j].fired<<j;
        if(mission.countdown!=atoi(argv[i+1]) || fired!=atoi(argv[i+2]) || mission.retry!=atoi(argv[i+3])){
            fprintf(stderr,"Tick %u: countdown, fired, retry = %d %d %d\n",ticks,mission.countdown,fired,mission.retry);
            return 2;
        }
    }
    free(mission.states);
}
'''

pieces = ''.join(f'piece {name} 0 1 0 1 0 1 1 1 0 0 0\n' for name in 'XABCD')
pieces += ''.join(f'button {name}\n' for name in 'ABCD')


def check(binary, rules, *steps, reject=False):
    script = pieces + ''.join(f'when\nif {rule}\ndo 0 win\n' for rule in rules)
    # Each step: new presses, countdown, fired rules (bit mask), optional retry ticks.
    args = [str(value) for step in steps for value in (step if len(step) == 4 else (*step, 0))]
    result = subprocess.run([binary, *args], input=script, text=True, capture_output=True)
    if result.returncode != int(reject):
        raise AssertionError(f'{rules} {steps}: exit {result.returncode}\n{result.stdout}{result.stderr}')


with TemporaryDirectory(dir='/tmp/opencode') as directory:
    binary = Path(directory) / 'sequence'
    subprocess.run(['cc', '-std=c11', '-Werror', '-x', 'c', '-', '-lm', '-o', binary],
                   input=source, text=True, check=True, env=dict(os.environ, TMPDIR=directory))
    pair = ['sequence A B 3']
    check(binary, pair, ('A', 3, 0), ('B', 0, 1))
    check(binary, pair, ('B', 0, 0), ('A', 3, 0), ('', 2, 0), ('', 1, 0), ('B', 0, 1))
    check(binary, pair, ('AB', 3, 0), ('', 2, 0), ('B', 0, 1))
    # The real character's button animation sets its mover bit repeatedly.
    # The clock starts on the first contact, not the last frame of the pose.
    check(binary, pair, ('A', 3, 0), ('A', 2, 0), ('A', 1, 0),
          ('A', 0, 0, 60), ('B', 0, 0, 59), ('A', 3, 0), ('B', 0, 1))
    check(binary, pair, ('B', 0, 0), ('AB', 3, 0), ('B', 2, 0), ('', 1, 0), ('B', 0, 1))
    check(binary, pair, ('A', 3, 0), ('', 2, 0), ('A', 3, 0), ('', 2, 0), ('B', 0, 1))
    check(binary, ['sequence A B 1'], ('A', 1, 0), ('', 0, 0, 60), ('B', 0, 0, 59),
          ('A', 1, 0), ('B', 0, 1))
    # Short pair expires while the longer one continues. D unlocks the completed
    # pair later; the ordinary press of B must also survive until D.
    check(binary, ['sequence A B 1', 'press D\nif sequence A C 3', 'press D\nif press B'],
          ('A', 1, 0), ('', 2, 0, 60), ('B', 1, 0, 59), ('C', 0, 0),
          ('', 0, 0), ('D', 0, 6), ('A', 1, 6), ('B', 0, 7))
    check(binary, ['sequence A B 32767'], ('A', 32767, 0))
    check(binary, ['sequence A\tB ' + '0'*30 + '3'], ('A', 3, 0))
    for invalid in ('Z B 2', 'A Z 2', 'A A 2', 'X B 2', 'A X 2', 'A B 0', 'A B -1',
                    'A B 32768', 'A B 9999999999999999999999', 'A B', 'A B 2x', 'A B 2 junk'):
        check(binary, ['sequence ' + invalid], reject=True)
    print('Switch sequence timing, independent rules and parser checks passed')
    subprocess.run([binary, 'camera'], text=True, check=True, input=(
        'when\nif start\n'
        'do 2 camera 10 0 100 0 0 10 3\n'
        'do 5 camera 20 0 100 0 0 10 2\n'
        'do 2147483647 camera 30 0 100 0 0 10 1\n'))
    print('Camera delay, consecutive shots and exact shot lengths passed')
