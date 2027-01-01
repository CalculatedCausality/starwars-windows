// anim.c: launch each visible, posed part, then spin, fall and bounce at
// 30 Hz. Retain the usual hidden body for contacts, scripts and expiry.
#include "heading.h"
static int breakTrace;

// The tank skirt and carrier hull are much longer than they are tall.
// Keep the live pose, roll it slightly and drop it onto its lowest vertex.
// A quarter turn onto local Y would leave both vehicles balancing on end.
static int wreckFloor(const s16 *xy,const ModelPart *shape,const Matrix *m,int floor){
    int n=shape->pointCount;
    int low=INT_MAX;
    for(int i=0;i<n;i++){
        int z=xy[2*i]*m->m[0][2]+xy[2*i+1]*m->m[1][2]+xy[2*n+i]*m->m[2][2];
        if(z<low)low=z;
    }
    return n?floor-(low>>12):floor;
}
static int longBarrel(const ModelPart *shape){
    return shape->unk10[1]>3*max(shape->unk10[0],shape->unk10[2]);
}
static void launchArmour(FallingPart *p,const ModelPart *shape,int x,int y){
    int hull=p->bone==1,heavy=shape->radius>=460;
    Vec c=transform(&p->pose,shape->center.x,shape->center.y,shape->center.z);
    // The hull loses its hover. Loose guns fly away from the centre;
    // broad side panels fall closer to the hull.
    if(hull){
        p->speed=(SVec){0,0,-24};
        p->spin=(SVec){y<-10240?-8:8,0,4};
    }else{
        int speed=heavy?192:392;
        p->speed.x+=c.x<x?-speed:speed;
        p->speed.y+=c.y<y?-speed:speed;
        if(heavy)p->speed.z/=3;
        int drag=heavy?24:5;
        p->spin.x/=drag;p->spin.y/=drag;p->spin.z/=drag;
        // Guns turn mostly in the horizontal plane as they come loose.
        if(longBarrel(shape)){p->spin.x/=8;p->spin.z/=8;}
    }
}
static void dropArmour(FallingPart *p,const ModelPart *shape,const s16 *xy,int floor,s16 scale[3]){
    Matrix *m=&p->pose,turn;
    if(p->flat)return;
    // Rotate about the panel's centre. The rack and door pivots can be
    // several hundred units away from the detached mesh.
    SVec c=shape->center;
    Vec before=transform(m,c.x,c.y,c.z);
    buildEulerRotationMatrix(&turn,&p->spin);
    composeBoneTransforms(m,&turn,m);
    Vec after=transform(m,c.x,c.y,c.z);
    m->t[0]+=lroundf(before.x-after.x)+(p->speed.x>>4);
    m->t[1]+=lroundf(before.y-after.y)+(p->speed.y>>4);
    p->speed.z-=40;
    m->t[2]+=lroundf(before.z-after.z)+(p->speed.z>>4);
    if(p->speed.z>0)return;
    p->floor=wreckFloor(xy,shape,m,floor);
    if(m->t[2]<=p->floor){
        // Rest the whole barrel on the grass, not just its muzzle. Preserve
        // its heading and the position of its centre as the other end drops.
        if(longBarrel(shape)){
            SVec angles={0,floatHeading(-m->m[1][0],m->m[1][1]),0};
            Vec at=transform(m,c.x,c.y,c.z);
            buildEulerRotationMatrix(m,&angles);
            scaleMatrixAxes(m,scale);
            Vec local=transform(m,c.x,c.y,c.z);
            m->t[0]=lroundf(at.x-local.x);
            m->t[1]=lroundf(at.y-local.y);
            p->floor=wreckFloor(xy,shape,m,floor);
        }
        m->t[2]=p->floor;
        p->flat=1;
    }
}

/* The campaign and defence games launch the same posed parts. Only the
   source of the pose and the floor beneath it differ. */
static void breakFlash(SVec *at,u32 *seed){
    spawnOrQueueExplosion(at,64,0x640,0,fxNoise(seed)&1);
    // Keep the sparks near the impact so the falling limbs stay visible.
    spawnSparkBurst(6,at,18,3,0x100,1,1,0x80ffd0,0x40ffd0,0x600);
}
static void breakImpulse(FallingPart *p,u32 *seed){
    p->speed.x=fxNoise(seed)&127;
    p->speed.y=fxNoise(seed)&127;
    p->speed.z=384+(fxNoise(seed)&63);
    if(p->speed.z&1)p->speed.x=-p->speed.x;
    if(p->speed.z&2)p->speed.y=-p->speed.y;
    p->spin.x=((int)(fxNoise(seed)&31)-16)*16;
    p->spin.y=((int)(fxNoise(seed)&31)-16)*16;
    p->spin.z=((int)(fxNoise(seed)&31)-16)*16;
    p->yaw=fxNoise(seed)&4095;
}
static void launchPiece(FallingPart *p,const ModelPart *shape,int ground,int scale){
    p->pose.t[0]+=p->speed.x>>4;
    p->pose.t[1]+=p->speed.y>>4;
    p->pose.t[2]+=p->speed.z>>4;
    // After the quarter turn, local Y points up. Rest the low edge of
    // the part on the launch floor, not its pivot halfway below it.
    p->floor=ground+((shape->unk10[1]-shape->center.y)*scale>>12);
}
/* Live models use an indexed part table. Cast snapshots flatten it by
   bone while the level is still resident. Both use the same impulses. */
