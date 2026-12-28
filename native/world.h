// Native triangle index for the recovered ground, sight and movement queries.
#include "build/ground.inc"
typedef struct {Vec a,u,v,n;Face face;} Surface;
typedef struct {Surface **items;unsigned count;} Bucket;
static Bucket grid[128][128],*bucket;
static unsigned cursor;
static Surface *surfaces;
static SVec corner;
static int deltaZ;
static struct {u32 face;int thing;SVec corners[4];int crate;} ledge;
static Vec sub(Vec a,Vec b){return (Vec){a.x-b.x,a.y-b.y,a.z-b.z};}
static Vec addScaled(Vec a,Vec b,float t){return (Vec){a.x+b.x*t,a.y+b.y*t,a.z+b.z*t};}
static Vec cross(Vec a,Vec b){return (Vec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static SVec narrow(Vec p){return (SVec){lroundf(p.x),lroundf(p.y),lroundf(p.z)};}
static int cell(float x){return (int)fmaxf(0,fminf(127,floorf(x/512)+64));}
static void buildSurfaces(void){
    surfaces=calloc(vertices/3,sizeof *surfaces);CHECK(surfaces);
    for(unsigned j=0;j<vertices;j+=3){
        Vec a=mesh[j].p,b=mesh[j+1].p,c=mesh[j+2].p;
        Surface *s=surfaces+j/3;
        s->a=a;s->u=sub(b,a);s->v=sub(c,a);s->face.flags=faceFlags[j/3];
        Vec n=cross(s->u,s->v);
        float len=sqrtf(dot(n,n));if(!len)continue;
        s->n=addScaled((Vec){0},n,1/len);
        for(int y=cell(fminf(a.y,fminf(b.y,c.y)));y<=cell(fmaxf(a.y,fmaxf(b.y,c.y)));y++)
        for(int x=cell(fminf(a.x,fminf(b.x,c.x)));x<=cell(fmaxf(a.x,fmaxf(b.x,c.x)));x++){
            Bucket *bkt=&grid[y][x];
            bkt->items=realloc(bkt->items,++bkt->count*sizeof(Surface*));CHECK(bkt->items);
            bkt->items[bkt->count-1]=s;
        }
    }
}
static void freeSurfaces(void){
    for(int y=0;y<128;y++)for(int x=0;x<128;x++)free(grid[y][x].items);
    free(surfaces);
}
void func_8005FE28(SVec *a,int r,int how,SVec *to,int margin){
    bucket=&grid[cell(a->y)][cell(a->x)];cursor=0;
}
void *func_8005F880(int mask,int b,int c){
    while(cursor<bucket->count){
        Surface *s=bucket->items[cursor++];
        if(mask==FACE_HOLD){
            if(!(s->face.flags&FACE_HOLD))continue;
            ledge.face=(u32)&s->face;
            ledge.corners[0]=narrow(s->a);
            ledge.corners[1]=narrow(addScaled(s->a,s->u,1));
            ledge.corners[2]=ledge.corners[3]=narrow(addScaled(s->a,s->v,1));
            return &ledge;
        }
        if(!(s->face.flags&mask) && fabsf(s->n.z)>.65f)return s;
    }
    return NULL;
}
int func_8005A09C(SVec *at,void *face){
    Surface *s=face;
    float x=at->x-s->a.x,y=at->y-s->a.y,d=s->u.x*s->v.y-s->u.y*s->v.x;
    float u=(x*s->v.y-y*s->v.x)/d,v=(y*s->u.x-x*s->u.y)/d;
    if(u<0 || v<0 || u+v>1.00001f)return 0;
    deltaZ=lroundf(s->a.z+u*s->u.z+v*s->v.z)-at->z;
    return 1;
}
int func_8005A1B0(void){return deltaZ;}
void func_80057398(void *face,FaceHit *hit){
    Surface *s=face;
    hit->face=(u32)&s->face;hit->corner=narrow(s->a);hit->thing=0;
    hit->normal=narrow(addScaled((Vec){0},s->n,s->n.z<0?-4096:4096));
}
int func_8005765C(SVec *at,int unused){
    int low=0;
    func_8005FE28(at,0,0,NULL,0);
    Surface *s;
    while((s=func_8005F880(0x800,0,0)))
        if(func_8005A09C(at,s) && deltaZ>128 && deltaZ<=716 && (!low || deltaZ<low))low=deltaZ;
    return low;
}
void func_800573D8(SVec *unused,SVec *normal){*normal=nativeNormal;}
SVec *func_8005740C(void){return &corner;}
int func_80057418(SVec *from,SVec *to,int up,int radius,int mask,int how,int all){
    Vec a={from->x,from->y,from->z+up},b={to->x,to->y,to->z+up},dir=sub(b,a);
    float best=1.0001f;
    Surface *hit=NULL;
    for(int y=cell(fminf(a.y,b.y)-radius);y<=cell(fmaxf(a.y,b.y)+radius);y++)
    for(int x=cell(fminf(a.x,b.x)-radius);x<=cell(fmaxf(a.x,b.x)+radius);x++){
        Bucket *g=&grid[y][x];
        for(unsigned i=0;i<g->count;i++){
            Surface *s=g->items[i];
            if(mask==FACE_CRATE || mask==0x100){
                if(!(s->face.flags&mask))continue;
            }else if(s->face.flags&mask)continue;
            Vec start=sub(a,s->a);
            float d=dot(start,s->n),v=dot(dir,s->n);
            if(d*v>=0 && dot(dir,dir)>0)continue;
            if(fabsf(d)>radius+fabsf(v))continue;
            float t=fabsf(d)<=radius?0:(fabsf(d)-radius)/fabsf(v);
            if(t>=best || (!radius && t<.0001f))continue;
            Vec at=addScaled(start,dir,t);
            float area=dot(cross(s->u,s->v),s->n);
            float u=dot(cross(at,s->v),s->n),w=dot(cross(s->u,at),s->n);
            if(u<0 || w<0 || u+w>area)continue;
            best=t;hit=s;
            nativeNormal=narrow(addScaled((Vec){0},s->n,d<0?-4096:4096));
        }
    }
    if(!hit)return 0;
    nativeContact=narrow(addScaled(a,dir,best));corner=narrow(hit->a);
    return (int)&hit->face;
}
int func_80057A48(SVec *a,SVec *b,int unused,int unused2){
    float x=nativeNormal.x/4096.f,y=nativeNormal.y/4096.f;
    float along=(b->x-a->x)*x+(b->y-a->y)*y;
    b->x-=lroundf(along*x);b->y-=lroundf(along*y);
    return b->x!=a->x || b->y!=a->y;
}
