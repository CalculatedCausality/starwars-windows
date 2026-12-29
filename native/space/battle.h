#ifndef NATIVE_SPACE_BATTLE_H
#define NATIVE_SPACE_BATTLE_H

#include <stdint.h>
#include <math.h>
#include <string.h>

/* A standalone 30 Hz match. Even seats fly for Naboo, odd seats for the
   Federation. The host owns every ship; a pilot supplies controls only. */
enum {
    SPACE_HZ=30, SPACE_SEATS=24, SPACE_PLAYERS=8, SPACE_SHOTS=128,
    SPACE_MAPS=2, SPACE_LIVES=60, SPACE_RESPAWN=90, SPACE_SHIELD=60,
    SPACE_LOCK=18, SPACE_RELOAD=105, SPACE_RADIUS=1800,
    SPACE_FIRE=1, SPACE_MISSILE=2, SPACE_BOOST=4
};
typedef struct {float x,y,z;} SpaceVec;
/* turn right, nose up, faster: each axis -100..100. Neutral cruises. */
typedef struct {int8_t turn,climb,throttle;uint8_t buttons;} SpaceInput;
typedef struct {
    SpaceVec pos;
    float yaw,pitch,bank,speed; /* radians; +Y forward, +Z up, positive yaw right */
    int hp,energy;              /* 0..100 */
    int respawn,shield,hit;     /* ticks remaining; hp=0 during respawn */
    int laser,missile,boost;    /* cooldowns, boost active */
    int target,lock;            /* -1 if none, ticks held in sights */
    int kills,deaths;
} SpaceShip;
typedef struct {
    SpaceVec pos,vel;
    int life,owner,target;     /* life=0 unused; target=-1 for laser bolts */
} SpaceShot;
typedef struct {
    int tick,map,tickets[2],winner; /* -1 playing, 0/1 winner, 2 draw */
    uint32_t humans;
    SpaceShip ship[SPACE_SEATS];
    SpaceShot shot[SPACE_SHOTS];
} SpaceMatch;

static inline SpaceVec spaceAdd(SpaceVec a,SpaceVec b){return (SpaceVec){a.x+b.x,a.y+b.y,a.z+b.z};}
static inline SpaceVec spaceSub(SpaceVec a,SpaceVec b){return (SpaceVec){a.x-b.x,a.y-b.y,a.z-b.z};}
static inline SpaceVec spaceScale(SpaceVec a,float k){return (SpaceVec){a.x*k,a.y*k,a.z*k};}
static inline float spaceDot(SpaceVec a,SpaceVec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static inline float spaceLength(SpaceVec a){return sqrtf(spaceDot(a,a));}
static inline SpaceVec spaceForward(float yaw,float pitch){
    return (SpaceVec){sinf(yaw)*cosf(pitch),cosf(yaw)*cosf(pitch),sinf(pitch)};
}
static inline SpaceVec spaceRight(float yaw){return (SpaceVec){cosf(yaw),-sinf(yaw),0};}
static inline SpaceVec spaceUp(float yaw,float pitch){
    return (SpaceVec){-sinf(yaw)*sinf(pitch),-cosf(yaw)*sinf(pitch),cosf(pitch)};
}

/* The same rocks block shots and ships in the second arena. Keep the
   approach to each launch point clear. Distances are in metres. */
typedef struct {SpaceVec centre;float radius;} SpaceRock;
static const SpaceRock spaceRocks[]={
    {{-330,-140,45},76},{{330,140,-45},76},
    {{-630,290,-125},119},{{630,-290,125},119},
    {{-110,410,180},63},{{110,-410,-180},63},
    {{-430,-620,-205},94},{{430,620,205},94},
    {{-70,-65,295},74},{{70,65,-295},74},
    {{875,235,-45},91},{{-875,-235,45},91}
};
enum { SPACE_ROCKS=sizeof spaceRocks/sizeof *spaceRocks };
#endif
