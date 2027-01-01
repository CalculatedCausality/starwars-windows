// World-space replacements for object1.c's ACT_FRAME packets. The PSX
// packet colours below are BGR; rendering never advances the simulation.
static void fxVertex(Vec p,u32 color,float alpha){
    glColor4f((color&255)/255.f,((color>>8)&255)/255.f,((color>>16)&255)/255.f,alpha);
    glVertex3f(p.x,p.y,p.z);
}
static Vec fxOffset(Vec p,Vec d,float n){
    return (Vec){p.x+d.x*n,p.y+d.y*n,p.z+d.z*n};
}
static Vec fxPoint(SVec p){return (Vec){p.x,p.y,p.z};}
static Vec fxRight,fxUp,fxForward;
static float fxOrthoPixel;
static int fxDepth(Vec p){
    Vec d=fxOffset(p,eye,-1);
    return (int)(sqrtf(d.x*d.x+d.y*d.y+d.z*d.z)/8);
}
static float fxPixel(Vec p){
    if(fxOrthoPixel)return fxOrthoPixel;
    Vec d=fxOffset(p,eye,-1);
    return max(4.f,d.x*fxForward.x+d.y*fxForward.y+d.z*fxForward.z)/192.f;
}
#include "fxart.h"

// Radial sprite in the viewer's camera plane.
static void fxGlow(Vec p,float radius,u32 color,float alpha){
    glBegin(GL_TRIANGLE_FAN);
    fxVertex(p,color,alpha);
    for(int i=0;i<=32;i++){
        float x=lookupFixedCosine(i*128)*radius/4096.f;
        float y=lookupFixedSine(i*128)*radius/4096.f;
        fxVertex(fxOffset(fxOffset(p,fxRight,x),fxUp,y),color,0);
    }
    glEnd();
}
// One PSX pixel at each end, independent of the window resolution.
static void fxScaledLine(Vec a,Vec b,float sa,float sb,u32 color,float start,float end){
    Vec d=fxOffset(fxOffset(b,eye,-1),fxOffset(a,eye,-1),-sb/sa);
    float x=d.x*fxRight.x+d.y*fxRight.y,y=d.x*fxUp.x+d.y*fxUp.y+d.z*fxUp.z;
    float len=sqrtf(x*x+y*y);
    if(len<.001f)return;
    Vec normal=fxOffset(fxOffset((Vec){0},fxRight,-.5f*y/len),fxUp,.5f*x/len);
    glBegin(GL_TRIANGLE_STRIP);
    fxVertex(fxOffset(a,normal,-sa),color,start);fxVertex(fxOffset(b,normal,-sb),color,end);
    fxVertex(fxOffset(a,normal,sa),color,start);fxVertex(fxOffset(b,normal,sb),color,end);
    glEnd();
}
static void fxLine(Vec a,Vec b,u32 color,float start,float end){
    fxScaledLine(a,b,fxPixel(a),fxPixel(b),color,start,end);
}
static Vec fxShift(Vec p,int i){
    if(!i)return p;
    return fxOffset(p,i<=2?fxRight:fxUp,i&1?fxPixel(p):-fxPixel(p));
}
static void fxBeam(Vec a,Vec b,float radius,u32 color,float start,float end){
    Vec d=fxOffset(b,a,-1),v=fxOffset(eye,a,-1);
    Vec n={d.y*v.z-d.z*v.y,d.z*v.x-d.x*v.z,d.x*v.y-d.y*v.x};
    float length=sqrtf(n.x*n.x+n.y*n.y+n.z*n.z);
    if(length<.001f)return;
    float r=radius/length;
    glBegin(GL_TRIANGLE_STRIP);
    fxVertex(fxOffset(a,n,-r),color,0);fxVertex(fxOffset(b,n,-r),color,0);
    fxVertex(a,color,start);fxVertex(b,color,end);
    fxVertex(fxOffset(a,n,r),color,0);fxVertex(fxOffset(b,n,r),color,0);
    glEnd();
}

