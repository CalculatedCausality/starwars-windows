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

// Radial sprite in the viewer's camera plane.
static void fxGlow(Vec p,float radius,u32 color,float alpha){
    float c=cosf(yaw),s=sinf(yaw),v=sinf(pitch);
    Vec right={c,-s,0},up={-s*v,-c*v,cosf(pitch)};
    glBegin(GL_TRIANGLE_FAN);
    fxVertex(p,color,alpha);
    for(int i=0;i<=32;i++){
        float x=func_80084AD8(i*128)*radius/4096.f;
        float y=func_80084ADC(i*128)*radius/4096.f;
        fxVertex(fxOffset(fxOffset(p,right,x),up,y),color,0);
    }
    glEnd();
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
    const s16 *xy=(const s16*)(D_8009A9A0->modelPoints+part->points);
    span((const u8*)xy-file,count*6);
    const s16 *z=xy+2*count;
    int lo=z[0],hi=z[0];
    for(int i=1;i<count;i++){lo=min(lo,z[i]);hi=max(hi,z[i]);}
    if(hi<=lo)return;
    Matrix *m=s->bones+bone;
    Vec base=transform(m,0,0,lo),tip=transform(m,0,0,lo+((hi-lo)*out>>12));
    fxBeam(base,tip,17,color,.85f,.85f);
    fxBeam(base,tip,5,0xffffff,1,1);
    fxGlow(tip,10,color,.7f);
}

// 8002788C and 80027AC0: local -Y follows the current flight axis,
// including deflections. Time restarts at a bounce; age does not.
static void fxBolt(const Shot *s,const Matrix *m){
    int twin=s->kind==13 || s->kind==25;
    int small=s->kind==SHOT_SMALL;
    u32 color=0x1ff01f,tail=0x104008;
    if(twin){color=0xbf2000;tail=0x602000;}
    else if(small){color=0xffffff;tail=0xf0b070;}
    else if(s->kind==SHOT_DEST)tail=0x806030;
    else if(s->kind==1 || s->kind==SHOT_SMALL_2){color=0x2020ff;tail=0x201030;}
    int size=min(16,s->age);
    int length=(s->time*(D_80079354[s->kind].speed>>8)+31)>>5;
    length=min(length,small?400:260)*size/16;
    int core=(small?64:70)*size/16;
    float width=small || s->kind==SHOT_DEST?2:4;
    for(int x=twin?16:0;x>=-16;x-=32){
        Vec a=transform(m,x,0,0),b=transform(m,x,-core,0);
        fxBeam(a,b,width*3,color,1,.9f);
        fxBeam(a,b,width,0xffffff,.85f,.65f);
        fxGlow(a,width*4,color,.85f);
        if(length>core)fxBeam(b,transform(m,x,-length,0),width*2,tail,1,0);
    }
}
static void fxWave(const Shot *s,const Matrix *m){
    // D_8007A058 in the EU data at 0x7a084; the native loader omits it.
    static const int curve[]={0,8,12,14,15,14,12,8,0};
    int evil=s->kind==SHOT_EVIL_FORCE;
    float size=s->own.size*(s->age+128.f)/4194304.f;
    float intensity=max(.1f,s->own.size/8192.f);
    for(int i=0;i<3;i++){
        glBegin(GL_TRIANGLE_STRIP);
        for(int k=0;k<9;k++)for(int row=i;row<=i+1;row++){
            u32 color=0;
            if(k>0 && k<8){
                if(row==1)color=evil?0x102030:0x403020;
                if(row==2)color=k==1 || k==7?(evil?0x1f2f6f:0x3f2f4f):(evil?0x304080:0x706050);
            }
            fxVertex(transform(m,(k*64-256)*size,(row*64-256+curve[k]*6)*size,0),color,intensity);
        }
        glEnd();
    }
}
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
        for(int i=0;i<7;i++)fxBeam(a,transform(&m,rays[i][0],84,rays[i][1]),2,0xfff07f,1,0);
        break;
    }
    case SHOT_RING:{
        float r=s->time*.5f+32;
        glBegin(GL_TRIANGLE_STRIP);
        for(int i=0;i<=32;i++){
            float x=func_80084ADC(128*i)*r/4096.f,y=func_80084AD8(128*i)*r/4096.f;
            fxVertex(transform(&m,x,y,0),0xffffbf,max(0,4000-s->time)/16384.f);
            fxVertex(transform(&m,x*.75f,y*.75f,0),0xffffbf,0);
        }
        glEnd();
        break;
    }
    case SHOT_SPHERE:{
        int bright=min(1020,min(s->time,8191-s->time));
        fxGlow(p,max(32,2048-262144/max(1,s->time>>2)),0xffffff,max(0,bright)/1020.f);
        break;
    }
    case SHOT_BALL:
        fxGlow(p,40+((s->age>>3)&3)*3,0xff7f3f,1);
        fxGlow(p,17,0xffffff,1);
        break;
    case SHOT_SPIN:{
        int n=s->own.trail.count;
        float alpha=1;
        for(int i=1;i<=min(n,7);i++){
            SVec q=s->own.trail.at[(n-i)&7];
            float fade=max(0,1024-(int)(u16)(s->age-q.pad))/1024.f;
            fxBeam(p,fxPoint(q),6,0x3faf00,alpha,fade);
            p=fxPoint(q);alpha=fade;
        }
        break;
    }
    case 14:case SHOT_THIN_LIGHTNING:case 24:{
        Vec a=fxPoint(s->from),d=fxOffset(p,a,-1),prev=a;
        u32 color=s->kind==24?0x1f2f7f:s->kind==14?0xcf6f28:0xff7f00;
        for(int i=1;i<=12;i++){
            Vec q=fxOffset(a,d,i/12.f);
            if(i<12){
                int phase=(i*1739+(s->age>>6)*751)&4095;
                q.x+=func_80084ADC(phase)/256.f;q.z+=func_80084AD8(phase)/256.f;
            }
            fxBeam(prev,q,s->kind==SHOT_THIN_LIGHTNING?3:8,color,1,1);
            prev=q;
        }
        break;
    }
    default:
        // Model-backed projectiles have no native model binding yet.
        if(s->body && (s->speed.x || s->speed.y || s->speed.z)){
            Vec last={s->body->lastX,s->body->lastY,s->body->lastZ};
            fxBeam(p,last,8,0x2060ff,1,0);
            fxGlow(p,15,0x80c0ff,1);
        }
    }
}
static void drawEffects(void){
    Player *p=D_8007A7A8;
    for(ListNode *n=bodies.first;n;n=n->next){
        Body *b=(Body*)(n+1);
        if(!b->skeleton || !(b->flags&BODY_THERE))continue;
        if(b==p->body){
            if(IS_JEDI(p))fxSaber(b,p->bladeBone,p->bladeOut,p->who==OBI_WAN?0xff7b28:0x50ff20);
        }else{
            int blue=!_stricmp(b->kind->name,"obiwan.baf");
            if(!blue && _stricmp(b->kind->name,"quiweap.baf") && _stricmp(b->kind->name,"quigon.baf"))continue;
            for(int i=0;i<b->kind->model.boneCount;i++)
                if(b->kind->model.bones[i].kind==9)fxSaber(b,i,4096,blue?0xff7b28:0x50ff20);
        }
    }
    for(Shot *s=D_800B6DDC;s;s=s->next)if(!(s->flags&SHOT_GONE))fxShot(s);
}
