#ifndef NATIVE_SPACE_ASSAULT_HUD_H
#define NATIVE_SPACE_ASSAULT_HUD_H

static const char *const spaceParts[]={"Shields","Reactor","Missiles"};

/* The same three colours mark the landing deck, the passages and each
   ship's live systems. A flashing name means the fuse is running. */
static void spaceDamageReport(const SpaceMatch *m,int width){
    int team=sortie.seat&1;
    for(int side=0;side<2;side++){
        int base=team^side;
        int left=side?width-128:12;
        for(int j=0;j<SPACE_PORT;j++){
            const SpaceSystem *q=&m->system[base][j];
            int x=left+40*j;
            unsigned ink=q->charge && m->tick%10<5?HUD_FIRE:q->hp?HUD_ICE:0x9a9694;
            hudLabel(spaceParts[j],x+18,36,0,36,FONT_SMALL,ink);
            hudInk(0x0d1929);glRecti(x,37,x+36,40);
            hudInk(q->hp?daPath[j]:0x70332a);
            glRecti(x+1,38,x+1+(q->hp?((34*q->hp+99)/100):34),39);
            if(!q->hp){hudInk(HUD_FIRE);glRecti(x,31,x+36,32);}
        }
        int t=m->breach[base];
        if(t){
            char text[48];
            const SpaceShip *p=m->ship+sortie.seat;
            int aboard=p->hp && !spaceFlying(p) && p->base==base;
            snprintf(text,sizeof text,"%s  %d s",aboard?"Evacuate":side?"Enemy ship":"Home ship",
                     (t+SPACE_HZ-1)/SPACE_HZ);
            hudLabel(text,side?width-12:left,54,side?1:-1,116,FONT_SMALL,aboard?HUD_FIRE:HUD_GOLD);
        }
    }
}

/* The flight line is at the bottom of the plan, engineering at the top.
   Draw the same wall footprints used for sight and movement. */
static void spaceDeckPlan(const SpaceMatch *m,const SpaceShip *p){
    int base=p->base;
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0,.025f,.08f,.77f);glRecti(10,164,72,230);
    glDisable(GL_BLEND);
    glPushMatrix();
    glTranslatef(41,226,0);glScalef(.32f,-.32f,1);
    hudInk(0x92aec4);
    for(int i=0;i<SPACE_WALLS;i++){
        SpaceDeckBox b=spaceDeckWalls[i];
        if(!b.lo.z)glRectf(b.lo.x,b.lo.y,b.hi.x,b.hi.y);
    }
    hudInk(HUD_BLUE);glRectf(-80,-1,80,1);
    for(int i=0;i<SPACE_PORT;i++){
        SpaceVec at=spacePart(i);
        const SpaceSystem *q=&m->system[base][i];
        hudBlip(at.x,at.y,q->charge && m->tick%10<5?10:7,q->hp?daPath[i]:0x7c7f87);
    }
    for(int i=0;i<SPACE_SEATS;i++){
        const SpaceShip *s=m->ship+i;
        if(!s->hp || s->base!=base || (!spaceAboard(s) && s->mode!=SPACE_LANDING))continue;
        SpaceVec at=spacePad(s->pad);
        hudInk(i==sortie.seat?HUD_GOLD:s->mode==SPACE_LANDING?HUD_FIRE:0x546882);
        glRectf(at.x-5,at.y-8,at.x+5,at.y+8);
        if(s->mode!=SPACE_FOOT || i==sortie.seat)continue;
        at=spaceLocal(base,s->pos);
        hudBlip(at.x,at.y,4,(i^sortie.seat)&1?HUD_FIRE:HUD_BLUE);
    }
    SpaceVec here=spaceLocal(base,p->pos);
    glTranslatef(here.x,here.y,0);
    glRotatef((spaceInward(base)-p->yaw)*57.29578f,0,0,1);
    hudInk(HUD_GOLD);
    glBegin(GL_TRIANGLES);
    glVertex2i(0,12);glVertex2i(-7,-6);glVertex2i(7,-6);
    glEnd();
    glPopMatrix();
}

static void spaceFootScope(const SpaceMatch *m,const SpaceView *v,const SpaceShip *p,
                           int width,float scale){
    int base=p->base;
    SpaceVec eye=spaceLocal(base,p->pos);eye.z+=1.3f;
    SpaceVec d=spaceDeckDir(base,sfHeading(p));
    float ray=fminf(125,sbDeckRay(m,base,eye,d,125,0)),x,y;
    for(int i=0;i<SPACE_PORT;i++)
        ray=fminf(ray,sfContact(eye,d,ray,spacePart(i),2.8f));
    SpaceVec at=spaceWorld(base,spaceAdd(eye,spaceScale(d,fmaxf(.5f,ray))));
    if(spaceProject(v,at,width,&x,&y)){
        spaceBrackets(x,y,sortie.focus?3:5,scale,HUD_ICE);
        hudBlip(x,y,.8f,HUD_GOLD);
    }
    /* Use the same line of sight as the hand blaster. */
    for(int i=0;i<SPACE_SEATS+SPACE_GUARDS;i++){
        if(i<SPACE_SEATS){
            const SpaceShip *s=m->ship+i;
            if(i==sortie.seat || s->mode!=SPACE_FOOT || !s->hp || s->base!=base)continue;
            at=spaceLocal(base,s->pos);
        }else{
            if(base==(sortie.seat&1) || !m->guard[base][i-SPACE_SEATS].hp)continue;
            at=spaceWatch(i-SPACE_SEATS,m->tick);
        }
        at.z=1.2f;
        if(sbRange(eye,at)>60 || !sbClear(m,base,eye,at))continue;
        at.z=2.28f;
        if(spaceProject(v,spaceWorld(base,at),width,&x,&y))
            hudBlip(x,y,1.5f,i<SPACE_SEATS && !((i^sortie.seat)&1)?HUD_BLUE:HUD_FIRE);
    }
}