static void fxSaber(Body *b,int bone,int out,u32 color){
    Skeleton *s=b->skeleton;
    Model *model=&b->kind->model;
    if(out<=0 || bone<0 || bone>=model->boneCount ||
       (bone<32 && !(s->drawn&(1u<<bone))))return;
    int index=model->bones[bone].part;
    if(index<0 || index>=model->unk0)return;
    // The recovered blade reader (800236B8) is empty. Obi-Wan and Qui-Gon
    // have crossed blade faces along local +Z. Read their span as in addPart.
    ModelPart *part=model->parts+index;
    int count=part->pointCount;
    if(!count)return;
    const s16 *xy=modelCoordinates(modelBank(model),part);
    const s16 *z=xy+2*count;
    int lo=z[0],hi=z[0],width=0;
    for(int i=0;i<count;i++){
        lo=min(lo,z[i]);hi=max(hi,z[i]);
        width=max(width,max(abs(xy[2*i]),abs(xy[2*i+1])));
    }
    if(hi<=lo)return;
    Matrix *m=s->bones+bone;
    Vec base=transform(m,0,0,lo),tip=transform(m,0,0,lo+((hi-lo)*out>>12));
    Vec axis=fxOffset(tip,base,-1);
    float radius=width*sqrtf(axis.x*axis.x+axis.y*axis.y+axis.z*axis.z)/(hi-lo);
    if(b==D_8007A7A8->body){
        // Keep a single swept quad between consecutive attack poses. Repaints
        // in a paused frame must use the same two samples.
        static struct {Body *body;unsigned tick;Vec base,tip;} last,now;
        if(now.body!=b || now.tick!=ticks){
            last=now;
            now.body=b;now.tick=ticks;now.base=base;now.tip=tip;
        }
        Vec move=fxOffset(base,last.base,-1);
        if(last.body==b && ticks-last.tick==1 && out==4096 &&
           D_8007A7A8->state==STATE_SABRE_ATTACK &&
           move.x*move.x+move.y*move.y+move.z*move.z<256*256){
            glBegin(GL_TRIANGLE_STRIP);
            fxVertex(last.base,color,0);fxVertex(last.tip,color,0);
            fxVertex(base,color,.1f);fxVertex(tip,color,.5f);
            glEnd();
        }
    }
    fxBeam(base,tip,radius*4,color,.85f,.85f);
    fxBeam(base,tip,radius,0xffffff,1,1);
    fxGlow(tip,radius*2,color,.7f);
    fxGlow(base,radius*5,color,.35f);
}

