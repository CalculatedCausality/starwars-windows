#ifndef NATIVE_SPACE_CAPITAL_H
#define NATIVE_SPACE_CAPITAL_H
#include "deck.h"
#include "shipyard.h"
#include "federation.h"

/* Index only armour, once per process. Rendering and collision tests use the
   same triangles; both sides of the ring and the space inside it matter. */
typedef struct {
    SpaceDeckBox box;
    int start,count,child;
} ScNode;
typedef struct {ScNode *nodes;int *ids,used;} ScTree;
static ScTree scTree[2];

static float scAxis(SpaceVec p,int axis){return axis==0?p.x:axis==1?p.y:p.z;}
static void scSplit(int team,int index,int start,int count,int depth){
    ScTree *tree=scTree+team;
    ScNode *node=tree->nodes+index;
    const ScFace *faces=scShips[team].faces;
    SpaceVec lo=faces[tree->ids[start]].p[0],hi=lo;
    for(int i=start;i<start+count;i++){
        const ScFace *f=faces+tree->ids[i];
        for(int j=0;j<3;j++){
            SpaceVec p=f->p[j];
            lo=scV(fminf(lo.x,p.x),fminf(lo.y,p.y),fminf(lo.z,p.z));
            hi=scV(fmaxf(hi.x,p.x),fmaxf(hi.y,p.y),fmaxf(hi.z,p.z));
        }
    }
    *node=(ScNode){{lo,hi},start,count,0};
    if(count<=10 || depth>=24)return;
    SpaceVec size=spaceSub(hi,lo);
    int axis=size.y>size.x;
    if(size.z>scAxis(size,axis))axis=2;
    float split=1.5f*(scAxis(lo,axis)+scAxis(hi,axis));
    int cut=start;
    for(int i=start;i<start+count;i++){
        int id=tree->ids[i];
        const SpaceVec *p=faces[id].p;
        if(scAxis(p[0],axis)+scAxis(p[1],axis)+scAxis(p[2],axis)<split){
            tree->ids[i]=tree->ids[cut];tree->ids[cut++]=id;
        }
    }
    if(cut==start || cut==start+count)cut=start+count/2;
    node->child=tree->used;tree->used+=2;
    scSplit(team,node->child,start,cut-start,depth+1);
    scSplit(team,node->child+1,cut,start+count-cut,depth+1);
}
static void spaceShipsFree(void){
    for(int team=0;team<2;team++){
        free(scTree[team].nodes);free(scTree[team].ids);
        scTree[team]=(ScTree){0};
        free(scShips[team].faces);
        scShips[team]=(ScMesh){0};
    }
}
static inline int spaceShipsInit(void){
    if(scTree[1].nodes)return 1;
    for(int team=0;team<2;team++){
        ScMesh *mesh=scBuilding=scShips+team;
        scFederation(team);
        scBuilding=NULL;
        ScTree *tree=scTree+team;
        tree->ids=malloc(mesh->count*sizeof *tree->ids);
        if(mesh->failed || !tree->ids)goto fail;
        int count=0;
        for(int j=0;j<mesh->count;j++)
            if(!(mesh->faces[j].ink&SC_DETAIL))tree->ids[count++]=j;
        tree->nodes=malloc(2*count*sizeof *tree->nodes);
        if(!count || !tree->nodes)goto fail;
        tree->used=1;
        scSplit(team,0,0,count,0);
    }
    return 1;
fail:
    spaceShipsFree();
    return 0;
}
static float scRayFace(const ScFace *f,SpaceVec p,SpaceVec d,float first){
    SpaceVec a=spaceSub(f->p[1],f->p[0]),b=spaceSub(f->p[2],f->p[0]);
    SpaceVec h=scCross(d,b),v=spaceSub(p,f->p[0]);
    float det=spaceDot(a,h);
    if(fabsf(det)<1e-7f)return first;
    float u=spaceDot(v,h)/det;
    if(u<-.00001f || u>1.00001f)return first;
    SpaceVec q=scCross(v,a);
    float w=spaceDot(d,q)/det;
    if(w<-.00001f || u+w>1.00001f)return first;
    float t=spaceDot(b,q)/det;
    return t>=0 && t<first?t:first;
}
static float scRayNode(int team,int index,SpaceVec p,SpaceVec dir,float first){
    const ScTree *tree=scTree+team;
    const ScNode *n=tree->nodes+index;
    if(spaceBoxRay(p,dir,first,&n->box,.01f)>first)return first;
    if(n->child){
        first=scRayNode(team,n->child,p,dir,first);
        return scRayNode(team,n->child+1,p,dir,first);
    }
    for(int i=n->start;i<n->start+n->count;i++)
        first=scRayFace(scShips[team].faces+tree->ids[i],p,dir,first);
    return first;
}
static const SpaceDeckBox scField={{-80,-.25f,0},{80,.25f,40}};
static float spaceHullRay(SpaceVec pos,SpaceVec dir,float range,int field){
    float first=range+1;
    for(int team=0;team<2;team++){
        SpaceVec p=spaceLocal(team,pos),d=spaceDeckDir(team,dir);
        if(p.y+first< -32)continue;
        if(field)first=fminf(first,spaceBoxRay(p,d,range,&scField,0));
        if(scTree[team].nodes)first=scRayNode(team,0,p,d,first);
    }
    return first;
}

