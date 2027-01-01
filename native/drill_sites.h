// Placement reads the current world index. No actor creation, mover updates
// or simulation random numbers until the caller accepts the returned sites.
typedef struct { SVec at; int angle,group; } DrillSite;
typedef struct { SVec at; int radius,height,next; } DrillObstacle;
typedef struct { unsigned key; int x,y; } DrillCell;
typedef struct {
    int first[128][128],used,reach,radius,height,ahead;
    int large,largeCount,routes,route[64];
    float fx,fy;
    DrillCell cells[128*128];
    DrillObstacle obstacles[];
} DrillSpace;

static unsigned drillRandom(unsigned *seed){
    *seed=*seed*1664525u+1013904223u;
    return *seed>>8;
}
static int drillOrder(const void *a,const void *b){
    const DrillCell *p=a,*q=b;
    if(p->key!=q->key)return p->key<q->key?-1:1;
    return p->y!=q->y?p->y-q->y:p->x-q->x;
}
static void drillReserve(DrillSpace *d,SVec p,int radius,int height){
    // Keep the carrier out of the common search radius. A single 1900-unit
    // hull otherwise makes every rifle placement visit up to 100 buckets.
    int large=radius>256 && d->largeCount<16;
    int *head=large?&d->large:&d->first[queryCell(p.y)][queryCell(p.x)];
    d->obstacles[d->used]=(DrillObstacle){p,radius,height,*head};
    *head=++d->used;
    if(large)d->largeCount++;
    else d->reach=max(d->reach,radius+d->radius+48);
}
static int drillOverlap(const DrillSpace *d,SVec p,int i){
    while(i){
        const DrillObstacle *b=&d->obstacles[i-1];
        float dx=p.x-b->at.x,dy=p.y-b->at.y,gap=b->radius+d->radius+48;
        if(p.z<=b->at.z+b->height && p.z+d->height>=b->at.z && dx*dx+dy*dy<gap*gap)return 1;
        i=b->next;
    }
    return 0;
}
static int drillOccupied(const DrillSpace *d,SVec p){
    if(drillOverlap(d,p,d->large))return 1;
    for(int y=queryCell(p.y-d->reach);y<=queryCell(p.y+d->reach);y++)
    for(int x=queryCell(p.x-d->reach);x<=queryCell(p.x+d->reach);x++)
        if(drillOverlap(d,p,d->first[y][x]))return 1;
    return 0;
}

// Keep authored routes open, including the closing leg of a patrol. The
// BATTLE carriage extends far beyond its body cylinder (carrier.h).
static int drillOnRoute(const DrillSpace *d,SVec p,int radius,int height){
    Level *l=D_8009A9A0;
    for(int k=0;k<(d->routes<0?l->spawnCount:d->routes);k++){
        int i=d->routes<0?k:d->route[k];
        Spawn *s=l->spawns[i];
        if(!s || s->wayCount<2)continue;
        int carrier=battlefield==1 && i==17;
        int gap=radius+(carrier?1900:s->what==8?400:88);
        SVec a=s->way[s->wayCount-1];
        for(int j=0;j<s->wayCount;j++){
            SVec b=s->way[j];
            if(p.z+height+64>=min(a.z,b.z) && p.z<=max(a.z,b.z)+(carrier?1440:512) &&
               p.x>=min(a.x,b.x)-gap && p.x<=max(a.x,b.x)+gap &&
               p.y>=min(a.y,b.y)-gap && p.y<=max(a.y,b.y)+gap){
                float x=p.x-a.x,y=p.y-a.y,u=b.x-a.x,v=b.y-a.y;
                float t=fminf(1,fmaxf(0,(x*u+y*v)/fmaxf(1,u*u+v*v)));
                x-=t*u;y-=t*v;
                if(x*x+y*y<gap*gap)return 1;
            }
            a=b;
        }
    }
    return 0;
}

