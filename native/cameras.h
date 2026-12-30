// object2.c: keep the scripted viewer separate from the player's manual
// orbit and the gameplay listener/trigger position. Replay advances this
// state once per simulation tick, including ticks with no rendered frame.
static struct {
    LevelCamera slots[16];
    Viewer view;
    SVec target;
    int facing,previousFacing,ground,actorTarget;
    int fixed,number,relative,up,moving,active,fast;
    int groundBlend,framed,leftFrame;
} shotCamera;

// After relocation, before player/actor initialisation can set a camera.
static void cameraReset(void){
    Level *l=D_8009A9A0;
    memset(&shotCamera,0,sizeof shotCamera);
    memcpy(shotCamera.slots,l->cameras,sizeof shotCamera.slots);
    shotCamera.fixed=shotCamera.number=-1;
    shotCamera.target=l->cameraAt;
    Viewer *v=&shotCamera.view;
    v->at[0]=l->cameraAt.x;v->at[1]=l->cameraAt.y;v->at[2]=l->cameraAt.z;
    v->unk1C[0]=l->cameraTurn.x;v->unk1C[1]=l->cameraTurn.y;
    v->offset.x=l->cameraFrom.x-l->cameraAt.x;
    v->offset.y=l->cameraFrom.y-l->cameraAt.y;
    v->offset.z=l->cameraFrom.z-l->cameraAt.z;
}

void configureLevelCamera(int n,int flags,SVec *offset,SVec *turn){
    if((unsigned)n>=16 || !offset || !turn)return;
    LevelCamera *c=&shotCamera.slots[n];
    c->flags=flags;c->up=turn->x;c->around=turn->y;
    c->x=offset->x;c->y=offset->y;c->z=offset->z;
}
void overrideLevelCamera(int n){if((unsigned)n<16)shotCamera.fixed=n;}
void clearLevelCameraOverride(void){shotCamera.fixed=-1;}

// Native FaceHit.face is a full pointer to the flags. Snapshot the slot
// while the actor and its contact are live, never retain either pointer.
static int cameraGround(u32 face){
    return face?(word((const u8*)(uintptr_t)face)>>14)&15:0;
}
void setCameraTarget(FaceHit *under,SVec *at,int around,int turns){
    (void)turns; // 28EE0 recomputes the change from consecutive frames.
    if(!at)return;
    shotCamera.ground=cameraGround(under?under->face:0);
    shotCamera.target=*at;
    shotCamera.facing=around&4095;
    shotCamera.actorTarget=at!=&D_8007A7A8->at;
}

static int cameraNear(int k,int from,int to){
    return abs(from-to)<=2?to:to+(((from-to)*k)>>12);
}
static int cameraSin(int a){
    int i=(a&4095)>>2,s=D_800828E4[i].sin;
    return s+(((D_800828E4[(i+1)&1023].sin-s)*(a&3))>>2);
}
// 28C74, 59E98 and 58E88: rotate horizontal offset, then add
// vertical offset in world space. No writes to the shared GTE.
static void cameraPlace(Viewer *v){
    int x=v->offset.x,y=v->offset.y;
    if(v->mode<2){
        int sn=cameraSin(v->unk1C[1]),cs=cameraSin(v->unk1C[1]+1024);
        int cp=cameraSin(v->unk1C[0]+1024);
        x=(cs*v->offset.x+((-sn*cp)>>12)*v->offset.y)>>12;
        y=(sn*v->offset.x+((cs*cp)>>12)*v->offset.y)>>12;
        x=max(-32768,min(32767,x));y=max(-32768,min(32767,y));
    }
    v->x=v->at[0]+x;v->y=v->at[1]+y;v->z=v->at[2]+v->offset.z;
}

enum { cameraBlendTicks=10 };
static void cameraFramePlayer(int reset,const LevelCamera *slot);

