"""Linux host: nice -n 10 python3 -ISB modding/tools/check_pod_drive.py"""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / 'native'
source = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "pods/drive.h"

static void course(float length){
    float maxGrade=0,maxCurve=0,maxBank=0,total=0;
    printf("length %.2f\n",length);
    assert(length>=100000 && length<=160000);
    for(int d=-14336;d<=3584;d+=16){
        PodRoad p=podRoad(d);
        assert(p.x==-5120 && p.y==3584+d && p.z==-26112);
        assert(p.rx==1 && !p.ry && !p.grade && !p.bank && !p.curve && p.half==1850);
    }
    float ds=length/6000;
    for(int i=0;i<6000;i++){
        PodRoad a=podRoad(i*ds),b=podRoad((i+1)*ds);
        float xy=hypotf(b.x-a.x,b.y-a.y);
        assert(fabsf(hypotf(xy,b.z-a.z)-ds)<.1f);
        assert(fabsf((b.z-a.z)/xy-a.grade)<.004f);
        assert(fabsf(a.rx*a.rx+a.ry*a.ry-1)<.0001f);
        assert(fabsf((a.ry*b.rx-a.rx*b.ry)/ds-a.curve)<.00001f);
        assert(a.half>=1200 && a.half<=2500 && fabsf(a.curve)*a.half<.85f);
        maxGrade=fmaxf(maxGrade,fabsf(a.grade));
        maxCurve=fmaxf(maxCurve,fabsf(a.curve));
        maxBank=fmaxf(maxBank,fabsf(a.bank));
        total+=ds*a.curve;
        if(i%10==0)for(int j=i+300;j<6000 && j<=i+5700;j+=10){
            PodRoad other=podRoad(j*ds);
            assert(hypotf(a.x-other.x,a.y-other.y)>a.half+other.half);
        }
    }
    printf("min radius %.1f, peak grade %.3f, bank %.3f\n",1/maxCurve,maxGrade,maxBank);
    assert(maxGrade<.25f && maxBank>.1f && fabsf(total-6.283185f)<.01f);
}

static void start(PodRace *r){
    podReset(r);
    assert(podRank(r,0)==3);
    for(int i=1;i<POD_COUNT;i++)
        if(r->pod[i].distance<r->pod[0].distance && r->pod[i].side==r->pod[0].side)
            assert(r->pod[i].distance<=r->pod[0].distance-1600);
    for(int t=-90;t<0;t++){
        assert(r->tick==t && r->phase==POD_GRID && r->pod[0].distance==-4096);
        podStep(r,(PodInput){0,1,0,1});
    }
    assert(!r->tick && r->phase==POD_RUN);
}

static void frozen(PodRace *r){
    PodRace before;
    memcpy(&before,r,sizeof before);
    podStep(r,(PodInput){1,1,1,1});
    assert(!memcmp(&before,r,sizeof before));
}

static void controls(void){
    PodRace r;
    Pod *p=r.pod;
    start(&r);
    r.phase=POD_PAUSE;
    frozen(&r);
    r.phase=POD_RUN;
    for(int i=0;i<90;i++)podStep(&r,(PodInput){0,1,0,1});
    assert(p->hot && !p->boosting && p->heat>.9f);
    float speed=p->speed;
    podStep(&r,(PodInput){0,1,1,1});
    assert(p->speed<speed && !p->boosting);
    for(int i=0;i<180;i++)podStep(&r,(PodInput){0,0,1,0});
    assert(!p->hot && !p->heat && !p->speed);
    /* Match the Windows check: keep right held when switching to brake. */
    start(&r);
    for(int i=0;i<24;i++)podStep(&r,(PodInput){1,1,0,0});
    assert(p->speed>40 && p->side>-780);
    int bumped=0;
    for(int i=0;i<3*POD_HZ/2 && p->speed;i++){
        float before=p->speed;
        podStep(&r,(PodInput){1,0,1,0});
        if(!i)assert(p->speed==before-6);
        if(p->speed>before)bumped=1;
    }
    assert(bumped && !p->speed);
    float stopped=p->distance;
    /* Contact can still separate pods sideways while parked. */
    for(int i=0;i<POD_HZ;i++){
        podStep(&r,(PodInput){1,0,1,0});
        assert(!p->speed && p->distance==stopped);
    }
    start(&r);
    /* Keep following traffic clear while measuring the wall repair timer. */
    for(int i=1;i<POD_COUNT;i++)r.pod[i].distance+=24000;
    for(int i=0;i<120 && !p->impact;i++)podStep(&r,(PodInput){-1,1,0,0});
    assert(p->impact==12 && p->repair==45);
    for(int i=0;i<45;i++)podStep(&r,podDemoInput(&r));
    assert(!p->impact && !p->repair);
    Pod a={.distance=100,.speed=190},b={.distance=500,.speed=90};
    podContact(&a,&b,r.length);
    assert(a.speed<190 && b.speed>90 && a.repair && a.yaw*b.yaw<0);
    assert(b.side-a.side==400);
    a.side=1480;
    b.side=1510;
    podContact(&a,&b,r.length);
    assert(b.side==1520 && b.side-a.side==400);
}

