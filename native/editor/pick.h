#ifndef ED_PICK_H
#define ED_PICK_H

#include "spatial.h"
#include "records.h"

extern int editorModelBounds(int kind,float low[3],float high[3]);
extern int editorModelOffset(int kind,int xyz[3]);
extern int editorPlayerKind(int who);

typedef struct { EdRef ref; EdVec point; double distance; } EdPick;

static EdVec edPickRotate(EdVec v,double cs,double sn){
    return (EdVec){cs*v.x+sn*v.y,cs*v.y-sn*v.x,v.z};
}

/* Invert the preview's +Z rotation around its fixed world offset.
   Bounds already include that offset at facing zero. */
static double edPickModel(EdRay ray,EdVec pos,int kind,int facing,int ceiling,
                          const float lo[3],const float hi[3]){
    int xyz[3]={0};
    editorModelOffset(kind,xyz);
    EdVec offset={xyz[0],xyz[1],xyz[2]};
    double angle=(facing&4092)*(6.283185307179586/4096);
    double cs=cos(angle),sn=sin(angle);
    EdVec relative=edSub(ray.from,edAdd(pos,offset));
    ray.from=edAdd(offset,edPickRotate(relative,cs,sn));
    ray.dir=edPickRotate(ray.dir,cs,sn);
    return edBoxHit(ray,(EdVec){lo[0],lo[1],lo[2]},
                    (EdVec){hi[0],hi[1],fmin(hi[2],ceiling-pos.z)});
}

static int edPick(const EdDoc *d,EdCamera c,double sx,double sy,int ceiling,
                  int type,int through,EdPick *out){
    EdRay ray=edRay(c,sx,sy);
    if(!d || !out || !edValidRay(ray) || sx<0 || sy<0 || sx>=c.w || sy>=c.h)return 0;
    /* Clip in camera depth, but return distance along the unit ray. */
    double cosine=edDot(ray.dir,edRay(c,.5*c.w,.5*c.h).dir);
    double start=4/cosine,limit=60000/cosine;
    ray.from=edAdd(c.eye,edScale(ray.dir,start));
    int tri;
    EdVec hit;
    if((!through || type==ED_BLOCK) && edTrace(&d->terrain,ray,ceiling,0,&tri,&hit)){
        double distance=edDot(edSub(hit,c.eye),ray.dir);
        if(type==ED_BLOCK){
            if(distance>limit)return 0;
            *out=(EdPick){{ED_BLOCK,d->terrain.tri[tri].slot,0},hit,distance};
            return 1;
        }
        limit=fmin(limit,distance+2); /* Markers resting just inside a surface. */
    }
    const EdVersion *v=&d->now;
    if(type==ED_BLOCK || !v->lvl)return 0;
    int actor=v->selected.id;
    const uint8_t *route=type==ED_WAY && (v->selected.type==ED_ACTOR || v->selected.type==ED_WAY)
                         ?edSpawn(v,actor):NULL;
    int counts[ED_TYPES]={1,edCount(v,0x14c),route?edShort(route+98):0,
                          edCount(v,0x158),17,edCount(v,0x1b0),d->terrain.movers,0,d->eventCount};
    double closest=INFINITY;
    for(int k=0;k<ED_TYPES;k++){
        if(type!=-1 && type!=k)continue;
        for(int i=0;i<counts[k];i++){
            EdRef ref=k==ED_WAY?(EdRef){k,actor,i}:(EdRef){k,i,0};
            EdItem item;
            if(!edItem(d,ref,&item) || !item.location || item.z>ceiling)continue;
            EdVec pos={item.x,item.y,item.z};
            int kind=k==ED_PLAYER?editorPlayerKind(edCount(v,0x28)):
                     k==ED_ACTOR?edSpawn(v,i)[65]:-1;
            float lo[3],hi[3];
            double distance;
            if(kind>=0 && editorModelBounds(kind,lo,hi)){
                double t=edPickModel(ray,pos,kind,item.field[3].value,ceiling,lo,hi);
                if(t<0)continue;
                distance=start+t;
            }else{
                double x,y,z;
                if(!edProject(c,pos,&x,&y,&z) || z<4 || hypot(x-sx,y-sy)>8)continue;
                distance=z/cosine;
            }
            if(distance>limit || distance>=closest)continue;
            closest=distance;
            *out=(EdPick){ref,edAdd(c.eye,edScale(ray.dir,distance)),distance};
        }
    }
    return closest<INFINITY;
}

static EdVec edPickUnit(int axis){
    return (EdVec){axis==0,axis==1,axis==2};
}

/* Absolute world coordinate on the axis. Solve for ray distance in the
   plane perpendicular to the axis; an end-on view has no stable solution. */
static int edDragAxis(EdCamera c,EdVec origin,int axis,double sx,double sy,double *coordinate){
    EdRay ray=edRay(c,sx,sy);
    if(!coordinate || axis<0 || axis>2 || !edValidRay(ray))return 0;
    EdVec a=edPickUnit(axis),v=edSub(ray.dir,edScale(a,edDot(ray.dir,a)));
    double den=edDot(v,v);
    if(den<1e-4)return 0;
    double t=edDot(edSub(origin,c.eye),v)/den;
    double value=edDot(c.eye,a)+t*edDot(ray.dir,a);
    if(t<=0 || !isfinite(value))return 0;
    *coordinate=value;
    return 1;
}

static int edPickAxis(EdCamera c,EdVec origin,double length,double sx,double sy){
    double x,y,z;
    if(!(length>0) || !edProject(c,origin,&x,&y,&z) || z<4 || z>60000)return -1;
    double u=sx-x,v=sy-y,best=8;
    if(hypot(u,v)<=8)return -1;
    int axis=-1;
    for(int i=0;i<3;i++){
        double dx,dy;
        if(!edProject(c,edAdd(origin,edScale(edPickUnit(i),length)),&dx,&dy,NULL))continue;
        dx-=x;dy-=y;
        double n=dx*dx+dy*dy;
        if(n<=64)continue;
        double t=fmin(1,(dx*u+dy*v)/n);
        double dist=hypot(u-t*dx,v-t*dy);
        if(t>0 && dist<=best){axis=i;best=dist;}
    }
    return axis;
}
#endif