// 28EE0. Keep slot zero warm even while the normal follow view is shown.
static void cameraTick(void){
    Viewer *v=&shotCamera.view;
    int n=shotCamera.fixed;
    if(n<0)n=D_8007A7A8->state==STATE_HANG?cameraGround(D_80057734):shotCamera.ground;
    LevelCamera *c=&shotCamera.slots[n];
    int last=shotCamera.number,first=last<0;
    int previous=first?0:shotCamera.slots[last].flags;
    int jump=first || ((previous|c->flags)&CAMERA_JUMPS);
    int rotation=shotCamera.fast?0x666:0xf5c;
    int position=shotCamera.fast?0x666:0xd55;
    shotCamera.fast=c->flags&CAMERA_FAST;
    shotCamera.active=shotCamera.fixed>=0 || n!=0 || shotCamera.actorTarget;
    if(last!=n)shotCamera.moving=1;
    shotCamera.number=n;
    v->at[0]=(v->at[0]+shotCamera.target.x)>>1;
    v->at[1]=(v->at[1]+shotCamera.target.y)>>1;
    v->at[2]=(v->at[2]+shotCamera.target.z)>>1;
    if(!first)v->unk1C[0]=max(0xc00,cameraNear(rotation,v->unk1C[0],shotCamera.up));
    int facing=shotCamera.facing,delta=facing-shotCamera.previousFacing;
    shotCamera.previousFacing=facing;
    if(delta>2048)delta-=4096;
    if(delta< -2048)delta+=4096;
    if(first || abs(delta)<204)delta=0;

    SVec dest={c->x,c->y,c->z,0};
    int bearing=c->around;
    shotCamera.up=c->up;
    if(c->flags&(CAMERA_STANDS|CAMERA_STANDS_TURNED|CAMERA_FOLLOWS)){
        if(!v->mode)shotCamera.relative+=facing;
        facing=delta=0;
        v->mode=1;
        if(c->flags&CAMERA_STANDS){
            s16 dx=v->at[0]-dest.x,dy=v->at[1]-dest.y,dz=v->at[2]-dest.z;
            int x=abs(dx),y=abs(dy),distance=max(x,y)+((min(x,y)*13)>>5);
            bearing=ratan2(-dx,dy)&4095;
            shotCamera.up=ratan2(dz,distance)&4095;
            dest.x=0;dest.y=-distance;dest.z=-dz;
        }else if(c->flags&CAMERA_STANDS_TURNED){
            v->mode=2;
            dest.x-=v->at[0];dest.y-=v->at[1];dest.z-=v->at[2];
        }
    }else if(v->mode){
        shotCamera.relative-=facing;
        delta=0;v->mode=0;
    }
    int from=shotCamera.relative&4095,to=bearing;
    if(abs(from-to)>2048){
        if(from<1024 || to>3072)from+=4096;
        else if(from>3072 || to<1024)to+=4096;
    }
    shotCamera.relative=cameraNear(rotation,from,to)&4095;
    s16 dx=dest.x-v->offset.x,dy=dest.y-v->offset.y,dz=dest.z-v->offset.z;
    unsigned distance2=(unsigned)(dx*dx)+(unsigned)(dy*dy)+(unsigned)(dz*dz);
    if(distance2>=257*257)shotCamera.moving=1;
    if(jump){
        shotCamera.moving=0;
        shotCamera.relative=bearing;
        v->unk1C[0]=shotCamera.up;
        v->offset=dest;
    }else if(!shotCamera.moving && distance2<51*51){
        v->offset=dest;
    }else{
        v->offset.x=cameraNear(position,v->offset.x,dest.x);
        v->offset.y=cameraNear(position,v->offset.y,dest.y);
        v->offset.z=cameraNear(position,v->offset.z,dest.z);
        if(distance2<4)shotCamera.moving=0;
    }
    int angle=(facing+shotCamera.relative)&4095;
    if(delta){
        int old=v->unk1C[1];
        if(delta>0 && old>3072 && angle<1024)old-=4096;
        if(delta<0 && old<1024 && angle>3072)old+=4096;
        angle=cameraNear(2048,old,angle);
    }
    v->unk1C[1]=angle&4095;
    cameraPlace(v);
    // The manual arm replaces authored slot zero. Ease across its boundary
    // in simulation time, including when re-running a save without drawing.
    if(v->mode || shotCamera.actorTarget || shotCamera.fixed>=0 || jump)
        shotCamera.groundBlend=shotCamera.active?cameraBlendTicks:0;
    else if(n)shotCamera.groundBlend=min(cameraBlendTicks,shotCamera.groundBlend+1);
    else shotCamera.groundBlend=max(0,shotCamera.groundBlend-1);
    cameraFramePlayer(last!=n,c);
}

