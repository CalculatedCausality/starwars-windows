#ifndef NATIVE_INTERACTION_TRACE_H
#define NATIVE_INTERACTION_TRACE_H

/* Optional, read-only observation after each simulation step, including a
   saved replay. TPM_MOVER_TRACE=first:last:id,id,... uses one-based signals.
   TPM_SURFACE_TRACE accepts one or more x,y,z ground probes or two endpoints
   for a horizontal passage test, separated by semicolons. */
typedef struct { SVec a,b; int wall; } SurfaceProbe;
static struct {
    unsigned first,last;
    int id[16],count,probes;
    SurfaceProbe probe[16];
} encounterTrace;

static int traceInteger(const char **s,int lo,int hi){
    char *end;
    long n=strtol(*s,&end,10);
    CHECK(end!=*s && n>=lo && n<=hi);
    *s=end;
    return n;
}
static SVec tracePoint(const char **s){
    SVec p={0};
    p.x=traceInteger(s,-32768,32767);
    CHECK(*(*s)++==',');
    p.y=traceInteger(s,-32768,32767);
    CHECK(*(*s)++==',');
    p.z=traceInteger(s,-32768,32767);
    return p;
}
static void interactionTraceInit(void){
    const char *s=getenv("TPM_MOVER_TRACE");
    if(!s || !*s)return;
    encounterTrace.first=traceInteger(&s,1,180000);
    CHECK(*s++==':');
    encounterTrace.last=traceInteger(&s,encounterTrace.first,180000);
    if(*s){
        CHECK(*s++==':');
        for(;;){
            CHECK(encounterTrace.count<16);
            encounterTrace.id[encounterTrace.count++]=traceInteger(&s,1,moverCount);
            if(!*s)break;
            CHECK(*s++==',');
        }
    }
    s=getenv("TPM_SURFACE_TRACE");
    while(s && *s){
        CHECK(encounterTrace.probes<16);
        SurfaceProbe *p=encounterTrace.probe+encounterTrace.probes++;
        p->a=tracePoint(&s);
        if(*s==','){s++;p->b=tracePoint(&s);p->wall=1;}
        if(!*s)break;
        CHECK(*s++==';');
    }
}
static void traceSurfaces(unsigned frame){
    /* Queries normally leave their last result in the collision search.
       Restore those fields before any subsequent gameplay or camera work. */
    Bucket *g=bucket;
    unsigned pos=cursor;
    int sx=searchX,sy=searchY,x0=firstX,x1=lastX,y1=lastY,dz=deltaZ,crate=lastCrate;
    SVec normal=nativeNormal,point=nativeContact,edge=corner;
    for(int i=0;i<encounterTrace.probes;i++){
        SurfaceProbe p=encounterTrace.probe[i];
        if(p.wall){
            int wall=findSphereSweepHitFace(&p.a,&p.b,0,8,3,2,0);
            printf("Passage %u %d %d\n",frame,i,!!wall);
        }else{
            FaceHit floor={0};
            findGroundFaceAtPoint(&p.a,&floor);
            printf("Deck %u %d %d %d\n",frame,i,floor.face?p.a.z+floor.distance:-65536,
                   floor.face && floor.thing!=0);
        }
    }
    bucket=g;cursor=pos;searchX=sx;searchY=sy;firstX=x0;lastX=x1;lastY=y1;
    deltaZ=dz;lastCrate=crate;nativeNormal=normal;nativeContact=point;corner=edge;
}
static void interactionTrace(unsigned frame,const Player *p){
    if(frame<encounterTrace.first || frame>encounterTrace.last)return;
    printf("Control %u %d %d %d %d %d %u %u %u\n",frame,p->at.x,p->at.y,p->at.z,
           !!(D_80086814&ACTION_USE),p->action==updatePlayerButtonPress,pressedList,plateList,
           fixedVertices/3);
    for(int k=0;k<encounterTrace.count;k++){
        int id=encounterTrace.id[k];
        unsigned state=((u32*)D_8009A9A4)[id-1]&0x7fff;
        int pose=-1,ride=0,drawn=0,solid=0,low=32768,high=-32769;
        for(unsigned i=0;i<activeCount;i++){
            const ActiveMover *m=active+i;
            if(m->id!=(unsigned)id)continue;
            pose=m->frame;
            drawn=(m->end-m->first)/3;
            for(unsigned j=m->first;j<m->end;j+=3){
                const Contact *c=contacts+j/3;
                if(c->kind){
                    solid++;
                    if(p->hero.under.face && c->thing==p->hero.under.thing)ride=1;
                }
                for(unsigned v=j;v<j+3;v++){
                    int z=(int)mesh[v].p.z;
                    if(z<low)low=z;
                    if(z>high)high=z;
                }
            }
            break;
        }
        printf("Mover %u %d %u %d %d %d %d %d %d\n",
               frame,id,state,pose,drawn,solid,ride,low,high);
    }
    if(encounterTrace.probes)traceSurfaces(frame);
    if(p->state==STATE_HANG || p->state==STATE_FIXED_JUMP)
        printf("Grip %u %d %d %d %d %d %d %d\n",frame,p->at.x,p->at.y,p->at.z,
               p->around,p->state==STATE_HANG,p->body->anim,stickX);
    if(p->state==STATE_TRIPOD_GUN){
        printf("Mounted %u %d %d %d %d %d %d\n",frame,p->gunActor,
               p->gunAround,p->gunUp,p->gunWait,p->gunShotWait,shotCamera.number);
        for(const Shot *s=activeShots;s;s=s->next)
            if(s->kind==22 && s->body->side==BODY_PLAYER)
                printf("Barrel %u %d %d %d %d %d %d\n",frame,
                       s->from.x,s->from.y,s->from.z,s->at.x,s->at.y,s->at.z);
    }
}
#endif
