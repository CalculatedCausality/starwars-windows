// One independent sling per lane. All motion is sampled on the 30 Hz
// simulation clock, including the release point used by the renderer.
enum { SL_FLIGHT=36, SL_SPLASH=20, SL_RELOAD=110, SL_RADIUS=405 };
typedef struct {
    Vec base,axis,start,end;
    int wait,age,marked; // spawn number + 1, fixed when the shot is aimed
    Body impact; // actor2 keeps hitBy after the touch callback returns
    unsigned shots,landed;
} FieldSling;
static FieldSling slings[4];
static unsigned slingHits,slingDamage,slingManual;
static float slingPeak;

static Vec slingCup(float pull){
    return (Vec){85-250*pull,0,322-120*pull};
}
static Vec slingCenter(FieldSling *s,float pull){
    Vec cup=slingCup(pull);
    Vec p=fxOffset(s->base,s->axis,cup.x);
    p.z+=cup.z;
    return p;
}
static Vec slingArc(FieldSling *s,int age){
    float t=age/(float)SL_FLIGHT;
    Vec p=fxOffset(s->start,fxOffset(s->end,s->start,-1),t);
    p.z+=4*870*t*(1-t);
    return p;
}
static int slingEnemy(Actor *a){
    return a->health>0 && a->what==2 && a->body && a->body->side==2 &&
           a->body->what==2 && (a->body->flags&BODY_THERE);
}
static Vec slingHull(Actor *a){
    Vec p=fxPoint(a->at);
    // The MTT's origin is deep inside its hull. Hit the front armour over
    // the rack, using the same point again to measure the impact distance.
    if(a==battleCarrier()){p.x-=1140;p.z+=840;}
    else p.z+=nativeTankControls(a)?264:96;
    return p;
}
// Rotate between called targets. Look up each spawn afresh at release;
// the projectile keeps its trajectory even if the target moves or dies.
static Actor *slingOrder(void){
    for(int k=0;k<mission.groups;k++){
        int i=(mission.nextOrder+k)%mission.groups;
        const MissionGroup *g=mission.group+i;
        if(g->order!=ORDER_MARKED)continue;
        for(int j=0;j<g->count;j++){
            Actor *a=D_8009A9A0->spawns[g->ids[j]]->actor;
            if(a && slingEnemy(a)){
                mission.nextOrder=i+1;
                return a;
            }
        }
    }
    return NULL;
}
static int slingAim(FieldSling *s){
    Actor *choice=slingOrder();
    s->marked=choice?choice->number+1:0;
    if(choice){
        s->end=slingHull(choice);
        printf("Salvo %u: sling %d aimed at %d\n",ticks,(int)(s-slings),choice->number);
    }else{
        float best=0;
        for(ListNode *n=actors.first;n;n=n->next){
            Actor *a=(Actor*)(n+1);
            if(!slingEnemy(a) || a->at.x<-2304 || a->at.x>0 ||
               fabsf(a->at.z-s->base.z)>480)continue;
            float dx=a->at.x+1750,dy=a->at.y-s->base.y;
            float score=dx*dx+3*dy*dy;
            if(!choice || score<best){choice=a;best=score;}
        }
        if(!choice)return 0;
        s->end=(Vec){choice->at.x,choice->at.y,s->base.z+20};
    }
    float x=s->end.x-s->base.x,y=s->end.y-s->base.y;
    float len=hypotf(x,y);
    if(len>0)s->axis=(Vec){x/len,y/len,0};
    return 1;
}
// Both battlefield weapons go through the victim's normal damage and
// death script. The projectile's Body must outlive the hitBy reference.
static void fieldProjectile(Body *by,SVec at,int kind){
    *by=(Body){.x=at.x,.y=at.y,.z=at.z,.what=BODY_SHOT,
        .side=BODY_PLAYER,.weapon=shotKinds[kind].how,.halo=-1,.kind=BODY_BALL};
}
static int fieldHit(Actor *a,Body *by){
    Process *owner=a->body->process;
    if(!owner || !owner->touched)return 0;
    Process *runs=D_800B7790;
    Touch saved=D_800B77C4;
    int hp=a->health;
    D_800B77C4=(Touch){.by=by,.who=a->body,.what=by->what,.weapon=by->weapon};
    D_800B7790=owner;
    owner->touched();
    D_800B77C4=saved;
    D_800B7790=runs;
    return hp-max(0,a->health);
}
static void slingImpact(FieldSling *s){
    // Ordinary plasma uses the tank round profile. Called volleys use the
    // thermal charge profile. Both go through the normal hit cooldowns,
    // shields, kill credit and the victim's own death script.
    Body *by=&s->impact;
    int kind=s->marked?SHOT_THERMAL:SHOT_TANK;
    SVec at={s->end.x,s->end.y,s->end.z};
    fieldProjectile(by,at,kind);
    if(replayPad(SLING_SHOCK))lightningArea(by,&at);
    if(s->marked){
        effectVoice((SoundDef){0x8116,0,224,0x822,0x1c00},NULL,&at.x);
    }
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *a=(Actor*)(n+1);
        if(!slingEnemy(a))continue;
        Vec p=s->marked && a->number==s->marked-1?slingHull(a):fxPoint(a->at);
        if(!inBlastRadius(p,s->end,SL_RADIUS))continue;
        int hp=a->health,damage=fieldHit(a,by);
        if(damage>0){
            slingHits++;
            slingDamage+=damage;
            if(s->marked && a->number==s->marked-1)
                printf("Salvo %u: sling %d hit %d health %d to %d\n",
                       ticks,(int)(s-slings),a->number,hp,a->health);
        }
    }
    s->landed++;
}
// The player must face a loaded cradle to trigger it with Use.
static int slingInReach(const FieldSling *s,const Player *p,float limit){
    if(p->dead || p->mode!=PLAYER_PLAYS || D_800B84F4.on ||
       s->wait<=4 || s->wait>48 || fabsf(s->base.z-p->at.z)>=320)return 0;
    float x=s->base.x-p->at.x,y=s->base.y-p->at.y,d=hypotf(x,y);
    return d<limit && -x*lookupFixedSine(p->around)+y*lookupFixedCosine(p->around)>=2048*d;
}
static void launcherTick(int use){
    Player *p=D_8007A7A8;
    static const int lanes[]={-660,1930,660,-1930};
    for(int i=0;i<4;i++){
        FieldSling *s=slings+i;
        if(!ticks)*s=(FieldSling){.base={-5170,-10240+lanes[i],-24576},
            .axis={1,0,0},.wait=21+i*22,.age=SL_FLIGHT+SL_SPLASH};
        if(s->age<SL_FLIGHT+SL_SPLASH){
            s->age++;
            if(s->age==SL_FLIGHT)slingImpact(s);
            if(s->age<SL_FLIGHT){
                float rise=slingArc(s,s->age).z-s->start.z;
                slingPeak=fmaxf(slingPeak,rise);
            }
        }
        // Keep the three-frame snap forward on a manual release.
        if(use && slingInReach(s,p,520)){
            s->wait=4;
            slingManual++;
            printf("Manual sling %d at tick %u\n",i,ticks);
        }
        if(s->wait>4)s->wait--;
        else if(s->wait<4 || slingAim(s))s->wait--;
        if(!s->wait){
            s->start=slingCenter(s,0);
            s->shots++;
            s->age=0;
            s->wait=SL_RELOAD;
        }
    }
}
static void verifyLaunchers(void){
    unsigned shots=0,landed=0;
    for(int i=0;i<4;i++){
        shots+=slings[i].shots;
        landed+=slings[i].landed;
    }
    printf("Battle slings: %u launched (%u manual), %u impacts, rise %.0f, %u hits, %u HP\n",
           shots,slingManual,landed,slingPeak,slingHits,slingDamage);
    for(int i=0;i<4;i++)CHECK(slings[i].landed);
    CHECK(shots>4 && slingPeak>650 && slingHits && slingDamage);
}

