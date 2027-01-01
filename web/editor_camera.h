#ifndef WEB_EDITOR_CAMERA_H
#define WEB_EDITOR_CAMERA_H
#include <math.h>

typedef struct {
    int w,h,scene,type,through,grid,whole,cut;
    double x,y,scale,ratio;
    double startX,startY,dx,dy;
    int moving;
} EditorCamera;

/* Math.round on the page rounds negative ties towards positive infinity. */
static int cameraRound(double x){return (int)floor(x+.5);}
static double cameraX(const EditorCamera *c,double x){return c->w*.5+(x-c->x)*c->scale;}
static double cameraY(const EditorCamera *c,double y){return c->h*.5-(y-c->y)*c->scale;}
static int cameraMarker(const EditorCamera *c,const EditorObject *o){
    return o->located && o->shown && o->z<=c->cut;
}
static int cameraHit(const EditorCamera *c,const EditorList *list,double x,double y){
    int hit=-1;
    double best=13;
    for(int i=0;i<list->count;i++){
        const EditorObject *o=list->rows+i;
        if(!cameraMarker(c,o))continue;
        double distance=hypot(x-cameraX(c,o->x),y-cameraY(c,o->y));
        if(distance<best){hit=i;best=distance;}
    }
    return hit;
}
static void cameraPan(EditorCamera *c,double x,double y){
    c->x=fmax(-1e8,fmin(1e8,x));c->y=fmax(-1e8,fmin(1e8,y));
}
static void cameraZoom(EditorCamera *c,double by,double x,double y){
    double next=fmax(.008,fmin(3,c->scale*by));
    cameraPan(c,c->x+(x-c->w*.5)*(1/c->scale-1/next),c->y-(y-c->h*.5)*(1/c->scale-1/next));
    c->scale=next;
}
static void cameraRaster(const EditorCamera *c,int a[6],double rect[4]){
    double ratio=fmin(1,fmin(4096./c->w,fmin(4096./c->h,sqrt(5000000./c->w/c->h))));
    double scale=c->scale*ratio;
    a[0]=(int)(c->w*ratio);a[1]=(int)(c->h*ratio);
    a[2]=cameraRound(c->x);a[3]=cameraRound(c->y);
    a[4]=cameraRound(scale*1e6);a[5]=c->cut;
    rect[2]=a[0]/scale;rect[3]=a[1]/scale;
    rect[0]=a[2]-rect[2]/2;rect[1]=-a[3]-rect[3]/2;
}
static double cameraSpeed(double elapsed,int fast){
    return fmax(0,fmin(80,elapsed))*.001*(fast?4200:950);
}
static int cameraSetup(EditorCamera *c,const double *a,int n){
    if(n<9 || n>16)return 0;
    for(int i=0;i<n;i++){
        if(!isfinite(a[i]) || fabs(a[i])>1e7 || (i<9 && a[i]!=floor(a[i])))return 0;
    }
    static const int lengths[]={0,0,1,2,7,3,2,3,6};
    int op=(int)a[0];
    if((unsigned)op>=sizeof lengths/sizeof *lengths ||
       (n!=9+lengths[op] && !(op==2 && n==12)))return 0;
    if(op==4)for(int i=10;i<n;i++)if(fabs(a[i])>1)return 0;
    if(a[1]<1 || a[1]>65536 || a[2]<1 || a[2]>65536 || (unsigned)(int)a[3]>1 ||
       a[4]<-1 || a[4]>=ED_TYPES || (unsigned)(int)a[5]>1 || (unsigned)(int)a[7]>1 ||
       a[6]<1 || a[6]>256 || ((int)a[6]&((int)a[6]-1)) || (a[6]!=1 && a[6]<8) ||
       (a[8]!=100000 && fabs(a[8])>65536))return 0;
    c->w=a[1];c->h=a[2];c->scene=a[3];c->type=a[4];c->through=a[5];
    c->grid=a[6];c->whole=a[7];c->cut=a[8];
    c->ratio=fmin(1,fmin(1440./c->w,1024./c->h));
    return 1;
}
#endif
