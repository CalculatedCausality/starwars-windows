#ifndef NATIVE_FIELD_FIGHTER_H
#define NATIVE_FIELD_FIGHTER_H

/* BATTLE stays live. The pilot keeps his inventory, body and replay slot.
   The ship uses the QUEEN mesh from Space Battle in level coordinates. */
enum { FIELD_SCALE=36, FIELD_BOLTS=16, FIELD_LIFT=36, FIELD_LAND=54,
       FIELD_LEFT=-10300, FIELD_RIGHT=4140, FIELD_SOUTH=-15400, FIELD_NORTH=-5060,
       FIELD_CEILING=-21600 };
static struct {
    HWND window;
    int ready,trace,approaches;
    GLuint hills;
    SpaceShip ship;
    SpaceVec from,to,aim;
    float gear;
    SpaceShot bolt[FIELD_BOLTS];
    Body impact[FIELD_BOLTS];
    unsigned fired,hits,kills;
    s16 engine;
    double rate;
} field;

static Vec fieldPoint(SpaceVec p){return (Vec){p.x,p.y,p.z};}
static SpaceVec fieldVec(Vec p){return scV(p.x,p.y,p.z);}
static int fieldAboard(void){return field.ready && field.ship.mode!=SPACE_FOOT;}
#ifdef __EMSCRIPTEN__
static const char *fieldControlMode(void){
    if(!fieldAboard())return NULL;
    return field.ship.mode==SPACE_PARKED?"parked":"flying";
}
#endif
static void fieldStart(HWND window){
    char error[160];
    if(!spaceLoadBank(0,0,error)){
        fprintf(stderr,"Naboo fighter: %s\n",error);
        spaceFleetFree();
        return; // A partial installation can still play the ground battle.
    }
    const EdPreview *mesh=spaceBanks[0].models+spaceFighters[0];
    field.ready=1;
    field.window=window;
    field.engine=-1;
    field.trace=getenv("TPM_FIGHTER_TRACE")!=NULL;
    field.gear=8+7*FIELD_SCALE*(mesh->high[2]-mesh->low[2])/(mesh->high[0]-mesh->low[0]);
    // Between Obi-Wan and the south sling, clear of the reserve ranks.
    field.ship=(SpaceShip){.pos={-5500,-10544,-24576+field.gear},.yaw=1.51f,
                          .mode=SPACE_FOOT,.hp=100,.energy=100,.target=-1};
}

/* In the cockpit the two signed replay bytes carry the flight stick
   (-100..100), while the two arrow bits carry the throttle. */
static void rideInput(int keys,int *actions){
    if(keys && mouse.use)*actions|=ACTION_USE;
    mouse.use=0;
}
static void fieldInput(int keys,int *actions,int *buttons){
    if(!field.ready)return;
    rideInput(keys,actions);
    if(!fieldAboard())return;
    int turn=-stickX/4096,throttle=stickY/4096;
    int climb=!!(*buttons&BUTTON_UP)-!!(*buttons&BUTTON_DOWN);
    int dx=0,dy=0;
    if(keys){
        int pad=padPlaying?((padHeld&~padIgnore)|padTaps):0;
        padTaps=0;
        if(padFrames==1)padQuiet();
        else if(padFrames)padFrames--;
        if(!turn)turn=down(VK_RIGHT)-down(VK_LEFT);
        if(!turn && padPlaying)turn=-padMoveX(pad);
        if(!climb && padPlaying)climb=padMoveY(pad);
        if(mouse.takeoff)throttle=1;
        if(!throttle)throttle=!!(pad&XINPUT_GAMEPAD_RIGHT_SHOULDER)-!!(pad&XINPUT_GAMEPAD_LEFT_SHOULDER);
        if(mouse.fire || (pad&(PAD_RT|XINPUT_GAMEPAD_X)))*actions|=ACTION_ATTACK;
        if(pad&XINPUT_GAMEPAD_B)*actions|=ACTION_USE;
        if(pad&XINPUT_GAMEPAD_A)*actions|=ACTION_JUMP;
        mouse.takeoff=mouse.fire=0;
        if(field.ship.mode==SPACE_FLYING && !D_800B84F4.asks){
            flightMouse(field.window,&mouse.centre,&dx,&dy);
            mouse.aiming=1;
        }
    }
    stickX=4096*(turn?100*turn:(int)sfClamp(dx*4.f,100));
    stickY=4096*(climb?100*climb:(int)sfClamp(-dy*4.f,100));
    *buttons=throttle>0?BUTTON_UP:throttle<0?BUTTON_DOWN:0;
}

