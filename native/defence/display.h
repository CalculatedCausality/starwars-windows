#ifndef NATIVE_DEFENCE_DISPLAY_H
#define NATIVE_DEFENCE_DISPLAY_H

/* The planning view is an orthographic projection of the actual deck.
   Keep picking and rendering in the same 1280 x 720 space as Bonus Games. */
enum { TD_MID=470,TD_CENTRE=360,TD_PANEL=940 };
static const float tdSlope=.85f;
static float tdScale(void){return td.match.mode==TD_SHAFT?13.4f:22.f;}
static float tdScreenY(float y){
    return TD_CENTRE-tdScale()*(tdSlope*y+sqrtf(1-tdSlope*tdSlope)*tdZ(&td.match,y));
}
static int tdPick(float x,float y){
    int col=(int)floorf((x-TD_MID)/(3*tdScale())+TD_W*.5f);
    if((unsigned)col>=TD_W || y<59 || y>=668)return -1;
    for(int i=col;i<TD_CELLS;i+=TD_W){
        if(tdFloor(&td.match,i) && y>=tdScreenY(tdY(i)+1.5f) && y<tdScreenY(tdY(i)-1.5f))return i;
    }
    return -1;
}
static int tdRowY(int type){return 110+type*42+(type>=TD_KNIGHT?36:0);}
static int tdOptionY(int row){return 328+row*66;}
static int tdOptions(void){return td.match.phase==TD_LOST?2:3;}
static void tdColour(unsigned c,float alpha){
    glColor4ub(c>>16,c>>8,c,(GLubyte)(255*alpha));
}
static void tdPoint(float x,float y,float lift){
    glVertex3f(x,y,tdZ(&td.match,y)+lift);
}
static SpaceVec tdAbove(float x,float y,float lift){
    return scV(x,y,tdZ(&td.match,y)+lift);
}
static void tdCircle(float x,float y,float radius,unsigned ink,float alpha){
    glBegin(GL_QUAD_STRIP);
    tdColour(ink,alpha);
    for(int j=0;j<=48;j++){
        float t=j*.1308997f;
        for(int k=0;k<2;k++){
            float r=radius-.085f*k;
            tdPoint(x+r*cosf(t),y+r*sinf(t),.048f);
        }
    }
    glEnd();
}
static void tdGrid(const TdMatch *m){
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    if(m->phase==TD_PLAN && m->mode!=TD_GUNS){
        glBegin(GL_LINES);
        tdColour(0xbad8eb,.43f);
        for(int i=0;i<TD_CELLS;i++){
            if(!tdFloor(m,i) || (m->travel && tdBridge(i)>=0))continue;
            float x=tdX(i),y=tdY(i);
            tdPoint(x-1.5f,y-1.5f,.025f);tdPoint(x+1.5f,y-1.5f,.025f);
            tdPoint(x-1.5f,y-1.5f,.025f);tdPoint(x-1.5f,y+1.5f,.025f);
            if(!tdFloor(m,i+TD_W)){
                tdPoint(x-1.5f,y+1.5f,.025f);tdPoint(x+1.5f,y+1.5f,.025f);
            }
            if(i%TD_W==TD_W-1 || !tdFloor(m,i+1)){
                tdPoint(x+1.5f,y-1.5f,.025f);tdPoint(x+1.5f,y+1.5f,.025f);
            }
        }
        glEnd();
        int at=td.cell,type=td.selected,route[TD_CELLS],distance[TD_CELLS];
        const int *next=m->next;
        if(tdFloor(m,at)){
            const TdPost *p=m->post+at;
            int valid=tdPlace(&td.match,at,p->type?p->type:type,0)==TD_OK;
            if(valid && !p->type && tdRoutes(m,at,route,distance))next=route;
            unsigned ink=valid?HUD_GREEN:HUD_FIRE;
            float x=tdX(at),y=tdY(at);
            tdColour(ink,.31f);
            glBegin(GL_QUADS);
            tdPoint(x-1.45f,y-1.45f,.03f);tdPoint(x+1.45f,y-1.45f,.03f);
            tdPoint(x+1.45f,y+1.45f,.03f);tdPoint(x-1.45f,y+1.45f,.03f);
            glEnd();
            if(!tdReserved(m,at)){
                int show=p->type?p->type:type;
                if(show>TD_WALL)tdCircle(x,y,tdRange(show,p->rank),p->type?HUD_BLUE:ink,.72f);
            }
        }
        for(int d=0;d<2 && !m->travel;d++){
            glBegin(GL_TRIANGLES);
            for(int i=tdDoor(m,d);i!=tdCore(m);i=next[i]){
                int j=next[i];
                float dx=(tdX(j)-tdX(i))/3,dy=(tdY(j)-tdY(i))/3;
                float a=(m->tick%45)/45.f+.8f,x=tdX(i)+dx*a,y=tdY(i)+dy*a;
                tdColour(0xffb346,.83f);
                tdPoint(x+.52f*dx,y+.52f*dy,.078f);
                tdPoint(x-.32f*dy,y+.32f*dx,.078f);
                tdPoint(x+.32f*dy,y-.32f*dx,.078f);
            }
            glEnd();
        }
    }
    for(int i=0;i<2;i++)tdCircle(tdGunX(m,i),tdGunY(m),1.38f,m->gun==i?HUD_GOLD:HUD_BLUE,.95f);
    glDepthMask(GL_TRUE);glDisable(GL_BLEND);
}
static void tdModel(int kind,float x,float y,float yaw,int walk,int attack,unsigned tick,float size){
    glPushMatrix();
    glTranslatef(x,y,tdZ(&td.match,y));
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    spaceDeckShade(scV(0,0,0),.74f*size,.8f*size,.79f);
    glDisable(GL_BLEND);glDepthMask(GL_TRUE);
    glTranslatef(0,0,.024f);glRotatef(-57.29578f*yaw,0,0,1);
    glScalef(size,size,size);
    tdCastDraw(kind,walk,attack,tick);
    glPopMatrix();
}
static void tdUnits(const TdMatch *m,int close){
    if(m->mode!=TD_GUNS && m->phase==TD_PLAN && td.cell>=0 && !m->post[td.cell].type &&
       td.selected!=TD_WALL && tdPlace(&td.match,td.cell,td.selected,0)==TD_OK)
        tdModel(tdKit[td.selected].kind,tdX(td.cell),tdY(td.cell),2.8f,0,0,m->tick,1.3f);
    for(int i=0;i<2;i++)if(!td.mounted || m->gun!=i)
        tdModel(TD_TRIPOD,tdGunX(m,i),tdGunY(m),i==m->gun?m->yaw:0,0,0,0,1.6f);
    for(int i=0;i<TD_CELLS;i++){
        const TdPost *p=m->post+i;
        if(!p->type)continue;
        float x=tdX(i),y=tdY(i);
        if(p->type==TD_WALL){
            glPushMatrix();glTranslatef(x,y,tdZ(m,y));
            glRotatef(57.29578f*atanf(tdZ(m,y+.5f)-tdZ(m,y-.5f)),1,0,0);
            tdBarrierDraw();glPopMatrix();
            continue;
        }
        unsigned c=p->jam?HUD_FIRE:p->type==TD_ION?0x8ddcff:p->type==TD_GUN?HUD_GOLD:HUD_GREEN;
        tdCircle(x,y,1.15f,c,1);
        for(int j=0;j<p->rank;j++)tdCircle(x,y,1.32f+j*.14f,c,1);
        float reach=tdJedi(p->type) && p->attack?
            fminf(2.1f,hypotf(p->tx-x,p->ty-y)*.52f)*sinf(p->attack*.2617994f):0;
        tdModel(tdKit[p->type].kind,x+reach*sinf(p->yaw),y+reach*cosf(p->yaw),
                p->yaw,0,p->attack,m->tick,close?1:1.3f);
    }
    for(int i=0;i<TD_CAP;i++){
        const TdEnemy *e=m->enemy+i;
        if(!e->hp)continue;
        if(!castLive(i))tdModel(e->kind,e->x,e->y,e->yaw,!e->stun,tdEnemyAttack(e),m->tick+3*i,close?1:1.21f);
        if(e->kind==TD_MAUL)tdCircle(e->x,e->y,1.18f,HUD_FIRE,1);
    }
}
static void tdBolt(SpaceView view,SpaceVec from,SpaceVec to,SpaceVec colour){
    SpaceVec side=scCross(spaceSub(to,from),spaceSub(view.eye,from));
    float d=spaceLength(side);
    if(d<.0001f)return;
    side=spaceScale(side,.145f/d);
    spaceBeam(to,from,side,colour,1);
    spaceBeam(from,to,side,colour,1);
    side=spaceScale(side,.33f);
    spaceBeam(to,from,side,spaceWhite,.93f);
    spaceGlow(from,view.right,view.up,.46f,colour,.8f);
}
/* The original shot renderer uses hundredths of a metre. A single
   short, fading tail follows each bullet from its current position. */
