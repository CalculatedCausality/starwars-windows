"""Linux: python3 -B modding/tools/check_editor_spatial.py (GCC + sanitizers)."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
HARNESS = r'''
#include <assert.h>
#include <stdio.h>
#define near
#define far
#define min(a,b) forbidden
#define max(a,b) forbidden
#include "spatial.h"

static void closeTo(double a,double b){assert(fabs(a-b)<1e-7);}
static void camera(void){
    EdCamera c={{12,34,56},0,0,1000,500};
    double x,y,z;
    EdRay r=edRay(c,500,250);
    closeTo(r.dir.y,1);
    assert(edProject(c,(EdVec){17,38,58.5},&x,&y,&z));
    closeTo(x,1000);closeTo(y,0);closeTo(z,4);
    assert(!edProject(c,c.eye,&x,&y,&z));
    assert(!edProject(c,(EdVec){0,33,0},&x,&y,&z));
    assert(!edProject(c,(EdVec){0,INFINITY,0},&x,&y,&z));
    c.yaw=acos(0);
    closeTo(edRay(c,500,250).dir.x,1);
    c.pitch=acos(0)/3;
    closeTo(edRay(c,500,250).dir.z,.5);
    for(int i=-5;i<=5;i++){
        c.pitch=i*acos(0)/5;c.yaw=i*.37;
        for(int j=-1;j<=5;j++){
            double u=j*250.25,v=500-j*125.5;
            r=edRay(c,u,v);
            closeTo(edDot(r.dir,r.dir),1);
            assert(edProject(c,edAdd(r.from,edScale(r.dir,j?100000:1)),&x,&y,&z));
            closeTo(x,u);closeTo(y,v);assert(z>0);
        }
    }
    assert(!edValidRay(edRay(c,NAN,0)));
    c.w=0;
    assert(!edValidRay(edRay(c,0,0)));
    c.w=1;c.pitch=NAN;
    assert(!edProject(c,r.from,&x,&y,&z));
}

static void handles(void){
    EdRay r={{1,0,5},{0,0,-2}};
    EdVec lo={-1,-1,-1},hi={1,1,1},origin={0},p;
    closeTo(edBoxHit(r,lo,hi),4);
    assert(edPlaneHit(r,origin,hi,&p));closeTo(p.z,-1);
    assert(!edPlaneHit(r,origin,(EdVec){1,0,0},&p));
    assert(!edPlaneHit(r,origin,origin,&p));
    assert(edBoxHit(r,hi,lo)==-1);
    r.from.x=2;assert(edBoxHit(r,lo,hi)==-1);
    r.from=origin;assert(edBoxHit(r,lo,hi)==0);
    r.from.z=-5;
    assert(edBoxHit(r,lo,hi)==-1 && !edPlaneHit(r,origin,hi,&p));
    r.dir.z=NAN;
    assert(edBoxHit(r,lo,hi)==-1 && !edPlaneHit(r,origin,hi,&p));
}

static void terrain(void){
    EdTriangle faces[6]={0};
    EdTerrain t={.tri=faces,.triangles=6};
    for(int i=0;i<5;i++){
        faces[i].p[1].x=100;faces[i].p[2].y=100;
    }
    faces[1].p[1].z=50;
    faces[2].p[1].z=200;
    faces[3].p[1].z=300;faces[3].flags=8;
    faces[4]=faces[1];faces[4].flags=0x40000;
    EdCamera c={{20,20,100},0,-acos(0),800,600};
    EdRay r=edRay(c,400,300);
    EdVec p;
    int i,z;
    assert(edTrace(&t,r,100,0,&i,&p) && i==3);closeTo(p.z,60);
    assert(edTrace(&t,r,50,0,&i,&p) && i==2);closeTo(p.z,40);
    assert(edTrace(&t,r,100,1,&i,&p) && i==4);closeTo(p.z,10);
    assert(edGround(&t,20,20,100,&z,&i) && z==10 && i==4);
    assert(edTrace(&t,r,9,1,&i,&p) && i==0);
    assert(!edTrace(&t,r,-1,0,&i,&p));
    faces[2].p[1].z=100;faces[2].flags=2;
    assert(edTrace(&t,r,100,1,&i,&p) && i==2);
    faces[2].flags=1;
    assert(edTrace(&t,r,100,1,&i,&p) && i==4);
    r.from.z=-1;r.dir.z=1;
    assert(edTrace(&t,r,100,0,&i,&p) && i==0);
    r.dir=(EdVec){1,0,0};r.from.x=200;
    assert(!edTrace(&t,r,100,0,&i,&p));
    assert(!edTrace(&t,(EdRay){0},100,0,&i,&p));
    assert(!edTrace(NULL,r,100,0,&i,&p));
}

static void level(size_t size,int city){
    unsigned char *data=malloc(size);
    assert(data && fread(data,1,size,stdin)==size);
    EdTerrain t;
    char error[160];
    assert(edTerrainRead(&t,data,size,city,error));
    free(data);
    int checked=0;
    for(int i=0;i<t.triangles && checked<8;i+=1+t.triangles/128){
        const EdVertex *v=t.tri[i].p;
        int x=(v[0].x+v[1].x+v[2].x)/3,y=(v[0].y+v[1].y+v[2].y)/3,z;
        if(!edGround(&t,x,y,50000,&z,NULL))continue;
        EdVec hit;
        assert(edTrace(&t,(EdRay){{x,y,50000},{0,0,-1}},50000,1,NULL,&hit));
        assert(fabs(hit.z-z)<=.51);
        checked++;
    }
    assert(checked);
    edTerrainFree(&t);
}

int main(int argc,char **argv){
    if(argc==1){camera();handles();terrain();}
    else level(strtoul(argv[1],NULL,10),atoi(argv[2]));
    return 0;
}
'''


def main():
    levels = sorted((ROOT/'modding/extracted').glob('*.LVL'))
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp)/'spatial'
        subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-O1',
                        '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-no-pie',
                        '-I', ROOT/'native/editor', '-x', 'c', '-', '-o', exe, '-lm'],
                       input=HARNESS.encode(), check=True)
        subprocess.run([exe], check=True)
        for path in levels:
            with path.open('rb') as source:
                subprocess.run([exe, str(path.stat().st_size), str(int(path.stem == 'BIGCITY'))],
                               stdin=source, check=True)
    print(f'Camera and picking passed; {len(levels)} extracted levels checked.')


if __name__ == '__main__':
    main()
