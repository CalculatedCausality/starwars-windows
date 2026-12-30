// Long-range reverse searches. Share a tree between squads approaching the
// same target area, never between hull sizes. A node is also its queue entry:
// links are one-based indices, so no addresses escape a reset or allocation.
enum { DR_BRANCHES=4, DR_NODES=32768, DR_STRIDE=192, DR_SLICE=64 };
typedef struct {
    SVec at;
    unsigned short parent,link;
} DrillNode;
typedef struct {
    DrillNode nodes[DR_NODES];
    unsigned short head[DR_NODES];
    unsigned built,used,expanded;
    int front,count;
} DrillTree;
typedef struct {
    SVec to,target;
    unsigned tick;
    int kind,valid;
} DrillLeg;
static struct {
    DrillTree *trees[DR_TYPES][DR_BRANCHES];
    DrillLeg legs[DR_LIMIT];
} *drillRoutes;

static void drillForgetRoutes(void){
    if(!drillRoutes)return;
    for(int k=0;k<DR_TYPES;k++)for(int i=0;i<DR_BRANCHES;i++)
        free(drillRoutes->trees[k][i]);
    free(drillRoutes);
    drillRoutes=NULL;
}

// All segments are local. Check support along the whole segment as well as
// sweeping the hull, including when skipping over a turn in the tree.
static int drillLegClear(SVec a,SVec b,int radius){
    int x=b.x-a.x,y=b.y-a.y;
    int span=max(abs(x),abs(y));
    if(span>DR_STRIDE*2 || !drillPath(a,b,radius))return 0;
    int steps=(span+63)/64;
    for(int i=1;i<steps;i++){
        SVec mid={a.x+x*i/steps,a.y+y*i/steps,a.z+(b.z-a.z)*i/steps};
        if(!drillFooting(&mid))return 0;
    }
    return 1;
}
static unsigned drillNodeKey(int x,int y){
    return ((unsigned)(x+32768)/DR_STRIDE*131u+(unsigned)(y+32768)/DR_STRIDE)&(DR_NODES-1);
}
static int drillLookup(DrillTree *t,int x,int y,int z){
    for(int i=t->head[drillNodeKey(x,y)];i;){
        DrillNode *n=t->nodes+i-1;
        if(n->at.x==x && n->at.y==y && abs(n->at.z-z)<=96)return i;
        i=n->link;
    }
    return 0;
}
static void drillEnqueue(DrillTree *t,SVec p,int parent){
    unsigned short *head=&t->head[drillNodeKey(p.x,p.y)];
    t->nodes[t->count]=(DrillNode){p,parent,*head};
    *head=++t->count;
}
static void drillGrow(DrillTree *t,int radius){
    if(t->expanded==ticks || t->front==t->count)return;
    t->expanded=ticks;
    for(int budget=DR_SLICE;budget && t->front<t->count;budget--){
        SVec a=t->nodes[t->front++].at;
        for(int k=0;k<4 && t->count<DR_NODES;k++){
            int dx=((k==0)-(k==1))*DR_STRIDE,dy=((k==2)-(k==3))*DR_STRIDE;
            SVec b;
            if(!drillPoint(a,dx,dy,&b) || drillLookup(t,b.x,b.y,a.z) ||
               !drillFooting(&b) || !drillLegClear(b,a,radius))continue;
            drillEnqueue(t,b,t->front);
        }
        if(t->count==DR_NODES){t->front=t->count;break;}
    }
}