typedef struct {
    const Model *model;
    const ModelPart *shape;
    s16 *const *points;
    int bones,armour;
} BreakRig;
static int breakModel(FallingPart *out,BreakRig rig,const Matrix *pose,u32 mask,int blade,
                      SVec offset,Vec base,int scale,u32 seed,int flightAge){
    int count=0;
    for(int i=1;i<rig.bones;i++){
        if(i==blade || (i<32 && !(mask&(1u<<i))))continue;
        int part=rig.model?rig.model->bones[i].part:i;
        if(part<0 || (rig.model && part>=rig.model->unk0))continue;
        FallingPart *p=out+count++;
        p->bone=i;
        p->pose=pose[i];
        p->pose.t[0]+=offset.x;p->pose.t[1]+=offset.y;p->pose.t[2]+=offset.z;
        breakImpulse(p,&seed);
        const ModelPart *shape=rig.shape+part;
        if(flightAge>=0){
            /* No floor in flight. Centre the upward impulse on zero and
               evaluate spin at snapshot age, including skipped frames. */
            float drift=scale*flightAge/(14*128.f);
            SVec spin={p->spin.x*flightAge,p->spin.y*flightAge,p->spin.z*flightAge};
            Matrix turn;
            buildEulerRotationMatrix(&turn,&spin);
            composeBoneTransforms(&p->pose,&p->pose,&turn);
            p->pose.t[0]+=lroundf(drift*p->speed.x);
            p->pose.t[1]+=lroundf(drift*p->speed.y);
            p->pose.t[2]+=lroundf(drift*(p->speed.z-416)*4);
        }else if(rig.armour)launchArmour(p,shape,base.x,base.y);
        else launchPiece(p,shape,base.z,scale);
    }
    return count;
}
static BreakRig bodyRig(const Model *m,int armour){
    return (BreakRig){m,m->parts,NULL,m->boneCount,armour};
}
void toggleSkeletonBreakup(Skeleton *s){
    Body *b=s->body;
    clearBodyShocks(b);
    if(s->pieces){clearBreakup(s);return;}
    int hidden=s->hidden;
    s->hidden=-1;
    if(!b || !b->kind || b->kind==BODY_BALL || !(b->flags&BODY_THERE) ||
       !s->bones || !s->drawn)return;
    Model *model=&b->kind->model;
    Breakup *d=calloc(1,sizeof *d+model->boneCount*sizeof *d->part);
    CHECK(d);
    s->pieces=d;
    d->born=ticks;
    d->hidden=hidden;
    d->moving=1;
    if(battlefield==1 || battlefield==2){
        if(!_stricmp(b->kind->name,"tank.baf"))d->wreck=WRECK_TANK;
        if(!_stricmp(b->kind->name,"mtt.baf"))d->wreck=WRECK_CARRIER;
        // The floor calculation expects plain, non-continuation meshes.
        for(int i=0;d->wreck && i<model->unk0;i++)
            if(model->parts[i].center.pad || model->parts[i].at<0)d->wreck=0;
    }
    d->scale[0]=b->scaleX;d->scale[1]=b->scaleY;d->scale[2]=b->scaleZ;
    // Do not consume any of the random numbers used by combat or replay.
    Matrix *root=s->bones;
    SVec at={root->t[0],root->t[1],root->t[2]+80};
    u32 seed=ticks*731u+(u16)at.x+((u32)(u16)at.y<<16);
    int sound=-1;
    // The test Vulture uses a flight model without the infantry blast flag.
    int testDroid=b->process==&enemies && b->actor && b->actor->script==&nativeDrillScript;
    if(testDroid && b->halo>=0)removeBodyHalo(b->halo);
    if((model->flags&1) || testDroid){
        breakFlash(&at,&seed);
        // effectVoice copies the fixed position. Keep the range and volume
        // local to this sound so later script calls retain their settings.
        sound=effectVoice((SoundDef){0x8116,0,255,0x822,0x1400},NULL,&at.x);
    }
    int blade=b==D_8007A7A8->body && IS_JEDI(D_8007A7A8)?D_8007A7A8->bladeBone:-1;
    d->count=breakModel(d->part,bodyRig(model,d->wreck),s->bones,s->drawn,blade,
        (SVec){0},(Vec){b->x,b->y,b->z+b->offsetZ},b->scaleZ,seed,-1);
    if(breakTrace)printf("Break %u actor %d %.36s parts %d sound %04x pose %08x\n",ticks,
        b->process==&enemies && b->actor?b->actor->number:-1,b->kind->name,d->count,
        sound>=0?0x8116:0,fingerprint((u8*)d->part,d->count*sizeof *d->part));
}