static void spaceDeckPrompt(const SpaceMatch *m,const SpaceShip *p,int width){
    int base=p->base,hostile=base!=(sortie.seat&1);
    int j=sbAtSystem(p);
    const char *use=spacePadPrompts()?"X":"E";
    char text[64];
    int charge=-1,active=0;
    SpaceVec here=spaceLocal(base,p->pos);
    for(int i=0;i<SPACE_PORT;i++){
        const SpaceSystem *q=&m->system[base][i];
        if(q->charge){
            /* A nearby fuse takes priority over a shorter one two rooms away. */
            if(sbRange(here,spacePart(i))<10)charge=i;
            else if(charge<0 || (sbRange(here,spacePart(charge))>=10 &&
                    q->charge<m->system[base][charge].charge))charge=i;
        }
        if(q->hp && !q->charge)active++;
    }
    if(sbAtFighter(p))snprintf(text,sizeof text,"%s  Board fighter",use);
    else if(j>=0 && m->system[base][j].hp && !m->system[base][j].charge && hostile)
        snprintf(text,sizeof text,"%s  Plant charge",use);
    else if(j>=0 && m->system[base][j].charge && !hostile)
        snprintf(text,sizeof text,"%s  Disarm charge",use);
    else if(charge>=0 && !hostile)strcpy(text,"Disarm the charge");
    else if(charge>=0 && sbRange(here,spacePart(charge))<10)
        strcpy(text,"Get clear!");
    else if(!active || m->breach[base])strcpy(text,"Return to your fighter");
    else if(hostile)strcpy(text,"Destroy the systems");
    else strcpy(text,"Defend engineering");
    int room=min(width-196,width/2-12);
    hudLabel(text,width/2,223,0,room,FONT_SMALL,HUD_GOLD);
    if(charge>=0){
        int t=m->system[base][charge].charge;
        snprintf(text,sizeof text,"%s  %d s",spaceParts[charge],(t+SPACE_HZ-1)/SPACE_HZ);
        hudLabel(text,width/2,207,0,room,FONT_SMALL,HUD_FIRE);
    }else if(j>=0){
        snprintf(text,sizeof text,"%s  %d%%",spaceParts[j],m->system[base][j].hp);
        hudLabel(text,width/2,207,0,room,FONT_SMALL,daPath[j]);
    }
}