/* Closest point including seams, narrow spikes and triangle corners. */
static SpaceVec scNearest(const ScFace *f,SpaceVec p){
    SpaceVec a=f->p[0],b=f->p[1],c=f->p[2];
    SpaceVec ab=spaceSub(b,a),ac=spaceSub(c,a),ap=spaceSub(p,a);
    float d1=spaceDot(ab,ap),d2=spaceDot(ac,ap);
    if(d1<=0 && d2<=0)return a;
    SpaceVec bp=spaceSub(p,b);
    float d3=spaceDot(ab,bp),d4=spaceDot(ac,bp);
    if(d3>=0 && d4<=d3)return b;
    float vc=d1*d4-d3*d2;
    if(vc<=0 && d1>=0 && d3<=0 && d1>d3)
        return spaceAdd(a,spaceScale(ab,d1/(d1-d3)));
    SpaceVec cp=spaceSub(p,c);
    float d5=spaceDot(ab,cp),d6=spaceDot(ac,cp);
    if(d6>=0 && d5<=d6)return c;
    float vb=d5*d2-d1*d6;
    if(vb<=0 && d2>=0 && d6<=0 && d2>d6)
        return spaceAdd(a,spaceScale(ac,d2/(d2-d6)));
    float va=d3*d6-d5*d4;
    if(va<=0 && d4>=d3 && d5>=d6 && d4-d3+d5-d6>0)
        return spaceAdd(b,spaceScale(spaceSub(c,b),(d4-d3)/((d4-d3)+(d5-d6))));
    float sum=va+vb+vc;
    if(sum<=0)return a;
    return spaceAdd(a,spaceAdd(spaceScale(ab,vb/sum),spaceScale(ac,vc/sum)));
}
static int scInBox(SpaceVec p,const SpaceDeckBox *box,float r){
    return p.x>=box->lo.x-r && p.x<=box->hi.x+r &&
           p.y>=box->lo.y-r && p.y<=box->hi.y+r &&
           p.z>=box->lo.z-r && p.z<=box->hi.z+r;
}
static void scDistance(int team,int index,SpaceVec p,float *best,SpaceVec *vector){
    const ScTree *tree=scTree+team;
    const ScNode *n=tree->nodes+index;
    if(!scInBox(p,&n->box,11))return;
    if(n->child){
        scDistance(team,n->child,p,best,vector);
        scDistance(team,n->child+1,p,best,vector);
        return;
    }
    for(int i=n->start;i<n->start+n->count;i++){
        const ScFace *f=scShips[team].faces+tree->ids[i];
        SpaceVec v=spaceSub(p,scNearest(f,p));
        float d=spaceDot(v,v);
        if(d<*best){*best=d;*vector=v;}
    }
}
/* The fighter can move at most nine metres per step. Subdivide additional
   traffic corrections as well, so even a thin fin cannot be crossed. */
static int spaceHullMove(SpaceVec from,SpaceVec *to,SpaceVec *normal){
    if(fmaxf(fabsf(from.y),fabsf(to->y))<SPACE_BAY-48)return 0;
    int team=to->y>0;
    SpaceVec a=spaceLocal(team,from),delta=spaceSub(spaceLocal(team,*to),a);
    int steps=1+(int)(spaceLength(delta)/8);
    for(int i=1;i<=steps;i++){
        SpaceVec pos=spaceAdd(a,spaceScale(delta,(float)i/steps));
        SpaceVec v={0};
        float best=11*11;
        if(scTree[team].nodes)scDistance(team,0,pos,&best,&v);
        if(scInBox(pos,&scField,11) && pos.y<=0 && pos.y*pos.y<best){
            v=scV(0,-1,0);best=1;
        }
        if(best<11*11){
            if(best<1e-7f || spaceDot(v,delta)>0)v=spaceScale(delta,-1);
            if(spaceDot(v,v)<1e-7f)v=scV(0,-1,0);
            *normal=spaceDeckDir(team,spaceScale(v,1/spaceLength(v)));
            *to=spaceWorld(team,spaceAdd(a,spaceScale(delta,(i-1.f)/steps)));
            return 1;
        }
    }
    return 0;
}
#endif
