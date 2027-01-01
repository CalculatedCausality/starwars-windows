#ifndef ED_VIEWPORT_H
#define ED_VIEWPORT_H

#include <limits.h>

typedef struct EdViewport {
    EdCamera camera;
    int ceiling,through,type,grid,dragging;
    EdVec delta;
    EdVec pivot,origin,grab;
    double distance;
    int axis;
} EdViewport;

/* Focus can precede the first resize. The centre ray needs only orientation. */
static EdVec edViewForward(EdCamera c){
    c.w=c.h=2;
    return edRay(c,1,1).dir;
}

static void edViewPlace(EdViewport *v){
    v->camera.eye=edSub(v->pivot,edScale(edViewForward(v->camera),v->distance));
}

static void edViewFocus(EdViewport *v,const EdDoc *d,int overhead){
    if(!d || !d->now.lvl)return;
    EdItem item;
    EdRef ref=d->now.selected;
    if(!edItem(d,ref,&item) || !item.location){
        ref=(EdRef){ED_PLAYER,0,0};
        edItem(d,ref,&item);
    }
    v->pivot=(EdVec){item.x,item.y,item.z};
    double yaw=.62,span=480;
    if(ref.type==ED_PLAYER || ref.type==ED_ACTOR){
        yaw-=item.field[3].value*(6.283185307179586/4096);
        float lo[3],hi[3];
        int kind=edGuideKind(&d->now,ref);
        if(kind>=0 && editorModelBounds(kind,lo,hi)){
            v->pivot.z+=(lo[2]+hi[2])*.5;
            for(int i=0;i<3;i++)span=fmax(span,2.6*(hi[i]-lo[i]));
        }
    }
    if(item.z<=v->ceiling)v->pivot.z=fmin(v->pivot.z,v->ceiling);
    v->camera.pitch=overhead?-1.5707963267948966:-.38;
    double wanted=fmin(24000,overhead?fmax(span,1400):span);
    v->distance=0;
    /* Try the rear quarter first, then other bearings before settling for
       a close-up against a wall. Start clear of the origin's own floor. */
    for(int i=0;i<(overhead?1:8);i++){
        EdCamera c=v->camera;
        c.yaw=overhead?0:yaw+i*.7853981633974483;
        EdVec back=edScale(edViewForward(c),-1),hit;
        EdRay ray={edAdd(v->pivot,edScale(back,1)),back};
        double room=wanted;
        if(edTrace(&d->terrain,ray,v->ceiling,0,NULL,&hit))
            room=fmin(room,edDot(edSub(hit,v->pivot),back)-12);
        if(!i || room>v->distance){
            v->camera.yaw=c.yaw;
            v->distance=fmax(8,room);
        }
        if(room>=wanted)break;
    }
    edViewPlace(v);
}

static void edViewOrbit(EdViewport *v,double dx,double dy){
    v->camera.yaw+=dx*.006;
    v->camera.pitch=fmax(-1.5707963267948966,fmin(1.5707963267948966,v->camera.pitch+dy*.006));
    edViewPlace(v);
}

static void edViewShift(EdViewport *v,EdVec shift){
    v->pivot=edAdd(v->pivot,shift);
    v->camera.eye=edAdd(v->camera.eye,shift);
}

static void edViewPan(EdViewport *v,double dx,double dy){
    EdVec r,u,f;
    if(!edBasis(v->camera,&r,&u,&f))return;
    edViewShift(v,edScale(edSub(edScale(u,dy),edScale(r,dx)),v->distance/(.8*v->camera.h)));
}

static void edViewZoom(EdViewport *v,double notches){
    v->distance=fmax(8,fmin(48000,v->distance*pow(.85,notches)));
    edViewPlace(v);
}

static void edViewFly(EdViewport *v,double right,double forward,double vertical){
    EdVec r,u,f;
    if(!edBasis(v->camera,&r,&u,&f))return;
    EdVec shift=edAdd(edScale(r,right),edScale(f,forward));
    shift.z+=vertical;
    edViewShift(v,shift);
}