/* Check the landing footprint and the pilot's exit against the actual
   field. Rocks, the MTT, crews, and live troops all occupy ground. */
static int fieldFloor(int x,int y){
    SVec p={x,y,-20480};
    FaceHit h={0};
    findGroundFaceAtPoint(&p,&h);
    return h.face?p.z+h.distance:0;
}
static int rideClear(SVec p,int radius){
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *a=(Actor*)(n+1);
        if(!a->body || !(a->body->flags&BODY_THERE) || a->health<=0)continue;
        if(tankCarrier(a)){
            if(tankCarrierGap(a,p)<radius+150)return 0;
        }else if(abs(a->at.x-p.x)<radius+600 && abs(a->at.y-p.y)<radius+600 &&
                hypotf(a->at.x-p.x,a->at.y-p.y)<radius+(nativeTankControls(a)?480:a->body->radius))return 0;
    }
    return 1;
}
static int fieldClear(SVec p,int radius){
    for(int i=0;i<4;i++)
        if(hypotf(p.x-slings[i].base.x,p.y-slings[i].base.y)<radius+180)return 0;
    return rideClear(p,radius);
}
static int fieldPad(int x,int y,SpaceVec *pad){
    if(x<FIELD_LEFT || x>FIELD_RIGHT || y<FIELD_SOUTH || y>FIELD_NORTH)return 0;
    int z=fieldFloor(x,y);
    SVec at={x,y,z};
    // Leave room for the wing tips, a dismount and advancing troops.
    // The placement test also rejects thin tree trunks and gold plates.
    if(!z || !fieldClear(at,740) || !drillClear(at,430,450))return 0;
    for(int i=0;i<8;i++){
        int dx=lroundf(430*cosf(i*.78539816f)),dy=lroundf(430*sinf(i*.78539816f));
        if(abs(fieldFloor(x+dx,y+dy)-z)>42)return 0;
    }
    *pad=scV(x,y,z+field.gear);
    return 1;
}
static int fieldApproach(SpaceShip *s){
    /* Aim for the turf below the ship. Over a formation, ease to the
       nearest clear patch before descending. Never teleport to the start. */
    for(int ring=0;ring<=18;ring++){
        int count=ring?ring*6:1;
        for(int i=0;i<count;i++){
            float a=s->yaw+6.28318531f*i/count;
            int x=lroundf(s->pos.x+ring*260*sinf(a)),y=lroundf(s->pos.y+ring*260*cosf(a));
            if(!fieldPad(x,y,&field.to))continue;
            field.from=s->pos;
            s->mode=SPACE_LANDING;
            s->phase=FIELD_LAND;
            s->boost=0;
            resetMouse();
            return 1;
        }
    }
    return 0;
}
static int fieldExit(SpaceShip *s,SVec *out){
    int z=lroundf(s->pos.z-field.gear);
    SVec centre={lroundf(s->pos.x),lroundf(s->pos.y),z};
    for(int i=0;i<8;i++){
        float a=s->yaw+((i&1)?1:-1)*1.57079633f+(i/2)*.78539816f;
        int x=lroundf(s->pos.x+396*sinf(a)),y=lroundf(s->pos.y+396*cosf(a));
        SVec at={x,y,fieldFloor(x,y)};
        if(abs(at.z-z)>48 || !fieldClear(at,80) || !drillClear(at,60,190) ||
           findSphereSweepHitFace(&centre,&at,100,60,3,2,1))continue;
        *out=at;
        return 1;
    }
    return 0;
}

