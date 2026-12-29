#ifndef NATIVE_SPACE_DECK_H
#define NATIVE_SPACE_DECK_H
#include "battle.h"

/* Local +Y points from the flight line towards engineering. The same wall
   faces stop pilots, blaster shots, sentry sight lines and the chase camera. */
typedef struct {SpaceVec lo,hi;} SpaceDeckBox;
static const SpaceDeckBox spaceDeckWalls[]={
    {{-84,0,0},{-80,118,40}},{{80,0,0},{84,118,40}},
    {{-80,114,0},{-44,118,40}},{{-32,114,0},{-6,118,40}},
    {{6,114,0},{32,118,40}},{{44,114,0},{80,118,40}},
    {{-44,114,7},{-32,118,40}},{{-6,114,7},{6,118,40}},{{32,114,7},{44,118,40}},
    {{-61,118,0},{-57,134,8}},{{57,118,0},{61,134,8}},
    {{-57,134,0},{-44,138,8}},{{-32,134,0},{-6,138,8}},
    {{6,134,0},{32,138,8}},{{44,134,0},{57,138,8}},
    {{-44,134,7},{-32,138,8}},{{-6,134,7},{6,138,8}},{{32,134,7},{44,138,8}},
    {{-59,138,0},{-55,178,8}},{{-21,138,0},{-17,178,8}},
    {{17,138,0},{21,178,8}},{{55,138,0},{59,178,8}},
    {{-59,178,0},{59,182,8}},
    {{-46,147,0},{-30,149,5}},{{-8,147,0},{8,149,5}},{{30,147,0},{46,149,5}}
};
enum { SPACE_WALLS=sizeof spaceDeckWalls/sizeof *spaceDeckWalls };

static inline SpaceVec spaceDeckDir(int team,SpaceVec d){
    return team?d:(SpaceVec){-d.x,-d.y,d.z};
}
static inline SpaceVec spaceWorld(int team,SpaceVec p){
    p.y+=SPACE_BAY;p.z-=16;
    return spaceDeckDir(team,p);
}
static inline SpaceVec spaceLocal(int team,SpaceVec p){
    p=spaceDeckDir(team,p);
    p.y-=SPACE_BAY;p.z+=16;
    return p;
}
static inline float spaceInward(int team){return team?0:3.14159265f;}
static inline SpaceVec spacePad(int pad){
    static const int xs[]={-13,13,-39,39,-65,65};
    return (SpaceVec){xs[pad%6],pad<6?76:46,3};
}
static inline SpaceVec spacePart(int part){
    if(part<SPACE_PORT)return (SpaceVec){(part-1)*38,166,2.5f};
    return (SpaceVec){part==SPACE_PORT?-130:130,-8,25};
}
static inline SpaceVec spaceWatch(int guard,int tick){
    static const SpaceVec post[SPACE_GUARDS]={{-23,106,0},{23,106,0},{-23,126,0},{23,126,0}};
    SpaceVec p=post[guard];
    p.x+=8*sinf((tick+guard*63)*.022f);
    return p;
}
/* Slab intersection against a box, optionally inflated by the mover's radius. */
static float spaceBoxRay(SpaceVec p,SpaceVec d,float maxRange,const SpaceDeckBox *box,float pad){
    float low=0,high=maxRange;
    float origin[]={p.x,p.y,p.z},step[]={d.x,d.y,d.z};
    float lo[]={box->lo.x-pad,box->lo.y-pad,box->lo.z-pad};
    float hi[]={box->hi.x+pad,box->hi.y+pad,box->hi.z+pad};
    for(int i=0;i<3;i++){
        if(fabsf(step[i])<1e-7f){
            if(origin[i]<lo[i] || origin[i]>hi[i])return maxRange+1;
        }else{
            float a=(lo[i]-origin[i])/step[i],b=(hi[i]-origin[i])/step[i];
            low=fmaxf(low,fminf(a,b));high=fminf(high,fmaxf(a,b));
            if(low>high)return maxRange+1;
        }
    }
    return low;
}
static inline float spaceWallRay(SpaceVec p,SpaceVec dir,float range,float pad){
    float first=range+1;
    for(int i=0;i<SPACE_WALLS;i++)
        first=fminf(first,spaceBoxRay(p,dir,range,spaceDeckWalls+i,pad));
    return first;
}
#endif
