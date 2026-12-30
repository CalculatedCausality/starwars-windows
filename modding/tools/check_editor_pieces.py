"""Compare the editor stream with mission.h's actual geometry on Linux."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from level_names import BATTLE_VARIANTS, CAMPAIGN, CUSTOM

ROOT = Path(__file__).resolve().parents[2]
HARNESS = r'''
#include <assert.h>
#include "pieces.h"

/* Supply just the renderer interface used by missionEmit. */
typedef struct {float x,y,z;} Vec;
typedef struct {int *kind,thing,id;Vec at;} Contact;
static int missionFloor,missionWall;
static struct {int on,pieces,buttons[24];MissionPiece piece[192];} mission;
static Vec addScaled(Vec a,Vec b,float f){return (Vec){a.x+b.x*f,a.y+b.y*f,a.z+b.z*f};}
static float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
#define max(a,b) ((a)>(b)?(a):(b))
static EdDoc d;
static int events[192],count,seen;
static EdTriangle expected[40000];
static int owner[40000];
static void polygon(Vec *p,int *ids,int kind,Contact c){
    const uint8_t *world=d.now.lvl+edWord(d.now.lvl+20);
    const uint8_t *mat=world+28+edWord(world+12)+8*kind;
    int texture=edWord(mat+4)&4095;
    const uint8_t *uv=d.now.lvl+d.terrain.textureOffset+24*texture+4;
    int order[]={0,1,2,2,1,3};
    for(int j=0;j<(ids[2]==ids[3]?3:6);j+=3){
        assert(count<40000);
        owner[count]=events[c.thing-1];
        EdTriangle *t=&expected[count++];
        *t=(EdTriangle){.slot=-1,.kind=kind,.texture=texture,.flags=edWord(mat)};
        for(int i=0;i<3;i++){
            int k=order[j+i];
            Vec v=p[ids[k]];
            t->p[i]=(EdVertex){lroundf(v.x),lroundf(v.y),lroundf(v.z),uv[2*k],uv[2*k+1]};
        }
    }
}
/* runtime */

static int compare(void *ctx,const EdTriangle *t,int event){
    assert(ctx==&d && seen<count && event==owner[seen]);
    const EdTriangle *a=&expected[seen++];
    assert(t->slot==-1 && t->kind==a->kind && t->flags==a->flags && t->texture==a->texture);
    for(int i=0;i<3;i++){
        EdVertex v=t->p[i],w=a->p[i];
        assert(v.x==w.x && v.y==w.y && v.z==w.z && v.u==w.u && v.v==w.v);
    }
    return 1;
}
static int reject(void *ctx,const EdTriangle *t,int event){
    compare(ctx,t,event);
    return 0;
}
static void check(void){
    char error[160];
    mission.on=1;
    mission.pieces=count=seen=0;
    for(int i=0;i<d.eventCount;i++){
        EdEvent *e=d.events+i;
        if(!strncmp(e->title,"piece ",6)){
            events[mission.pieces]=i;
            MissionPiece *p=&mission.piece[mission.pieces++];
            *p=(MissionPiece){.button=-1,.top=atoi(e->values[7]),.side=atoi(e->values[8]),
                              .hidden=atoi(e->values[9])};
            for(int j=0;j<3;j++){
                p->min[j]=atoi(e->values[1+j*2]);
                p->max[j]=atoi(e->values[2+j*2]);
            }
        }else if(!strncmp(e->title,"rock ",5)){
            for(int j=0;j<mission.pieces;j++)
                if(!strcmp(e->values[0],d.events[events[j]].values[0]))mission.piece[j].rock=1;
        }
    }
    missionEmit();
    assert(edPieces(&d,compare,&d,error) && seen==count && !*error);
    if(count){
        seen=0;
        assert(!edPieces(&d,reject,&d,error) && seen==1 && *error);
    }
}
static void *load(const char *file,size_t *size){
    FILE *f=fopen(file,"rb");
    assert(f && !fseek(f,0,SEEK_END));
    long n=ftell(f);
    assert(n>=0 && !fseek(f,0,SEEK_SET));
    char *buf=malloc(n+1);
    assert(buf && fread(buf,1,n,f)==(size_t)n && !fclose(f));
    buf[n]=0;
    if(size)*size=n;
    return buf;
}
int main(int argc,char **argv){
    assert(argc==3 || argc==4);
    d.name=argv[1];
    d.city=!strcmp(d.name,"BIGCITY");
    d.now.lvl=load(argv[2],&d.now.size);
    d.now.mis=argc==4?load(argv[3],NULL):calloc(1,1);
    char error[160];
    if(!edViewVersion(&d,&d.now,error)){fprintf(stderr,"%s: %s\n",d.name,error);return 1;}
    check();
    if(argc==3)assert(!count && !d.eventCount);
    printf("%s: %d triangles\n",d.name,count);
    free(d.events);
    /* A hidden piece affects rotation. The modifier can follow other pieces. */
    const char *sample="piece a 0 100 0 100 0 100 1 2 1 0 0\n"
                       "piece b -200 120 -400 100 0 70 2 1 0 0 0\n"
                       "piece c -700 101 20 410 -51 260 1 2 0 0 0\nrock b\n";
    d.eventCount=edEvents(sample,strlen(sample),&d.events);
    assert(d.eventCount==4);
    check();
    assert(count==21+2*(4*2+2*(4+2)*2));
    strcpy(d.events[1].values[7],"999999999");
    assert(!edPieces(&d,compare,&d,error) && *error);
    free(d.events);
    edTerrainFree(&d.terrain);
    edVersionFree(&d.now);
}
'''


def main():
    source = (ROOT / "native/mission.h").read_text()
    piece = source[source.index("typedef struct {"):source.index("enum { WHEN_START")]
    geometry = source[source.index("static float missionAt("):source.index("static void fxFlash(")]
    code = HARNESS.replace("/* Supply", piece + "/* Supply").replace("/* runtime */", geometry)
    scratch = Path("/tmp/opencode/show/phantom/native-editor/pieces")
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=scratch) as tmp:
        exe = Path(tmp) / "pieces"
        env = dict(os.environ, TMPDIR=tmp)
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-O1", "-Wall", "-Wextra",
                        "-Wno-unused-function", "-fsanitize=address,undefined", "-no-pie",
                        "-fno-sanitize-recover=all", "-Inative/editor", "-x", "c", "-", "-lm",
                        "-o", exe], cwd=ROOT, env=env, input=code.encode(), check=True)
        for name in CAMPAIGN:
            subprocess.run([exe, name, f"modding/extracted/{name}.LVL"], cwd=ROOT, env=env, check=True)
        for name in CUSTOM + BATTLE_VARIANTS:
            mission = "BATTLE" if name in BATTLE_VARIANTS else name
            subprocess.run([exe, name, f"modding/built/{name}.LVL", f"modding/built/{mission}.MIS"],
                           cwd=ROOT, env=env, check=True)


if __name__ == "__main__":
    main()
