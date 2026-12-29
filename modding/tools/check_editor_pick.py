"""Compile an in-memory perspective picker test without graphics or game files."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TEST = r'''
#include <assert.h>
#include <strings.h>
#define _stricmp strcasecmp
#define near
#define far
#include "pick.h"

int editorPlayerKind(int who){assert(who==3);return 2;}
int editorModelOffset(int kind,int xyz[3]){
    xyz[0]=kind==1?30:0;xyz[1]=xyz[2]=0;return 1;
}
int editorModelBounds(int kind,float low[3],float high[3]){
    low[0]=kind==1?40:-5;high[0]=low[0]+10;
    low[1]=-4;high[1]=4;low[2]=0;high[2]=12;
    return 1;
}
static void check(double a,double b){assert(fabs(a-b)<1e-7);}
int main(void){
    EdCamera c={{0,0,5},0,0,800,500};
    EdPick p;
    uint8_t b[2048]={0},*s=b+512;
    EdDoc d={.now={.lvl=b,.size=sizeof b}};
    edPutWord(b+0x28,3);edPutShort(b+0x2e,150);
    edPutWord(b+0x14c,1);edPutWord(b+0x150,448);edPutWord(b+448,512);
    edPutWord(b+0x1c,460);edPutWord(b+464,640);
    s[65]=1;edPutShort(s+68,-30);edPutShort(s+70,90);
    edPutShort(s+98,2);edPutShort(s+108,10);edPutShort(s+110,50);edPutShort(s+112,5);
    #define pick(type,through) edPick(&d,c,400,250,100,type,through,&p)
    assert(!pick(ED_ACTOR,0));
    assert(pick(-1,0) && p.ref.type==ED_PLAYER);check(p.distance,146);
    edPutShort(s+18,1027);
    assert(pick(-1,0) && p.ref.type==ED_ACTOR);check(p.distance,100);
    check(p.point.y,100);check(p.point.z,5);
    d.now.selected=(EdRef){ED_PLAYER,0,0};
    assert(!edPick(&d,c,480,250,100,ED_WAY,0,&p));
    d.now.selected=(EdRef){ED_ACTOR,0,0};
    assert(edPick(&d,c,480,250,100,ED_WAY,0,&p) && p.ref.point==1);
    d.now.selected=p.ref;
    assert(edPick(&d,c,480,250,100,ED_WAY,0,&p) && p.ref.point==1);
    assert(!edPick(&d,c,480,250,100,-1,0,&p));
    d.now.selected.id=1;
    assert(!edPick(&d,c,480,250,100,ED_WAY,0,&p));

    EdTriangle walls[2]={0};
    for(int i=0;i<2;i++){
        int y=i?80:2;
        walls[i]=(EdTriangle){.slot=i,.flags=1,
            .p={{.x=-50,.y=y},{.x=50,.y=y},{.y=y,.z=50}}};
    }
    d.terrain=(EdTerrain){.tri=walls,.triangles=2,.slots=2};
    assert(!pick(-1,0));assert(pick(-1,1));check(p.distance,100);
    assert(pick(ED_BLOCK,1) && p.ref.id==1);check(p.distance,80);
    assert(!edPick(&d,c,400,250,4,ED_BLOCK,0,&p));
    assert(!edPick(&d,c,400,250,4,ED_ACTOR,1,&p));
    for(int i=0;i<3;i++)walls[1].p[i].y=99;
    assert(pick(ED_ACTOR,0));
    c.eye.y=-59910;
    assert(!pick(ED_ACTOR,1));assert(pick(ED_BLOCK,0));
    c.eye.y=98;
    assert(pick(ED_ACTOR,0));check(p.distance,4);
    c.eye.y=0;

    /* First mover slot is signal-only; the second has one empty piece. */
    uint8_t *world=b+768,*data=world+28;
    edPutWord(b+20,768);
    int offsets[]={36,60,68,580,580};
    for(int i=0;i<5;i++)edPutWord(world+8+4*i,offsets[i]);
    edPutWord(data+580,1);edPutWord(data+584,5<<15);
    edPutShort(data+8,50);edPutShort(data+10,50);
    edPutShort(data+12,5);edPutShort(data+14,5);
    edPutShort(data+16,8);edPutWord(data+20,1<<21);edPutWord(data+24,0x8000);
    edPutWord(data+28,1<<20);edPutShort(data+32,4);edPutShort(data+34,2<<9);
    d.terrain.movers=2;
    assert(pick(ED_MOVER,0) && p.ref.id==1);check(p.distance,50);

    EdVec o={10,100,5};
    assert(edPickAxis(c,o,20,448,250)==-1);
    assert(edPickAxis(c,o,20,500,258)==0);
    assert(edPickAxis(c,o,20,500,259)==-1);
    assert(edPickAxis(c,o,20,440,180)==2);
    assert(edPickAxis(c,o,20,529,250)==-1);
    double value;
    assert(edDragAxis(c,o,0,500,250,&value));check(value,25);
    assert(edDragAxis(c,o,2,440,210,&value));check(value,15);
    assert(edDragAxis(c,o,1,432,250,&value));check(value,125);
    assert(!edDragAxis(c,o,1,401,250,&value));check(value,125);
    assert(!edDragAxis(c,o,1,400,250,&value));
    assert(!edDragAxis(c,o,3,400,250,&value));
    puts("Perspective picking and axis checks passed");
}
'''


def main():
    scratch = Path("/tmp/opencode/show/phantom/native-editor/pick")
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=scratch) as tmp:
        env = dict(os.environ, TMPDIR=tmp)
        exe = Path(tmp) / "pick"
        subprocess.run([env.get("CC", "cc"), "-std=c11", "-O1", "-Wall", "-Wextra",
                        "-Wno-unused-function", "-fsanitize=address,undefined",
                        "-fno-sanitize-recover=all", "-no-pie", "-Inative/editor",
                        "-x", "c", "-", "-lm", "-o", exe], input=TEST, text=True,
                       cwd=ROOT, env=env, check=True)
        subprocess.run([exe], cwd=tmp, env=env, check=True)


if __name__ == "__main__":
    main()