static int slowPiece(int v){
    return v>5?v-5:v<-5?v+5:0;
}
static int fallPiece(FallingPart *p,s16 scale[3]){
    Matrix *m=&p->pose;
    SVec *v=&p->speed;
    v->x=slowPiece(v->x);
    v->y=slowPiece(v->y);
    int x=m->t[0]+(v->x>>4),y=m->t[1]+(v->y>>4),z=m->t[2];
    if(!p->flat || v->z || z!=p->floor){
        v->z-=40;
        z+=v->z>>4;
        if(z<=p->floor && v->z<0){
            v->z=-v->z>>1;
            if(v->z<40)v->z=0;
            z=p->floor+(v->z?(p->floor-z)>>1:0);
            if(!p->flat){
                p->flat=1;
                p->spin.y=(p->yaw&63)*8;
            }
        }
    }
    if(p->flat){
        p->yaw=(p->yaw+p->spin.y)&4095;
        p->spin.y=max(0,p->spin.y-8);
        SVec turn={1024,p->yaw,0};
        buildEulerRotationMatrix(m,&turn);
        scaleMatrixAxes(m,scale);
    }else{
        Matrix turn;
        buildEulerRotationMatrix(&turn,&p->spin);
        composeBoneTransforms(m,&turn,m);
    }
    m->t[0]=x;m->t[1]=y;m->t[2]=z;
    // At the top of a bounce vertical speed can be zero for a tick.
    return !p->flat || z!=p->floor || v->x || v->y || v->z || p->spin.y;
}
static int settlePieces(FallingPart *parts,int count,BreakRig rig,int floor,s16 scale[3],int *flat){
    int moving=0;
    for(int i=0;i<count;i++){
        FallingPart *p=parts+i;
        if(rig.armour){
            int bone=p->bone;
            const ModelPart *shape=rig.shape+(rig.model?rig.model->bones[bone].part:bone);
            const s16 *xy=rig.model?modelCoordinates(modelBank(rig.model),shape):rig.points[bone];
            dropArmour(p,shape,xy,floor,scale);
            moving|=!p->flat;
        }else moving|=fallPiece(p,scale);
        if(flat && p->flat)(*flat)++;
    }
    return moving;
}
static void advanceBreakup(Skeleton *s){
    Breakup *d=s->pieces;
    if(!d->moving || d->born==ticks)return;
    int flat=0;
    d->moving=settlePieces(d->part,d->count,bodyRig(&s->body->kind->model,d->wreck),
                           s->body->z,d->scale,&flat);
    if(breakTrace && (ticks-d->born==8 || ticks-d->born==30 || !d->moving))
        printf("Break %u from %u flat %d/%d moving %d pose %08x\n",ticks,d->born,flat,d->count,
               d->moving,fingerprint((u8*)d->part,d->count*sizeof *d->part));
    if(breakTrace && d->wreck && !d->moving && d->count){
        const FallingPart *hull=d->part;
        // Check the actual rendered vertices independently of the stored
        // pivot heights. Rounding up can leave less than one unit of air.
        const Model *model=&s->body->kind->model;
        for(int i=0;i<d->count;i++){
            const FallingPart *p=d->part+i;
            const ModelPart *shape=model->parts+model->bones[p->bone].part;
            const s16 *xy=modelCoordinates(modelBank(model),shape);
            float low=INFINITY;
            for(int j=0;j<shape->pointCount;j++){
                Vec v=transform(&p->pose,xy[2*j],xy[2*j+1],xy[2*shape->pointCount+j]);
                low=fminf(low,v.z);
            }
            CHECK(!shape->pointCount || (low>=s->body->z && low<=s->body->z+1));
            CHECK(!longBarrel(shape) || !p->pose.m[1][2]);
        }
        printf("Wreck %u %.36s from %u grounded %d/%d hull %d up %d floor %d\n",ticks,
               s->body->kind->name,d->born,flat,d->count,hull->bone,hull->pose.m[2][2],s->body->z);
    }
}
