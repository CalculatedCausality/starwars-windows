"""Linux check of editor mesh assembly and GL submission, without a context."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
HARNESS = r'''
#include <assert.h>
#include <strings.h>
#include <GL/gl.h>
#include "document.h"
#define _stricmp strcasecmp
#include "../levels.h"
#include "../world_data.h"
static const char *archive;
static unsigned char *gameResource(const char *path,size_t limit,size_t *size){
    return worldRead(archive,path,limit,size);
}
#include "source.h"
#define MAX_PATH 260
static FILE *openMission(const char *path,const char *mode){
    assert(strrchr(path,'.') && !strcmp(strrchr(path,'.'),".MIS"));
    return fopen(path,mode);
}
#define _fsopen(path,mode,share) openMission(path,mode)
/* storage */

typedef void (*PROC)(void);
#define wglGetProcAddress(name) NULL
static int cut,culling,uploads,deletes,opaque,blend,depth;
static int wantCull;
static void enabled(GLenum flag,int on){if(flag==GL_CULL_FACE)culling=on;}
#define glEnable(f) enabled(f,1)
#define glDisable(f) enabled(f,0)
#define glIsEnabled(f) (assert((f)==GL_CLIP_PLANE0),cut)
#define glGetError() GL_NO_ERROR
#define glGenTextures(n,p) (*(p)=++uploads)
#define glDeleteTextures(n,p) (deletes++)
#define glTexImage2D(t,l,i,w,h,b,f,k,p) assert((w)==(h) && (w)>=1024 && (p))
#define glBindTexture(...) ((void)0)
#define glTexParameteri(...) ((void)0)
#define glPushAttrib(...) (depth++)
#define glPushClientAttrib(...) (depth++)
#define glPopAttrib() (depth--)
#define glPopClientAttrib() (depth--)
#define glTexEnvi(...) ((void)0)
#define glAlphaFunc(...) ((void)0)
#define glFrontFace(...) ((void)0)
#define glCullFace(...) ((void)0)
#define glEnableClientState(...) ((void)0)
#define glColorPointer(...) ((void)0)
#define glVertexPointer(...) ((void)0)
#define glTexCoordPointer(...) ((void)0)
#define glBlendFunc(...) ((void)0)
#define glDepthMask(...) ((void)0)
#define glDrawElements(mode,n,type,p) do{assert(culling==(!opaque && wantCull));opaque+=(n);}while(0)
#define glDrawArrays(mode,i,n) do{assert((n)<=3072 && (!culling || wantCull));blend+=(n);}while(0)
#include "mesh.h"

static void check(const char *name,int original){
    EdFiles f;
    EdDoc d={.name=name,.city=!strcmp(name,"BIGCITY")};
    EdMesh m={0};
    char error[160];
    assert(!edLocate(&f,name,!original,error));
    assert(edLocate(&f,name,original,error) && edReadPair(&f,NULL,&d.now,NULL,error));
    assert(!strcmp(f.source,original?"modding/extracted":"modding/built"));
    assert(!strcmp(f.root,original?"modding/edited/base":"modding/edited/expanded"));
    assert(!!*d.now.mis==!original);
    assert(edViewVersion(&d,&d.now,error));
    int before=uploads;
    if(!edMeshLoad(&m,&f,&d,error)){fprintf(stderr,"%s: %s\n",name,error);abort();}
    assert(m.total && m.fixed==3u*d.terrain.triangles);
    WorldDraw *g=&m.draw;
    unsigned lit=0;
    for(unsigned i=0;i<g->tiles.count;i++)assert(!g->tiles.tile[i].uv);
    for(unsigned i=0;i<m.fixed;i++){
        EdTriangle t=d.terrain.tri[i/3];
        EdVertex p=t.p[i%3];
        Vertex v=m.vertices[i];
        unsigned b=d.terrain.slot[t.slot].word;
        unsigned flip=(b>>31 ^ b>>30 ^ b>>29)&1;
        assert(g->index[i]==(t.texture && i%3 && flip?i/3*3+3-i%3:t.texture?i:i/3*3));
        assert(v.p.x==p.x && v.p.y==p.y && v.p.z==p.z);
        unsigned slot=worldSlot(&g->tiles,t.texture),w=g->tiles.size;
        assert(v.u*w==slot%w+p.u+.5f && v.v*w==slot/w+p.v+.5f);
        if(g->tiles.tile[t.texture].page&0x4000)assert(g->color[i]==0xffffffffu);
        if(g->color[i]!=0xffffffffu)lit++;
    }
    assert(customLevelId(name)?!lit:lit>0);
    for(cut=0;cut<=1;cut++){
        wantCull=!cut && !customLevelId(name);
        opaque=blend=0;
        edMeshOpaque(&m,(EdCamera){.eye={0,-50000,0}});
        edMeshBlend(&m);
        assert(!depth && opaque==(int)m.total && blend==3*(int)g->count);
    }
    /* Drop the source allocation and replace the mission. */
    uint8_t *copy=malloc(d.now.size);
    memcpy(copy,d.now.lvl,d.now.size);
    free(d.now.lvl);d.now.lvl=copy;
    int k=1;
    const uint8_t *world=copy+edWord(copy+20),*mat=world+28+edWord(world+12);
    while(k<d.terrain.materials && ((edWord(mat+8*k)&0x80000009u) ||
          !(edWord(mat+8*k+4)&4095)))k++;
    assert(k<d.terrain.materials);
    char sample[256];
    snprintf(sample,sizeof sample,"piece a 0 100 0 100 0 100 %d %d 1 0 0\n"
             "piece b 0 100 0 100 0 70 %d %d 0 0 0\n",k,k,k,k);
    free(d.events);
    d.eventCount=edEvents(sample,strlen(sample),&d.events);
    assert(d.eventCount==2 && edMeshRefresh(&m,&d,error) && m.total==m.fixed+30);
    EdVec hit;
    int event;
    EdRay down={{40,40,200},{0,0,-1}},side={{-20,40,30},{1,0,0}};
    assert(edMeshPieceHit(&m,down,70,1,&event,&hit) && hit.z==70 && event==1);
    assert(!edMeshPieceHit(&m,down,69,0,NULL,NULL));
    assert(edMeshPieceHit(&m,side,30,0,&event,&hit) && !hit.x && event==1);
    assert(!edMeshPieceHit(&m,side,100,1,NULL,NULL));
    d.events[1].fields=0;
    assert(!edMeshRefresh(&m,&d,error) && *error && !m.total && !g->visible);
    assert(!edMeshPieceHit(&m,down,100,0,NULL,NULL));
    d.eventCount=0;
    assert(edMeshRefresh(&m,&d,error) && m.total==m.fixed && uploads==before+1);
    printf("%s: %u vertices, %u shaded, %u blended triangles\n",name,m.fixed,lit,g->fixed);
    edDocumentFree(&d);
    edMeshFree(&m);edMeshFree(&m);
    assert(deletes==uploads);
}
int main(int argc,char **argv){
    assert(argc==2);
    archive=argv[1];
    for(int i=0;i<campaignCount;i++)check(campaignLevels[i],1);
    for(int i=0;i<customCount;i++)check(customLevelName(customIdAt(i)),0);
}
'''


def main():
    sys.path.insert(0, str(ROOT / "web"))
    import records
    import world_data

    storage = (ROOT / "native/editor/storage.h").read_text()
    portable = storage[storage.index("typedef struct {uint32_t lvl,mis;"):storage.index("static void edReceipt")]
    scratch = Path("/tmp/opencode/show/phantom/native-editor/mesh")
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=scratch) as tmp:
        exe = Path(tmp) / "mesh"
        env = dict(os.environ, TMPDIR=tmp)
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-O1", "-Wall", "-Wextra",
                        "-Wno-unused-function", "-Wno-unused-parameter", "-fsanitize=address,undefined",
                        "-fno-sanitize-recover=all", "-no-pie", "-Inative/editor", "-x", "c", "-",
                        "-lm", "-o", exe], cwd=ROOT, env=env, check=True,
                       input=HARNESS.replace("/* storage */", portable).encode())
        archive = Path(tmp) / "world.tpr"
        inputs = records.world_inputs(ROOT / "modding/extracted", ROOT / "modding/built")
        world_data.convert({key: path for key, path in inputs.items()
                            if key.endswith((".LVL", ".VRJ"))}, archive, campaign=True)
        subprocess.run([exe, archive], cwd=ROOT, env=env, check=True)


if __name__ == "__main__":
    main()
