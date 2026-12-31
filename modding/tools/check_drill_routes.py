"""Run native squad steering against a displaced opening, without the game."""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_drill_sites import native, source, world

drill = (native / 'drill.h').read_text()
squad = (native / 'squad.h').read_text()
# Reuse the host's world grid, surface builder, and actual hull sweep.
source = source[:source.index('#include "drill_sites.h"')]
source = source.replace('Face *kind;', 'Face *kind; int crate; unsigned char mirrored;')
source = source.replace('SVec at; int around;', 'SVec at; int around,mode;')
source += r'''
#include <stdint.h>
enum { PLAYER_WAITS=1 };
static unsigned ticks,probes;
static SVec nativeNormal,nativeContact;
static int crateVisible(int i){return 1;}
static int swimWallSweep(const SVec *from,const SVec *to){return 0;} // NPC paths only
static Face *carrierSweep(Vec a,Vec b,int r,int mask,float *best){return NULL;}
static float squadDistance(SVec a,SVec b){return hypotf(a.x-b.x,a.y-b.y);}
static const struct { int radius; } drillTypes[]={{55},{105},{168}};
'''
source += world[world.index('int findSphereSweepHitFace'):world.index('int slideAlongWall')]
source += squad[squad.index('static int squadNeighbour'):squad.index('static int squadPacked;')]
source += r'''
static int drillFooting(SVec *p){
    probes++;
    return p->z==0 && abs(p->x)<=6400 && abs(p->y)<=3072;
}
'''
source += drill[drill.index('static int drillPoint'):drill.index('static void drillExpand')]
source += r'''
#include "drill_routes.h"
static void wall(int low,int high){
    Vec pts[]={{0,low,0},{0,high,0},{0,low,512},{0,high,512},{0,low,512},{0,high,0}};
    for(int i=0;i<6;i++){
        faces[vertices/3].flags=FACE_TWO_SIDES|3;
        contacts[vertices/3]=(Contact){faces+vertices/3,-1};
        mesh[vertices++].p=pts[i];
    }
}
static void setup(int closed){
    vertices=0;capacity=12;
    wall(-3200,closed?2500:1500);
    wall(2500,3200);
    buildSurfaces(1);
}
static void march(int kind,int sign){
    drillForgetRoutes();
    ticks=0;
    setup(0);
    SVec from={-5100*sign,-150,0},target={4300*sign,70,0};
    int crossed=0;
    for(;ticks<800;ticks++){
        SVec goal=target;
        if(!drillDetour(kind,DR_LIMIT-1,from,&goal)){
            assert(!memcmp(&goal,&target,sizeof goal));
            continue;
        }
        assert(drillPath(from,goal,drillTypes[kind].radius));
        int dx=goal.x-from.x,dy=goal.y-from.y;
        float distance=hypotf(dx,dy);
        assert(distance<=550 && distance>0);
        float step=fminf(1,24/distance);
        SVec next={from.x+lroundf(dx*step),from.y+lroundf(dy*step),0};
        assert(drillPath(from,next,drillTypes[kind].radius));
        if(from.x*sign<0 && next.x*sign>=0){
            assert(next.y>1500 && next.y<2500);
            crossed++;
        }
        from=next;
        if(squadNeighbour(from,target,32))break;
    }
    printf("kind %d direction %d reached in %u ticks\n",kind,sign,ticks);
    assert(crossed==1 && ticks<800);
}
int main(void){
    for(int kind=0;kind<DR_TYPES;kind++){
        march(kind,1);
        march(kind,-1);
    }
    drillForgetRoutes();
    ticks=0;
    setup(1);
    SVec from={-5200,0,0},target={5200,0,0};
    for(;ticks<100;ticks++){
        probes=0;
        for(int i=0;i<DR_LIMIT;i+=8){
            SVec goal=target;
            assert(!drillDetour(0,i,from,&goal));
            assert(!memcmp(&goal,&target,sizeof goal));
        }
        assert(probes<1000);
    }
    setup(0);
    int found=0;
    for(;ticks<300 && !found;ticks++){
        SVec go=target;
        found=drillDetour(0,0,from,&go);
    }
    assert(found);
    SVec goal={-5350,0,0};
    assert(drillDetour(0,0,from,&goal) && goal.x==-5350);
    drillForgetRoutes();
    drillForgetRoutes();
    assert(!drillRoutes);
    freeSurfaces();
}
'''

if __name__ == '__main__':
    with TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'check'
        subprocess.run(['cc', '-std=c11', '-O1', '-fsanitize=address,undefined',
                        '-fno-sanitize-recover=all', '-I', native, '-x', 'c', '-',
                        '-lm', '-o', exe], input=source.encode(), check=True)
        subprocess.run([exe], check=True)
