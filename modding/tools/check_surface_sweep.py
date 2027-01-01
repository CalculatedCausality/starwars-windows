"""Linux host: nice -n 10 python3 -IB modding/tools/check_surface_sweep.py"""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / 'native'
world = (native / 'world.h').read_text()
viewer = (native / 'viewer.c').read_text()
save = (native / 'save.h').read_text()
source = r'''
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define CHECK assert
#define FACE_BUTTON 0x40000
#define FACE_TWO_SIDES 0x800
#define PLAYER_WAITS 1
#define STATE_SWIM 2
typedef unsigned u32;
typedef unsigned char u8;
typedef struct {short x,y,z;} SVec;
typedef struct {unsigned flags;} Face;
typedef struct {int mode,state;SVec at,to;} Player;
static Player *D_8007A7A8;
static unsigned ticks;
static int recording,restoring;
static struct {u8 pad;} inputs[2];
static SVec nativeContact,nativeNormal;
static Face floorFace={3},plate={FACE_BUTTON|FACE_TWO_SIDES|3},crate={3},carrier;
static int visits,calls;
static float carrierTime;
static int crateVisible(int i){return i==7;}
'''
source += viewer[viewer.index('typedef struct {float x,y,z;} Vec;'):viewer.index('static Vec eye;')]
flags = save.index('enum { KEEP_BURST=')
source += save[flags:save.index(';', flags)+1] + '\n'
source += save[save.index('static int replayPad('):save.index('static int useHoldPerimeters(')]
source += world[world.index('typedef struct {Vec a,u,v,n;'):world.index('void beginFaceSearch')]
source += r'''
static Face *carrierSweep(Vec a,Vec dir,int radius,int mask,float *best){
    calls++;
    if(carrierTime>=*best)return NULL;
    *best=carrierTime;nativeNormal=(SVec){4096,0,0};
    return &carrier;
}
'''
sweep = world[world.index('int findSphereSweepHitFace'):world.index('int slideAlongWall')]
source += sweep.replace('Surface *s=surfaces+', 'visits++;Surface *s=surfaces+')
source += r'''
static void triangle(Face *face,int z,int reverse){
    contacts[vertices/3]=(Contact){face,0,face==&crate?7:-1};
    mesh[vertices].p=(Vec){0,0,z};
    mesh[vertices+1+reverse].p=(Vec){256,0,z};
    mesh[vertices+2-reverse].p=(Vec){0,256,z};
    vertices+=3;
}
static void check(SVec a,SVec b,int r,int count,Face *face,int z,int nz,int origin){
    visits=calls=0;
    nativeContact=nativeNormal=corner=(SVec){1,2,3};lastCrate=9;
    assert(findSphereSweepHitFace(&a,&b,0,r,3,2,1)==(int)face);
    assert(calls==1 && visits==count);
    SVec keep={1,2,3},p={64,64,z},n={face==&carrier?4096:0,0,nz},c={0,0,origin};
    if(face==&carrier)c=p;
    assert(!memcmp(&nativeContact,face?&p:&keep,sizeof p));
    assert(!memcmp(&nativeNormal,face?&n:&keep,sizeof n));
    assert(!memcmp(&corner,face?&c:&keep,sizeof c));
    assert(lastCrate==(face?(face==&crate?7:-1):9));
}
static void swim(void){
    // Outward normal -X, as on the west side of the Gardens. A step
    // starts outside the collision radius and crosses into it.
    static Face wall={1};
    vertices=3;
    contacts[0]=(Contact){.kind=&wall,.crate=-1};
    mesh[0].p=(Vec){0,256,0};mesh[1].p=(Vec){0,0,0};mesh[2].p=(Vec){0,256,256};
    buildSurfaces(1);
    Player p={.state=STATE_SWIM,.at={80,192,0},.to={49,192,0}};
    D_8007A7A8=&p;
    #define HIT() findSphereSweepHitFace(&p.at,&p.to,128,65,3,2,1)
    recording=1;inputs[0].pad=SWIM_WALLS;
    assert(HIT()==(int)&wall && inputs[0].pad==SWIM_WALLS);
    ticks=1;inputs[1].pad=BREAK_RIFLE;
    p.state=0;
    assert(HIT()==(int)&wall && inputs[1].pad==BREAK_RIFLE);
    p.state=STATE_SWIM;
    SVec probe=p.to;
    assert(findSphereSweepHitFace(&p.at,&probe,128,65,3,2,1)==(int)&wall);
    assert(!HIT() && inputs[1].pad==(SWIM_WALLS|BREAK_RIFLE));
    restoring=1;
    assert(!HIT());
    inputs[1].pad=KEEP_BURST;
    assert(HIT()==(int)&wall && inputs[1].pad==KEEP_BURST);
    restoring=0;
    wall.flags|=FACE_TWO_SIDES;
    assert(HIT()==(int)&wall);
    wall.flags=1;
    contacts[0].mirrored=1;buildSurfaces(1);
    assert(HIT()==(int)&wall);
    p.at.x=32;p.to.x=12;
    assert(HIT()==(int)&wall);
    p.at.x=-80;p.to.x=-49;
    assert(!HIT());
    contacts[0].mirrored=0;buildSurfaces(1);
    assert(HIT()==(int)&wall);
    // A moving panel still blocks from behind.
    vertices=0;buildSurfaces(1);vertices=3;buildSurfaces(0);
    p.at.x=80;p.to.x=49;
    assert(HIT()==(int)&wall);
    D_8007A7A8=NULL;
    #undef HIT
}
int main(void){
    for(int x=-65536;x<=65536;x++)assert(cell(x)==queryCell(x));
    Vertex points[12];Contact kinds[4];
    mesh=points;contacts=kinds;capacity=12;carrierTime=2;
    triangle(&floorFace,0,0);triangle(&plate,0,1);buildSurfaces(1);
    SVec high={64,64,128},low={64,64,-128},edge={64,64,32};
    check(high,high,32,0,NULL,0,0,0);
    check(edge,edge,32,2,&plate,32,4096,0);
    check(high,edge,32,2,&plate,32,4096,0);
    check(low,high,32,2,&plate,-32,-4096,0);
    check((SVec){-8128,64,128},(SVec){8256,64,-128},0,2,&plate,0,4096,0);
    triangle(&crate,96,0);buildSurfaces(0);
    check(high,high,32,1,&crate,128,4096,96);
    carrierTime=.25f;
    check(high,high,16,1,&carrier,128,0,0);
    vertices=fixedVertices;buildSurfaces(0);
    check(high,low,0,2,&carrier,64,0,0);
    carrierTime=2;
    triangle(&floorFace,96,0);buildSurfaces(1);
    // The raised face follows the two flat ones. It must still be visited.
    assert(grid[64][64].flat==2 && grid[64][64].items[0]==1);
    check(high,high,32,1,&floorFace,128,4096,96);
    check(edge,edge,32,3,&plate,32,4096,0);
    // A sloping face ends the flat run even when all anchors are at zero.
    mesh[7].p.z=224;mesh[6].p.z=mesh[8].p.z=0;buildSurfaces(1);
    check(high,high,32,1,NULL,0,0,0);
    // Sort a new raised plate ahead of the flat run; neither the slope
    // nor the lower button can be skipped on a stationary ground probe.
    triangle(&plate,96,0);buildSurfaces(1);
    assert(grid[64][64].flat==1 && grid[64][64].items[0]==3);
    check(high,high,32,4,&plate,128,4096,96);
    check(edge,edge,32,3,&plate,32,4096,0);
    // A slope first leaves no skippable prefix.
    vertices=9;mesh[4].p.z=224;buildSurfaces(1);
    assert(!grid[64][64].flat);
    check(high,high,32,3,NULL,0,0,0);
    vertices=0;triangle(&floorFace,96,0);buildSurfaces(1);
    check(low,low,32,0,NULL,0,0,0);
    check(high,high,32,1,&floorFace,128,4096,96);
    swim();
    freeSurfaces();
}
'''

# Keep static Face addresses representable by the Windows port's 32-bit return type.
with TemporaryDirectory() as directory:
    binary = Path(directory) / 'sweep'
    subprocess.run(['cc', '-std=c11', '-O2', '-no-pie', '-Werror', '-Wno-pointer-to-int-cast',
                    '-x', 'c', '-', '-lm', '-o', binary], input=source, text=True, check=True)
    subprocess.run([binary], check=True)