// Read the static grid directly: gameplay owns the face search and hit state.
static float cameraRoof(Vec at,float low,float ceiling,unsigned flags){
    const Bucket *b=&grid[cell(at.y)][cell(at.x)];
    for(unsigned i=0;i<b->fixed;i++){
        const Surface *s=surfaces+b->items[i];
        if((s->contact.kind->flags&flags)!=flags || s->u.z || s->v.z)continue;
        float roof=s->a.z;
        if(roof<=low || roof>=ceiling)continue;
        Vec r=sub(at,s->a);
        float det=cross(s->u,s->v).z;
        float u=cross(r,s->v).z/det,w=cross(s->u,r).z/det;
        if(u>=0 && w>=0 && u+w<=1.00001f)ceiling=roof;
    }
    return ceiling;
}

// A ground camera can sit above a low roof (FEDSHIP's core). Keep the
// authored bearing and pitch, but lower the eye below solid overhead faces.
static void cameraBelowRoof(const Viewer *v){
    float ceiling=cameraRoof(eye,v->at[2]+256,eye.z+64,FACE_NO_WAY);
    if(ceiling>=eye.z+64)return;
    // Tight overhead views also need to see through the doorway beneath
    // the roof. Keep room for the player even when passing under its lintel.
    float reach=hypotf(eye.x-v->at[0],eye.y-v->at[1]);
    eye.z=fminf(eye.z,v->at[2]+fmaxf(352,2*reach));
    eye.z=fminf(eye.z,ceiling-64);
}

// Shorten the ordinary follow arm along its original sight line. Test both
// sides without changing gameplay contacts. Scripted maps also have moving
// pieces in the grid after the fixed triangles.
static Vec cameraTraceArm(Vec target,Vec want,const Surface **hitFace,int overheadTrim){
    Vec arm=sub(want,target);
    float best=2.0f;
    int moving=missionActive();
    for(int y=cell(fminf(target.y,want.y));y<=cell(fmaxf(target.y,want.y));y++)
    for(int x=cell(fminf(target.x,want.x));x<=cell(fmaxf(target.x,want.x));x++){
        const Bucket *b=&grid[y][x];
        unsigned count=moving?b->count:b->fixed;
        for(unsigned i=0;i<count;i++){
            const Surface *s=surfaces+b->items[i];
            if(s->contact.crate>=0 && !crateVisible(s->contact.crate))continue;
            unsigned flags=s->contact.kind->flags;
            if(overheadTrim){
                // Flat, textured grilles above passages can be marked as
                // sliding surfaces, with neither of the wall bits set.
                if(flags!=(FACE_SLIDES|8) || s->u.z || s->v.z ||
                   !(s->contact.kind->unk4&4095) || s->a.z<=target.z+256)continue;
            }else if(flags==(FACE_TWO_SIDES|8)){
                // FEDSHIP's vent chute has a 45-degree textured FACE_CUTS
                // roof. Only the ordinary follow ray from below should
                // stop here. Leave glass and directed camera tests alone.
                unsigned material=s->contact.kind->unk4,mask=material>>24;
                if(!hitFace || i>=b->fixed || !(material&0x800000) || !(material&4095) ||
                   (mask && mask!=255) ||
                   fabsf(s->n.z*s->n.z-.5f)>.0001f || dot(arm,s->n)*s->n.z<=0)continue;
            }else if(!(flags&(FACE_NO_STAND|FACE_NO_WAY)) &&
               (flags || !arm.z || fabsf(s->n.z)>.8f))continue;
            float speed=dot(arm,s->n);
            if(fabsf(speed)<.0001f)continue;
            Vec start=sub(target,s->a);
            float t=-dot(start,s->n)/speed;
            if(t<=0 || t>1 || t>=best)continue;
            Vec hit=addScaled(start,arm,t);
            float area=dot(cross(s->u,s->v),s->n);
            float u=dot(cross(hit,s->v),s->n),v=dot(cross(s->u,hit),s->n);
            float eps=area*.00001f;
            if(u>=-eps && v>=-eps && u+v<=area+eps){
                best=t;
                if(hitFace)*hitFace=s;
            }
        }
    }
    if(best<=1){
        float margin=fminf(best*.5f,32/sqrtf(dot(arm,arm)));
        return addScaled(target,arm,best-margin);
    }
    return want;
}