static double edViewLength(EdCamera c,EdVec p){
    double depth;
    return edProject(c,p,NULL,NULL,&depth)?depth*fmin(.28,90./c.h):0;
}

static void edViewDraw(EdViewport *v,const EdDoc *d,EdMesh *mesh,int wholeRoute){
    EdCamera c=v->camera;
    if(c.w<=0 || c.h<=0)return;
    glViewport(0,0,c.w,c.h);
    glDepthMask(GL_TRUE);
    glClearColor(.055f,.075f,.10f,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);
    glDisable(GL_LIGHTING);glDisable(GL_FOG);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    double w=2.5*c.w/c.h;
    glFrustum(-w,w,-2.5,2.5,4,60000);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glRotated(-90-c.pitch*57.29577951308232,1,0,0);
    glRotated(c.yaw*57.29577951308232,0,0,1);
    glTranslated(-c.eye.x,-c.eye.y,-c.eye.z);
    glDisable(GL_CLIP_PLANE0);
    if(!d || !d->now.lvl)return;
    if(v->ceiling!=INT_MAX){
        GLdouble plane[]={0,0,-1,v->ceiling};
        glClipPlane(GL_CLIP_PLANE0,plane);
        glEnable(GL_CLIP_PLANE0);
    }
    edMeshOpaque(mesh,c);
    EdRef ref=d->now.selected;
    EdVec delta=v->dragging?v->delta:(EdVec){0};
    int actors=edBrowserCount(d,ED_ACTOR);
    for(int i=-1;i<actors;i++){
        EdRef model=i<0?(EdRef){ED_PLAYER,0,0}:(EdRef){ED_ACTOR,i,0};
        EdItem item;
        if(!edItem(d,model,&item))continue;
        int kind=edGuideKind(&d->now,model);
        if(kind<0)continue;
        int linked=i>=0 && ref.type==ED_WAY && !ref.point;
        if(ref.id==model.id && (ref.type==model.type || linked)){
            item.x+=(int)delta.x;item.y+=(int)delta.y;item.z+=(int)delta.z;
        }
        if(!edBelowCut(&item,v->ceiling))continue;
        float lo[3],hi[3];
        int offset[3];
        if(!editorModelBounds(kind,lo,hi) || !editorModelOffset(kind,offset))continue;
        double radius2=0;
        for(int axis=0;axis<3;axis++){
            double extent=fmax(fabs(lo[axis]-offset[axis]),fabs(hi[axis]-offset[axis]));
            radius2+=extent*extent;
        }
        EdVec centre={item.x+offset[0],item.y+offset[1],item.z+offset[2]};
        if(edSphereVisible(c,centre,sqrt(radius2)))
            editorModelDraw(kind,item.x,item.y,item.z,item.field[3].value);
    }
    edMeshBlend(mesh);
    /* Keep a filtered-out selection in the document without showing its handles. */
    EdDoc filtered;
    if(v->type!=-1 && v->type!=ref.type){
        filtered=*d;
        filtered.now.selected.id=-1;
        d=&filtered;
    }
    EdItem item;
    double length=0;
    if(edItem(d,d->now.selected,&item) && item.movable)
        length=edViewLength(c,edAdd((EdVec){item.x,item.y,item.z},delta));
    edGuides(d,c,v->type,v->ceiling,delta,length,v->through,wholeRoute);
    glDisable(GL_CLIP_PLANE0);
}

/* Match edPick's near and far planes even for rays at the viewport edges. */
static double edViewRay(EdCamera c,int x,int y,EdRay *ray){
    if(x<0 || y<0 || x>=c.w || y>=c.h)return 0;
    *ray=edRay(c,x,y);
    if(!edValidRay(*ray))return 0;
    double cosine=edDot(ray->dir,edViewForward(c));
    ray->from=edAdd(c.eye,edScale(ray->dir,4/cosine));
    return 60000/cosine;
}

