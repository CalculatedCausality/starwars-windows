#ifndef NATIVE_POD_RACE_H
#define NATIVE_POD_RACE_H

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

#endif