static float fieldClearance(SpaceVec p){
    int ground=fieldFloor(lroundf(p.x),lroundf(p.y));
    // The wooded perimeter has taller cover than the open turf.
    float bank=fmaxf(fabsf(p.y+10240)-2600,fabsf(p.x+2620)-3060);
    float floor=(ground?ground:-24576)+550+740*sbEase(bank/1120);
    /* Start climbing before the nose reaches the carrier's solid roof. */
    Actor *a=battleCarrier();
    if(a && a->health>0){
        float dx=fmaxf(0,fabsf(p.x-a->at.x-363)-1516);
        float dy=fmaxf(0,fabsf(p.y-a->at.y+5)-416);
        floor=fmaxf(floor,a->at.z+1970-fmaxf(0,hypotf(dx,dy)-440)*.74f);
    }
    return floor;
}
static void fieldFly(SpaceShip *s,SpaceInput in){
    sfSteer(s,in,ticks,1,.77f);
    float speed=s->boost?9:in.throttle<0?0:in.throttle>0?6:3.6f;
    s->speed+=(speed-s->speed)*.12f;
    SpaceVec p=spaceAdd(s->pos,spaceScale(sfHeading(s),s->speed*14));
    if(p.x<FIELD_LEFT || p.x>FIELD_RIGHT)sfBounce(s,scV(p.x<FIELD_LEFT?1:-1,0,0));
    if(p.y<FIELD_SOUTH || p.y>FIELD_NORTH)sfBounce(s,scV(0,p.y<FIELD_SOUTH?1:-1,0));
    p.x=fminf(FIELD_RIGHT,fmaxf(FIELD_LEFT,p.x));p.y=fminf(FIELD_NORTH,fmaxf(FIELD_SOUTH,p.y));
    p.z=fmaxf(fieldClearance(p),fminf(FIELD_CEILING,p.z));
    s->pos=p;
}
static void fieldLift(SpaceShip *s){
    field.from=s->pos;
    s->mode=SPACE_LAUNCHING;
    s->phase=FIELD_LIFT;
    field.to.z=fminf(FIELD_CEILING,fmaxf(field.from.z+860,fieldClearance(s->pos)));
}
static void fieldTransition(SpaceShip *s){
    if(s->mode==SPACE_LAUNCHING){
        float t=1-(s->phase-1.f)/FIELD_LIFT;
        s->pos.z=field.from.z+(field.to.z-field.from.z)*sbEase(t);
        s->pitch=.08f*sinf(t*3.14159265f);
        if(!--s->phase){s->mode=SPACE_FLYING;s->pitch=0;}
    }else{
        float t=1-(s->phase-1.f)/FIELD_LAND;
        float travel=sbEase(t/.55f),drop=sbEase((t-.55f)/.45f);
        s->speed*=.84f;s->pitch*=.84f;s->bank*=.84f;
        s->pos=spaceAdd(field.from,spaceScale(spaceSub(field.to,field.from),travel));
        float height=fmaxf(field.from.z,fieldClearance(s->pos));
        s->pos.z=height+(field.to.z-height)*drop;
        if(t>=.55f && !fieldClear(narrow(fieldPoint(field.to)),420)){
            // Troops can walk underneath after the pilot commits. Look
            // again while high, otherwise break off for another pass.
            if(drop>.25f || ++field.approaches>2 || !fieldApproach(s))fieldLift(s);
        }else if(!--s->phase){
            s->pos=field.to;s->speed=s->pitch=s->bank=0;s->mode=SPACE_PARKED;
        }
    }
}

/* Use Space Battle's small aiming allowance, then keep both bolts on
   their own courses. Collisions use the live actors, including the MTT's
   full hull instead of the small body at its origin. */
