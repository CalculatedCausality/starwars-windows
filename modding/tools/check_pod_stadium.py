"""Exercise both stadium passes against the extracted EU arena on Linux."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_editor_mesh import HARNESS, ROOT


STADIUM = r'''
#define CHECK assert
typedef struct {int kind,x,y,z,around;} Spawn;
static struct {int spawnCount; Spawn *spawns[118];} level, *D_8009A9A0=&level;
static Vec eye={-5120,-12000,-25800};
static float yaw,pitch;
static unsigned vertices,drawn;
static Vertex *mesh;
static WorldDraw terrainDraw;
static int editorModelDraw(int kind,int x,int y,int z,int facing){
    static const int ids[]={109,110,113,114,115,116,117};
    assert(drawn<7 && opaque==36924*3 && !blend);
    Spawn *s=level.spawns[ids[drawn++]];
    assert(kind==s->kind && x==s->x && y==s->y && z==s->z && facing==s->around);
    return 1;
}
#include "../pods/stadium.h"
#include "../pods/drive.h"
static int atlasSize;
static const int triangleOrder[]={0,1,2,2,1,3};
#include "../pods/landscape.h"

/* From the racing camera, cast through the gap under the first steps.
   Only count terrain on the approach, never the far side of the loop. */
static int covered(Vec eye,Vec target){
    float dx=target.x-eye.x,dy=target.y-eye.y,dz=target.z-eye.z;
    for(unsigned i=0;i<podGround.used;i+=3){
        Vec a=podGround.v[i].p,b=podGround.v[i+1].p,c=podGround.v[i+2].p;
        if(a.y< -13000 || a.y> -9216 || a.x< -16000 || a.x>1200)continue;
        float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
        float u=c.x-a.x,v=c.y-a.y,w=c.z-a.z;
        float nx=y*w-z*v,ny=z*u-x*w,nz=x*v-y*u;
        float dot=nx*dx+ny*dy+nz*dz;
        if(!dot)continue;
        float t=(nx*(a.x-eye.x)+ny*(a.y-eye.y)+nz*(a.z-eye.z))/dot;
        if(t<0)continue;
        float ex=eye.x+t*dx-a.x,ey=eye.y+t*dy-a.y,ez=eye.z+t*dz-a.z;
        float s=((ey*w-ez*v)*dx+(ez*u-ex*w)*dy+(ex*v-ey*u)*dz)/dot;
        float r=((y*ez-z*ey)*dx+(z*ex-x*ez)*dy+(x*ey-y*ex)*dz)/dot;
        if(s>=0 && r>=0 && s+r<=1)return 1;
    }
    return 0;
}

static void checkApproach(void){
    PodRace race;
    podReset(&race);
    atlasSize=terrainDraw.tiles.size;
    podLandscapeInit(race.length);
    for(int side=-1500;side<=1500;side+=750){
        Vec camera={-5120+side,-15300,-26112+505};
        for(int h=40;h<=460;h+=60)
            for(int y=-10752;y<=-9728;y+=128)
                assert(covered(camera,(Vec){-2816,y,-26112+h}));
        for(int x=-2816;x<=-768;x+=128){
            float h=fminf(1360,650+.5f*(x+2816));
            assert(covered(camera,(Vec){x,-10752,-26112+h}));
        }
        assert(!covered(camera,(Vec){-5120,-9216,-26112+105}));
        assert(!covered(camera,(Vec){-8800,-9216,-26112+240}));
    }
    free(podGround.v);
    free(podGround.batch);
}

int main(int argc,char **argv){
    assert(argc==2);
    archive=argv[1];
    EdFiles f;
    EdDoc d={.name="RACE"};
    EdMesh m={0};
    char error[160];
    assert(edLocate(&f,d.name,1,error) && edReadPair(&f,NULL,&d.now,NULL,error));
    assert(edViewVersion(&d,&d.now,error) && edMeshLoad(&m,&f,&d,error));
    const uint8_t *b=d.now.lvl;
    level.spawnCount=edWord(b+332);
    Spawn people[118];
    for(int i=109;i<=117;i++){
        const uint8_t *s=b+edWord(b+edWord(b+336)+4*i);
        int16_t xyz[3],facing;
        memcpy(xyz,s+68,6);
        memcpy(&facing,s+18,2);
        people[i]=(Spawn){s[65],xyz[0],xyz[1],xyz[2],facing};
        level.spawns[i]=people+i;
    }
    vertices=m.fixed;mesh=m.vertices;terrainDraw=m.draw;
    checkApproach();
    podStadiumInit();
    unsigned total=0,bridge=0,lit=0,layers=0,nearColumns=0,farColumn=0;
    for(unsigned r=0;r<podStandCount;r++){
        PodStadiumRun run=podStands[r];
        /* cells() keeps a quad's two blended triangles in one WorldLayer.
           Neither boundary may cut through such a pair. */
        for(unsigned side=0;side<2;side++){
            unsigned at=(run.first+side*run.count)/3;
            if(!at || at==vertices/3)continue;
            EdTriangle *t=d.terrain.tri+at;
            assert(t->slot!=t[-1].slot || t->kind!=t[-1].kind ||
                   !terrainDraw.tiles.tile[t->texture].blend ||
                   memcmp(t->p,t[-1].p+2,sizeof(EdVertex)) ||
                   memcmp(t->p+1,t[-1].p+1,sizeof(EdVertex)));
        }
        for(unsigned i=run.first;i<run.first+run.count;i+=3){
            int west=1,east=1,wall=1;
            for(unsigned j=i;j<i+3;j++){
                Vec p=mesh[j].p;
                west&=p.x<=-7424;
                east&=p.x>=-3270; /* road centre + half width */
                wall&=p.x>=-2816;
                lit+=terrainDraw.color[j]!=0xffffffffu;
            }
            if(east && !wall && (mesh[i].p.y<0 || mesh[i].p.y>=6912)){
                for(unsigned j=i;j<i+3;j++)assert(mesh[j].p.x>=-3000);
                if(mesh[i].p.y<0)nearColumns++;
                else farColumn++;
            }else if(!west && !wall){
                for(unsigned j=i;j<i+3;j++){
                    Vec p=mesh[j].p;
                    assert(p.z>=-25504 && p.y>=3072 && p.y<=4352);
                }
                bridge++;
            }
            layers+=!!terrainDraw.tiles.tile[d.terrain.tri[i/3].texture].blend;
            total++;
        }
    }
    printf("%u runs, %u triangles, %u bridge, %u lit vertices, %u layered\n",
           podStandCount,total,bridge,lit,layers);
    fflush(stdout);
    assert(nearColumns==144 && farColumn==66);
    assert(total==36924 && bridge==816 && lit==109656 && layers==450);
    wantCull=1;
    podStadiumDraw();
    assert(drawn==7 && !depth && (unsigned)blend==3*layers);
    podStadiumFree();
    assert(!podStands && !podStandCount);
    edMeshFree(&m);
    edDocumentFree(&d);
}
'''


def main():
    sys.path.insert(0, str(ROOT / "web"))
    import world_data

    storage = (ROOT / "native/editor/storage.h").read_text()
    portable = storage[storage.index("typedef struct {uint32_t lvl,mis;"):storage.index("static void edReceipt")]
    source = HARNESS.split("static void check(")[0].replace("/* storage */", portable) + STADIUM
    # The stadium draws multiple static runs. Only the editor disables culling for moving pieces.
    source = source.replace("(!opaque && wantCull)", "wantCull")
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "stadium"
        subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-O1", "-Wall", "-Wextra",
                        "-Wno-unused-function", "-Wno-unused-parameter", "-fsanitize=address,undefined",
                        "-fno-sanitize-recover=all", "-no-pie", "-Inative/editor", "-x", "c", "-",
                        "-lm", "-o", exe], cwd=ROOT, env=dict(os.environ, TMPDIR=tmp),
                       input=source.encode(), check=True)
        # The shared editor harness reads level and mesh data from a world archive.
        archive = Path(tmp) / "world.tpr"
        inputs = {f"modding/extracted/RACE.{ext}": ROOT / f"modding/extracted/RACE.{ext}"
                  for ext in ("LVL", "VRJ")}
        world_data.convert(inputs, archive, campaign=True)
        subprocess.run([exe, archive], cwd=ROOT, check=True)


if __name__ == "__main__":
    main()
