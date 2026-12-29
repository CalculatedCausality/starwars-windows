"""Exercise the editor camera, picking and drag maths on in-memory triangles."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TEST = r'''
#include <assert.h>
#include <strings.h>
#include <GL/gl.h>
#define _stricmp strcasecmp
#define near
#define far
#include "pick.h"
#include "../levels.h"
#define MAX_PATH 260
typedef struct {char *name,*art,*source;int original;} EdFiles;
static int edMissing(const char *path){return 1;}
static uint8_t *edReadFile(const char *path,int n,size_t *len,void *stamp,char *error){return NULL;}
typedef void (*PROC)(void);
#define wglGetProcAddress(name) NULL
#include "mesh.h"
#include "guides.h"
int editorPlayerKind(int who){return 0;}
int editorModelBounds(int kind,float low[3],float high[3]){
    for(int i=0;i<3;i++){low[i]=-5;high[i]=5;}
    return 1;
}
int editorModelOffset(int kind,int xyz[3]){return 0;}
int editorModelDraw(int kind,int x,int y,int z,int facing){return 1;}
#include "viewport.h"

static EdTriangle surface(int z){
    return (EdTriangle){.p={{-500,-500,z,0,0},{500,-500,z,0,0},{0,500,z,0,0}}};
}
int main(void){
    uint8_t lvl[512]={0};
    EdTriangle roof=surface(100),platform=surface(50);
    EdDoc d={.now={.lvl=lvl,.size=sizeof lvl},.terrain={.tri=&roof,.triangles=1}};
    EdMesh m={.pieces={.tri=&platform,.triangles=1}};
    EdViewport v={.camera={.w=800,.h=500},.type=-1,.ceiling=INT_MAX,.grid=8};
    edViewFocus(&v,&d,1);
    assert(v.camera.eye.z>60 && v.camera.eye.z<100);
    EdVec point;
    EdRef pick;
    assert(edViewSnap(&v,&d,&m,400,250,&point) && point.z==50);
    assert(edViewHit(&v,&d,&m,400,250,&pick) && pick.type==ED_EVENT);
    v.type=ED_PLAYER;
    assert(!edViewHit(&v,&d,&m,400,250,&pick));
    v.through=1;
    assert(edViewHit(&v,&d,&m,400,250,&pick) && pick.type==ED_PLAYER);
    v.through=0;v.type=-1;
    roof=surface(60);
    assert(!edViewHit(&v,&d,&m,400,250,&pick));
    assert(edViewSnap(&v,&d,&m,400,250,&point) && point.z==60);
    v.ceiling=49;
    assert(!edViewSnap(&v,&d,&m,400,250,&point));
    assert(edViewHit(&v,&d,&m,400,250,&pick) && pick.type==ED_PLAYER);
    assert(edViewBegin(&v,&d,400,250));
    edViewDrag(&v,451,200);
    assert(v.delta.x==8 && v.delta.y==8 && !v.delta.z);
    v.dragging=0;
    assert(edViewBegin(&v,&d,460,250) && v.axis==0);
    edViewDrag(&v,540,200);
    assert(v.delta.x==16 && !v.delta.y && !v.delta.z);
    edViewOrbit(&v,100,140);
    edViewZoom(&v,2);
    edViewPan(&v,50,40);
    double x,y;
    assert(edProject(v.camera,(EdVec){0},&x,&y,NULL));
    assert(fabs(x-450)<1e-6 && fabs(y-290)<1e-6);
    edViewFly(&v,10,20,30);
    assert(edProject(v.camera,v.pivot,&x,&y,NULL));
    assert(fabs(x-400)<1e-6 && fabs(y-250)<1e-6);
}
'''

if __name__ == "__main__":
    with tempfile.TemporaryDirectory(dir="/tmp/opencode") as tmp:
        exe = Path(tmp) / "viewport"
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-O1", "-Wall", "-Wextra",
                        "-Wno-unused-function", "-Wno-unused-parameter", "-fsanitize=address,undefined",
                        "-fno-sanitize-recover=all", "-no-pie", "-I", ROOT / "native/editor", "-x", "c", "-",
                        "-lm", "-o", exe], input=TEST.encode(), check=True, cwd=ROOT,
                       env=dict(os.environ, TMPDIR=tmp))
        subprocess.run([exe], check=True)