static int drillGround(const Surface *s){
    unsigned flags=s->contact.kind->flags;
    return fabsf(s->n.z)>.95f && FACE_GROUND(flags)!=14 &&
        !(flags&(0x80000008u|FACE_NO_STAND|FACE_NO_WAY|FACE_WATER|FACE_WATER_END|
                 FACE_MOVES|FACE_BELT|FACE_BUTTON|FACE_SLIDES|FACE_CRATE));
}
// Choose the fixed floor closest to the requested deck, also on multilevel
// maps. Use world.h's triangle containment and height rounding.
static int drillFloor(SVec *p,int tolerance){
    Bucket *g=&grid[cell(p->y)][cell(p->x)];
    int best=tolerance+1,z=p->z;
    for(unsigned i=0;i<g->fixed;i++){
        Surface *s=surfaces+g->items[i];
        if(drillGround(s) && isPointInsideFaceXY(p,s) && abs(deltaZ)<best){
            z=p->z+deltaZ;best=abs(deltaZ);
            if(!best)break;
        }
    }
    if(best>tolerance || z< -32700 || z>32200)return 0;
    p->z=z;
    return 1;
}
// Conservative triangle bounds catch thin walls and corners even when a
// stationary sphere's centre projects outside both triangles of a panel.
static int drillClear(SVec p,int r,int height){
    // Leave an extra half tile around moving panels and lifts.
    for(int y=cell(p.y-r-128);y<=cell(p.y+r+128);y++)
    for(int x=cell(p.x-r-128);x<=cell(p.x+r+128);x++){
        Bucket *g=&grid[y][x];
        for(unsigned i=0;i<g->count;i++){
            Surface *s=surfaces+g->items[i];
            Vec a=s->a,b=addScaled(a,s->u,1),c=addScaled(a,s->v,1);
            unsigned flags=s->contact.kind->flags;
            int moving=i>=g->fixed || (flags&FACE_MOVES);
            int margin=moving?128:0,w=r+margin;
            int top=p.z+(FACE_GROUND(flags)==14?512:height+margin);
            if((a.z>top && b.z>top && c.z>top) ||
               (a.z<p.z-16-margin && b.z<p.z-16-margin && c.z<p.z-16-margin) ||
               (a.x<p.x-w && b.x<p.x-w && c.x<p.x-w) ||
               (a.x>p.x+w && b.x>p.x+w && c.x>p.x+w) ||
               (a.y<p.y-w && b.y<p.y-w && c.y<p.y-w) ||
               (a.y>p.y+w && b.y>p.y+w && c.y>p.y+w))continue;
            if(i>=g->fixed || !drillGround(s))return 0;
            float dz=a.z-p.z-((p.x-a.x)*s->n.x+(p.y-a.y)*s->n.y)/s->n.z;
            if(dz>24)return 0;
        }
    }
    return 1;
}
// Playable field in field.py. The surrounding hills have floors too.
enum { DR_LEFT=-44*256, DR_RIGHT=20*256, DR_BOTTOM=-64*256, DR_TOP=-16*256 };
static int drillFit(DrillSpace *d,int x,int y,SVec *at,int leader){
    SVec hero=D_8007A7A8->at;
    int r=d->radius+20;
    if(abs(x)+r>=32767 || abs(y)+r>=32767)return 0;
    if(battlefield==1 && (x-r<=DR_LEFT || x+r>=DR_RIGHT || y-r<=DR_BOTTOM || y+r>=DR_TOP))return 0;
    float dx=x-hero.x,dy=y-hero.y;
    // The follow camera can orbit independently of the player's heading.
    // Leave its full arm and the new hull clear, including for flank slots.
    float gap=fmaxf(512,cameraDistance+r);
    if(dx*dx+dy*dy<gap*gap || (d->ahead && dx*d->fx+dy*d->fy<320+r))return 0;
    SVec p={x,y,at->z};
    if(!drillFloor(&p,leader?(d->ahead?2560:65535):56) || drillOccupied(d,p) ||
       !drillClear(p,r,d->height))return 0;
    static const int rim[][2]={{10,0},{7,7},{0,10},{-7,7},{-10,0},{-7,-7},{0,-10},{7,-7}};
    for(int i=0;i<8;i++){
        SVec q={x+rim[i][0]*r/10,y+rim[i][1]*r/10,p.z};
        if(!drillFloor(&q,32))return 0;
    }
    if(drillOnRoute(d,p,d->radius,d->height))return 0;
    *at=p;
    return 1;
}