// Hexagonal tapered spars, with flat lighting baked into each facet.
static void slingSpar(Vec a,Vec b,float r,float tip,u32 color){
    Vec d=fxOffset(b,a,-1);
    float h=hypotf(d.x,d.y),len=hypotf(h,d.z);
    if(len<.01f)return;
    Vec u=h>0?(Vec){-d.y/h,d.x/h,0}:(Vec){1,0,0};
    Vec v={-u.y*d.z/len,u.x*d.z/len,h/len};
    Vec lo[6],hi[6];
    for(int i=0;i<6;i++){
        float t=1.04719755f*i;
        Vec n=fxOffset(fxOffset((Vec){0},u,cosf(t)),v,sinf(t));
        lo[i]=fxOffset(a,n,r);
        hi[i]=fxOffset(b,n,tip);
    }
    glBegin(GL_QUADS);
    for(int i=0;i<6;i++){
        int j=(i+1)%6;
        Vec n=fxOffset(fxOffset(lo[i],lo[j],1),a,-2);
        float k=.68f+.16f*(n.z-.4f*n.x+.3f*n.y)/r;
        u32 c=(u32)((color&255)*k)|((u32)(((color>>8)&255)*k)<<8)|((u32)((color>>16)*k)<<16);
        fxVertex(lo[i],c,1);fxVertex(hi[i],c,1);fxVertex(hi[j],c,1);fxVertex(lo[j],c,1);
    }
    glEnd();
    for(int j=0;j<2;j++){
        glBegin(GL_TRIANGLE_FAN);
        for(int i=0;i<6;i++)fxVertex(j?hi[i]:lo[i],color,1);
        glEnd();
    }
}
// Each side is rigid in launcher space. Keep its list before that side's
// moving straps, including when list allocation falls back to immediate mode.
static void slingTruss(int side,Vec horn,u32 brass,u32 reed,u32 leather){
    static GLuint truss[2];
    GLuint *list=&truss[side>0];
    if(!*list){
        *list=glGenLists(1);
        if(*list)glNewList(*list,GL_COMPILE);
        const u32 wood=0x39669e;
        Vec heel={-163,side*115,20},toe={151,side*115,20};
        Vec hip={-20,side*85,133},bend={32,side*139,238};
        slingSpar(heel,toe,22,25,wood);
        slingSpar(toe,(Vec){180,side*102,55},25,9,brass);
        slingSpar(heel,hip,18,32,wood);
        slingSpar(toe,bend,23,13,wood);
        slingSpar(hip,bend,31,25,wood);
        slingSpar(bend,horn,25,11,wood);
        slingSpar(horn,(Vec){99,side*151,406},13,3,brass);
        // Alternating diagonal lashings across the side trusses.
        for(int i=0;i<5;i++){
            float x=-129+50*i;
            Vec knot={x+25,side*101,81+13*(2-abs(i-2))};
            slingSpar((Vec){x,side*114,36},knot,5,4,reed);
            slingSpar(knot,(Vec){x+50,side*114,36},4,5,reed);
        }
        slingSpar((Vec){-112,side*103,72},(Vec){137,side*103,72},7,7,leather);
        slingSpar((Vec){-20,side*62,133},(Vec){-20,side*130,133},35,24,brass);
        slingSpar((Vec){-20,side*130,133},(Vec){-20,side*138,133},15,10,0x817833);
        for(int j=0;j<3;j++){
            Vec band=fxOffset(horn,fxOffset(bend,horn,-1),.05f+j*.105f);
            slingSpar(band,fxOffset(band,fxOffset(bend,horn,-1),.06f),16+j,17+j,brass);
        }
        if(*list)glEndList();
    }
    if(*list)glCallList(*list);
}
static void slingFrame(FieldSling *s,float pull){
    const u32 brass=0x69c0ee,reed=0x78b3c4,leather=0x283753;
    Vec cup=slingCup(pull);
    glPushMatrix();
    glTranslatef(s->base.x,s->base.y,s->base.z);
    glRotatef(57.29578f*atan2f(s->axis.y,s->axis.x),0,0,1);
    for(int side=-1;side<=1;side+=2){
        Vec horn={71,side*161,374};
        slingTruss(side,horn,brass,reed,leather);
        Vec rim={cup.x-10,side*48,cup.z-23};
        slingSpar(horn,rim,6,9,leather);
        slingSpar((Vec){59,side*155,333},rim,4,6,reed);
        slingSpar(rim,(Vec){cup.x,0,cup.z-56},12,18,leather);
    }
    for(int x=-115;x<=115;x+=115)
        slingSpar((Vec){x,-115,26},(Vec){x,115,26},16,16,brass);
    slingSpar((Vec){cup.x,0,cup.z-65},(Vec){cup.x,0,cup.z-42},24,52,brass);
    glPopMatrix();
}
static void slingOrb(Vec p,float r){
    fxGlow(p,r*2.3f,0xff691b,.74f);
    fxGlow(p,r*1.2f,0xffbc38,1);
    fxGlow(p,r*.8f,0xfffdbd,1);
    glBegin(GL_TRIANGLE_STRIP);
    for(int i=0;i<=20;i++){
        float a=i*.31415927f;
        Vec d=fxOffset(fxOffset((Vec){0},fxRight,cosf(a)),fxUp,sinf(a));
        fxVertex(fxOffset(p,d,.72f*r),0xff9514,.18f);
        fxVertex(fxOffset(p,d,r),0xffd866,.85f);
    }
    glEnd();
}
static void slingBurst(Vec p,float t){
    float fade=1-t;
    fxGlow(p,330*fade,0xffc547,fade);
    glBegin(GL_TRIANGLE_STRIP);
    for(int i=0;i<=32;i++){
        float a=i*.19634954f;
        Vec d={cosf(a),sinf(a),0};
        fxVertex(fxOffset(p,d,SL_RADIUS*t*.72f),0xff8116,0);
        fxVertex(fxOffset(p,d,SL_RADIUS*t),0xffe887,fade);
    }
    glEnd();
    for(int i=0;i<17;i++){
        float a=i*2.4f,r=184+i*13;
        Vec d={r*cosf(a),r*sinf(a),0};
        float h=135+(i*71)%230,b=fmaxf(0,t-.14f);
        Vec tip=fxOffset(p,d,t),tail=fxOffset(p,d,b);
        tip.z+=4*h*t*fade;tail.z+=4*h*b*(1-b);
        fxBeam(tail,tip,24,0xffad32,0,fade);
        fxGlow(tip,38,0xffedaf,fade);
    }
}
// A small gold pointer follows each live order. Draw it in world space so a
// hill or a shield generator still occludes the vehicle behind it.
static void slingMarker(Actor *a){
    if(!a || !slingEnemy(a) || !a->spawn || a->spawn->startingHealth<=0)return;
    Vec p=slingHull(a);
    if(a==battleCarrier()){
        // Keep the marker on the front armour when the roof is out of view.
        p.x-=80;p.z+=260;
    }else p.z+=nativeTankControls(a)?386:190;
    float pixel=fxPixel(p);
    if(pixel<1)return;
    Vec left=fxOffset(p,fxRight,-10*pixel),right=fxOffset(p,fxRight,10*pixel);
    Vec end=fxOffset(left,fxRight,20*pixel*fminf(1,a->health/(float)a->spawn->startingHealth));
    glBegin(GL_QUADS);
    for(int fill=0;fill<2;fill++){
        float inset=fill?0:pixel;
        Vec l=fxOffset(left,fxRight,-inset),r=fxOffset(fill?end:right,fxRight,inset);
        u32 color=fill?0x438aff:0x1c1617;
        fxVertex(fxOffset(l,fxUp,-inset),color,1);
        fxVertex(fxOffset(r,fxUp,-inset),color,1);
        fxVertex(fxOffset(r,fxUp,2*pixel+inset),color,1);
        fxVertex(fxOffset(l,fxUp,2*pixel+inset),color,1);
    }
    glEnd();
    glBegin(GL_TRIANGLES);
    p=fxOffset(p,fxUp,-pixel);
    fxVertex(fxOffset(p,fxRight,-3*pixel),0x53caff,1);
    fxVertex(fxOffset(p,fxRight,3*pixel),0x53caff,1);
    fxVertex(fxOffset(p,fxUp,-3*pixel),0x97faff,1);
    glEnd();
}
static void drawLaunchers(void){
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    float pull[4];
    for(int i=0;i<4;i++){
        FieldSling *s=slings+i;
        pull[i]=s->wait<4?s->wait*.25f:fminf(1,(SL_RELOAD-s->wait)/62.f);
        slingFrame(s,pull[i]);
    }
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(int i=0;i<mission.groups;i++){
        const MissionGroup *g=mission.group+i;
        if(g->order==ORDER_MARKED)
            for(int j=0;j<g->count;j++)slingMarker(D_8009A9A0->spawns[g->ids[j]]->actor);
    }
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    for(int i=0;i<4;i++){
        FieldSling *s=slings+i;
        if(s->wait<66)
            slingOrb(slingCenter(s,pull[i]),fminf(54,(66-s->wait)*3.f));
        if(s->age<SL_FLIGHT){
            Vec p=slingArc(s,s->age);
            fxBeam(slingArc(s,max(0,s->age-5)),p,s->marked?95:61,s->marked?0xffe869:0xff8428,0,.85f);
            slingOrb(p,s->marked?84:58);
        }else if(s->age<SL_FLIGHT+SL_SPLASH)
            slingBurst(s->end,(s->age-SL_FLIGHT)/(float)SL_SPLASH);
    }
}
