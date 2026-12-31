"""Linux host: nice -n 10 python3 -IB modding/tools/check_contact_tags.py"""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    native = Path(__file__).resolve().parents[2] / "native"
    world = (native / "world.h").read_text()
    source = r"""
#include <assert.h>
#include <stdint.h>
#include <math.h>
#include <stddef.h>
typedef uintptr_t u32;
typedef int s32;
typedef short s16;
typedef struct {short x,y,z,pad;} SVec;
typedef struct {float x,y,z;} Vec;
typedef struct {unsigned flags;} Face;
typedef struct {Face *kind;int thing,crate;Vec origin;unsigned char tag;} Contact;
typedef struct {u32 face;int thing;SVec normal,corner;int crate;} FaceHit;
typedef struct {struct {FaceHit under;} hero;int state;} Player;
#define STATE_HANG 1
#define FACE_HOLD 2
#define FACE_FALL 4
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
#define FAR_AWAY 0x7fffffff
#define ABS(x) ((x)<0?-(x):(x))
static int crateVisible(int n){return 1;}
int ratan2(int y,int x){return (int)lround(atan2(y,x)*651.8986469);}
"""
    source += world[world.index("typedef struct {Vec a,u,v,n;"):world.index("static void buildSurfaces")]
    source += world[world.index("void beginFaceSearch"):world.index("int isPointInsideFaceXY")]
    source += world[world.index("void copyFoundFaceToHit"):world.index("int findLowCeilingClearance")]
    source += r"""
int main(void){
    assert(ledgeFraction(524288,-1)==-1); // overflowing signed quotient
    Face kinds[4]={{FACE_HOLD},{FACE_HOLD},{FACE_HOLD},{FACE_HOLD}};
    Surface hits[4]={0};
    unsigned order[]={0,1,2,3};
    int y[]={80,30,30,60};
    surfaces=hits;
    grid[cell(30)][cell(0)]=(Bucket){.items=order,.count=4};
    for(int i=0;i<4;i++){
        hits[i].contact=(Contact){.kind=kinds+i,.crate=-1,.tag=0x81+i};
        hits[i].a=(Vec){-10,y[i],5};
        hits[i].u=(Vec){20,0,0};
        hits[i].v=(Vec){0,10,0};
    }
    Player p={0};
    copyFoundFaceToHit(hits,&p.hero.under);
    assert(playerGroupTag(&p)==0x81 && p.hero.under.face==(u32)kinds);
    assert(p.hero.under.corner.x==-10 && p.hero.under.corner.y==80 && p.hero.under.corner.z==5);
    SVec at={0,0,5},to={0,100,6},edge={1,2,3,4};
    assert(findNearestGrabbableEdge(&at,&to,&edge,1,1,-2048,1)==2048);
    assert(edge.x==0 && edge.y==30 && edge.z==5 && edge.pad==4);
    assert(ledgeFace==(u32)(kinds+1));
    assert(playerGroupTag(&p)==0x81);
    p.state=STATE_HANG;
    assert(playerGroupTag(&p)==0x82);
    edge=(SVec){1,2,3,4};
    assert(findNearestGrabbableEdge(&at,&to,&edge,1,1,2047,1)==FAR_AWAY);
    to.z=7;
    assert(findNearestGrabbableEdge(&at,&to,&edge,1,1,2048,1)==FAR_AWAY);
    assert(edge.x==1 && edge.y==2 && edge.z==3 && edge.pad==4);
    assert(ledgeFace==(u32)(kinds+1));
    assert(playerGroupTag(&p)==0x82);
    p.hero.under.face=0;
    assert(!playerGroupTag(&p));
    p.state=0;
    assert(!playerGroupTag(&p));
    hits[0].contact=(Contact){.kind=kinds,.thing=1,.origin={3,4,5}};
    copyFoundFaceToHit(hits,&p.hero.under);
    assert(!playerGroupTag(&p) && p.hero.under.corner.x==3);
}
"""
    with TemporaryDirectory(dir="/tmp/opencode", prefix="contact-tags-") as tmp:
        exe = Path(tmp) / "check"
        subprocess.run(["cc", "-std=gnu11", "-I", native,
                        "-x", "c", "-", "-lm", "-o", exe], input=source,
                       text=True, cwd=tmp, check=True)
        subprocess.run([exe], cwd=tmp, check=True)
    print("Contact tags: ground, moving face, nearest ledge, tie and missed search passed")


if __name__ == "__main__":
    main()
