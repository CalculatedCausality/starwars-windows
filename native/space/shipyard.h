#ifndef NATIVE_SPACE_SHIPYARD_H
#define NATIVE_SPACE_SHIPYARD_H
#include "battle.h"
#include <stdlib.h>

/* Each ship is built once in metres, looking IN from the flight deck:
   x right, y aft, z up. The forward lip of the hangar floor is (0,0,0).
   Solid triangles serve both the renderer and the host's collision tests.
   Recesses, stripes, lights and other trim can share the underlying armour. */
enum { SC_DETAIL=0x1000000, SC_LIT=0x3000000, SC_PLAIN=-1 };
typedef struct {
    SpaceVec p[3];
    unsigned ink;
    int tile,second;
    float u,v;
} ScFace;
typedef struct {
    ScFace *faces;
    int count,capacity,failed;
} ScMesh;
static ScMesh scShips[2],*scBuilding;
static inline SpaceVec scV(float x,float y,float z){return (SpaceVec){x,y,z};}
static inline SpaceVec scCross(SpaceVec a,SpaceVec b){
    return scV(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);
}
static inline unsigned scShade(unsigned rgb,float k){
    unsigned out=rgb&0xff000000;
    for(int i=0;i<24;i+=8)out|=(unsigned)fminf(255,((rgb>>i)&255)*k+.5f)<<i;
    return out;
}
static void scEmit(SpaceVec a,SpaceVec b,SpaceVec c,int tile,unsigned ink,float u,float v,int second){
    ScMesh *m=scBuilding;
    if(m->failed)return;
    if(m->count==m->capacity){
        int cap=m->capacity?m->capacity*2:4096;
        ScFace *more=cap<=524288?realloc(m->faces,cap*sizeof *more):NULL;
        if(!more){m->failed=1;return;}
        m->capacity=cap;m->faces=more;
    }
    m->faces[m->count++]=(ScFace){{a,b,c},ink,tile,second,u,v};
}
/* Tiles are opaque FEDSHIP.VRM material numbers, SC_PLAIN for flat paint.
   The low 24 bits are RGB modulation. Quads run around the perimeter.
   The first and second edges correspond to horizontal and vertical UVs. */
static inline void scTri(SpaceVec a,SpaceVec b,SpaceVec c,int tile,unsigned ink){
    scEmit(a,b,c,tile,ink,1,1,0);
}
static inline void scPanel(SpaceVec a,SpaceVec b,SpaceVec c,SpaceVec d,int tile,unsigned ink,float u,float v){
    scEmit(a,b,c,tile,ink,u,v,0);scEmit(a,c,d,tile,ink,u,v,1);
}
static inline void scQuad(SpaceVec a,SpaceVec b,SpaceVec c,SpaceVec d,int tile,unsigned ink){
    scPanel(a,b,c,d,tile,ink,1,1);
}
static void scBox(SpaceVec lo,SpaceVec hi,int tile,unsigned ink){
    SpaceVec p[8];
    for(int i=0;i<8;i++)p[i]=scV(i&1?hi.x:lo.x,i&2?hi.y:lo.y,i&4?hi.z:lo.z);
    scQuad(p[0],p[1],p[5],p[4],tile,scShade(ink,.89f));
    scQuad(p[3],p[2],p[6],p[7],tile,scShade(ink,.66f));
    scQuad(p[2],p[0],p[4],p[6],tile,scShade(ink,.76f));
    scQuad(p[1],p[3],p[7],p[5],tile,scShade(ink,.57f));
    scQuad(p[4],p[5],p[7],p[6],tile,ink);
    scQuad(p[2],p[3],p[1],p[0],tile,scShade(ink,.46f));
}
static inline SpaceVec scLatitude(SpaceVec c,SpaceVec r,float a,float b){
    return scV(c.x+r.x*cosf(a)*cosf(b),c.y+r.y*sinf(a)*cosf(b),c.z+r.z*sinf(b));
}
static void scGlobe(SpaceVec c,SpaceVec r,int sides,int rows,int tile,unsigned ink){
    for(int j=0;j<rows;j++)for(int i=0;i<sides;i++){
        float a=i*6.28318531f/sides,b=(i+1)*6.28318531f/sides;
        float l=(j/(float)rows-.5f)*3.14159265f,h=((j+1.f)/rows-.5f)*3.14159265f;
        SpaceVec n=scLatitude(scV(0,0,0),scV(1,1,1),(a+b)*.5f,(l+h)*.5f);
        float shade=.46f+.52f*fmaxf(0,spaceDot(n,scV(-.48f,-.61f,.63f)))+.06f*n.z;
        SpaceVec p=scLatitude(c,r,a,l),q=scLatitude(c,r,b,l);
        SpaceVec s=scLatitude(c,r,b,h),t=scLatitude(c,r,a,h);
        unsigned rgb=scShade(ink,shade);
        if(!j)scTri(p,s,t,tile,rgb);
        else if(j==rows-1)scTri(p,q,s,tile,rgb);
        else scQuad(p,q,s,t,tile,rgb);
    }
}
#endif