static Vec cameraClearArm(Vec target,Vec want){
    return cameraTraceArm(target,want,NULL,0);
}

// A fixed shot can outlast its scene. Walking out of the meeting room
// before its last line used to leave the playable character off screen.
// Only release a shot that actually framed the player under live control.
// Keep cutaways to other actors or places, and leave the script untouched.
static void cameraFramePlayer(int reset,const LevelCamera *slot){
    const Player *p=D_8007A7A8;
    const Viewer *v=&shotCamera.view;
    int tracking=shotCamera.fixed>=0 && v->mode==2 && !shotCamera.actorTarget && p->mode==PLAYER_PLAYS;
    if(reset || !tracking)shotCamera.framed=shotCamera.leftFrame=0;
    if(!tracking)return;
    if(shotCamera.leftFrame){shotCamera.groundBlend=0;return;}
    // Classify only once when control returns. During a pan use the
    // authored destination: somebody crossing an unrelated cutaway later
    // cannot turn it into a player shot.
    if(shotCamera.framed<0)return;
    Vec head={p->at.x,p->at.y,p->at.z+125},from={slot->x,slot->y,slot->z},d=sub(head,from);
    float a=-slot->around/651.89865f,b=slot->up/651.89865f;
    float ahead=d.x*sinf(a)+d.y*cosf(a);
    float z=ahead*cosf(b)+d.z*sinf(b);
    int visible=z>4 && fabsf(d.x*cosf(a)-d.y*sinf(a))<z*.76f &&
        fabsf(d.z*cosf(b)-ahead*sinf(b))<z*.53f;
    if(visible && z>1400){
        Vec blocked=sub(cameraClearArm(head,from),from);
        if(dot(blocked,blocked)>128*128)visible=0;
    }
    if(!shotCamera.framed)shotCamera.framed=visible?1:-1;
    else if(!visible){
        shotCamera.leftFrame=1;
        shotCamera.groundBlend=0;
    }
}

// Rise along the same bearing to see over low walls. If a beam blocks
// every high view, try looking along the passage from shoulder height.
static void cameraTightSpace(Vec target,Vec want){
    Vec arm=sub(want,target),best=sub(eye,target);
    float length=fminf(900,sqrtf(dot(arm,arm)));
    float room=dot(best,best);
    if(length<256 || arm.z<=0 || room>=length*length*.8f)return;
    float angle=atan2f(arm.z,hypotf(arm.x,arm.y));
    float bearing=atan2f(-arm.x,-arm.y);
    for(int i=1;i<=5;i++){
        float slope=angle+(1.53f-angle)*(.2f*i);
        float reach=length*cosf(slope);
        Vec end={target.x-reach*sinf(bearing),target.y-reach*cosf(bearing),target.z+length*sinf(slope)};
        Vec trial=cameraClearArm(target,end);
        Vec delta=sub(trial,target);
        if(dot(delta,delta)>fmaxf(room,180*180)){
            eye=trial;
            pitch=-slope;
            room=dot(delta,delta);
        }
        if(room>=length*length*.8f)return;
    }
    if(room>=180*180)return;
    for(int i=0;i<=6;i++){
        float a=bearing+(i%2?1:-1)*((i+1)/2)*.52359878f; // 0, +/-30, +/-60, +/-90 degrees
        Vec end={target.x-440*sinf(a),target.y-440*cosf(a),target.z-48};
        Vec trial=cameraClearArm(target,end);
        Vec delta=sub(trial,target);
        if(dot(delta,delta)>fmaxf(room,120*120)){
            eye=trial;
            pitch=atan2f(-delta.z,hypotf(delta.x,delta.y));
            yaw=a;
            room=dot(delta,delta);
        }
        if(room>=300*300)break;
    }
}