// Both vehicles acquire live enemy hulls. Project twice at flight time
// (as for the automatic tripods); a zero speed preserves direct fighter aim.
typedef float (*VehicleScore)(Actor *,SpaceVec,SpaceVec,SpaceVec,float);
static SpaceVec vehicleAim(SpaceVec from,SpaceVec dir,float reach,float speed,
                           float best,VehicleScore score,int skip,int *target){
    SpaceVec at=spaceAdd(from,spaceScale(dir,reach));
    *target=-1;
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *a=(Actor*)(n+1);
        if(!slingEnemy(a) || a->number==skip)continue;
        SpaceVec p=fieldVec(slingHull(a));
        if(speed>0){
            SpaceVec centre=scV(a->body->x,a->body->y,a->body->z+a->body->height*.5f);
            SpaceVec velocity=scV(a->v.x,a->v.y,a->v.z);
            p=centre;
            for(int pass=0;pass<2;pass++)
                p=spaceAdd(centre,spaceScale(velocity,spaceLength(spaceSub(p,from))/speed));
        }
        SpaceVec d=spaceSub(p,from);
        float range=spaceLength(d);
        float rank=score(a,from,dir,p,range);
        if(rank>best){best=rank;at=p;*target=a->number;}
    }
    return at;
}
static float fieldScore(Actor *a,SpaceVec from,SpaceVec dir,SpaceVec p,float range){
    if(range>8000 || range<320)return 0;
    float alignment=spaceDot(dir,spaceSub(p,from))/range;
    // Prefer armour under the sight over a rifleman at its feet.
    if(alignment>.992f && nativeTankControls(a) && sfContact(from,dir,range,p,292)<=range)
        alignment+=.008f;
    return alignment;
}
static SpaceVec fieldAim(SpaceShip *s){
    return vehicleAim(s->pos,sfHeading(s),4000,0,.992f,fieldScore,-1,&s->target);
}
static void fieldFire(SpaceShip *s){
    SpaceVec side=spaceAdd(spaceScale(spaceRight(s->yaw),cosf(s->bank)),
                           spaceScale(spaceUp(s->yaw,s->pitch),-sinf(s->bank)));
    for(int i=-1;i<=1;i+=2){
        SpaceVec p=spaceAdd(s->pos,spaceAdd(spaceScale(sfHeading(s),300),spaceScale(side,i*105)));
        SpaceVec dir=sfUnit(spaceSub(field.aim,p));
        field.bolt[field.fired++%FIELD_BOLTS]=(SpaceShot){p,spaceScale(dir,320),26,0,-1};
    }
    s->laser=5;
    effectVoice((SoundDef){.id=242,.volume=130,.flags=1},NULL,NULL);
}
static void fieldBolt(int i){
    SpaceShot *b=field.bolt+i;
    SpaceVec dir=sfUnit(b->vel),to=spaceAdd(b->pos,b->vel);
    SVec start=narrow(fieldPoint(b->pos)),end=narrow(fieldPoint(to));
    int wall=findSphereSweepHitFace(&start,&end,0,0,0,3,1);
    Actor *carrier=battleCarrier(),*hit=wall==(int)&carrierWall?carrier:NULL;
    float first=wall?spaceLength(spaceSub(fieldVec(fxPoint(nativeContact)),b->pos)):321;
    for(ListNode *n=actors.first;n;n=n->next){
        Actor *a=(Actor*)(n+1);
        if(a==carrier || !slingEnemy(a) || fabsf(a->at.x-b->pos.x)>900 || fabsf(a->at.y-b->pos.y)>900)continue;
        float radius=nativeTankControls(a)?292:fmaxf(88,a->body->radius);
        float d=sfContact(b->pos,dir,320,fieldVec(slingHull(a)),radius);
        if(d<first){first=d;hit=a;}
    }
    b->life--;
    if(!wall && !hit){b->pos=to;return;}
    b->life=0;
    SVec at=narrow(fieldPoint(spaceAdd(b->pos,spaceScale(dir,first))));
    spawnImpactEffectAtPoint(0,&at,0);
    spawnImpactEffectAtPoint(0,&at,8);
    if(!hit || !slingEnemy(hit))return;
    Body *by=field.impact+i;
    *by=(Body){.x=at.x,.y=at.y,.z=at.z,.what=BODY_SHOT,.side=BODY_PLAYER,
               .weapon=shotKinds[SHOT_THERMAL].how,.halo=-1,.kind=BODY_BALL};
    int damage=fieldHit(hit,by);
    if(damage>0){
        field.hits++;
        if(hit->health<=0)field.kills++;
        if(field.trace)printf("Fighter hit %u actor %d damage %d hp %d\n",ticks+1,hit->number,damage,hit->health);
    }
}
static void fieldCombat(void){
    if(!field.fired)return;
    for(int i=0;i<FIELD_BOLTS;i++)if(field.bolt[i].life)fieldBolt(i);
    /* A pilot who destroyed all three targets needn't mark an empty
       battlefield. Leave the existing victory actions and timing in charge. */
    if(!field.kills || !mission.on || mission.groups!=3)return;
    for(int i=0;i<3;i++){
        MissionGroup *g=mission.group+i;
        if(g->order==ORDER_NONE || g->count!=1 ||
           (g->ids[0]!=17 && g->ids[0]!=259 && g->ids[0]!=260) ||
           !missionMet(&(MissionCondition){.type=WHEN_DEAD,.index=i},D_8007A7A8))return;
    }
    // BATTLE.MIS needs only the carrier order. Marking both tanks would
    // also issue the intermediate "Mark the carrier" objective on victory.
    for(int i=0;i<3;i++)
        if(mission.group[i].ids[0]==17)mission.group[i].order=ORDER_MARKED;
}