// Two staggered rows, four files per full squad. Consecutive positions
// alternate rows; skipping one still leaves a same-row connection.
static int drillRanks(DrillSpace *d,DrillSite *out,int want){
    Player *hero=D_8007A7A8;
    int pitch=2*d->radius+48,half=pitch/2;
    int rise=(int)ceilf(pitch*.866026f);
    int total=0,group=0,edge=d->radius+21;
    // Fill long runs before revisiting broken rows. Reserve each accepted
    // squad in the same grid as the original bodies and earlier kinds.
    for(int pass=0;pass<3 && total<want;pass++){
        int minimum=pass==0?6:pass==1?2:1;
        for(int y=DR_BOTTOM+edge;y<DR_TOP-edge && total<want;y+=2*rise){
            int left=DR_LEFT+edge;
            for(int file=0;left+file*half<DR_RIGHT-edge && total<want;){
                int start=total,last=-1;
                for(;total-start<8 && total<want;file++){
                    int x=left+file*half,row=y+(file&1)*rise;
                    if(x>=DR_RIGHT-edge)break;
                    int first=total==start;
                    SVec a=first?hero->at:out[total-1].at,b=a;
                    if(!drillFit(d,x,row,&b,first)){
                        if(!first && file-last>=2)break;
                        continue;
                    }
                    if(!first){
                        SVec mid={(a.x+b.x)/2,(a.y+b.y)/2,(a.z+b.z)/2};
                        if(!drillFloor(&mid,24) || !drillClear(mid,half+3,d->height))break;
                    }
                    out[total++]=(DrillSite){b,0,group};
                    last=file;
                }
                if(total==start || (total-start<minimum && total<want)){
                    total=start;
                    continue;
                }
                // Lead from the centre, favouring the row nearer the player.
                int centre=start+(total-start-1)/2;
                if((total-start)%2==0 && abs(hero->at.y-out[centre+1].at.y)<
                   abs(hero->at.y-out[centre].at.y))centre++;
                SVec p=out[centre].at;
                int angle=(int)lroundf(atan2f(p.x-hero->at.x,hero->at.y-p.y)*651.89865f)&4095;
                // Reverse the left half so every follower still has a
                // previously placed neighbour with a checked midpoint.
                for(int i=start,j=centre;i<j;i++,j--){
                    DrillSite tmp=out[i];out[i]=out[j];out[j]=tmp;
                }
                for(int i=start;i<total;i++){
                    out[i].angle=angle;
                    drillReserve(d,out[i].at,d->radius,d->height);
                }
                group++;
            }
        }
    }
    return total;
}

