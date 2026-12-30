"""Linux host: nice -n 10 python3 -IB modding/tools/check_switch_sequence.py"""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / 'native'
header = (native / 'mission.h').read_text()
progression = (native / 'progression.h').read_text()
levels = (native / 'levels.h').read_text()
source = r'''
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "items.h"
#include "mission_log.h"
#define _stricmp strcasecmp
#define CHECK(test) do {if(!(test)){fprintf(stderr,"Rejected: %s\n",#test);exit(1);}} while(0)
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
typedef uintptr_t u32;
typedef unsigned char u8;
typedef struct {int x,y,z;} SVec;
typedef struct {int flags,blocks;} Face;
typedef struct {u32 face;int thing;SVec corner;int distance;} FaceHit;
static FaceHit ground;
static void findGroundFaceAtPoint(SVec *at,FaceHit *hit){
    *hit=ground;
    hit->distance-=at->z;
}
typedef struct {int health,unk11F;} Actor;
typedef struct {
    int flags,made,what,script,kind,nextCount,wayCount,x,y,z;
    Actor *actor;
    SVec way[1];
} Spawn;
#define SPAWN_ON 1
#define BODY_CRATE 16
typedef struct {SVec at;struct {FaceHit under;} hero;int mode,dead,who;} Player;
typedef struct {int spawnCount;Spawn **spawns;SVec cameraAt,unk34;int unk18,unk20;} Level;
static Level level,*D_8009A9A0=&level;
static u32 movers[2];
static unsigned moverCount;
static u8 *D_8009A9A4=(u8*)movers;
static void dispatchButton(int id){
    CHECK(id==1);
    ((u32*)D_8009A9A4)[id-1]|=0x4000;
}
static unsigned ticks;
static FILE *route;
static int D_800B6AD8,battlefield,campaignMap;
static Player *D_8007A7A8;
static u8 D_800B7D0C[1250];
static int wall,acquired,denied;
static int carryingItem(int flag){return (D_800B7D0C[flag>>3]>>(flag&7))&1;}
static void missionItemNotice(int flag,int took){
    CHECK(flag==79);
    if(took)acquired++;else denied++;
}
#define findSphereSweepHitFace(...) wall
static struct {int health;} status,*D_800B2F10=&status;
void requestPlayerCharacterChange(int who,SVec *at,int around){
    D_8007A7A8->at=*at;
}
void decreasePlayerHealth(int amount){status.health-=amount;}
#define PLAYER_PLAYS 1
#define spawnImpactEffectAtCoords(...) abort()
static int dust;
static void fxFlash(SVec *at,int size,int delay,int duration,u32 colour,int smoke){
    if(smoke){
        CHECK(at->x==-32768 && at->y==5 && at->z==32767 && size==512);
        CHECK(!delay && duration==36 && colour==0x507ba4);
        dust++;
    }
}
'''
# Keep the loader, conditions, actions, custom map IDs and checkpoint reset.
# Skip file opening, drawing and particles on this flat synthetic level.
source += levels[levels.index('static const char *const customLevels'):levels.index('static const char *const levelNames')]
source += 'static int menuBattle,customExit;\n'
source += progression[progression.index('static int levelFailed'):progression.index('static void openFailure')]
source += header[header.index('enum { EMITTERS'):header.index('static FILE *missionOpen')]
source += header[header.index('static void missionShorts'):header.index('static void missionQuad')]
source += header[header.index('static void missionSequence'):header.index('void spawnSparkBurst')]
source += '#define missionAir(p) ((void)0)\n'
source += header[header.index('static int missionBelowFloor'):header.index('static int missionKeeps')]
source += r'''
int main(int argc,char **argv){
    Player player={.mode=PLAYER_PLAYS};
    D_8007A7A8=&player;
    Spawn donor={.flags=33,.what=19,.nextCount=2,.wayCount=1,.x=5,.way={{5,6,7}}};
    Spawn guard={.what=2,.wayCount=1},crate={.what=16,.wayCount=1};
    Spawn scripted={.what=19,.script=1,.wayCount=1},moving={.what=19,.wayCount=2};
    Spawn *spawns[]={&donor,&guard,&crate,&scripted,&moving};
    level=(Level){.spawnCount=5,.spawns=spawns,.unk18=1,.unk20=2};
    if(argc==3 && !strcmp(argv[1],"kind"))donor.what=atoi(argv[2]);
    int city=argc==2 && !strcmp(argv[1],"city");
    int siege=argc==2 && !strcmp(argv[1],"siege");
    if(siege){battlefield=1;guard.flags=1;}
    int signal=argc==2 && !strcmp(argv[1],"signal");
    if(signal){moverCount=1;movers[0]=1;}
    missionLoad(city?"BIGCITY":"test",stdin,0);
    if(signal){
        missionTick(&player);
        CHECK(mission.states[0]==1);
        ticks++;missionTick(&player);
        CHECK(mission.states[0]==0x4001);
        free(mission.states);
        return 0;
    }
    if(argc==2 && !strcmp(argv[1],"log")){
        missionTick(&player);
        CHECK(mission.logs==1 && !strcmp(mission.log[0]->title,"Berth") && !mission.objective[0]);
        mission.rule[0].fired=0;
        ticks++;missionTick(&player);
        CHECK(mission.logs==2 && !strcmp(mission.log[1]->detail[1],"314") && !mission.objective[0]);
        free(mission.states);
        return 0;
    }
    if(argc==2 && !strcmp(argv[1],"lock")){
        MissionPiece *button=mission.piece+missionPiece("A");
        u32 *signal=mission.states+mission.first+button->button;
        D_800B7D0C[78>>3]=1<<(78&7); // The blue key cannot open a red lock.
        *signal=1;missionTick(&player);
        CHECK(!*signal && denied==1 && !acquired && !button->pressed && !button->activated);
        player.at.x=500;player.at.z=81;
        *signal=1;ticks++;missionTick(&player);
        player.at.z=0;wall=1;
        *signal=1;ticks++;missionTick(&player);
        CHECK(!carryingItem(79) && !acquired);
        wall=0;
        *signal=1;ticks++;missionTick(&player);
        CHECK(denied==1 && acquired==1 && carryingItem(79) && carryingItem(78));
        *signal=1;ticks++;missionTick(&player);
        CHECK(!button->activated && !button->pressed && !mission.rule->fired);
        ticks++;missionTick(&player);
        CHECK(!mission.rule->fired);
        *signal=1;ticks++;missionTick(&player);
        CHECK(button->activated && button->pressed && mission.rule->fired && D_800B6AD8==3);
        D_800B7D0C[79>>3]&=~(1<<(79&7));
        ticks++;missionTick(&player);
        CHECK(!carryingItem(79) && carryingItem(78) && acquired==1);
        free(mission.states);
        return 0;
    }
    if(siege){
        MissionGroup *target=mission.group;
        CHECK(target->order==ORDER_PENDING && target->count==1 && target->woken);
        Actor tank={.health=250};
        guard.actor=&tank;
        for(ticks=0;ticks<=2;ticks++){
            missionTick(&player);
            CHECK((target->order==ORDER_MARKED)==(ticks==2));
            CHECK(!mission.rule[1].fired);
        }
        // Conditions are sampled before this tick's delayed actions.
        ticks++;missionTick(&player);
        CHECK(mission.rule[1].fired && !D_800B6AD8);
        tank.health=0;
        ticks++;missionTick(&player);
        CHECK(!D_800B6AD8); // before STEP_DEAD
        guard.actor=NULL;
        for(guard.made=0;guard.made<=1;guard.made++){
            ticks++;missionTick(&player);
            CHECK(!D_800B6AD8);
        }
        // A tank remains linked during its death script. The carrier
        // detaches immediately. Either must count, but only once.
        guard.actor=&tank;tank.unk11F=1;
        MissionCondition dead={.type=WHEN_DEAD};
        CHECK(missionMet(&dead,&player));
        guard.actor=NULL;guard.made=2;
        ticks++;missionTick(&player);
        CHECK(D_800B6AD8==3);
        free(mission.states);
        return 0;
    }
    if(argc==2 && !strcmp(argv[1],"hold")){
        player.hero.under=ground=(FaceHit){(u32)&missionFloor,1,{0},100};
        player.at.z=100;
        MissionPiece *slab=mission.piece;
        // The button must already be active. Both condition orders see
        // the same first eligible frame, and independent clocks can race.
        for(ticks=1;ticks<=3;ticks++){
            missionTick(&player);
            CHECK(!mission.holdLeft && !slab->holdLeft && !mission.rule[0].fired && !mission.rule[1].fired);
        }
        mission.states[mission.first]=1;
        for(int i=0;i<7;i++){
            ticks++;missionTick(&player);
            CHECK(mission.holdLeft==2 && slab->holdLeft==2 && slab->holdTotal==3);
            ticks++;missionTick(&player);
            CHECK(mission.holdLeft==1);
            // Lose contact by jumping, moving to another face, hiding the
            // solid, losing control, dying or standing on another piece.
            if(i==0)player.at.z++;
            if(i==1)player.hero.under.face=(u32)&missionWall;
            if(i==2)slab->hidden=1;
            if(i==3)player.mode=0;
            if(i==4)player.dead=1;
            if(i==5)player.hero.under.thing=2;
            if(i==6)ground.thing=2; // One last stride across the edge.
            ticks++;missionTick(&player);
            CHECK(!mission.holdLeft && !mission.rule[0].fired && !mission.rule[1].fired);
            CHECK(slab->holdLeft==(slab->hidden?0:3));
            CHECK(!mission.rule[0].when[0].left && !mission.rule[1].when[1].left);
            slab->hidden=player.dead=0;
            player.mode=PLAYER_PLAYS;
            player.hero.under=ground=(FaceHit){(u32)&missionFloor,1,{0},100};
            player.at.z=100;
        }
        for(int pass=0;pass<2;pass++){
            // Moving deck: the contact corner is from the current mesh.
            for(int i=0;i<5;i++){
                player.hero.under.corner.z=10*i;
                ground.distance=player.at.z=100+10*i;
                ticks++;missionTick(&player);
                int left[]={2,1,2,1,0};
                CHECK(mission.holdLeft==left[i] && slab->holdLeft==left[i]);
                CHECK(mission.rule[0].fired==(i>=2) && mission.rule[1].fired==(i>=4));
                CHECK(!strcmp(mission.objective,i<3?"":i==3?"short":"long"));
            }
            CHECK(mission.action[2].due==ticks+3);
            missionReturn(&player);
            CHECK(!mission.rule[0].fired && !mission.rule[1].fired && mission.action[2].due==-1);
            mission.objective[0]=0;
        }
        free(mission.states);
        return 0;
    }
    if(argc==2 && !strcmp(argv[1],"hold-rock")){
        player.hero.under=ground=(FaceHit){(u32)&missionFloor,1,{0},84};
        player.at.z=84;
        missionTick(&player);
        CHECK(mission.holdLeft==1);
        ground.distance=83;
        ticks++;missionTick(&player);
        CHECK(!mission.rule[0].fired && !mission.holdLeft);
        ground.distance=84;
        ticks++;missionTick(&player);
        CHECK(!mission.rule[0].fired && mission.holdLeft==1);
        ticks++;missionTick(&player);
        CHECK(mission.rule[0].fired && !mission.holdLeft && D_800B6AD8==3);
        free(mission.states);
        return 0;
    }
    if(city){
        CHECK(mission.cityEscort);
        free(mission.states);
        return 0;
    }
    if(argc==2 && !strcmp(argv[1],"rock")){
        CHECK(mission.pieces==1 && mission.piece[0].rock);
        // A faceted top is below the peak (Z=100) at this point.
        // A nearby jumper and a player on a different solid must not fire it.
        player.hero.under=ground=(FaceHit){(u32)&missionFloor,1,{0},84};
        player.at.z=100;
        missionTick(&player);
        CHECK(!mission.rule[0].fired);
        ticks++;player.at.z=84;ground.thing=2;
        missionTick(&player);
        CHECK(!mission.rule[0].fired);
        ticks++;ground.thing=1;
        missionTick(&player);
        CHECK(mission.rule[0].fired && !dust);
        for(ticks=3;ticks<=7;ticks++){
            missionTick(&player);
            CHECK(dust==(ticks>=5));
        }
        free(mission.states);
        return 0;
    }
    if(argc==3 && !strcmp(argv[1],"kind")){
        CHECK(level.spawnCount==6 && level.spawns[5]->what==donor.what);
        free(mission.spawns);
        free(mission.states);
        return 0;
    }
    if(argc==2 && !strcmp(argv[1],"pickup")){
        CHECK(level.spawnCount==37 && level.spawns!=spawns && level.spawns[0]==&donor);
        CHECK(donor.flags==33 && donor.nextCount==2 && donor.x==5 && donor.way[0].z==7);
        missionTick(&player);
        for(int i=5;i<level.spawnCount;i++){
            Spawn *s=level.spawns[i];
            CHECK(s==&mission.pickup[i-5] && !s->actor && !s->made && !s->nextCount);
            CHECK(s->flags==(i==5?33:32) && s->what==19 && !s->script && s->wayCount==1);
            CHECK(s->x==-32768 && s->y==i && s->z==32767);
            CHECK(s->way[0].x==s->x && s->way[0].y==s->y && s->way[0].z==s->z);
        }
        free(mission.spawns);
        free(mission.states);
        return 0;
    }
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
    subprocess.run(['cc', '-std=c11', '-Werror', '-I', native, '-x', 'c', '-', '-lm', '-o', binary],
                    input=source, text=True, check=True, env=dict(os.environ, TMPDIR=directory))
    entry = 'when\nif start\ndo 0 log Berth|Closed.||||||Ship|314\r\n'
    subprocess.run([binary, 'log'], text=True, check=True, input=(
        entry + 'when\nif start\ndo 1 log Customs|Received.||||||Shipment|314\n'))
    for bad in ('do -1 log', 'do 0log', 'do 0 log |', 'do 0 log ' + 'X'*32):
        result = subprocess.run([binary], text=True, input=entry.replace('do 0 log', bad), capture_output=True)
        assert result.returncode == 1, bad
    print('Ship log: delayed records, checkpoint duplicates, no HUD objectives and invalid entries passed')
    activation = 'overlay\nwhen\nif start\ndo 1 signal 1\n'
    subprocess.run([binary, 'signal'], text=True, check=True, input=activation)
    for bad in ('0', '2', '1.5', '-1', '+1', '1 2', '257', '9999999999999'):
        result = subprocess.run([binary, 'signal'], text=True, capture_output=True,
                                input=activation.replace('signal 1', 'signal ' + bad))
        assert result.returncode == 1 and 'Rejected:' in result.stderr, bad
    print('Level movers: delayed signal, bounds and malformed IDs passed')
    subprocess.run([binary, 'lock'], text=True, check=True, input=(
        pieces + 'item 79 500 0 0\nlock A 79\nwhen\nif press A\ndo 0 win\n'))
    for invalid in ('item 50 1 2 3', 'item 85 1 2 3', 'item 79 1 32768 3', 'item 79 1 2 3 extra',
                    'item 79 1 2 3\nitem 79 1 2 3', 'lock A 80\nlock A 79', 'lock X 79',
                    'lock A 85', 'lock A 78 79', 'when\nlock A 80'):
        result = subprocess.run([binary], input=pieces + invalid, text=True, capture_output=True)
        assert result.returncode == 1, (invalid, result.returncode)
    print('Inventory: wrong key, height, wall, held press, fresh press and one-time collection passed')
    slab = 'piece slab 0 256 0 256 0 100 1 2 0 0 0\n'
    rock = slab + 'rock slab\n'
    trigger = 'when\nif stand slab\ndo 3 dust '
    subprocess.run([binary, 'rock'], text=True, check=True,
                   input=rock + trigger + '-32768 5 32767 512\r\n')
    for invalid in (rock+'rock slab\n', slab+'rock missing\n', rock+'button slab\n',
                    slab+'button slab\nrock slab\n', slab+'rock slab extra\n',
                    rock.replace('0 0 0\n', '0 0 1\n'), rock.replace('0 100', '0 0'),
                    *(rock + trigger + args + '\n' for args in (
                        '1 2 3 0', '1 2 3 513', '0 0 -32769 4', '0 32768 0 1',
                        'nan 0 0 1', '0 0 0 1.5', '0-2 2 1', '1 2 3', '1 2 3 4 extra'))):
        result = subprocess.run([binary], input=invalid, text=True, capture_output=True)
        assert result.returncode == 1, (invalid, result.returncode)
    print('Rock contacts, delayed dust and invalid directives passed')
    subprocess.run([binary, 'hold'], text=True, check=True, input=(
        slab.replace('0 0 0\n', '0 1 0\n') + 'piece switch 260 270 0 100 0 100 1 2 0 0 0\nbutton switch\n'
        'when\nif hold slab 3\nif press switch\ndo 1 say short\n'
        'when\nif press switch\nif\thold slab\t005\r\ndo 0 say long\ndo 3 win\n'))
    subprocess.run([binary, 'hold-rock'], text=True, check=True, input=(
        rock + 'when\nif hold slab 2\ndo 0 win\n'))
    for valid in ('hold X 1', 'hold X 32767', 'hold X ' + '0'*498 + '1'):
        check(binary, [valid])
    for rule in ('hold', 'hold X', 'hold Z 1', 'hold X 0', 'hold X +1', 'hold X -1',
                 'hold X 32768', 'hold X 3.0', 'hold X 2 extra', 'hold X 1\x00', 'hold X\v1',
                 'hold X\r 1', 'hold X ' + '9'*80, 'hold X ' + '0'*499 + '1',
                 'hold X 2\nif stand A', 'stand X\nif hold X 1', 'hold X 2\nif hold A 3'):
        check(binary, [rule], reject=True)
    print('Timed plates: prerequisites, resets, moving and sloped contact, countdown and input limits passed')
    orders = ('overlay\r\ngroup tank 1\nwhen\nif start\ndo\t02 bombard tank\n'
              'when\nif marked tank\ndo 0 say fired\nwhen\nif marked tank\nif dead tank\ndo 0 win\n')
    subprocess.run([binary, 'siege'], text=True, check=True, input=orders)
    for args, data in [([], orders), (['siege'], orders.split('\n', 1)[1]),
                       (['siege'], orders.replace('group tank 1', 'group tank')),
                       (['siege'], orders.replace('bombard tank', 'say nothing')),
                       *((['siege'], orders.replace('do\t02 bombard tank', row)) for row in (
                           'do -0 bombard tank', 'do +2 bombard tank', 'do 2bombard tank', 'do 0 bombard',
                           'do 2 bombard tank extra', 'do 0 bombard missing', 'do 2 bombard\vtank',
                           'do 2147483648 bombard tank', 'do 2 bombard tank'.ljust(510))),
                       *((['siege'], orders.replace('if marked tank', row)) for row in (
                           'if marked', 'if marked tank extra', 'if marked missing', 'if marked\rtank'))]:
        result = subprocess.run([binary, *args], input=data, text=True, capture_output=True)
        assert result.returncode == 1 and ('Rejected:' in result.stderr or 'no group' in result.stderr), data
    print('Catapult orders: marked overlay, delayed targeting, death scripts and invalid groups passed')
    city = 'overlay\r\ncityEscort\r\n'
    subprocess.run([binary, 'city'], text=True, check=True, input=city)
    for args, data in [([], city), (['city'], 'cityEscort\n'), (['city'], city + 'cityEscort\n'),
                       (['city'], 'overlay\ncityEscort bad\n'), (['city'], 'overlay\nwhen\ncityEscort\n')]:
        result = subprocess.run([binary, *args], input=data, text=True, capture_output=True)
        assert result.returncode == 1 and 'Rejected:' in result.stderr, data
    print('Coruscant escort: restricted to the marked overlay before the first rule')
    pickups = 'overlay\r\n' + ''.join(f'pickup {i} 0 -32768 {i} 32767\r\n' for i in range(5, 37))
    subprocess.run([binary, 'pickup'], text=True, check=True, input=(
        pickups + 'group rockets 5\nwhen\nif start\ndo 0 wake rockets\n'))
    valid = 'pickup 5 0 0 0 0\n'
    for kind in range(9, 29):
        result = subprocess.run([binary, 'kind', str(kind)], input='overlay\n' + valid, text=True, capture_output=True)
        assert result.returncode == int(kind in (9, 11, 12, 16, 28)), (kind, result.returncode)
    for invalid in (valid, '\noverlay\n' + valid, pickups + 'pickup 37 0 0 0 0\n',
                    'overlay\n' + valid + 'pickup 6 5 1 2 3\n', 'overlay\nwhen\n' + valid,
                    *('overlay\npickup ' + args + '\n' for args in (
                        '4 0 0 0 0', '6 0 0 0 0', '5 -1 0 0 0', '5 1 0 0 0', '5 2 0 0 0',
                        '5 3 0 0 0', '5 4 0 0 0', '5 0 0 0', '5 0 0 0 0 extra', '5 0 0-1 1',
                        '5 0 32768 0 0', '5 0 0 -32769 0', '5 0 0 0 99999999999999999999'))):
        result = subprocess.run([binary], input=invalid, text=True, capture_output=True)
        assert result.returncode == 1, (invalid, result.returncode)
    print('Overlay pickups: donor, position, activation, capacity and invalid records passed')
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
