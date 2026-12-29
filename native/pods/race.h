#ifndef NATIVE_POD_RACE_H
#define NATIVE_POD_RACE_H

#include <math.h>

/* Positions use the same world units as RACE.LVL. The original track runs
   north (+Y), with the finish under the spectators' bridge. Distance is
   measured along the course, including gradients, and never wraps a lap. */
enum { POD_COUNT=7, POD_LAPS=3, POD_HZ=30, POD_COUNTDOWN=3*POD_HZ };
enum { POD_GRID, POD_RUN, POD_PAUSE, POD_RESULT };
static const int podKinds[POD_COUNT]={5,2,1,3,52,53,54};
typedef struct {
    float x,y,z,rx,ry; /* right unit vector; forward is (-ry,rx,grade) */
    float grade,half,curve,bank;
} PodRoad;
typedef struct {
    float distance,side,speed,yaw,steer; /* units/tick, yaw relative to road, right positive */
    float heat;                         /* 0..1 */
    int boosting,hot,impact,repair;
    int laps,split[POD_LAPS],place;
} Pod;
typedef struct {
    Pod pod[POD_COUNT];
    int phase,previous,row,tick,finished;
    float length;
} PodRace;
typedef struct {
    float steer; /* -1 left to +1 right */
    int throttle,brake,boost;
} PodInput;

static PodRoad podRoad(float distance);
static int podRank(const PodRace *race,int id);

/* Scoring freezes at the line. Rivals coast for one more second. */
static inline int podActiveDistance(const PodRace *r,int id,float *distance){
    const Pod *p=&r->pod[id];
    *distance=p->distance;
    if(id && p->laps>=POD_LAPS){
        int elapsed=r->tick-p->split[POD_LAPS-1];
        if(elapsed>POD_HZ)return 0;
        *distance=fmaxf(*distance,r->length*POD_LAPS+elapsed*155.f);
    }
    return 1;
}

#endif
