// Native triangle index for ground, sight and movement queries.
typedef struct {Vec a,u,v,n;Contact contact;} Surface;
typedef struct {unsigned *items,count,fixed,cap,flat;float fixedZ;} Bucket;
static Bucket grid[128][128],*bucket;
static unsigned cursor;
static int searchX,searchY,firstX,lastX,lastY;
static Surface *surfaces;
static SVec corner;
static int deltaZ,lastCrate=-1;
int getLastHitCrateIndex(void){return lastCrate;}
enum { SEARCH_NEAR_SEGMENT = 2 };
static Vec sub(Vec a,Vec b){return (Vec){a.x-b.x,a.y-b.y,a.z-b.z};}
static Vec addScaled(Vec a,Vec b,float t){return (Vec){a.x+b.x*t,a.y+b.y*t,a.z+b.z*t};}
static Vec cross(Vec a,Vec b){return (Vec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static float dot(Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static SVec narrow(Vec p){return (SVec){lroundf(p.x),lroundf(p.y),lroundf(p.z)};}
static int cell(float x){return (int)fmaxf(0,fminf(127,floorf(x/512)+64));}
// Queries start from integral map positions. Offset before shifting so
// negative coordinates round down just as they do when indexing the mesh.
static int queryCell(int x){return x<-32768?0:x>32767?127:(x+32768)>>9;}
static unsigned fixedVertices,surfaceCap;
static void buildSurfaces(int fixed){
    for(int y=0;y<128;y++)for(int x=0;x<128;x++){
        Bucket *g=&grid[y][x];g->count=fixed?0:g->fixed;
    }
    if(surfaceCap<vertices/3){
        surfaceCap=capacity/3+1;
        surfaces=realloc(surfaces,surfaceCap*sizeof *surfaces);CHECK(surfaces);
    }
    for(unsigned j=fixed?0:fixedVertices;j<vertices;j+=3){
        if(!contacts[j/3].kind)continue;
        Vec a=mesh[j].p,b=mesh[j+1].p,c=mesh[j+2].p;
        Surface *s=surfaces+j/3;
        s->a=a;s->u=sub(b,a);s->v=sub(c,a);s->contact=contacts[j/3];
        Vec n=cross(s->u,s->v);
        float len=sqrtf(dot(n,n));if(!len)continue;
        s->n=addScaled((Vec){0},n,1/len);
        for(int y=cell(fminf(a.y,fminf(b.y,c.y)));y<=cell(fmaxf(a.y,fmaxf(b.y,c.y)));y++)
        for(int x=cell(fminf(a.x,fminf(b.x,c.x)));x<=cell(fmaxf(a.x,fmaxf(b.x,c.x)));x++){
            Bucket *bkt=&grid[y][x];
            if(bkt->count==bkt->cap){
                bkt->cap=bkt->cap?2*bkt->cap:16;
                bkt->items=realloc(bkt->items,bkt->cap*sizeof(unsigned));CHECK(bkt->items);
            }
            // Ground queries keep the first face on ties. Put pressure
            // plates ahead of coplanar art, preserving all other surfaces.
            unsigned slot=bkt->count++;
            if(fixed && (s->contact.kind->flags&FACE_BUTTON) && slot){
                memmove(bkt->items+1,bkt->items,slot*sizeof *bkt->items);
                slot=0;
            }
            bkt->items[slot]=j/3;
        }
    }
    if(fixed){
        fixedVertices=vertices;
        for(int y=0;y<128;y++)for(int x=0;x<128;x++){
            Bucket *g=&grid[y][x];
            g->fixed=g->count;
            // Only a leading run can be skipped without changing tie order.
            // Inspect the final order after pressure plates have moved up.
            g->flat=0;
            while(g->flat<g->fixed){
                Surface *s=surfaces+g->items[g->flat];
                if(!g->flat)g->fixedZ=s->a.z;
                if(s->a.z!=g->fixedZ || s->n.x || s->n.y || fabsf(s->n.z)!=1)break;
                g->flat++;
            }
        }
    }
}
static void freeSurfaces(void){
    for(int y=0;y<128;y++)for(int x=0;x<128;x++)free(grid[y][x].items);
    free(surfaces);
}
void beginFaceSearch(SVec *a,int r,int how,SVec *to,int margin){
    firstX=lastX=queryCell(a->x);
    searchY=lastY=queryCell(a->y);
    // A reach can cross a grid boundary even when the player cannot.
    if(how==SEARCH_NEAR_SEGMENT && to){
        firstX=queryCell(min(a->x,to->x)-margin);
        lastX=queryCell(max(a->x,to->x)+margin);
        searchY=queryCell(min(a->y,to->y)-margin);
        lastY=queryCell(max(a->y,to->y)+margin);
    }
    searchX=firstX;
    bucket=&grid[searchY][searchX];cursor=0;
}
void *findNextMatchingFace(int mask,int b,int c){
    for(;;){
        if(cursor>=bucket->count){
            if(searchX<lastX)searchX++;
            else if(searchY<lastY){searchY++;searchX=firstX;}
            else return NULL;
            bucket=&grid[searchY][searchX];cursor=0;
            continue;
        }
        Surface *s=surfaces+bucket->items[cursor++];
        if(s->contact.crate>=0 && !crateVisible(s->contact.crate))continue;
        if(mask==FACE_HOLD){
            // Older recorded inputs used each draw triangle separately.
            // Reproduce their grip and heading only while replaying them.
            static LedgeSurface ledge;
            if(!(s->contact.kind->flags&FACE_HOLD))continue;
            ledge.face=(u32)s->contact.kind;
            ledge.thing=s->contact.thing;
            ledge.corners[0]=narrow(s->a);
            ledge.corners[0].pad=s->contact.tag;
            // The grab search walks each edge backwards. Present horizontal
            // ledges clockwise so the grab direction points onto the ledge.
            int reverse=s->n.z>0 && !(s->contact.kind->flags&8);
            ledge.corners[1]=narrow(addScaled(s->a,reverse?s->v:s->u,1));
            ledge.corners[2]=ledge.corners[3]=narrow(addScaled(s->a,reverse?s->u:s->v,1));
            return &ledge;
        }
        // The fall handler needs the height and normal of steep slopes
        // even when the player cannot stand on them (actor6.c, 80049DA8).
        unsigned flags=s->contact.kind->flags;
        // game_5D970.c cell_faces omits signed-negative static materials.
        // Drawing-only ceilings must not become floors during a jump.
        if(mask==9 && (flags&0x80000000u) && s<surfaces+fixedVertices/3)continue;
        if(!(flags&mask) && (fabsf(s->n.z)>.65f ||
           (mask==9 && (flags&FACE_FALL) && s->n.z!=0)))return s;
    }
    return NULL;
}
int isPointInsideFaceXY(SVec *at,void *face){
    Surface *s=face;
    float x=at->x-s->a.x,y=at->y-s->a.y,d=s->u.x*s->v.y-s->u.y*s->v.x;
    float u=(x*s->v.y-y*s->v.x)/d,v=(y*s->u.x-x*s->u.y)/d;
    if(u<0 || v<0 || u+v>1.00001f)return 0;
    deltaZ=lroundf(s->a.z+u*s->u.z+v*s->v.z)-at->z;
    return 1;
}
int getFaceHeightAboveSearchPoint(void){return deltaZ;}
int getWaterDepthAtPoint(SVec *p){
    // game_5D970.c: search down from 512 above the player for material 14.
    D_800B6AD0=-65536;
    beginFaceSearch(p,0,0,NULL,0);
    Surface *s;
    while((s=findNextMatchingFace(0,0,0))){
        if(FACE_GROUND(s->contact.kind->flags)==14 && isPointInsideFaceXY(p,s) && deltaZ<=512)
            D_800B6AD0=max(D_800B6AD0,p->z+deltaZ);
    }
    return D_800B6AD0==-65536?FAR_AWAY:D_800B6AD0-p->z;
}
void copyFoundFaceToHit(void *face,FaceHit *hit){
    Surface *s=face;
    hit->face=(u32)s->contact.kind;hit->thing=s->contact.thing;hit->crate=s->contact.crate;
    hit->corner=narrow(hit->thing?s->contact.origin:s->a);
    hit->corner.pad=s->contact.tag;
    hit->normal=narrow(addScaled((Vec){0},s->n,s->n.z<0?-4096:4096));
}
static int useHoldPerimeters(void);
#include "clones/ledges.h"
static unsigned playerGroupTag(const Player *p){
    if(!p->hero.under.face)return 0;
    return p->state==STATE_HANG?ledgeTag:(unsigned char)p->hero.under.corner.pad;
}
int findLowCeilingClearance(SVec *at,int unused){
    int low=0;
    beginFaceSearch(at,0,0,NULL,0);
    Surface *s;
    // hand1.c asks for (0x800, 1, 0): is_wanted in game_5D970.c
    // includes two-sided faces. One-sided catwalks are open from below.
    while((s=findNextMatchingFace(0x80000000u,0,0))){
        // Ignore hanging vines and flat decorative no-way undersides.
        unsigned flags=s->contact.kind->flags;
        if(!(flags&FACE_TWO_SIDES))continue;
        if((flags&8) && ((flags&FACE_HOLD) ||
           ((flags&FACE_NO_WAY) && !s->u.z && !s->v.z)))continue;
        // Narrow railing caps (32 units wide in BIGCITY) still collide
        // with the body, but cannot cover the airborne sweep's 65-unit radius.
        if(!isPointInsideFaceXY(at,s) || deltaZ<=128 || deltaZ>716)continue;
        if(!s->u.z && !s->v.z){
            float width=fmaxf(fabsf(s->u.x-s->v.x),fmaxf(fabsf(s->u.x),fabsf(s->v.x)));
            float depth=fmaxf(fabsf(s->u.y-s->v.y),fmaxf(fabsf(s->u.y),fabsf(s->v.y)));
            if(fminf(width,depth)<=32 && fmaxf(width,depth)>=256)continue;
        }
        if(!low || deltaZ<low)low=deltaZ;
    }
    return low;
}
void copyLastHitNormal(SVec *unused,SVec *normal){*normal=nativeNormal;}
SVec *getLastHitFaceCorner(void){return &corner;}
static int swimWallSweep(const SVec *from,const SVec *to);
int findSphereSweepHitFace(SVec *from,SVec *to,int up,int radius,int mask,int how,int all){
    Vec a={from->x,from->y,from->z+up},b={to->x,to->y,to->z+up},dir=sub(b,a);
    int swimming=mask==3 && radius && swimWallSweep(from,to);
    float best=1.0001f;
    Surface *hit=NULL;
    int left=queryCell((from->x<to->x?from->x:to->x)-radius);
    int right=queryCell((from->x>to->x?from->x:to->x)+radius);
    int low=queryCell((from->y<to->y?from->y:to->y)-radius);
    int high=queryCell((from->y>to->y?from->y:to->y)+radius);
    for(int y=low;y<=high;y++)
    for(int x=left;x<=right;x++){
        Bucket *g=&grid[y][x];
        // For coplanar fixed faces with normals (0,0,±1), the distance
        // rejection below is identical throughout the leading run.
        unsigned first=fabsf(a.z-g->fixedZ)>radius+fabsf(dir.z)?g->flat:0;
        for(unsigned i=first;i<g->count;i++){
            Surface *s=surfaces+g->items[i];
            if(s->contact.crate>=0 && !crateVisible(s->contact.crate))continue;
            unsigned flags=s->contact.kind->flags;
            // hand1.c 80057418 requests matching flags, unlike ground checks.
            if(mask && !(flags&mask))continue;
            Vec start=sub(a,s->a);
            float d=dot(start,s->n),v=dot(dir,s->n);
            // Scripted entrances cross the backs of static walls (the palace
            // window in FINAL). The recovered sweep, sweepSphereAgainstFaceAndEdges, tests
            // the reverse normal only for explicitly two-sided faces.
            if(mask==3 && up==102 && radius && d<0 && v>0 &&
               g->items[i]<fixedVertices/3 && !(flags&FACE_TWO_SIDES) &&
               D_8007A7A8 && D_8007A7A8->mode==PLAYER_WAITS)continue;
            // GARDEN's waterfall faces out of the river. As in cell_faces
            // and sweepSphereAgainstFaceAndEdges, a swimmer can pass through
            // its back. Mirrored blocks reverse the mesh winding.
            if(swimming && !s->n.z && g->items[i]<fixedVertices/3 && !(flags&FACE_TWO_SIDES)){
                if(s->contact.mirrored?d>0:d<0)continue;
            }else if(radius && mask==3 && d<0 && d>-radius && v>0 && !(flags&FACE_TWO_SIDES)){
                // Let a body trapped behind a closing panel step back out.
                continue;
            }
            if(d*v>=0 && dot(dir,dir)>0)continue;
            if(fabsf(d)>radius+fabsf(v))continue;
            float t=fabsf(d)<=radius?0:(fabsf(d)-radius)/fabsf(v);
            if(t>=best || (!radius && t<.0001f))continue;
            Vec at=addScaled(start,dir,t);
            float area=dot(cross(s->u,s->v),s->n);
            float u=dot(cross(at,s->v),s->n),w=dot(cross(s->u,at),s->n);
            if(u<0 || w<0 || u+w>area){
                // A use probe can reach the edge of a raised switch even
                // when its centre line passes below the panel.
                if(mask!=0x100 || !radius)continue;
                Vec edges[]={s->a,addScaled(s->a,s->u,1),addScaled(s->a,s->v,1),s->a};
                int edge;
                for(edge=0;edge<3;edge++){
                    Vec e=sub(edges[edge+1],edges[edge]),q=sub(b,edges[edge]);
                    float f=dot(q,e)/fmaxf(1,dot(e,e));
                    Vec gap=addScaled(q,e,-fminf(1,fmaxf(0,f)));
                    if(dot(gap,gap)<=radius*radius)break;
                }
                if(edge==3)continue;
            }
            best=t;hit=s;
            nativeNormal=narrow(addScaled((Vec){0},s->n,d<0?-4096:4096));
        }
    }
    Face *wall=carrierSweep(a,dir,radius,mask,&best);
    if(wall){
        nativeContact=narrow(addScaled(a,dir,best));
        corner=nativeContact;
        lastCrate=-1;
        return (int)wall;
    }
    if(!hit)return 0;
    nativeContact=narrow(addScaled(a,dir,best));corner=narrow(hit->a);
    lastCrate=hit->contact.crate;
    return (int)hit->contact.kind;
}
int slideAlongWall(SVec *a,SVec *b,int unused,int unused2){
    float x=nativeNormal.x/4096.f,y=nativeNormal.y/4096.f;
    float along=(b->x-a->x)*x+(b->y-a->y)*y;
    b->x-=lroundf(along*x);b->y-=lroundf(along*y);
    return b->x!=a->x || b->y!=a->y;
}

#include "clones/ground.h"