static int rideReady(Player *p,SpaceVec seat){
    return p->state==STATE_STAND && !p->dead && p->mode==PLAYER_PLAYS &&
           !D_800B84F4.on && !p->action && p->who==OBI_WAN && fabsf(p->at.z-seat.z)<=230;
}
static void rideBoard(Player *p,int hideBody){
    if(hideBody){p->body->what=0;p->body->flags&=~BODY_THERE;}
    p->speed=p->turns=p->moves=p->up=p->fallen=0;
    p->pushed=p->carried=p->step=p->body->push=(SVec){0};
    p->hero.under=(FaceHit){0};
    memset(&saber,0,sizeof saber);
    resetMouse();
}
static void rideExit(Player *p,SVec exit){
    p->at=p->to=exit;
    findGroundFaceAtPoint(&p->at,&p->hero.under);
    p->body->flags|=BODY_THERE;p->body->what=BODY_PLAYER;
    resetMouse();
}
static void rideCamera(Player *p,float bearing,float tilt){
    p->angles.y=p->around=lroundf(-bearing*651.89865f)&4095;
    commitPlayerBodyTransform();
    setCameraTarget(&p->hero.under,&p->at,p->around,0);
    yaw=bearing;pitch=tilt;
    D_80086814&=ACTION_USE;
    D_80086374=stickX=stickY=0;
}
static void rideEngine(s16 *channel,double *rate,int tone,int volume,double speed){
    if(*channel<0 && effectVoice((SoundDef){.id=tone,.volume=volume,.flags=1|SND_LOOPS},channel,NULL)>=0)
        *rate=voices[*channel].step;
    if(*channel>=0)voices[*channel].step=*rate*speed;
}
static int fieldPilot(Player *p,int use,int buttons){
    if(!field.ready)return 0;
    SpaceShip *s=&field.ship;
    int before=s->mode;
    if(before==SPACE_FOOT){
        if(!use || (restoring && !(buttons&BUTTON_SELECT)) || !rideReady(p,s->pos))return 0;
        float distance=hypotf(p->at.x-s->pos.x,p->at.y-s->pos.y);
        if(distance>520)return 0;
        if(!restoring)for(int i=0;i<4;i++)
            if(slingInReach(&slings[i],p,distance))return 0;
        // Older saves could use a sling near this spot. Only a successful
        // boarding in a new recording sets this previously unused bit.
        if(recording && !restoring)inputs[ticks].buttons|=BUTTON_SELECT;
        s->mode=SPACE_PARKED;
        rideBoard(p,1);
    }else if(before==SPACE_PARKED){
        SVec exit;
        if(use && fieldExit(s,&exit)){
            s->mode=SPACE_FOOT;
            rideExit(p,exit);
        }else if(buttons&BUTTON_UP)fieldLift(s);
    }else if(before==SPACE_FLYING){
        SpaceInput in={stickX/4096,stickY/4096,buttons&BUTTON_UP?100:buttons&BUTTON_DOWN?-100:0,
                       D_80086814&ACTION_JUMP?SPACE_BOOST:0};
        if(use)field.approaches=0;
        if(!use || !fieldApproach(s)){
            fieldFly(s,in);
            field.aim=fieldAim(s);
            if(s->laser)s->laser--;
            if((D_80086814&ACTION_ATTACK) && !s->laser)fieldFire(s);
        }
    }else if(before==SPACE_LANDING && (D_80086814&ACTION_JUMP)){
        fieldLift(s);
    }else fieldTransition(s);
    if(s->mode==SPACE_FLYING && before!=s->mode)field.aim=fieldAim(s);
    if(spaceAboard(s))stopSoundChannel(field.engine);
    else{
        /* GARDEN tones 308 and 242 contain the same samples as the
           FEDSHIP engine (117) and starfighter cannons (218). */
        rideEngine(&field.engine,&field.rate,308,55,.72+.085*s->speed);
    }
    if(fieldAboard())p->at=p->to=narrow(fieldPoint(s->pos));
    rideCamera(p,s->yaw,-.29f);
    if(field.trace && (s->mode!=before || !(ticks%15)))
        printf("Fighter %u mode %d pos %d %d %d yaw %.3f pitch %.3f speed %.2f shots %u hits %u kills %u\n",
               ticks+1,s->mode,p->at.x,p->at.y,p->at.z,s->yaw,s->pitch,s->speed,field.fired,field.hits,field.kills);
    return 1;
}
static void fieldView(void){
    const SpaceShip *s=&field.ship;
    yaw=s->yaw;
    float angle=s->pitch-.16f;
    pitch=angle-.065f;
    SpaceVec arm=spaceAdd(spaceScale(spaceForward(yaw,angle),-1340-70*s->boost),
                          spaceScale(spaceUp(yaw,angle),385));
    eye=fieldPoint(spaceAdd(s->pos,arm));
    int ground=fieldFloor(lroundf(eye.x),lroundf(eye.y));
    if(ground && eye.z<ground+190){
        eye.z=ground+190;
        pitch=atan2f(s->pos.z-eye.z,hypotf(arm.x,arm.y))+.215f;
    }
}
static void fieldHud(int w,int h){
    const SpaceShip *s=&field.ship;
    if(s->mode!=SPACE_FLYING || mission.cameraTime)return;
    int width=hudWidth(w,h);
    SpaceView view={fieldVec(eye),spaceRight(yaw),spaceUp(yaw,pitch),spaceForward(yaw,pitch),192};
    float x,y;
    hudBegin(width);
    if(spaceProject(&view,field.aim,width,&x,&y)){
        spaceBrackets(x,y,5,h/240.f,s->target<0?HUD_ICE:HUD_FIRE);
        hudBlip(x,y,.85f,HUD_GOLD);
    }
    hudEnd();
}
/* From altitude the edge of the hills in field.py is visible. Mirror the
   outer eight rows of turf out to the fog, keeping the exact ridge seam.
   Only the view extends: movement, terrain queries and saves are unchanged. */
