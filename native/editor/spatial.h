#ifndef ED_SPATIAL_H
#define ED_SPATIAL_H

#include "terrain.h"

typedef struct {double x,y,z;} EdVec;
typedef struct {EdVec eye; double yaw,pitch; int w,h;} EdCamera;
typedef struct {EdVec from,dir;} EdRay;

static inline EdVec edAdd(EdVec a,EdVec b){
    return (EdVec){a.x+b.x,a.y+b.y,a.z+b.z};
}
static inline EdVec edSub(EdVec a,EdVec b){
    return (EdVec){a.x-b.x,a.y-b.y,a.z-b.z};
}
static inline EdVec edScale(EdVec a,double s){
    return (EdVec){a.x*s,a.y*s,a.z*s};
}
static inline double edDot(EdVec a,EdVec b){
    return a.x*b.x+a.y*b.y+a.z*b.z;
}
static inline EdVec edCross(EdVec a,EdVec b){
    return (EdVec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
static inline int edFinite(EdVec v){
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}
static inline int edValidRay(EdRay r){
    double n=edDot(r.dir,r.dir);
    return edFinite(r.from) && isfinite(n) && n>0;
}

// Inverse viewer.c rotations, in radians. Right stays defined at either pole.
static inline int edBasis(EdCamera c,EdVec *right,EdVec *up,EdVec *forward){
    if(c.w<=0 || c.h<=0 || !edFinite(c.eye) || !isfinite(c.yaw) || !isfinite(c.pitch))return 0;
    double x=sin(c.yaw),y=cos(c.yaw),s=sin(c.pitch),k=cos(c.pitch);
    *right=(EdVec){y,-x,0};
    *up=(EdVec){-x*s,-y*s,k};
    *forward=(EdVec){x*k,y*k,s};
    return 1;
}
static inline double edFlightStep(double elapsed,int fast,double *angle){
    double dt=fmax(0,fmin(80,elapsed))*.001;
    *angle=dt*260;
    return dt*(fast?4200:950);
}

// Continuous top-left coordinates; viewport centre is (w/2,h/2).
// Frustum half-height 2.5 at depth 4 gives a focal length of .8*h pixels.
static inline EdRay edRay(EdCamera c,double sx,double sy){
    EdVec right,up,forward;
    if(!edBasis(c,&right,&up,&forward) || !isfinite(sx) || !isfinite(sy))return (EdRay){0};
    EdVec d=edAdd(edScale(forward,.8*c.h),
                  edAdd(edScale(right,sx-.5*c.w),edScale(up,.5*c.h-sy)));
    double len=hypot(hypot(d.x,d.y),d.z);
    if(!isfinite(len) || len<=0)return (EdRay){0};
    return (EdRay){c.eye,edScale(d,1/len)};
}

// Forward depth, without viewport or near/far clipping.
static inline int edProject(EdCamera c,EdVec p,double *sx,double *sy,double *depth){
    EdVec right,up,forward;
    if(!edBasis(c,&right,&up,&forward) || !edFinite(p))return 0;
    EdVec d=edSub(p,c.eye);
    double z=edDot(d,forward);
    if(!isfinite(z) || z<=0)return 0;
    double x=.5*c.w+.8*c.h*(edDot(d,right)/z);
    double y=.5*c.h-.8*c.h*(edDot(d,up)/z);
    if(!isfinite(x) || !isfinite(y))return 0;
    if(sx)*sx=x;
    if(sy)*sy=y;
    if(depth)*depth=z;
    return 1;
}

/* Conservative sphere around a rotating preview. Test against the planes
   of edRay's frustum, with a world-unit guard for float matrix rounding. */
static inline int edSphereVisible(EdCamera c,EdVec centre,double radius){
    EdVec right,up,forward;
    if(!edBasis(c,&right,&up,&forward))return 1;
    EdVec delta=edSub(centre,c.eye);
    double z=edDot(delta,forward),r=radius+1;
    if(z+r<4 || z-r>60000)return 0;
    double y=.5/.8,x=y*c.w/c.h;
    return fabs(edDot(delta,right))<=x*z+r*sqrt(1+x*x) &&
           fabs(edDot(delta,up))<=y*z+r*sqrt(1+y*y);
}
static inline int edPlaneHit(EdRay ray,EdVec point,EdVec normal,EdVec *hit){
    if(!edValidRay(ray) || !edFinite(point) || !edFinite(normal))return 0;
    double den=edDot(ray.dir,normal);
    if(fabs(den)<=1e-12*sqrt(edDot(normal,normal))*sqrt(edDot(ray.dir,ray.dir)))return 0;
    double t=edDot(edSub(point,ray.from),normal)/den;
    if(!isfinite(t) || t<0)return 0;
    EdVec p=edAdd(ray.from,edScale(ray.dir,t));
    if(!edFinite(p))return 0;
    if(hit)*hit=p;
    return 1;
}

// Closed slabs: a ray starting inside has entry distance zero.
static inline double edBoxHit(EdRay ray,EdVec low,EdVec high){
    if(!edValidRay(ray) || !edFinite(low) || !edFinite(high))return -1;
    double o[]={ray.from.x,ray.from.y,ray.from.z},d[]={ray.dir.x,ray.dir.y,ray.dir.z};
    double lo[]={low.x,low.y,low.z},hi[]={high.x,high.y,high.z};
    double enter=0,leave=INFINITY;
    for(int i=0;i<3;i++){
        if(lo[i]>hi[i])return -1;
        if(!d[i]){
            if(o[i]<lo[i] || o[i]>hi[i])return -1;
            continue;
        }
        double a=(lo[i]-o[i])/d[i],b=(hi[i]-o[i])/d[i];
        if(a>b){double tmp=a;a=b;b=tmp;}
        if(a>enter)enter=a;
        if(b<leave)leave=b;
        if(enter>leave)return -1;
    }
    double distance=enter*sqrt(edDot(ray.dir,ray.dir));
    return isfinite(distance)?distance:-1;
}

static inline EdVec edPosition(EdVertex v){
    return (EdVec){v.x,v.y,v.z};
}

// Two-sided Moller-Trumbore. Clip the actual intersection, even on slopes.
static inline int edTrace(const EdTerrain *t,EdRay ray,int ceiling,int floorOnly,
                          int *triangle,EdVec *hit){
    if(!t || !t->tri || !edValidRay(ray))return 0;
    int best=-1;
    double closest=INFINITY;
    for(int i=0;i<t->triangles;i++){
        const EdTriangle *f=t->tri+i;
        if(floorOnly && (f->flags&0x80000009u))continue;
        EdVec a=edPosition(f->p[0]),b=edPosition(f->p[1]),c=edPosition(f->p[2]);
        if(a.z>ceiling && b.z>ceiling && c.z>ceiling)continue;
        EdVec e=edSub(b,a),g=edSub(c,a);
        if(floorOnly){
            EdVec n=edCross(e,g);
            float x=n.x,y=n.y,z=n.z;
            if(!z || fabsf(z)*(1/sqrtf(x*x+y*y+z*z))<=.65f)continue;
        }
        EdVec p=edCross(ray.dir,g),s=edSub(ray.from,a);
        double det=edDot(e,p);
        if(fabs(det)<1e-12)continue;
        double u=edDot(s,p)/det;
        if(!(u>=-1e-10 && u<=1.0000000001))continue;
        EdVec q=edCross(s,e);
        double v=edDot(ray.dir,q)/det;
        if(!(v>=-1e-10 && u+v<=1.0000000001))continue;
        double d=edDot(g,q)/det;
        if(!isfinite(d) || d<0 || d>closest)continue;
        if(d==closest && !(floorOnly && (f->flags&0x40000)))continue;
        if(a.z+u*e.z+v*g.z>ceiling+1e-9)continue;
        best=i;
        closest=d;
    }
    if(best<0)return 0;
    EdVec point=edAdd(ray.from,edScale(ray.dir,closest));
    if(!edFinite(point))return 0;
    if(triangle)*triangle=best;
    if(hit)*hit=point;
    return 1;
}
#endif
