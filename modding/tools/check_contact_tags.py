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
#include <stdlib.h>
#include <string.h>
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
#define FACE_HOLD 0x200
#define FACE_FALL 2
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
#define FAR_AWAY 0x7fffffff
#define ABS(x) ((x)<0?-(x):(x))
static int crateVisible(int n){return 1;}
int ratan2(int y,int x){return (int)lround(atan2(y,x)*651.8986469);}
#define CHECK assert
typedef struct {u32 face;int thing;SVec corners[4];int crate;} NativeCrateFace;
static NativeCrateFace crates[2];
static const NativeCrateFace *crateFaces(SVec *at){return crates;}
static int perimeter;
static int useHoldPerimeters(void){return perimeter;}
#include "world_tiles.h"
#include "holds.h"
"""
    source += world[world.index("typedef struct {Vec a,u,v,n;"):world.index("static void buildSurfaces")]
    source += world[world.index("void beginFaceSearch"):world.index("int isPointInsideFaceXY")]
    source += world[world.index("void copyFoundFaceToHit"):world.index("int findLowCeilingClearance")]
    source += r"""
static void tags(int current){
    perimeter=current;
    holds.count=holds.fixed=0;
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
        Vec tri[]={hits[i].a,{10,y[i],5},{-10,y[i]+10,5}};
        blockHold(0,0,0,0x80000081u+i,kinds+i,tri,(int[]){0,1,2,2});
    }
    holds.fixed=holds.count;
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

static void perimeters(void){
    Face face={FACE_HOLD},art={0x80000000u|FACE_HOLD},plain={8};
    Vec quad[]={{0,0,5},{100,0,5},{0,100,5},{100,100,5}};
    int strip[]={0,1,2,3};
    holds.count=holds.fixed=0;
    blockHold(0,0,0,0,&art,quad,strip);
    blockHold(0,0,0,0,&plain,quad,strip);
    assert(!holds.count);
    blockHold(0,0,0,0x8a,&face,quad,strip);
    holds.fixed=holds.count;
    SVec at={40,40,5},to={60,60,5},edge={7,8,9};
    // This reach crosses the draw diagonal but never leaves the surface.
    Surface half={.a=quad[0],.u={100,0,0},.v={0,100,0},.n={0,0,1},
                  .contact={.kind=&face,.crate=-1}};
    unsigned index=0;
    surfaces=&half;
    grid[cell(40)][cell(40)]=(Bucket){.items=&index,.count=1};
    perimeter=0;
    assert(findNearestGrabbableEdge(&at,&to,&edge,128,51,1536,341)==1536);
    assert(edge.x==50 && edge.y==50);
    perimeter=1;
    edge=(SVec){7,8,9};
    assert(findNearestGrabbableEdge(&at,&to,&edge,128,51,1536,341)==FAR_AWAY);
    assert(edge.x==7 && edge.y==8 && edge.z==9);
    at=(SVec){50,-10,5};to=(SVec){50,10,5};
    assert(findNearestGrabbableEdge(&at,&to,&edge,128,51,0,341)==0);
    assert(edge.x==50 && edge.y==0 && edge.z==5 && ledgeTag==0x8a);
    holds.count=0;
    blockHold(0,0,0,0x40000081,&face,quad,(int[]){1,0,3,2});
    assert(findNearestGrabbableEdge(&at,&to,&edge,128,51,0,341)==0 && ledgeTag==0x81);
    holds.count=0;
    blockHold(0,0,0,0,&face,quad,(int[]){0,1,2,2});
    SVec *tri=holds.items[0].surface.corners;
    assert(tri[1].y==100 && tri[2].x==100 && !memcmp(tri+2,tri+3,sizeof(SVec)));

    // Two adjacent SWAMP vine sections, from both sides and at the join.
    Face vine={0x608};
    holds.count=0;
    for(int y=8448;y<=8704;y+=256){
        Vec v[]={{-10812,y,-26368},{-10800,y,-26368},{-10812,y+256,-26368},{-10800,y+256,-26368}};
        blockHold(-11008,y,-26624,3,&vine,v,strip);
    }
    holds.fixed=holds.count;
    for(int y=8448;y<=8960;y++){
        at=(SVec){-10783,y,-26611};to=(SVec){-10834,y,-26368};
        assert(findNearestGrabbableEdge(&at,&to,&edge,128,51,1024,910)==1024);
        assert(edge.x==-10800 && edge.y==y && edge.z==-26368 && ledgeTag==3);
        at.x=-10829;to.x=-10778;
        assert((findNearestGrabbableEdge(&at,&to,&edge,128,51,3072,910)&4095)==3072);
        assert(edge.x==-10812 && edge.y==y);
    }
    at.y=to.y=8961;
    assert(findNearestGrabbableEdge(&at,&to,&edge,128,51,3072,910)==FAR_AWAY);
}

static void order(void){
    Face kinds[4]={{FACE_HOLD},{FACE_HOLD},{FACE_HOLD},{FACE_HOLD}};
    Vec q[]={{0,0,0},{100,0,0},{0,100,0},{100,100,0}};
    holds.count=0;
    int ids[]={0,1,2,3};
    blockHold(0,0,0,1,kinds,q,ids);
    blockHold(0,0,-256,2,kinds+1,q,ids);
    holds.fixed=holds.count;
    qsort(holds.items,holds.fixed,sizeof(Hold),holdOrder);
    crates[0].face=(u32)(kinds+2);
    s16 bounds[]={0,100,0,100,0,100};
    int uv[]={2,0,3,1};
    moverHold(0x80000000u,kinds+3,bounds,q,uv);
    moverHold(0x40000,kinds+3,bounds,q,uv);
    assert(holds.count==2);
    moverHold(0,kinds+3,bounds,q,uv);
    SVec a={50,-10,-5},b={50,10,0};
    HoldSearch s=nearbyHolds(&a,&b,4);
    assert(nextHold(&s)->face==(u32)(kinds+1));
    assert(nextHold(&s)->face==(u32)kinds);
    assert(nextHold(&s)==crates);
    const LedgeSurface *m=nextHold(&s);
    assert(m->face==(u32)(kinds+3) && m->corners[0].y==0 && m->corners[1].y==100);
    assert(!nextHold(&s));
    holds.count=holds.fixed;
    crates[0].face=0;
    a.z=b.z=10;
    s=nearbyHolds(&a,&b,4);
    assert(nextHold(&s)->face==(u32)kinds && !nextHold(&s));
}

int main(void){
    tags(0);
    tags(1);
    perimeters();
    order();
    free(holds.items);
}
"""
    with TemporaryDirectory(dir="/tmp/opencode", prefix="contact-tags-") as tmp:
        exe = Path(tmp) / "check"
        subprocess.run(["cc", "-std=gnu11", "-I", native,
                        "-x", "c", "-", "-lm", "-o", exe], input=source,
                       text=True, cwd=tmp, check=True)
        subprocess.run([exe], cwd=tmp, check=True)
    print("Contact tags, legacy searches, ledges, both sides of the vine, seams and mover order passed")


if __name__ == "__main__":
    main()