// The ends of the freight passages have no space to orbit behind the
// consoles. Look over the operator's shoulder from the entrance until
// there is room to turn. Derive the anchors from the actual switch faces.
typedef struct {Vec hand;float dx,dy,offset;} ConsoleView;
static ConsoleView shipViews[3];
static int shipViewCount;
static void cameraFreight(Vec target,Vec *want){
    for(int i=0;i<shipViewCount;i++){
        const ConsoleView *c=shipViews+i;
        Vec to=sub(c->hand,target);
        float distance=c->dx*to.x+c->dy*to.y,side=c->dy*to.x-c->dx*to.y;
        if(distance<-96 || distance>=368 || fabsf(side)>154 || fabsf(to.z)>100)continue;
        float t=fminf(1,(368-distance)/260);
        t=t*t*(3-2*t);
        float shift=t*(c->offset+side),reach=434-78*t;
        Vec from={target.x-c->dx*reach+c->dy*shift,target.y-c->dy*reach-c->dx*shift,
                  target.z+204-96*t};
        Vec arm=sub(cameraClearArm(target,from),target);
        if(dot(arm,arm)<220*220)break;
        *want=addScaled(target,arm,1);
        yaw=atan2f(-arm.x,-arm.y);
        pitch=atan2f(-arm.z,hypotf(arm.x,arm.y));
        return;
    }
}

// FEDSHIP's lintels and decorative ribs reach down to -21760. The ribs
// have no contact surface. Lower the eye before the player enters either
// run and keep it low until the whole sight line clears the last rib.
static float cameraDuctHeight(Vec target,Vec want){
    if(!campaignMap || D_800B6AD4!=0 || target.y<11776 || target.y>=12032 ||
       target.z< -21891 || target.z>=-21792)return want.z;
    float left=fminf(target.x,want.x),right=fmaxf(target.x,want.x);
    float entry=fmaxf(4226-right,left-5792);
    float exitGap=fmaxf(6912-right,left-7584);
    float gap=fminf(entry,exitGap);
    if(gap>=512)return want.z;
    return fminf(want.z,-21792+.4f*fmaxf(0,gap-96));
}
static void cameraClipFollow(void){
    const Player *p=D_8007A7A8;
    Vec target={p->at.x,p->at.y,p->at.z+125},want=eye;
    if(shipViewCount)cameraFreight(target,&want);
    float height=cameraDuctHeight(target,want);
    if(height<want.z){
        want.z=height;
        pitch=atan2f(target.z-height,hypotf(want.x-target.x,want.y-target.y));
    }
    const Surface *hit=NULL;
    eye=cameraTraceArm(target,want,&hit,0);
    // A steep manual view also has little horizontal reach. Leave it alone
    // when nothing blocks the requested position.
    if(!hit)return;
    // Under the vent roof the steep arm cuts off the player's head.
    // Try a shallower arm on the same bearing, still clipped against
    // both the roof and the side wall. Keep the original if space is tight.
    if(hit->contact.kind->flags==(FACE_TWO_SIDES|8) && want.z>target.z){
        Vec nearby=sub(eye,target);
        if(dot(nearby,nearby)>=240*240)return;
        Vec lower=want;
        lower.z=(target.z+want.z)*.5f;
        const Surface *block=NULL;
        Vec delta=sub(cameraTraceArm(target,lower,&block,0),target);
        float length=sqrtf(dot(delta,delta));
        if(length*length>dot(nearby,nearby)){
            // Limit reach after tracing so the wall margin comes in smoothly.
            eye=addScaled(target,delta,fminf(1,240/length));
            pitch=atan2f(-delta.z,hypotf(delta.x,delta.y));
        }
        return;
    }
    // A short wall can end below the sight line. In a tight alcove the eye
    // then sits over the opaque wall cap, looking into the roof (QUEEN).
    // Stay on the room side and try the smallest turn with room for a body.
    if(hypotf(eye.x-target.x,eye.y-target.y)>=256)return;
    float cap=cameraRoof(eye,target.z,eye.z,FACE_TWO_SIDES|FACE_NO_WAY|8);
    if(cap>=eye.z){
        Vec arm=sub(eye,target);
        if(dot(arm,arm)<100*100 || (dot(arm,arm)<210*210 && fabsf(hit->n.z)<.5f &&
           cameraRoof(eye,target.z,eye.z,FACE_NO_WAY)>=eye.z))
            cameraTightSpace(target,want);
        return;
    }
    float reach=hypotf(want.x-target.x,want.y-target.y),space=0;
    float bearing=yaw;
    target.z-=20;
    for(int step=0;step<=4 && space<256;step++){
        for(int side=-1;side<=1;side+=2){
            float angle=bearing+side*step*.26179939f; // 15 degrees
            Vec end={target.x-reach*sinf(angle),target.y-reach*cosf(angle),cap-16};
            Vec trial=cameraClearArm(target,end);
            float distance=hypotf(trial.x-target.x,trial.y-target.y);
            if(distance>space){
                eye=trial;
                yaw=angle;
                pitch=atan2f(target.z-eye.z,distance);
                space=distance;
            }
            if(!step)break;
        }
    }
}

