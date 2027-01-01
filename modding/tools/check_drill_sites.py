"""Linux host geometry check: nice -n 14 python3 -IB modding/tools/check_drill_sites.py"""
from pathlib import Path
from struct import pack, unpack_from
from subprocess import run
import sys
from tempfile import TemporaryDirectory

tools = Path(__file__).resolve().parent
sys.path.insert(0, str(tools))
from map import World

native = tools.parents[1] / 'native'
world = (native / 'world.h').read_text()
game = (native / 'include/game.h').read_text()
source = r'''
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#define _stricmp strcasecmp
#define CHECK assert
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
typedef unsigned u32;
typedef struct { short x,y,z,pad; } SVec;
typedef struct { float x,y,z; } Vec;
typedef struct { unsigned flags; } Face;
typedef struct { Face *kind; } Contact;
typedef struct { SVec at; int around; } Player;
typedef struct { int what,wayCount; SVec way[128]; } Spawn;
typedef struct { int spawnCount; Spawn **spawns; } Level;
typedef struct ListNode { struct ListNode *next; } ListNode;
typedef struct { char name[36]; } BodyKind;
#define BODY_BALL ((BodyKind*)1)
typedef struct { int x,y,z,radius,height; BodyKind *kind; } Body;
static struct { ListNode *first; int count; } bodies;
static Player player,*D_8007A7A8=&player;
static Level level,*D_8009A9A0=&level;
static int battlefield;
static float cameraDistance=480;
static unsigned vertices,capacity;
static struct { Vec p; } mesh[600000];
static Face faces[200000];
static Contact contacts[200000];
enum {DR_RIFLE,DR_ROLLER,DR_VULTURE,DR_TYPES,DR_LIMIT=4096};
'''
source += game[game.index('#define FACE_FALL'):game.index('/* ---- animation ----')]
source += world[world.index('typedef struct {Vec a,u,v,n;'):world.index('void beginFaceSearch')]
source += world[world.index('int isPointInsideFaceXY'):world.index('int getFaceHeightAboveSearchPoint')]
source += r'''
#include "heading.h"
#include "drill_sites.h"
static DrillSite out[DR_LIMIT],again[DR_LIMIT];
static struct { ListNode node; Body b; } live[DR_LIMIT];
static void readData(void *p,size_t n){assert(fread(p,1,n,stdin)==n);}
static void hazards(void){
    // One square deck and an optional triangle across its centre.
    Vec points[]={{0,0,0},{512,0,0},{0,512,0},{0,512,0},{512,0,0},{512,512,0},
                  {256,0,0},{256,512,0},{256,512,256}};
    capacity=9;
    for(int i=0;i<9;i++){mesh[i].p=points[i];contacts[i/3].kind=&faces[i/3];}
    vertices=6;
    buildSurfaces(1);
    DrillSpace *d=calloc(1,sizeof *d);
    d->radius=55;d->height=240;
    player.at=(SVec){-1024,-1024,0};
    SVec p={0};
    assert(drillFit(d,256,256,&p,1));
    // A good floor can still put a spawn inside the battlefield camera.
    // The original 512-unit gap misses this position behind the player.
    player.at=(SVec){1116,256,0};
    assert(drillFit(d,256,256,&p,1));
    cameraDistance=950;
    assert(!drillFit(d,256,256,&p,1));
    // The centre clears the camera at 1000, but the hull still clips it.
    player.at.x=256+1000;
    assert(!drillFit(d,256,256,&p,0));
    player.at.x=256+1025;
    assert(drillFit(d,256,256,&p,0));
    player.at=(SVec){-1024,-1024,0};
    assert(drillFit(d,256,256,&p,1));
    assert(!drillFit(d,40,256,&p,1));
    unsigned flags[]={FACE_FALL,FACE_WATER,14u<<26,FACE_BUTTON,FACE_MOVES,FACE_BELT};
    for(unsigned i=0;i<sizeof flags/sizeof *flags;i++){
        faces[0].flags=flags[i];
        assert(!drillFit(d,256,256,&p,1));
    }
    faces[0].flags=0;
    faces[2].flags=3;
    vertices=9;
    buildSurfaces(0);
    assert(!drillFit(d,160,256,&p,1));
    buildSurfaces(1);
    assert(!drillFit(d,200,256,&p,1));
    assert(drillFit(d,160,256,&p,1));
    free(d);
    vertices=0;
}
static void mixed(int want){
    DrillSpace *space=calloc(1,sizeof *space);
    assert(space && !bodies.count);
    int groups=0,full=0;
    for(int kind=DR_VULTURE;kind>=DR_RIFLE;kind--){
        int n=kind==DR_VULTURE?256:kind==DR_ROLLER?512:want-bodies.count;
        int r=space->radius=kind==DR_VULTURE?168:kind==DR_ROLLER?105:55;
        int h=space->height=kind==DR_VULTURE?352:240;
        int saved=deltaZ;
        assert(drillSites(out,n,kind,0,222,1)==n && deltaZ==saved);
        assert(drillSites(again,n,kind,0,222,1)==n && !memcmp(out,again,n*sizeof *out));
        int group=-1,size=0;
        for(int i=0;i<n;i++){
            SVec a=out[i].at,p=a;
            // Recheck floor, rim, clearance, camera, perimeter and patrol routes.
            assert(drillFit(space,a.x,a.y,&p,0) && p.z==a.z);
            if(out[i].group!=group){group++;size=0;}
            assert(out[i].group==group && ++size<=8 && out[i].angle==out[i+1-size].angle);
            full+=size==8;
            int linked=size==1;
            for(int j=i+1-size;j<i && !linked;j++){
                SVec b=out[j].at,mid={(a.x+b.x)/2,(a.y+b.y)/2,(a.z+b.z)/2};
                linked=abs(a.z-b.z)<=56 && hypotf(a.x-b.x,a.y-b.y)<=2*r+49 &&
                       drillFloor(&mid,24) && drillClear(mid,r+27,h);
            }
            assert(linked);
            for(int j=0;j<bodies.count;j++){
                Body b=live[j].b;
                int x=a.x-b.x,y=a.y-b.y,gap=r+b.radius+48;
                assert(x*x+y*y>=gap*gap);
            }
            int id=bodies.count++;
            live[id].b=(Body){a.x,a.y,a.z,r,h,NULL};
            live[id].node.next=bodies.first;bodies.first=&live[id].node;
        }
        groups+=group+1;
    }
    assert(bodies.count==want && full*8>want/2);
    printf("mixed %d: %d groups, %d full\n",want,groups,full);
    bodies.count=0;bodies.first=NULL;
    free(space);
}
int main(void){
    hazards();
    readData(&battlefield,4);readData(&player,sizeof player);
    cameraDistance=battlefield?950:480;
    readData(&level.spawnCount,4);
    level.spawns=calloc(level.spawnCount,sizeof(Spawn*));
    for(int i=0;i<level.spawnCount;i++){
        Spawn *s=level.spawns[i]=calloc(1,sizeof *s);
        readData(s,8);
        assert(s->wayCount<=128);
        readData(s->way,s->wayCount*sizeof(SVec));
    }
    while(fread(&faces[vertices/3],4,1,stdin)){
        assert(vertices+3<600000);
        contacts[vertices/3].kind=&faces[vertices/3];
        readData(mesh+vertices,3*sizeof *mesh);
        vertices+=3;
    }
    capacity=vertices;
    buildSurfaces(1);
    for(int ahead=0;ahead<=1;ahead++)for(int kind=0;kind<3;kind++){
        int r=kind==0?55:kind==1?105:168;
        clock_t start=clock();
        int n=drillSites(out,1024,kind,ahead,222,0);
        double ms=(clock()-start)*1000./CLOCKS_PER_SEC;
        assert(n>0 && n<=1024);
        if(battlefield && !kind && !ahead)assert(n==1024);
        assert(n==drillSites(again,1024,kind,ahead,222,0));
        assert(!memcmp(out,again,n*sizeof *out));
        int group=0,size=0;
        for(int i=0;i<n;i++){
            SVec a=out[i].at;
            if(out[i].group!=group){assert(size);group++;size=0;}
            assert(out[i].group==group && ++size<=8);
            assert(out[i].angle==out[i+1-size].angle);
            assert(hypotf(a.x-player.at.x,a.y-player.at.y)>=cameraDistance+r);
            if(ahead){
                float t=player.around/651.89865f;
                assert((a.y-player.at.y)*cosf(t)-(a.x-player.at.x)*sinf(t)>320);
            }
            if(battlefield)assert(a.x>-11264+r && a.x<5120-r && a.y>-16384+r && a.y<-4096-r);
            for(int j=0;j<i;j++){
                SVec b=out[j].at;
                assert(abs(a.z-b.z)>204 || hypotf(a.x-b.x,a.y-b.y)>=2*r);
            }
            static BodyKind models[]={{"baron.baf"},{"destroyr.baf"},{"drdfitr.baf"}};
            live[i].b=(Body){a.x,a.y,a.z,35,352,models+kind};
            live[i].node.next=bodies.first;bodies.first=&live[i].node;bodies.count++;
        }
        int next=drillSites(again,1024,kind,ahead,222,0);
        for(int i=0;i<next;i++)for(int j=0;j<n;j++){
            SVec a=again[i].at,b=out[j].at;
            assert(abs(a.z-b.z)>204 || hypotf(a.x-b.x,a.y-b.y)>=2*r);
        }
        bodies.count=0;bodies.first=NULL;
        printf("%s kind %d: %d in %d groups (%.1f ms), then %d\n",
               ahead?"ahead":"map",kind,n,group+1,ms,next);
    }
    if(battlefield){
        mixed(2048);
        mixed(4096);
    }
    freeSurfaces();
    for(int i=0;i<level.spawnCount;i++)free(level.spawns[i]);
    free(level.spawns);
}
'''


def geometry(name):
    path = next(p for folder in ('built', 'extracted')
                if (p := tools.parent / folder / (name + '.LVL')).exists())
    data = path.read_bytes()
    level = World(data)
    count, table = unpack_from('<II', data, 332)
    result = bytearray(pack('<i4hii', name == 'BATTLE', *unpack_from('<4h', data, 44),
                            unpack_from('<h', data, 54)[0], count))
    for i in range(count):
        p = level.word(table + i*4)
        n, = unpack_from('<h', data, p+98)
        result += pack('<ii', data[p+24], n) + data[p+100:p+100+n*8]
    for x, y, z, _, block in level.blocks():
        for _, flags, _, points in level.faces(x, y, z, block):
            if name == 'BATTLE' and flags == 0x80000000:
                continue
            for i in range(len(points)-2):
                result += pack('<I9f', flags, *points[i], *points[i+1], *points[i+2])
    return result


if __name__ == '__main__':
    with TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'check'
        run(['cc', '-std=c11', '-O2', '-I', native, '-x', 'c', '-', '-lm', '-o', exe],
            input=source.encode(), check=True)
        for name in ('FEDSHIP', 'GARDEN', 'BATTLE'):
            print(name, flush=True)
            run([exe], input=geometry(name), check=True)
