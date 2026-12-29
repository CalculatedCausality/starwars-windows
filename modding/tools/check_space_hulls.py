"""Run with nice -n 10 python3 -ISB modding/tools/check_space_hulls.py."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / "native"
source = r'''
#include <assert.h>
#include <stdio.h>
#include "space/capital.h"

static void same(SpaceVec a,SpaceVec b){
    assert(spaceLength(spaceSub(a,b))<.002f);
}
static float ray(int team,SpaceVec p,SpaceVec d,float range,int field){
    return spaceHullRay(spaceWorld(team,p),spaceDeckDir(team,d),range,field);
}
static void clear(int team,SpaceVec a,SpaceVec b){
    SpaceVec end=spaceWorld(team,b),normal;
    assert(!spaceHullMove(spaceWorld(team,a),&end,&normal));
    same(end,spaceWorld(team,b));
}
/* Check the visible surface and the last safe fighter position separately.
   A radius-11 fighter stops up to one subdivision before first contact. */
static void contact(int team,SpaceVec surface,SpaceVec outward){
    SpaceVec start=spaceAdd(surface,spaceScale(outward,60));
    SpaceVec end=spaceWorld(team,spaceSub(surface,spaceScale(outward,60))),normal;
    assert(fabsf(ray(team,start,spaceScale(outward,-1),120,0)-60)<.02f);
    assert(spaceHullMove(spaceWorld(team,start),&end,&normal));
    assert(spaceDot(spaceDeckDir(team,normal),outward)>.98f);
    float gap=spaceDot(spaceSub(spaceLocal(team,end),surface),outward);
    assert(gap>=10.99f && gap<=19.01f);
}
static void deck(int team){
    SpaceVec inward=scV(0,1,0),out=scV(0,-1,0);
    same(spaceForward(spaceInward(team),0),spaceDeckDir(team,inward));
    for(int i=0;i<SPACE_PADS;i++){
        SpaceVec pad=spacePad(i),front=scV(pad.x,-180,19);
        same(spaceLocal(team,spaceWorld(team,pad)),pad);
        assert(spaceWallRay(pad,out,160,1)>160);
        assert(ray(team,front,inward,280,0)>280);
        assert(fabsf(ray(team,front,inward,280,1)-179.75f)<.001f);
        /* Scripted launch crosses the field. Test armour clearance alone
           there, then check free flight beyond the field's reach. */
        for(int y=-12;y<=pad.y;y++){
            float best=121;
            SpaceVec v={0};
            scDistance(team,0,scV(pad.x,y,19),&best,&v);
            assert(best==121);
        }
        clear(team,scV(pad.x,-12,19),front);
    }
    for(int i=-1;i<=1;i++){
        SpaceVec p=scV(38*i,100,3);
        assert(spaceWallRay(p,inward,60,1)==46);
        p.z=10;
        assert(spaceWallRay(p,inward,60,0)==14);
    }
    for(int s=-1;s<=1;s+=2){
        assert(spaceWallRay(scV(0,55,19),scV(s,0,0),100,0)==80);
        assert(ray(team,scV(s*65,-180,19),inward,280,0)>280);
        contact(team,scV(s*130,0,25),out);
    }
    SpaceVec end=spaceWorld(team,scV(0,24,19)),normal;
    assert(spaceHullMove(spaceWorld(team,scV(0,-40,19)),&end,&normal));
    same(normal,spaceDeckDir(team,out));
    assert(spaceLocal(team,end).y<=-11);
}
static void structures(int team){
    SpaceVec up=scV(0,0,1),front=scV(0,-1,0);
    contact(team,scV(928,0,19),front);         /* shuttered pincer */
    contact(team,scV(12,28,141),front);        /* raised prow block */
    contact(team,scV(464,1000,team?710:578),up); /* control mast or bare sphere */
    contact(team,scV(464,648,226),front);      /* command sphere */
    contact(team,scV(588,2408,488),scV(0,1,0)); /* recessed exhaust */
    /* Approach each inner trench from inside the ring. */
    for(int s=-1;s<=1;s+=2){
        SpaceVec a=tfPoint(s,9,-264,12),b=tfPoint(s,10,-264,12);
        contact(team,spaceScale(spaceAdd(a,b),.5f),scV(-s,0,0));
    }
    clear(team,scV(464,-100,226),scV(464,600,226));
    for(int side=-1;side<=1;side+=2){
        float x=464+side*560;
        clear(team,scV(x,1000,-300),scV(x,1000,900));
        assert(ray(team,scV(x,1000,-300),up,1200,1)>1200);
    }
}
static void triangle(void){
    ScFace f={.p={{0,0,0},{12,0,0},{0,12,0}}};
    same(scNearest(&f,scV(3,4,-9)),scV(3,4,0));
    same(scNearest(&f,scV(3,-4,2)),scV(3,0,0));
    same(scNearest(&f,scV(-5,7,3)),scV(0,7,0));
    same(scNearest(&f,scV(10,8,4)),scV(7,5,0));
    same(scNearest(&f,scV(-3,-2,5)),f.p[0]);
    same(scNearest(&f,scV(15,-1,2)),f.p[1]);
    same(scNearest(&f,scV(-1,17,2)),f.p[2]);

    /* A long correction passes beside a triangle. Both endpoints and the
       centre ray miss it, but the fighter clips its edge or corner. */
    for(int i=0;i<3;i++)f.p[i].y+=300;
    int id=0;
    ScNode root;
    scShips[1]=(ScMesh){.faces=&f,.count=1};
    scTree[1]=(ScTree){&root,&id,1};
    scSplit(1,0,0,1,0);
    for(int x=-4;x<=4;x+=8){
        SpaceVec a=scV(x,294,41),b=scV(x,294,-41),normal;
        assert(ray(1,a,scV(0,0,-1),82,0)>82);
        SpaceVec end=spaceWorld(1,b);
        assert(spaceHullMove(spaceWorld(1,a),&end,&normal));
        SpaceVec stop=spaceLocal(1,end);
        float gap=spaceLength(spaceSub(stop,scNearest(&f,stop)));
        assert(stop.z>0 && gap>=11 && gap<=19);
        assert(normal.z>0 && normal.y<0);
        if(x<0)assert(normal.x<0);
        else assert(fabsf(normal.x)<.001f);
        a.y=b.y=288;
        clear(1,a,b);
    }
    scShips[1]=(ScMesh){0};
    scTree[1]=(ScTree){0};
}
/* Independent oracle: intersect the plane, then test each oriented edge.
   Scan both complete meshes without using the index or its broad phase. */
static float scan(SpaceVec origin,SpaceVec direction,float range){
    float best=range+1;
    for(int team=0;team<2;team++){
        SpaceVec p=spaceLocal(team,origin),d=spaceDeckDir(team,direction);
        for(int i=0;i<scShips[team].count;i++){
            const ScFace *f=scShips[team].faces+i;
            if(f->ink&SC_DETAIL)continue;
            const SpaceVec *v=f->p;
            SpaceVec n=scCross(spaceSub(v[1],v[0]),spaceSub(v[2],v[0]));
            float denom=spaceDot(n,d);
            if(fabsf(denom)<1e-7f)continue;
            float t=spaceDot(n,spaceSub(v[0],p))/denom;
            if(t<0 || t>=best)continue;
            SpaceVec hit=spaceAdd(p,spaceScale(d,t));
            int j=0;
            for(;j<3;j++){
                SpaceVec edge=spaceSub(v[(j+1)%3],v[j]);
                if(spaceDot(n,scCross(edge,spaceSub(hit,v[j])))<0)break;
            }
            if(j==3)best=t;
        }
    }
    return best;
}
static void indexed(int team){
    const SpaceVec target={17,982,91};
    int hits=0;
    for(int i=0;i<16;i++){
        SpaceVec d=spaceForward(.19f+i*2.4f,(i%7-3)*.43f);
        SpaceVec p=spaceWorld(team,spaceSub(target,spaceScale(d,1560)));
        d=spaceDeckDir(team,d);
        float expected=scan(p,d,3100);
        assert(fabsf(spaceHullRay(p,d,3100,0)-expected)<.02f);
        hits+=expected<=3100;
    }
    assert(hits>0);
    printf("team %d: %d faces, %d/16 passes hit armour\n",team,scShips[team].count,hits);
}
int main(void){
    triangle();
    for(int cycle=0;cycle<2;cycle++){
        assert(spaceShipsInit());
        ScFace *faces=scShips[0].faces;
        assert(spaceShipsInit() && scShips[0].faces==faces);
        for(int team=0;team<2;team++){
            deck(team);
            structures(team);
            if(!cycle)indexed(team);
        }
        spaceShipsFree();
        spaceShipsFree();
        for(int team=0;team<2;team++){
            assert(!scShips[team].faces && !scShips[team].count);
            assert(!scTree[team].nodes && !scTree[team].ids && !scTree[team].used);
        }
    }
}
'''

with TemporaryDirectory() as tmp:
    exe = Path(tmp) / "hulls"
    subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                    "-I", native, "-x", "c", "-", "-lm", "-o", exe],
                   input=source, text=True, check=True)
    subprocess.run([exe], check=True, cwd=tmp)
