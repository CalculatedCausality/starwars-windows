// anim.c: launch each visible, posed part, then spin, fall and bounce at
// 30 Hz. Retain the usual hidden body for contacts, scripts and expiry.
static int breakTrace;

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
    d->scale[0]=b->scaleX;d->scale[1]=b->scaleY;d->scale[2]=b->scaleZ;
    // Do not consume any of the random numbers used by combat or replay.
    Matrix *root=s->bones;
    SVec at={root->t[0],root->t[1],root->t[2]+80};
    u32 seed=ticks*731u+(u16)at.x+((u32)(u16)at.y<<16);
    int sound=-1;
    if(model->flags&1){
        spawnOrQueueExplosion(&at,64,0x640,0,fxNoise(&seed)&1);
        // Keep the sparks near the impact so the falling limbs stay visible.
        spawnSparkBurst(6,&at,18,3,0x100,1,1,0x80ffd0,0x40ffd0,0x600);
        // effectVoice copies the fixed position. Keep the range and volume
        // local to this sound so later script calls retain their settings.
        sound=effectVoice((SoundDef){0x8116,0,255,0x822,0x1400},NULL,&at.x);
    }
    for(int i=1;i<model->boneCount;i++){
        int part=model->bones[i].part;
        if(part<0 || part>=model->unk0 || (i<32 && !(s->drawn&(1u<<i))))continue;
        if(b==D_8007A7A8->body && IS_JEDI(D_8007A7A8) && i==D_8007A7A8->bladeBone)continue;
        FallingPart *p=d->part+d->count++;
        p->bone=i;
        p->pose=s->bones[i];
        p->speed.x=fxNoise(&seed)&127;
        p->speed.y=fxNoise(&seed)&127;
        p->speed.z=384+(fxNoise(&seed)&63);
        if(p->speed.z&1)p->speed.x=-p->speed.x;
        if(p->speed.z&2)p->speed.y=-p->speed.y;
        p->pose.t[0]+=p->speed.x>>4;
        p->pose.t[1]+=p->speed.y>>4;
        p->pose.t[2]+=p->speed.z>>4;
        p->spin.x=((int)(fxNoise(&seed)&31)-16)*16;
        p->spin.y=((int)(fxNoise(&seed)&31)-16)*16;
        p->spin.z=((int)(fxNoise(&seed)&31)-16)*16;
        p->yaw=fxNoise(&seed)&4095;
        // After the quarter turn, local Y points up. Rest the low edge of
        // the part on the launch floor, not its pivot halfway below it.
        ModelPart *shape=model->parts+part;
        p->floor=b->z+b->offsetZ+((shape->unk10[1]-shape->center.y)*b->scaleZ>>12);
    }
    if(breakTrace)printf("Break %u actor %d %.36s parts %d sound %04x pose %08x\n",ticks,
        b->process==&enemies && b->actor?b->actor->number:-1,b->kind->name,d->count,
        sound>=0?0x8116:0,fingerprint((u8*)d->part,d->count*sizeof *d->part));
}

static int slowPiece(int v){
    return v>5?v-5:v<-5?v+5:0;
}
static void advanceBreakup(Skeleton *s){
    Breakup *d=s->pieces;
    if(!d->moving || d->born==ticks)return;
    d->moving=0;
    int flat=0;
    for(int i=0;i<d->count;i++){
        FallingPart *p=d->part+i;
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
            flat++;
            p->yaw=(p->yaw+p->spin.y)&4095;
            p->spin.y=max(0,p->spin.y-8);
            SVec turn={1024,p->yaw,0};
            buildEulerRotationMatrix(m,&turn);
            scaleMatrixAxes(m,d->scale);
        }else{
            Matrix turn;
            buildEulerRotationMatrix(&turn,&p->spin);
            composeBoneTransforms(m,&turn,m);
        }
        m->t[0]=x;m->t[1]=y;m->t[2]=z;
        // At the top of a bounce vertical speed can be zero for a tick.
        if(!p->flat || z!=p->floor || v->x || v->y || v->z || p->spin.y)d->moving=1;
    }
    if(breakTrace && (ticks-d->born==8 || ticks-d->born==30 || !d->moving))
        printf("Break %u from %u flat %d/%d moving %d pose %08x\n",ticks,d->born,flat,d->count,
               d->moving,fingerprint((u8*)d->part,d->count*sizeof *d->part));
}