static SpaceVec tdMainEye(const TdMatch *m){
    return td.mounted?tdEye(m):scV(0,-27,43);
}
static Vec tdEffectEye(SpaceVec p){
    return (Vec){p.x*TD_UNITS,p.y*TD_UNITS,p.z*TD_UNITS};
}
static void tdBeginEffects(SpaceView v){
    eye=tdEffectEye(v.eye);
    fxRight=(Vec){v.right.x,v.right.y,v.right.z};
    fxUp=(Vec){v.up.x,v.up.y,v.up.z};
    fxForward=(Vec){v.forward.x,v.forward.y,v.forward.z};
    glPushMatrix();
    glScalef(1.f/TD_UNITS,1.f/TD_UNITS,1.f/TD_UNITS);
}
static void tdRounds(const TdMatch *m,SpaceView v,int close){
    tdBeginEffects(v);
    castArcs(m,close);
    for(int i=0;i<TD_ROUNDS;i++){
        const TdRound *r=m->round+i;
        if(!r->power || !r->age)continue;
        SpaceVec pos=spaceScale(r->at,TD_UNITS);
        if(r->type==TD_ION){
            spaceGlow(pos,v.right,v.up,36,spacePlumes[0],1);
            spaceGlow(pos,v.right,v.up,14,spaceWhite,1);
            continue;
        }
        Shot shot={.kind=TD_SHOT,.age=r->age,.time=r->age,
                   .at={lroundf(pos.x),lroundf(pos.y),lroundf(pos.z)}};
        shot.matrix.m[1][0]=lroundf(r->dir.x*4096);
        shot.matrix.m[1][1]=lroundf(r->dir.y*4096);
        shot.matrix.m[1][2]=lroundf(r->dir.z*4096);
        fxShot(&shot);
    }
    drawSmoke();
    fxParticles();
    glPopMatrix();
}
static void tdEffects(const TdMatch *m,SpaceView v,int close){
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);glDepthMask(GL_FALSE);
    tdRounds(m,v,close);
    for(int i=0;i<TD_CELLS;i++){
        const TdPost *p=m->post+i;
        if(p->attack>9 && (p->type==TD_MARKSMAN || p->type==TD_CAPTAIN))
            tdBolt(v,tdAbove(tdX(i),tdY(i),1.37f),tdAbove(p->tx,p->ty,1.1f),scV(.18f,1,.38f));
        if(p->jam)spaceGlow(tdAbove(tdX(i),tdY(i),1.4f),v.right,v.up,.8f,spaceFirelight,.55f);
    }
    for(int i=0;i<TD_CAP;i++){
        const TdEnemy *e=m->enemy+i;
        if(!e->hp)continue;
        SpaceVec at=tdAbove(e->x,e->y,1.1f);
        if(e->kind==TD_HEAVY && e->attack>62)tdBolt(v,at,tdAbove(e->tx,e->ty,1.25f),spacePlumes[1]);
        if(e->shield || e->slow){
            spaceGlow(at,v.right,v.up,1.6f,spacePlumes[0],.42f);
            glBegin(GL_LINE_LOOP);
            glColor4f(.38f,.71f,1,.72f);
            for(int j=0;j<32;j++){
                float t=j*.19634954f;
                spaceVertex(spaceAdd(at,spaceAdd(spaceScale(v.right,1.25f*cosf(t)),
                                                  spaceScale(v.up,1.25f*sinf(t)))));
            }
            glEnd();
        }
    }
    for(int i=0;i<32;i++){
        const TdSpark *s=m->spark+i;
        if(!s->life)continue;
        SpaceVec a=tdAbove(s->x,s->y,1.2f),colour=s->parry?spacePlumes[1]:spaceFirelight;
        float f=s->life/6.f;
        spaceGlow(a,v.right,v.up,1.2f*f,colour,1);
        spaceGlow(a,v.right,v.up,.88f*f,spaceWhite,1);
        for(int k=0;k<7;k++){
            float t=2.4f*k+i;
            SpaceVec r=spaceAdd(spaceScale(v.right,cosf(t)),spaceScale(v.up,sinf(t)));
            SpaceVec b=spaceAdd(a,spaceScale(r,(1.25f-f)*1.3f));
            spaceBeam(b,a,spaceScale(k&1?v.up:v.right,.09f),colour,f);
        }
    }
    glDepthMask(GL_TRUE);glDisable(GL_BLEND);
}
static const TdEnemy *tdWatch(const TdMatch *m){
    const TdEnemy *best=NULL;
    for(int i=0;i<TD_CAP;i++){
        const TdEnemy *e=m->enemy+i;
        if(!e->hp)continue;
        if(e->kind==TD_MAUL)return e;
        if(!best || m->distance[e->next]<m->distance[best->next])best=e;
    }
    return best;
}
static void tdRoom(const TdMatch *m,const TdEnemy *watch){
    int close=td.mounted || watch;
    float pitch=watch?-.46f:td.mounted?m->pitch:-asinf(tdSlope);
    float yaw=watch?.42f:td.mounted?m->yaw:0;
    SpaceView v={tdMainEye(m),
                 spaceRight(yaw),spaceUp(yaw,pitch),spaceForward(yaw,pitch),td.focus?310:195};
    if(watch){
        if(watch->x< -15){
            v.forward.x=-v.forward.x;v.up.x=-v.up.x;v.right.y=-v.right.y;
        }
        v.eye=spaceSub(tdAbove(watch->x,watch->y,1.08f),spaceScale(v.forward,5.1f));
    }
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);glDisable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);
    glDisable(GL_BLEND);glShadeModel(GL_SMOOTH);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    if(close){
        float t=watch?.043f:12.f/v.focal,r=t*(watch?1.4f:16.f/9);
        glFrustum(-r,r,-t,t,.1f,m->mode==TD_SHAFT?220:100);
    }else glOrtho(-TD_MID,1280-TD_MID,TD_CENTRE-720,TD_CENTRE,-2000,2000);
    glMatrixMode(GL_MODELVIEW);
    GLfloat view[]={v.right.x,v.up.x,-v.forward.x,0,v.right.y,v.up.y,-v.forward.y,0,
                    v.right.z,v.up.z,-v.forward.z,0,0,0,0,1};
    glLoadMatrixf(view);
    if(close)glTranslatef(-v.eye.x,-v.eye.y,-v.eye.z);
    else glScalef(tdScale(),tdScale(),tdScale());
    if(m->mode==TD_SHAFT)tdShaftDraw(m,close,v,yaw,pitch);
    else tdHangarDraw(m->tick,close);
    if(!close)tdGrid(m);
    tdUnits(m,close);
    tdDrawDebris(m,close);
    // On the flat planning map a pixel has the same width in every lane.
    if(!close)fxOrthoPixel=TD_UNITS/tdScale();
    tdEffects(m,v,close);
    fxOrthoPixel=0;
    if(td.mounted){
        /* The weapon sits in front of the camera. Use the same mesh as
           both gun positions, with an independent close clipping plane. */
        glClear(GL_DEPTH_BUFFER_BIT);
        glLoadIdentity();glRotatef(-90,1,0,0);
        glTranslatef(tdGunOffset.x,tdGunOffset.y,tdGunOffset.z);
        tdCastDraw(TD_TRIPOD,0,m->fire?8+m->fire:0,0);
    }
}