// Scope to rendering (including billboards and effects); saveGame and
// keyboard orbit always see the original manual view.
typedef struct {Vec eye;float yaw,pitch;} CameraView;
static CameraView cameraBegin(void){
    CameraView savedView={eye,yaw,pitch};
    if(following && !shotCamera.leftFrame && (shotCamera.active || shotCamera.groundBlend)){
        Viewer *v=&shotCamera.view;
        eye=(Vec){v->x,v->y,v->z};
        yaw=-v->unk1C[1]/651.89865f;
        pitch=(((v->unk1C[0]+2048)&4095)-2048)/651.89865f;
        // Follow slots set by the ground can put the camera behind a wall
        // in Mos Espa. Preserve directed shots and dialogue camera targets.
        if(!v->mode && shotCamera.fixed<0 && !shotCamera.actorTarget){
            const Player *p=D_8007A7A8;
            Vec head={p->at.x,p->at.y,p->at.z+125};
            // The arrows orbit relative to the player, including on a
            // different floor camera. Rotate the position and sight together.
            float orbit=remainderf(savedView.yaw+p->around/651.89865f,6.28318531f);
            if(fabsf(orbit)>.0001f){
                float x=eye.x-head.x,y=eye.y-head.y,c=cosf(orbit),s=sinf(orbit);
                eye.x=head.x+c*x+s*y;
                eye.y=head.y+c*y-s*x;
                yaw+=orbit;
            }
            float mix=shotCamera.groundBlend/(float)cameraBlendTicks;
            if(mix<1){
                eye=addScaled(savedView.eye,sub(eye,savedView.eye),mix);
                yaw=savedView.yaw+remainderf(yaw-savedView.yaw,6.28318531f)*mix;
            }
            // The floor camera blends into ordinary follow at the duct door.
            eye.z=cameraDuctHeight(head,eye);
            Vec raw=eye;
            cameraBelowRoof(v);
            Vec want=eye;
            if(want.z<=head.z)return savedView;
            // Short, high arms (the ship's dispenser) can aim above a
            // lintel. Keep the torso centred at the actual camera height.
            pitch=atan2f(head.z-want.z,hypotf(head.x-want.x,head.y-want.y));
            eye=cameraClearArm(head,want);
            if(eye.x!=want.x || eye.y!=want.y || eye.z!=want.z){
                yaw=atan2f(head.x-want.x,head.y-want.y);
                cameraTightSpace(head,raw);
            }
            // Clip the final ground view along its sight line. Re-aiming
            // or seeking a higher angle here can put us above the grille.
            if(eye.z>head.z+256)eye=cameraTraceArm(head,eye,NULL,1);
        }
    }else if(following && campaignMap)cameraClipFollow();
    return savedView;
}
static void cameraEnd(CameraView view){
    eye=view.eye;yaw=view.yaw;pitch=view.pitch;
}