// 8002788C and 80027AC0: local -Y follows the current flight axis,
// including deflections. Time restarts at a bounce; age does not.
static void fxBolt(const Shot *s,const Matrix *m){
    int twin=s->kind==13 || s->kind==25;
    int small=s->kind==SHOT_SMALL;
    int depth=fxDepth(fxPoint(s->at));
    if(depth<(twin?1:8) || depth>=1023)return;
    u32 grey=((1023-depth)>>3)*0x010101;
    float fade=max(0,512-max(0,depth-(small?32:16)))/512.f;
    u32 color=0x1ff01f,tail=0x104008;
    if(twin){color=0xbf2000;tail=0x602000;}
    else if(s->scatter){grey=0x83eaff;tail=0x104aff;}
    else if(small){color=0xffffff;tail=0xf0b070;}
    else if(s->kind==SHOT_DEST)tail=0x806030;
    else if(s->kind==1 || s->kind==SHOT_SMALL_2){color=0x2020ff;tail=0x201030;}
    int size=min(16,s->age);
    int length=(-(int)s->time*(shotKinds[s->kind].speed>>8))>>5;
    length=(max(length,small?-400:-260)*size)>>4;
    int core=((small?-64:-70)*size)>>4;
    int lines=small || s->kind==SHOT_DEST?1:5;
    for(int x=twin?16:0;x>=-16;x-=32){
        Vec a=transform(m,x,0,0),b=transform(m,x,core,0),c=transform(m,x,length,0);
        float sa=fxPixel(a),sb=fxPixel(b),sc=fxPixel(c);
        if(s->scatter)fxBeam(a,b,5,0x0844ff,fade,.15f*fade);
        for(int i=0;i<lines;i++){
            Vec head=a,mid=b;
            if(i){
                Vec axis=i<=2?fxRight:fxUp;
                head=fxOffset(a,axis,i&1?sa:-sa);
                mid=fxOffset(b,axis,i&1?sb:-sb);
            }
            // The shifted midpoint has one pixel scale shared by both segments.
            float sm=i?fxPixel(mid):sb;
            fxScaledLine(head,mid,i?fxPixel(head):sa,sm,i?color:grey,i?fade:1,i?fade:1);
            fxScaledLine(mid,c,sm,sc,tail,fade,0);
        }
        if(s->kind==SHOT_SMALL_2){
            Vec speed=fxPoint(s->speed);
            float n=sqrtf(speed.x*speed.x+speed.y*speed.y+speed.z*speed.z);
            if(n>0)fxBeam(a,fxOffset(a,speed,-min(256,s->time+16)/n),12,0x182860,1,1);
        }
    }
}
static void fxWave(const Shot *s,const Matrix *m){
    int evil=s->kind==SHOT_EVIL_FORCE;
    int size=s->own.size*(s->age+128)>>10;
    float intensity=max(396,1+s->own.size/2)/4096.f;
    for(int i=0;i<3;i++)for(int j=0;j<8;j++){
        glBegin(GL_TRIANGLE_STRIP);
        for(int row=i;row<=i+1;row++)for(int col=0;col<2;col++){
            int k=j+(col^((i+j)&1));
            u32 color=0;
            if(k>0 && k<8){
                if(row==1)color=evil?0x102030:0x403020;
                if(row==2)color=k==1 || k==7?(evil?0x1f2f6f:0x3f2f4f):(evil?0x304080:0x706050);
            }
            fxVertex(transform(m,((k*64-256)*size)>>12,((row*64-256+fxCurve[k]*6)*size)>>12,0),color,intensity);
        }
        glEnd();
    }
}
// 8005DA94/8005DEE4 use the second random generator. A local seed keeps
// redraws deterministic without consuming gameplay random numbers.
static void fxLightning(const Shot *s){
    int thin=s->kind==SHOT_THIN_LIGHTNING,red=s->kind==24;
    int parts=thin?16:32;
    Vec a=fxPoint(s->from),b=fxPoint(s->at);
    if(!thin && !red){Vec t=a;a=b;b=t;}
    Vec delta=fxOffset(b,a,-1),prev[3]={a,a,a};
    u32 r=(u32)s->age*0x731u+(u16)s->from.x;
    for(int i=1;i<parts;i++)for(int j=0;j<(thin?1:3);j++){
        Vec q=fxOffset(a,delta,i/(float)parts);
        if(i+1<parts){
            u32 n=r+0x6437;
            r=n*0x731;
            int shift=12-j;
            q.x+=((s32)(n<<27)>>shift)/65536.f;
            q.y+=((s32)(n<<22)>>shift)/65536.f;
            q.z+=((s32)(n<<17)>>shift)/65536.f;
        }
        u32 color=thin?0xff7f00:red?(j?0x081030:0x1f2f7f):(j?0x2f180a:0xcf6f28);
        fxLine(prev[j],q,color,1,1);
        prev[j]=q;
    }
    fxBeam(a,b,24,red?0x101040:0x2f0f1f,1,1);
}
static void fxDome(const Shot *s,Vec p){
    Body *player=D_8007A7A8->body;
    if(player)p.z=min(p.z,player->z);
    int bright=min(255,min(s->time,8191-s->time)>>2);
    if(bright<=0)return;
    float px=fxPixel(p);
    float radius=max(32*px,(32767-4194304/max(1,s->time>>2)+16)/192.f);
    glDisable(GL_DEPTH_TEST);
    glBegin(GL_TRIANGLE_FAN);
    fxVertex(p,0xffffff,bright/255.f);
    for(int i=0;i<=32;i++){
        float x=lookupFixedSine(i*128)*radius/4096.f;
        float y=-lookupFixedCosine(i*128)*radius/4096.f;
        if(y<0)y*=fabsf(fxForward.z);
        fxVertex(fxOffset(fxOffset(p,fxRight,x),fxUp,y),0xffffff,0);
    }
    glEnd();
    glEnable(GL_DEPTH_TEST);
}
#include "plumes.h"
#include "missile.h"
static void fxShot(const Shot *s){
    Matrix m=s->matrix;
    m.t[0]=s->at.x;m.t[1]=s->at.y;m.t[2]=s->at.z;
    Vec p=fxPoint(s->at);
    switch(s->kind){
    case 0:case 1:case SHOT_DEST:case SHOT_SMALL:case 13:case 22:case 25:case SHOT_SMALL_2:
        fxBolt(s,&m);break;
    case SHOT_FORCE:case SHOT_EVIL_FORCE:
        fxWave(s,&m);break;
    case 32:case SHOT_FLARE:{
        static const int rays[][2]={{20,20},{10,20},{-20,20},{-10,20},{20,-13},{-20,-13},{0,0}};
        Vec a=transform(&m,0,64,0);
        for(int i=0;i<7;i++)fxLine(a,transform(&m,rays[i][0],84,rays[i][1]),0xfff07f,1,0);
        break;
    }
    case SHOT_RING:{
        int bright=(4000-s->time)>>6;
        if(bright<=0)break;
        u32 color=bright*0x010100+((bright+(bright>>1))>>1);
        int scale=s->time*8+512;
        glDisable(GL_DEPTH_TEST);
        glBegin(GL_TRIANGLE_STRIP);
        for(int i=0;i<=32;i++){
            int x=lookupFixedSine(128*i),y=lookupFixedCosine(128*i);
            fxVertex(transform(&m,((x>>4)*scale)>>12,((y>>4)*scale)>>12,0),color,1);
            x-=x>>2;y-=y>>2;
            fxVertex(transform(&m,((x>>4)*scale)>>12,((y>>4)*scale)>>12,0),0,1);
        }
        glEnd();
        glEnable(GL_DEPTH_TEST);
        break;
    }
    case SHOT_SPHERE:fxDome(s,p);break;
    case 5:case SHOT_THERMAL:case SHOT_BALL:fxPicture(s,p);break;
    case SHOT_STAKE:case SHOT_MISSILE:case SHOT_MISSILE_2:case SHOT_TANK:
        if(fxDepth(p)>8 && fxDepth(p)<1024){
            fxModel(s->kind==SHOT_STAKE?&fxStake:&fxMissile,&m);
            if(s->kind==SHOT_TANK)tankExhaust(s,transform(&m,0,-60,0));
        }
        break;
    case SHOT_SPIN:{
        int n=s->own.trail.count;
        float alpha=1;
        for(int i=1;i<=min(n,7);i++){
            SVec q=s->own.trail.at[(n-i)&7];
            float fade=max(0,1024-(int)(u16)(s->age-q.pad))/1024.f;
            for(int j=0;j<5;j++)
                fxLine(fxShift(p,j),fxShift(fxPoint(q),j),j>2?0xaf00:0x3faf00,alpha,fade);
            p=fxPoint(q);alpha=fade;
        }
        break;
    }
    case 14:case SHOT_THIN_LIGHTNING:case 24:fxLightning(s);break;
    }
}
// Front hemisphere, with picture 6 repeated around the rim as in 80021D10.
static unsigned drawnHalos;
typedef struct {
    const ModelView *view;
    Vec dir[65];
    int ready;
} HaloPass;
static float haloAlpha(float fade,float z){
    return fminf(1,fade)*(.14f+.86f*powf(1-z,3));
}
static void fxHalo(NativeHalo *h,HaloPass *pass){
    Body *b=h->body;
    Vec center={b->x,b->y,b->z+b->height*.5f};
    int depth=fxDepth(center);
    float fade=h->time/1024.f;
    if(h->owner)fade+=h->owner->health/(float)h->health-1;
    if(depth<16 || depth>=1024 || fade<=0 || h->size<=0)return;
    float radius=h->size*5.333333f;
    float r=(h->color&255)/48.f,g=((h->color>>8)&255)/48.f,bv=((h->color>>16)&255)/48.f;
    drawnHalos++;
    glBindTexture(GL_TEXTURE_2D,fxPictures[6]);
    // The rings form a hemisphere in the orthonormal camera basis.
    // Keep the final colour and texture coordinates even if GL would
    // clip every strip. Use the last ring's exact cosine for alpha.
    if(outsideBounds(pass->view,center.x,center.y,center.z,radius*1.0001f)){
        glColor4f(r,g,bv,haloAlpha(fade,cosf(8*.19634954f)));
        glTexCoord2f(16,1);
        glDisable(GL_TEXTURE_2D);
        return;
    }
    if(!pass->ready){
        for(int i=0;i<=64;i++){
            float angle=i*.09817477f;
            pass->dir[i]=fxOffset((Vec){0},fxRight,cosf(angle));
            pass->dir[i]=fxOffset(pass->dir[i],fxUp,sinf(angle));
        }
        pass->ready=1;
    }
    Vec row[65];
    float alpha=0;
    glEnable(GL_TEXTURE_2D);
    // Keep the previous ring for the first vertex of each strip pair.
    for(int k=0;k<=8;k++){
        float t=k*.19634954f,z=cosf(t),width=radius*sinf(t);
        float nextAlpha=haloAlpha(fade,z);
        if(k)glBegin(GL_TRIANGLE_STRIP);
        for(int i=0;i<=64;i++){
            Vec v=fxOffset(fxOffset(center,pass->dir[i],width),fxForward,-radius*z);
            if(k){
                glColor4f(r,g,bv,alpha);
                glTexCoord2f(i*.25f,(k-1)*.125f);
                glVertex3f(row[i].x,row[i].y,row[i].z);
                glColor4f(r,g,bv,nextAlpha);
                glTexCoord2f(i*.25f,k*.125f);
                glVertex3f(v.x,v.y,v.z);
            }
            row[i]=v;
        }
        if(k)glEnd();
        alpha=nextAlpha;
    }
    glDisable(GL_TEXTURE_2D);
}
// level.c, trigger 20: sound starts with the sparks, before the delayed
// flash. Shots and breakups supply their own sounds at their call sites.
static void fxTriggeredExplosionAudio(const SVec *at){
    effectVoice((SoundDef){0x8116,0,255,SND_OWN_VOLUME,999<<12},NULL,&at->x);
}
#include "particles.h"
// Draw the arcs over the current pose. Redrawing a frame must not select
// new bones, deal another hit or consume any of the simulation's RNG.
static void fxShockArcs(const NativeShock *s,const Vec points[4],unsigned id){
    float fade=s->left/(float)s->life;
    u32 seed=ticks*731u+id;
    for(int k=1;k<4;k++){
        Vec from=points[k-1],d=fxOffset(points[k],from,-1),prev=from;
        for(int j=1;j<=8;j++){
            Vec p=fxOffset(from,d,j/8.f);
            if(j<8){
                p=fxOffset(p,fxRight,(int)(fxNoise(&seed)&31)-16);
                p=fxOffset(p,fxUp,(int)(fxNoise(&seed)&31)-16);
            }
            fxLine(prev,p,s->color,fade,fade);
            prev=p;
        }
    }
}
enum { FIELD_ARCS=32 };
static int nearestShockSlots(unsigned slots[FIELD_ARCS]){
    float distance[FIELD_ARCS];
    int count=0;
    for(unsigned i=0;i<shockSlots;i++){
        const NativeShock *s=shocks+i;
        Body *b=s->body;
        if(!b || s->newer || !(b->flags&BODY_THERE))continue;
        Vec v=fxOffset((Vec){b->x,b->y,b->z},eye,-1);
        float d=v.x*v.x+v.y*v.y+v.z*v.z;
        if(d>=8192.f*8192 || (count==FIELD_ARCS && d>=distance[count-1]))continue;
        int j=count<FIELD_ARCS?count++:FIELD_ARCS-1;
        while(j && distance[j-1]>d){
            distance[j]=distance[j-1];slots[j]=slots[j-1];j--;
        }
        distance[j]=d;slots[j]=i;
    }
    return count;
}
static void fxShocks(void){
    unsigned slots[FIELD_ARCS];
    int limit=battlefield==1 && shockSlots>FIELD_ARCS;
    unsigned count=limit?nearestShockSlots(slots):shockSlots;
    for(unsigned j=0;j<count;j++){
        unsigned i=limit?slots[j]:j;
        const NativeShock *s=shocks+i;
        Body *b=s->body;
        if(!limit && (!b || s->newer || !(b->flags&BODY_THERE) || fxDepth((Vec){b->x,b->y,b->z})>=1024))continue;
        Vec points[4];
        for(int k=0;k<4;k++){
            SVec at;
            int radius=getBoneBoundingSphere(b,s->bones[k],&at);
            points[k]=fxOffset(fxPoint(at),fxForward,-min(48,radius));
        }
        fxShockArcs(s,points,i);
    }
}
enum { WRECK_TANK=1, WRECK_CARRIER };
// Lift the fire and smoke from the breach, not from the actor's feet.
// These short overlapping plumes use the age of the actual wreck, including
// after replay. Drawing never advances the game or uses its random stream.
static void wreckFire(Vec at,float size,int age,int wind){
    if(age<0 || age>360)return;
    float heat=fminf(1,(360-age)/240.f);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for(int i=6;i>=0;i--){
        int frame=(age+8*i)%56;
        if(frame>age)continue;
        float t=frame/56.f;
        Vec p=at;
        p.x+=size*t*(t*1.5f+.26f*sinf(i+wind));
        p.y+=size*t*(.38f*cosf(i+wind)-t*.7f);
        p.z+=size*(.2f+t*3.4f);
        fxGlow(p,size*(.64f+1.1f*t),0x24242b,heat*(1-t)*.94f);
    }
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    float flash=fmaxf(0,1-age/22.f);
    if(flash)fxGlow(at,size*(3-1.2f*flash),0x64c9ff,flash);
    for(int i=0;i<5;i++){
        float t=((age+i*7)%17)/17.f;
        Vec p=at;
        p.x+=size*(.36f*sinf(2*i+wind)+t*t*.3f);
        p.y+=size*.38f*cosf(3*i+wind);
        p.z+=size*t*(1.1f+flash)*heat;
        fxGlow(p,size*(.32f+.75f*(1-t)),0x0d4aff,(1-t)*heat);
        fxGlow(p,size*(1-t)*.49f,0x6ce0ff,heat);
    }
}
static void drawHullFire(const Matrix *m,int age,int ground,int carrier){
    // A scorched footprint on the flat battlefield stays after the fire dies.
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_TRIANGLE_FAN);
    float rx=carrier?910:585,ry=carrier?2090:752;
    for(int i=-1;i<=24;i++){
        float a=i*.26179939f;
        Vec p=transform(m,i<0?0:rx*cosf(a),(carrier?-196:0)+(i<0?0:ry*sinf(a)),0);
        p.z=ground+3;
        fxVertex(p,0x100d16,i<0?.94f:0);
    }
    glEnd();
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    if(age>380)return;
    if(carrier){
        wreckFire(transform(m,0,1110,330),310,age,3);
        wreckFire(transform(m,-217,565,403),266,age-7,1);
        wreckFire(transform(m,259,270,156),255,age-12,2);
        wreckFire(transform(m,0,-146,822),272,age-18,5);
    }else{
        wreckFire(transform(m,0,-193,252),185,age,2);
        wreckFire(transform(m,36,203,197),130,age-6,1);
    }
}
static void drawWreck(const Breakup *d,int ground){
    if(d->count && d->part[0].bone==1)
        drawHullFire(&d->part[0].pose,ticks-d->born,ground,d->wreck==WRECK_CARRIER);
}
static void drawEffects(const ModelView *view){
    if(!fxPictures[0])fxLoadArt();
    float c=cosf(yaw),sn=sinf(yaw),v=sinf(pitch),h=cosf(pitch);
    fxRight=(Vec){c,-sn,0};
    fxUp=(Vec){-sn*v,-c*v,h};
    fxForward=(Vec){sn*h,c*h,v};
    Player *p=D_8007A7A8;
    for(ListNode *n=bodies.first;n;n=n->next){
        Body *b=(Body*)(n+1);
        if(!b->skeleton || !(b->flags&BODY_THERE))continue;
        if(b->skeleton->pieces && b->skeleton->pieces->wreck){
            drawWreck(b->skeleton->pieces,b->z);
        }else if(b==p->body){
            if(IS_JEDI(p))fxSaber(b,p->bladeBone,p->bladeOut,p->who==OBI_WAN?0xff7b28:0x50ff20);
        }else{
            const char *name=b->kind->name;
            int blue=name[0]=='o' || name[0]=='O';
            if(blue){
                if(_stricmp(name,"obiwan.baf"))continue;
            }else if((name[0]!='q' && name[0]!='Q') || (_stricmp(name,"quiweap.baf")
                     && _stricmp(name,"quigon.baf") && _stricmp(name,"quifinal.baf")))continue;
            for(int i=0;i<b->kind->model.boneCount;i++)
                if(b->kind->model.bones[i].kind==9)fxSaber(b,i,4096,blue?0xff7b28:0x50ff20);
        }
    }
    for(Shot *s=activeShots;s;s=s->next)if(!(s->flags&SHOT_GONE))fxShot(s);
    drawSmoke();
    fxParticles();
    fxShocks();
    HaloPass pass={.view=view};
    for(int i=0;i<haloCapacity;i++){
        Body *b=halos[i].body;
        if(b && b->halo==i && b->skeleton && (b->flags&BODY_THERE))fxHalo(halos+i,&pass);
    }
}