static int keyboard(int steer,int cycle){
    PodRace r;
    start(&r);
    Pod *p=r.pod;
    PodInput k={0,1,0,1};
    int overlap[POD_COUNT][POD_COUNT]={0},longest=0;
    while(r.phase==POD_RUN){
        assert(r.tick<6000);
        /* Hold each key combination for 300 ms. Correct only when
           current sideways motion would carry us out of the middle. */
        if(r.tick%9==0){
            float side=p->side+6*p->speed*p->yaw;
            if(steer)k.steer=side>340?-1:side< -340?1:0;
            if(cycle)k.boost=p->heat<.1f || (k.boost && p->heat<.82f);
        }
        podStep(&r,k);
        for(int i=0;i<POD_COUNT;i++)for(int j=0;j<i;j++){
            Pod *a=&r.pod[i],*b=&r.pod[j];
            if(a->place || b->place)continue;
            /* Less than half the contact range on both axes. */
            if(fabsf(a->side-b->side)<380 &&
               fabsf(podGap(a->distance-b->distance,r.length))<550){
                if(++overlap[i][j]>longest)longest=overlap[i][j];
            }else overlap[i][j]=0;
        }
    }
    printf("keyboard steer %d cycle %d: place %d, longest deep overlap %d ticks\n",
           steer,cycle,p->place,longest);
    assert(r.phase==POD_RESULT && p->laps==3 && p->split[2]==r.tick);
    assert(longest<=3);
    return p->place;
}

static void race(PodRace *r,int wait){
    start(r);
    int overtakes=0,boost=0,turn=0,peakRank=1;
    while(r->phase!=POD_RESULT){
        assert(r->tick<6000);
        PodInput k=r->tick<wait?(PodInput){0}:podDemoInput(r);
        PodRace old=*r;
        podStep(r,k);
        boost+=r->pod[0].boosting;
        turn+=fabsf(k.steer)>.1f;
        int ranks=0;
        for(int i=0;i<POD_COUNT;i++){
            Pod *p=&r->pod[i];
            int rank=podRank(r,i);
            assert(rank>=1 && rank<=7);
            ranks|=1<<rank;
            if(!i && rank>peakRank)peakRank=rank;
            assert(p->distance>=old.pod[i].distance && p->distance-old.pod[i].distance<=205.04f);
            assert(p->speed>=0 && p->speed<=205 && p->heat>=0 && p->heat<=1);
            assert(p->repair>=0 && p->repair<=45 && p->impact>=0 && p->impact<=12);
            assert(fabsf(p->side)<=podRoad(p->distance).half-329);
            for(int j=1;i && j<i;j++)
                overtakes+=(rank<podRank(r,j))!=(podRank(&old,i)<podRank(&old,j));
            for(int lap=0;lap<3;lap++){
                assert((p->split[lap]>0)==(p->distance>=(lap+1)*r->length));
                if(p->split[lap] && !old.pod[i].split[lap])assert(p->split[lap]==r->tick);
            }
        }
        assert(ranks==254);
    }
    Pod *p=&r->pod[0];
    printf("wait %d, place %d, worst rank %d, splits %d %d %d, AI passes %d, boost ticks %d\n",
           wait,p->place,peakRank,p->split[0],p->split[1],p->split[2],overtakes,boost);
    for(int i=1;i<POD_COUNT;i++)
        printf("  rival %d: place %d at %.0f\n",i,r->pod[i].place,r->pod[i].distance);
    assert(p->laps==3 && p->split[2]==r->tick && p->distance==3*r->length);
    assert(overtakes && turn && boost && peakRank>1);
    assert(wait ? p->place==7 : p->place==1);
    frozen(r);
}

int main(void){
    setbuf(stdout,NULL);
    PodRace a,b;
    podReset(&a);
    course(a.length);
    controls();
    race(&a,0);
    race(&b,0);
    assert(!memcmp(&a,&b,sizeof a));
    race(&b,600);
    assert(b.finished==7);
    assert(keyboard(0,0)>1);
    assert(keyboard(0,1)>1);
    assert(keyboard(1,0)==1);
    assert(keyboard(1,1)==1);
    return 0;
}
'''

with TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'drive'
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-I', str(native), '-x', 'c', '-', '-lm', '-o', str(exe)],
                   input=source, text=True, check=True)
    subprocess.run([str(exe)], cwd=tmp, check=True)