static void tdShade(int x,int y,int right,int bottom,float alpha){
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    tdColour(0x050d1c,alpha);glRecti(x,y,right,bottom);glDisable(GL_BLEND);
}
static void tdLabel(const char *text,int x,int y,int room,unsigned ink){
    frontLine(text,x,y,2.35f,2.1f,room,FONT_SMALL,ink);
}
static void tdChoice(const char *text,int mid,int y,int width,int on){
    if(on)frontPicture(7,mid-width/2,y-23,width,46,0,10);
    frontLine(text,mid,y,2.33f,1.87f,width-12,FONT_BIG,on?HUD_GOLD:HUD_ICE);
}
static const char *tdReason(const TdMatch *m,int result){
    static const char *const errors[]={NULL,"Keep the doors and core clear","Post occupied",
        "Refund the old post to move them","Leave a path from both doors","More credits needed",
        "Wait until the break","Fully upgraded"};
    if(result==TD_RESERVED && m->mode==TD_SHAFT && td.cell>=0 && tdBridge(td.cell)>=0)
        return "Keep the moving bridge clear";
    return errors[result];
}
static const char *tdAdvice(const TdMatch *m){
    static const char *const roles[]={"","Turn droids into a firing lane","Fires at the front of the line",
        "Slows groups and strips shields","Strikes quickly at close range","Stuns nearby droids with a sweep",
        "Pierces shields at long range","Fires rapid bursts"};
    if(td.cell<0 || m->phase!=TD_PLAN)return roles[td.selected];
    const TdPost *p=m->post+td.cell;
    if(p->type){
        static char line[64];
        int cost=tdCost(p);
        if(cost)snprintf(line,sizeof line,"%s   Upgrade %d   Refund %d",tdKit[p->type].name,cost,p->paid);
        else snprintf(line,sizeof line,"%s    Refund %d",tdKit[p->type].name,p->paid);
        return line;
    }
    int result=tdPlace(&td.match,td.cell,td.selected,0);
    return result?tdReason(m,result):roles[td.selected];
}
static void tdPanel(const TdMatch *m){
    char text[72];
    int mid=(TD_PANEL+1280)/2;
    tdShade(TD_PANEL,0,1280,720,.97f);
    frontLine(m->mode==TD_GUNS?"Hangar guns":m->mode==TD_SHAFT?"Generator catwalks":"Lower hangar",
              mid,37,2.8f,2.5f,308,FONT_BIG,HUD_GOLD);
    if(m->mode==TD_GUNS){
        tdLabel("Hold the lower deck",mid,127,300,HUD_BLUE);
        tdLabel("Stop the droids before they",mid,187,298,HUD_ICE);
        tdLabel("reach the generator.",mid,217,298,HUD_ICE);
        tdChoice("Left gun",mid,306,288,!m->gun);
        tdChoice("Right gun",mid,362,288,m->gun);
        tdLabel("Mouse or arrows to aim",mid,452,286,HUD_BLUE);
        tdLabel("Left click or Ctrl to fire",mid,484,286,HUD_BLUE);
        tdLabel("Tab to switch guns",mid,516,286,HUD_BLUE);
        tdChoice("E   Mount gun",mid,615,286,1);
        tdLabel("Esc   Back",mid,681,280,HUD_ICE);
        return;
    }
    snprintf(text,sizeof text,"%d credits",m->credits);
    tdLabel(text,mid,79,300,HUD_GOLD);
    if(m->phase==TD_WAVE){
        const TdEnemy *e=tdWatch(m);
        static const char *const names[]={"Battle droid","Runner","Droideka","Heavy gunner","Darth Maul"};
        tdLabel(e?names[e->kind]:"Watching the bays",mid,359,296,e?HUD_GOLD:HUD_BLUE);
        if(e){
            hudInk(0x283446);glRecti(965,382,1255,388);
            hudInk(e->shield?HUD_BLUE:HUD_FIRE);glRecti(965,382,965+290*e->hp/e->maxHp,388);
        }
        for(int i=TD_KNIGHT;i<=TD_CAPTAIN;i++){
            int post=tdHeroAt(m,i),y=425+(i-TD_KNIGHT)*34;
            if(post<0)continue;
            const TdPost *p=m->post+post;
            tdLabel(tdKit[i].name,1034,y,144,HUD_ICE);
            tdLabel(p->jam?"Stunned":p->attack?"Attacking":"Ready",1185,y,139,
                    p->jam?HUD_FIRE:p->attack?HUD_GREEN:HUD_BLUE);
        }
    }else{
        tdLabel("Build",mid,115,300,HUD_BLUE);
        tdLabel("Enlist",mid,274,300,HUD_BLUE);
        for(int i=1;i<TD_TYPES;i++){
            int y=tdRowY(i),active=td.selected==i;
            int placed=i>=TD_KNIGHT && tdHeroAt(m,i)>=0;
            unsigned ink=active?HUD_GOLD:placed?HUD_GREEN:m->credits<tdKit[i].price?0x9fa9bb:HUD_ICE;
            if(active)frontPicture(7,954,y-20,312,40,0,10);
            snprintf(text,sizeof text,"%d",i);
            tdLabel(text,979,y,22,HUD_BLUE);
            tdLabel(tdKit[i].name,1087,y,183,ink);
            snprintf(text,sizeof text,"%d",tdKit[i].price);
            tdLabel(placed?"Posted":text,1223,y,68,ink);
        }
        tdLabel(tdAdvice(m),mid,500,314,HUD_GOLD);
    }
    if(m->phase==TD_PLAN){
        snprintf(text,sizeof text,"Space   Start wave %u",m->wave+1);
        tdChoice(text,mid,566,307,1);
    }else{
        snprintf(text,sizeof text,"%d attackers left",m->alive+m->left);
        tdLabel(text,mid,566,307,HUD_FIRE);
    }
    tdChoice("E   Man a gun",mid,623,307,0);
    tdLabel("Esc   Pause",mid,683,294,HUD_BLUE);
}
static void tdOverlay(const TdMatch *m){
    char text[80];
    int room=td.mounted?1280:TD_PANEL;
    tdShade(0,0,room,59,.86f);
    snprintf(text,sizeof text,"%s %u",m->phase==TD_PLAN?"Next wave":"Wave",m->wave+(m->phase==TD_PLAN));
    frontLine(text,113,29,2.55f,2,204,FONT_BIG,HUD_GOLD);
    snprintf(text,sizeof text,"Generator   %d%%",m->core);
    tdLabel(text,room/2-35,30,242,m->core<30?HUD_FIRE:HUD_ICE);
    const TdEnemy *watch=tdWatch(m);
    int boss=m->phase==TD_PLAN?tdBoss(m->wave+1):watch && watch->kind==TD_MAUL;
    snprintf(text,sizeof text,"Kills   %u",m->kills);
    tdLabel(boss?"Darth Maul":text,room-122,30,220,boss?HUD_FIRE:HUD_BLUE);
    if(td.mounted){
        unsigned ink=tdSight(m)>=0?HUD_FIRE:HUD_ICE;
        for(int i=0;i<2;i++){
            int pad=i?0:1;
            hudInk(i?ink:0x061524);
            for(int side=-1;side<=1;side+=2){
                int x=640+side*17,y=360+side*17;
                glRecti(x-6-pad,359-pad,x+6+pad,361+pad);
                glRecti(639-pad,y-6-pad,641+pad,y+6+pad);
            }
        }
        hudInk(ink);glRecti(638,358,642,362);
        tdShade(0,667,1280,720,.75f);
        tdLabel(m->gun?"Right gun":"Left gun",118,694,208,HUD_GOLD);
        tdLabel("Tab   Switch guns       Right click   Focus",635,694,608,HUD_ICE);
        tdLabel(m->mode==TD_GUNS?"E   Pause":"E   View deck",1130,694,258,HUD_ICE);
    }else{
        tdPanel(m);
        tdShade(0,668,TD_PANEL,720,.89f);
        const char *help=m->mode==TD_GUNS?"Select a gun to begin":
            m->phase==TD_WAVE?"Defences will fire on their own. Man a gun to help.":
            "Left click   Place or upgrade        Right click   Refund";
        int bridge=m->mode==TD_SHAFT && m->phase==TD_PLAN;
        tdLabel(td.message?td.message:help,bridge?307:TD_MID,694,bridge?588:896,td.message?HUD_FIRE:HUD_ICE);
        if(bridge)tdChoice(m->travel?"Bridge moving":m->bridge?"R   Raise left bridge":"R   Raise right bridge",
                           776,694,312,!m->travel);
    }
    if(td.paused || m->phase==TD_LOST){
        int lost=m->phase==TD_LOST;
        tdShade(0,0,1280,720,.81f);
        frontLine(lost?"Generator lost":"Paused",640,188,3.45f,3,610,FONT_BIG,HUD_GOLD);
        snprintf(text,sizeof text,"Wave %u      Kills %u",m->wave,m->kills);
        tdLabel(text,640,247,485,HUD_BLUE);
        for(int i=0;i<tdOptions();i++){
            int choice=i+lost;
            tdChoice(!choice?"Resume":choice==1?"Restart":"Main menu",
                     640,tdOptionY(i),440,i==td.row);
        }
    }
}
static void tdDraw(HWND hwnd){
    RECT r=menuBounds(hwnd),client;
    GetClientRect(hwnd,&client);
    glViewport(r.left,client.bottom-r.bottom,r.right-r.left,r.bottom-r.top);
    glClearColor(.017f,.035f,.065f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    tdRoom(&td.match,NULL);
    hudBegin(MENU_W);glScalef(1,240.f/MENU_HEIGHT,1);
    tdOverlay(&td.match);
    hudEnd();
    /* The roster takes the place of the build list during a wave. Show
       the same live attack from beside the lane, including the boss duel. */
    if(!td.mounted && !td.paused && td.match.phase==TD_WAVE){
        const TdEnemy *watch=tdWatch(&td.match);
        if(!watch)return;
        int w=r.right-r.left,h=r.bottom-r.top;
        int x=r.left+956*w/MENU_W,y=client.bottom-r.bottom+393*h/MENU_HEIGHT;
        glEnable(GL_SCISSOR_TEST);
        glScissor(x,y,308*w/MENU_W,220*h/MENU_HEIGHT);
        glViewport(x,y,308*w/MENU_W,220*h/MENU_HEIGHT);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        tdRoom(&td.match,watch);
        glDisable(GL_SCISSOR_TEST);
    }
}
#endif