static int fieldRow(Vec p){
    return (int)fminf(10240-fabsf(p.x+3072),8192-fabsf(p.y+10240))/256;
}
static void fieldHills(void){
    glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_TEXTURE_BIT);
    glDisable(GL_CULL_FACE);glDisable(GL_BLEND);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,terrainDraw.texture);
    glColor3f(1,1,1);
    if(!field.hills){
        field.hills=glGenLists(1);
        if(field.hills)glNewList(field.hills,GL_COMPILE);
        glBegin(GL_TRIANGLES);
        for(unsigned i=0;i<fixedVertices;i+=3){
            Face *face=contacts[i/3].kind;
            if(!face || face->flags!=0x28000000u)continue;
            if(fieldRow(mesh[i].p)>=8 && fieldRow(mesh[i+1].p)>=8 && fieldRow(mesh[i+2].p)>=8)continue;
            for(int j=0;j<3;j++){
                Vertex a=mesh[i+j];
                float n=fieldRow(a.p),d=n*(300+145*n);
                float x=(a.p.x+3072)*(10240+d)/(10240-256*n)-3072;
                float y=(a.p.y+10240)*(8192+d)/(8192-256*n)-10240;
                float z=a.p.z+fminf(1,n*.25f)*(510*sinf(x*.00065f)*cosf(y*.0008f)-280);
                glTexCoord2f(a.u,a.v);glVertex3f(x,y,z);
            }
        }
        glEnd();
        if(field.hills)glEndList();
    }
    if(field.hills)glCallList(field.hills);
    glPopAttrib();
}
static void fieldDraw(void){
    const SpaceShip *s=&field.ship;
    spaceHullState();
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
    glPushMatrix();
    spaceShipPose(s);
    glScalef(FIELD_SCALE,FIELD_SCALE,FIELD_SCALE);
    spaceHull(0,0);
    glDisable(GL_ALPHA_TEST);glDisable(GL_TEXTURE_2D);
    glShadeModel(GL_SMOOTH);
    glDepthMask(GL_FALSE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    if(!spaceAboard(s))spaceJets(s,0,ticks,30);
    glPopMatrix();
    SpaceVec right=spaceRight(yaw),up=spaceUp(yaw,pitch);
    glPushMatrix();
    glScalef(12,12,12);
    for(int i=0;i<FIELD_BOLTS;i++)if(field.bolt[i].life){
        SpaceShot shot=field.bolt[i];
        shot.pos=spaceScale(shot.pos,1.f/12);
        spaceOrdnance(&shot,right,up,spaceLength(spaceSub(shot.pos,spaceScale(fieldVec(eye),1.f/12))));
    }
    glPopMatrix();
    glPopAttrib();
}
#endif