typedef struct {int x,y;} SpaceCaption;
static int spaceGateRow(SpaceCaption tag,SpaceLock lock,SpaceCaption other){
    int overLock=lock.bottom && abs(tag.x-lock.x)<(SPACE_GATE_TEXT+SPACE_TARGET_TEXT)/2+4;
    int overBay=other.y && abs(tag.x-other.x)<SPACE_GATE_TEXT+4;
    /* Nearest free baseline between the evacuation timers and Land.
       The lock can exclude at most 70 rows and the other bay 31 of 107. */
    int best=0;
    for(int row=68;row<=174;row++){
        if(overLock && row>=lock.top-3 && row<=lock.bottom+12)continue;
        if(overBay && abs(row-other.y)<16)continue;
        if(!best || abs(row-tag.y)<abs(best-tag.y))best=row;
        if(row>=tag.y)break;
    }
    return best;
}
static SpaceCaption spaceGateCaption(int width,float x,float y,float r,SpaceLock lock,SpaceCaption other){
    int side=x<width*.5f?-1:1;
    float offset=fmaxf(r+5,34-fabsf(x-width*.5f))+SPACE_GATE_TEXT/2;
    SpaceCaption tag={(int)(x+side*offset),(int)y+4};
    int margin=12+SPACE_GATE_TEXT/2;
    if(tag.x<margin || tag.x>width-margin){
        tag.x=max(margin,min((int)x,width-margin));
        tag.y=(int)(y-r-4);
        if(tag.y<68)tag.y=(int)(y+r+13);
    }
    int row=spaceGateRow(tag,lock,other);
    /* When the bay is straight ahead either side of the sights works.
       Prefer the unobstructed side to writing across the fighter below. */
    if(row!=tag.y && fabsf(x-width*.5f)+r<29){
        SpaceCaption opposite={width-tag.x,tag.y};
        if(spaceGateRow(opposite,lock,other)==tag.y)return opposite;
    }
    tag.y=row;
    return tag;
}
static void spaceApproachHud(const SpaceMatch *m,const SpaceView *v,const SpaceShip *p,
                             int width,float scale,SpaceLock lock){
    int team=sortie.seat&1,bay=sbApproach(p);
    SpaceCaption other={0};
    for(int side=0;side<2;side++){
        if(sortie.story && side!=(m->breach[1]?0:1))continue;
        int base=team^side;
        SpaceVec gate=spaceWorld(base,scV(0,-2,19));
        if(sortie.story && side)gate=spaceWorld(base,controlCore);
        SpaceVec delta=spaceSub(gate,p->pos);
        float distance=spaceLength(delta),x,y;
        unsigned ink=side?HUD_GOLD:HUD_BLUE;
        if(spaceProject(v,gate,width,&x,&y) && y>62 && y<177){
            if(!sortie.story || !m->system[1][SPACE_SCREEN].hp){
                float r=fminf(22,fmaxf(7,5400/(distance+1)));
                spaceBrackets(x,y,r,scale,ink);
                char title[32];
                snprintf(title,sizeof title,"%s  %.0f m",side?(sortie.story?"Reactor":"Enemy"):"Home",distance);
                other=spaceGateCaption(width,x,y,r,lock,other);
                hudLabel(title,other.x,other.y,0,SPACE_GATE_TEXT,FONT_SMALL,ink);
            }
        }else if(sortie.story || (side && bay<0)){
            /* The gold pointer locates the enemy bay even behind the pilot. */
            float dx=spaceDot(delta,v->right),dy=-spaceDot(delta,v->up);
            float a=atan2f(dy,dx);
            glPushMatrix();glTranslatef(width*.5f,120,0);glRotatef(a*57.29578f,0,0,1);
            hudInk(ink);glBegin(GL_TRIANGLES);
            glVertex2i(78,0);glVertex2i(70,-4);glVertex2i(70,4);
            glEnd();glPopMatrix();
        }
        if(!side)continue;
        for(int part=SPACE_PORT;part<SPACE_SYSTEMS;part++){
            if(!m->system[base][part].hp)continue;
            SpaceVec gun=spaceWorld(base,spacePart(part)),d=spaceSub(gun,p->pos);
            float range=spaceLength(d);
            if((sortie.story || range<915) && spaceProject(v,gun,width,&x,&y) &&
               sfCover(m,p->pos,sfUnit(d),range,0)>range)
                spaceBrackets(x,y,fminf(13,4+900/(range+1)),scale,range<915?HUD_FIRE:HUD_GOLD);
        }
    }
    if(sortie.story)return;
    if(bay>=0){
        const char *msg=sbLand(m,p)<0?"Hangar full":
                        (p->held&SPACE_USE_HELD)?(spacePadPrompts()?"Tap X again":"Tap E again"):
                        spacePadPrompts()?"X  Land":"E  Land";
        hudLabel(msg,width/2,195,0,width-210,FONT_BIG,HUD_GOLD);
    }else if(sbAligned(p,820)>=0){
        hudLabel("Line up with hangar",width/2,195,0,width-210,FONT_SMALL,HUD_ICE);
    }
}

static void spaceDeckHud(const SpaceMatch *m,const SpaceView *v,const SpaceShip *p,
                         int width,float scale){
    int right=width-12;
    if(p->mode==SPACE_FOOT){
        spaceFootScope(m,v,p,width,scale);
        glPushMatrix();
        glTranslatef(width-82,0,0);
        spaceDeckPlan(m,p);
        glPopMatrix();
        spaceDeckPrompt(m,p,width);
        /* The armed campaign HUD uses a 320 x 240 canvas. Both crews use
           the first level's frame colour and the same 30 Hz warning pulse. */
        glPushMatrix();
        glScalef(width/320.f,1,1);
        drawPlayerHealth(BRIGHT,p->hp,sortie.shownHealth,(m->tick%SPACE_HZ)*4096/SPACE_HZ,D_8007AB1C[0]);
        glPopMatrix();
        return;
    }
    int home=p->base==(sortie.seat&1);
    char text[56];
    snprintf(text,sizeof text,"%s hangar   Pad %02d",home?"Home":"Enemy",p->pad+1);
    hudLabel(text,width/2,184,0,206,FONT_SMALL,HUD_ICE);
    if(p->mode==SPACE_PARKED){
        if(p->held&SPACE_WAIT_RELEASE)strcpy(text,spacePadPrompts()?"Release thrust     X  Exit":"Release thrust     E  Exit");
        else if(sbBusy(m,p->base,p->pad))strcpy(text,"Waiting for launch lane");
        else strcpy(text,spacePadPrompts()?"A  Launch     X  Exit":"W  Launch     E  Exit");
    }else strcpy(text,p->mode==SPACE_LANDING?"Landing":"Launching");
    hudLabel(text,width/2,205,0,194,FONT_BIG,HUD_GOLD);
    spaceMeter(right,224,"Hull",p->hp,p->hp>25?HUD_GREEN:HUD_FIRE);
}
#endif