static DrillTree *drillTreeFor(int kind,SVec from,SVec target){
    DrillTree **pool=drillRoutes->trees[kind],*best=NULL;
    int closeTarget=squadNeighbour(from,target,1536);
    int slot=-1,nearest=2049;
    for(int i=0;i<DR_BRANCHES;i++){
        DrillTree *t=pool[i];
        if(!t || !t->count){slot=i;continue;}
        SVec root=t->nodes[0].at;
        unsigned age=ticks-t->used;
        if(age>16 && (slot<0 || (pool[slot] && age>ticks-pool[slot]->used)))slot=i;
        if(ticks-t->built>900){slot=i;continue;}
        if(abs(root.z-target.z)>80 || !squadNeighbour(root,target,closeTarget?192:1024))continue;
        int distance=abs(root.x-target.x)+abs(root.y-target.y);
        if(distance>=nearest)continue;
        if(closeTarget && distance && !drillLegClear(root,target,drillTypes[kind].radius))continue;
        best=t;
        nearest=distance;
    }
    if(!best){
        // Don't evict active searches for a transient change of target.
        if(slot<0 || !drillFooting(&target))return NULL;
        if(!pool[slot])pool[slot]=malloc(sizeof *best);
        best=pool[slot];
        if(!best)return NULL;
        memset(best->head,0,sizeof best->head);
        best->count=best->front=0;
        best->built=ticks;
        best->expanded=ticks-1;
        drillEnqueue(best,target,0);
    }
    best->used=ticks;
    return best;
}

static int drillDetour(int kind,int squadIndex,SVec from,SVec *goal){
    if((unsigned)kind>=DR_TYPES || (unsigned)squadIndex>=DR_LIMIT || !goal)return 0;
    if(!drillRoutes)drillRoutes=calloc(1,sizeof *drillRoutes);
    if(!drillRoutes)return 0;
    int radius=drillTypes[kind].radius;
    DrillLeg *leg=drillRoutes->legs+squadIndex;
    // drillMove still checks actual motion every tick. Keep the waypoint
    // steady between checks; a promoted leader may be far from this leg.
    if(leg->valid && leg->kind==kind && ticks-leg->tick<8 &&
       squadNeighbour(*goal,leg->target,320) && squadNeighbour(from,leg->to,384) &&
       abs(from.z-leg->to.z)<=96 && !squadNeighbour(from,leg->to,48)){
        *goal=leg->to;
        return 1;
    }
    leg->valid=0;
    SVec to=*goal;
    if(!squadNeighbour(from,to,DR_STRIDE*2) || !drillFooting(&to) || !drillLegClear(from,to,radius)){
        DrillTree *t=drillTreeFor(kind,from,*goal);
        if(!t)return 0;
        SVec root=t->nodes[0].at;
        int x=root.x+(int)lroundf((from.x-root.x)/(float)DR_STRIDE)*DR_STRIDE;
        int y=root.y+(int)lroundf((from.y-root.y)/(float)DR_STRIDE)*DR_STRIDE;
        int here=drillLookup(t,x,y,from.z);
        if(!here){
            drillGrow(t,radius);
            here=drillLookup(t,x,y,from.z);
        }
        // The closest square may be inside a wall, or on its far side.
        // Try adjacent squares in BFS order, checking the real connector.
        int chosen=0;
        for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++){
            int n=i || j?drillLookup(t,x+i*DR_STRIDE,y+j*DR_STRIDE,from.z):here;
            if(!n || (chosen && chosen<=n))continue;
            SVec p=t->nodes[n-1].at;
            if(squadNeighbour(from,p,40) || !drillLegClear(from,p,radius))continue;
            chosen=n;
        }
        if(!chosen){
            // Even a visited nearest square can be across a thin wall.
            // Keep searching our side instead of stopping at that square.
            if(t->front==t->count && ticks-t->expanded>=120){
                // An exhausted field can predate a door opening.
                t->count=0;
            }else drillGrow(t,radius);
            return 0;
        }
        to=t->nodes[chosen-1].at;
        int parent=t->nodes[chosen-1].parent;
        if(parent && drillLegClear(from,t->nodes[parent-1].at,radius))to=t->nodes[parent-1].at;
    }
    *leg=(DrillLeg){to,*goal,ticks,kind,1};
    *goal=to;
    return 1;
}