static int edViewHit(EdViewport *v,const EdDoc *d,const EdMesh *mesh,int x,int y,EdRef *picked){
    EdCamera c=v->camera;
    EdRay ray;
    double limit=edViewRay(c,x,y,&ray);
    if(!limit || !d || !d->now.lvl)return 0;
    EdPick p;
    int found=edPick(d,c,x,y,v->ceiling,v->type,v->through,&p);
    EdVec hit,wall;
    int event;
    if(edMeshPieceHit(mesh,ray,v->ceiling,0,&event,&hit)){
        double distance=edDot(edSub(hit,c.eye),ray.dir);
        if(distance<=limit && (!found || (!v->through && distance+2<p.distance))){
            if(v->type!=-1 && v->type!=ED_EVENT)return 0;
            if(!v->through && edTrace(&d->terrain,ray,v->ceiling,0,NULL,&wall) &&
               edDot(edSub(wall,c.eye),ray.dir)+2<distance)return 0;
            *picked=(EdRef){ED_EVENT,event,0};
            return 1;
        }
    }
    if(found)*picked=p.ref;
    return found;
}

static int edViewMovable(const EdViewport *v,const EdDoc *d,int x,int y,EdItem *item){
    if(!d || !d->now.lvl || x<0 || y<0 || x>=v->camera.w || y>=v->camera.h)return 0;
    EdRef ref=d->now.selected;
    return (v->type==-1 || v->type==ref.type) && edItem(d,ref,item) &&
           item->movable && item->z<=v->ceiling;
}

enum { ED_NO_FLOOR, ED_SNAPPED, ED_CANNOT_MOVE };
static int edViewFloor(const EdViewport *v,const EdDoc *d,const EdMesh *mesh,int x,int y,EdVec *target){
    EdRay ray;
    double limit=edViewRay(v->camera,x,y,&ray);
    if(!limit)return ED_NO_FLOOR;
    EdVec floorHit,piece;
    int found=edTrace(&d->terrain,ray,v->ceiling,1,NULL,&floorHit);
    if(edMeshPieceHit(mesh,ray,v->ceiling,1,NULL,&piece) &&
       (!found || edDot(edSub(piece,floorHit),ray.dir)<0)){
        floorHit=piece;
        found=1;
    }
    if(!found || edDot(edSub(floorHit,v->camera.eye),ray.dir)>limit)return ED_NO_FLOOR;
    *target=floorHit;
    return ED_SNAPPED;
}
static int edViewSnap(EdViewport *v,const EdDoc *d,const EdMesh *mesh,int x,int y,EdVec *target){
    EdItem item;
    if(!edViewMovable(v,d,x,y,&item))return ED_CANNOT_MOVE;
    return edViewFloor(v,d,mesh,x,y,target);
}

static int edViewGrab(const EdViewport *v,int x,int y,EdVec *point){
    if(v->axis<0)return edPlaneHit(edRay(v->camera,x,y),v->origin,edPickUnit(2),point);
    double coordinate;
    if(!edDragAxis(v->camera,v->origin,v->axis,x,y,&coordinate))return 0;
    *point=edScale(edPickUnit(v->axis),coordinate);
    return 1;
}

static int edViewBegin(EdViewport *v,const EdDoc *d,int x,int y){
    EdItem item;
    if(!edViewMovable(v,d,x,y,&item))return 0;
    EdVec p={item.x,item.y,item.z};
    double sx,sy,z;
    if(!edProject(v->camera,p,&sx,&sy,&z) || z<4 || z>60000)return 0;
    v->axis=edPickAxis(v->camera,p,edViewLength(v->camera,p),x,y);
    if(v->axis<0 && hypot(sx-x,sy-y)>8)return 0;
    v->origin=p;
    if(!edViewGrab(v,x,y,&v->grab))return 0;
    v->delta=(EdVec){0};
    v->dragging=1;
    return 1;
}

static void edViewDrag(EdViewport *v,int x,int y){
    EdVec point;
    if(!v->dragging || !edViewGrab(v,x,y,&point))return;
    EdVec diff=edSub(point,v->grab);
    if(fabs(diff.x)>65535 || fabs(diff.y)>65535 || fabs(diff.z)>65535)return;
    double g=v->grid>0?v->grid:1;
    v->delta=edScale((EdVec){round(diff.x/g),round(diff.y/g),round(diff.z/g)},g);
}

#endif