static int drillSites(DrillSite *out,int want,int kind,int ahead,unsigned seed,int ranks){
    Player *hero=D_8007A7A8;
    if(!hero || !D_8009A9A0 || !out || want<=0 || (unsigned)kind>=DR_TYPES)return 0;
    want=min(want,DR_LIMIT);
    DrillSpace *d=calloc(1,sizeof *d+(bodies.count+want)*sizeof(DrillObstacle));
    if(!d)return 0;
    d->radius=kind==DR_RIFLE?55:kind==DR_ROLLER?105:168;
    d->height=kind==DR_VULTURE?352:240;
    d->ahead=ahead;
    // BATTLE2048 has 2,048 spawn records but only 17 patrols.
    for(int i=0;i<D_8009A9A0->spawnCount;i++){
        const Spawn *s=D_8009A9A0->spawns[i];
        if(!s || s->wayCount<2)continue;
        if(d->routes==64){d->routes=-1;break;}
        d->route[d->routes++]=i;
    }
    d->fx=-sinf(hero->around/651.89865f);d->fy=cosf(hero->around/651.89865f);
    for(ListNode *n=bodies.first;n;n=n->next){
        Body *b=(Body*)(n+1);
        int radius=max(55,b->radius);
        if(b->kind && b->kind!=BODY_BALL){
            if(!_stricmp(b->kind->name,"drdfitr.baf"))radius=max(radius,168);
            if(!_stricmp(b->kind->name,"destroyr.baf"))radius=max(radius,105);
            if(!_stricmp(b->kind->name,"mtt.baf"))radius=max(radius,1900);
        }
        drillReserve(d,(SVec){b->x,b->y,b->z},radius,max(204,b->height));
    }
    int saved=deltaZ;
    if(ranks && battlefield==1 && !ahead){
        int n=drillRanks(d,out,want);
        deltaZ=saved;
        free(d);
        return n;
    }
    int cellsUsed=0;
    for(int y=0;y<128;y++)for(int x=0;x<128;x++){
        Bucket *g=&grid[y][x];
        unsigned i=0;
        while(i<g->fixed && !drillGround(surfaces+g->items[i]))i++;
        if(i==g->fixed)continue;
        int bx=(x-64)*512,by=(y-64)*512;
        float dx=bx+256-hero->at.x,dy=by+256-hero->at.y;
        if(ahead && dx*d->fx+dy*d->fy<0)continue;
        unsigned key=drillRandom(&seed);
        if(ahead)key=(unsigned)(hypotf(dx,dy)/512)*65536u+(key>>8);
        d->cells[cellsUsed++]=(DrillCell){key,bx,by};
    }
    qsort(d->cells,cellsUsed,sizeof *d->cells,drillOrder);
    int total=0,group=0,budget=min(20000,2048+want*18);
    int relax=budget/3;
    int pitch=kind==DR_RIFLE?208:kind==DR_ROLLER?304:432;
    // Centre front, flanks, then two ranks behind. Require a walkable link
    // to a member already placed, so a thin partition cannot split the group.
    static const int slots[][3]={{0,0,0},{-1,0,0},{1,0,0},{0,1,0},
                                  {-1,1,1},{1,1,2},{0,2,3},{-1,2,4},{1,2,5}};
    for(int pass=0;pass<24 && total<want && budget>0;pass++)
    for(int j=0;j<cellsUsed && total<want && budget>0;j++,budget--){
        DrillCell c=d->cells[j];
        int x=c.x+(drillRandom(&seed)>>15),y=c.y+(drillRandom(&seed)>>15);
        SVec p=hero->at;
        if(!drillFit(d,x,y,&p,1))continue;
        int angle=(int)lroundf(atan2f(x-hero->at.x,hero->at.y-y)*651.89865f)&4095;
        float sn=sinf(angle/651.89865f),cs=cosf(angle/651.89865f);
        int start=total,placed[9]={1};
        SVec rank[9]={p};
        out[total++]=(DrillSite){p,angle,group};
        for(int k=1;k<9 && total<want && total-start<8;k++){
            int side=slots[k][0],back=slots[k][1],parent=slots[k][2];
            if(!placed[parent] && back && side)parent=back==1?3:6;
            if(!placed[parent])continue;
            SVec a=rank[parent],b=a;
            if(!drillFit(d,x+lroundf(pitch*(side*cs+back*sn)),
                           y+lroundf(pitch*(side*sn-back*cs)),&b,0))continue;
            SVec mid={(a.x+b.x)/2,(a.y+b.y)/2,(a.z+b.z)/2};
            if(!drillFloor(&mid,24) || !drillClear(mid,pitch/2+2,d->height))continue;
            placed[k]=1;rank[k]=b;
            out[total++]=(DrillSite){b,angle,group};
        }
        if(pass<5 && budget>relax && total-start<(pass<2?4:2) && total<want){total=start;continue;}
        for(int k=start;k<total;k++)drillReserve(d,out[k].at,d->radius,d->height);
        group++;
    }
    deltaZ=saved;
    free(d);
    return total;
}
