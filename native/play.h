void func_80042FA0(int who,SVec *at,int angle),func_8004C4BC(int all);
int func_80042E58(void),func_800241D0(void),func_8002AE50(void);
int func_80046BCC(void),func_800470C4(void);
void func_8004C834(int time),func_8004C55C(int speaks);
int func_8004CD80(void),func_8004C5D0(int important),func_8004C360(void),func_80024734(void);
static unsigned ticks,font;
static unsigned parries,jumped,spoke,swings;
static Spawn *target;
static int teleports,balls,opposing;
static void startGame(HDC dc,int encounter,int battle,int exitProof,int garden){
    loadTables();
    D_80077B34.subtitles=1;
    Level *l=D_8009A9A0;
    CHECK((unsigned)l->who<4);
    for(int i=0;i<4;i++)D_800B8630[i].health=D_800B8630[i].force=100;
    SVec start=l->cameraAt;
    int angle=l->unk34.y;
    if(battle){
        start=(SVec){-5400,-10240,-24450};
        angle=3072;
    }else if(exitProof){
        start=garden?(SVec){-7700,-10150,-24450}:exitProof==2?
            (SVec){3712,13330,-22016}:(SVec){-1200,7080,-22016};
    }
    if(encounter>=0){
        CHECK(encounter<l->spawnCount);
        target=l->spawns[encounter];
        angle=(target->around+2048)&4095;
        start=(SVec){target->x+func_80084ADC(angle)*450/4096,
            target->y-func_80084AD8(angle)*450/4096,target->z};
    }
    func_8004C4BC(1);
    D_800B7790=&controls;
    func_80042FA0(l->who,&start,angle);
    func_8004764C();
    yaw=-angle/651.89865f;pitch=battle?-.29f:-.44f;follow();
    font=glGenLists(256);
    HFONT face=CreateFontA(-22,0,0,0,FW_BOLD,0,0,0,ANSI_CHARSET,0,0,0,0,"Arial");
    HGDIOBJ old=SelectObject(dc,face);
    CHECK(wglUseFontBitmapsA(dc,0,256,font));
    SelectObject(dc,old);DeleteObject(face);
    printf("Start %s at %d %d %d angle %d encounter %d\n",D_8007A7A8->kind->name,start.x,start.y,start.z,angle,encounter);
}
static void runTick(int keys,int walk,int fight){
    Player *p=D_8007A7A8;
    int actions=0,block=0;
    stickX=0;stickY=walk?4096:0;
    if(keys){
        stickX=4096*(down('A')-down('D'));stickY=4096*(down('W')-down('S'));
        if(down(VK_CONTROL)||down(VK_LBUTTON))actions|=ACTION_ATTACK;
        if(down('Q'))actions|=ACTION_FORCE;
        if(down(VK_SPACE))actions|=ACTION_JUMP;
        if(down('E'))actions|=ACTION_USE;
        if(down(VK_SHIFT))actions|=ACTION_RUN;
        block=down('B')||down(VK_RBUTTON);
    }
    if(fight){
        if(ticks>=12 && ticks<60)stickY=4096;
        if(ticks>=29 && ticks<95)actions|=ACTION_ATTACK;
        if(ticks==105)actions|=ACTION_JUMP;
        block=ticks>=95 && ticks<130;
    }
    D_80086374=D_80086814&~actions;D_80086814=actions;
    D_800B7780=D_800B6B94=136+((ticks%15)*8%15>=7);
    D_8009A9A0->time+=D_800B7780;
    D_800B7790=&controls;
    int before=p->around;
    Talk *t=&D_800B84F4;
    static int lastButtons;
    int buttons=keys?(down(VK_UP)*BUTTON_UP | down(VK_DOWN)*BUTTON_DOWN |
        (down('E')||down(VK_RETURN))*BUTTON_CROSS):0;
    D_8008635C=buttons&~lastButtons;lastButtons=buttons;
    if(t->on){
        spoke=1;
        if(t->asks){
            func_8004C5D0(1);
            stickX=stickY=D_80086814=D_80086374=block=0;
            if(func_8004CD80())t->answersNow=1;
        }else D_8008635C&=BUTTON_CROSS;
        if(t->asks?t->end<D_8009A9A0->time:!func_8004C360())func_8004C55C(0);
        else if(t->wait>0)t->wait--;
        else func_8004C834(D_800B7780);
    }
    D_800B84F8=t->on;
    if(block && p->mode==PLAYER_PLAYS && p->state==STATE_STAND && p->weapon==WEAPON_SABER)
        if(!func_80046BCC())func_800470C4();
    func_80042E58();
    // No video fade yet. Complete the recovered transition before a scene
    // can take the old body during PLAYER_FADES.
    if(p->mode==PLAYER_FADES){
        D_8008897C=0;
        func_80042E58();
        CHECK(p->mode==PLAYER_PLAYS);
        func_8004764C();
        CHECK(p->at.x==D_800B84E0.at.x && p->at.y==D_800B84E0.at.y && p->at.z==D_800B84E0.at.z);
        printf("PLAYER_ACT arrived %d,%d,%d facing %d\n",p->at.x,p->at.y,p->at.z,p->around);
        teleports++;
    }
    if(p->state==STATE_JEDI_JUMP)jumped=1;
    if(p->state==STATE_SABRE_ATTACK)swings=1;
    if(following)yaw-=(p->around-before)/651.89865f;
    memcpy(camera.at,&p->at,sizeof p->at);
    camera.x=p->at.x;camera.y=p->at.y;camera.z=p->at.z;
    D_800B7790=&enemies;func_80031E2C();
    D_800B7790=&bolts;func_800241D0();
    for(Shot *s=D_800B6DDC;s;s=s->next){
        if(s->kind==SHOT_BALL && s->body->side==1)balls=1;
        if(s->body->side==2)opposing=1;
    }
    poses(D_800B7780);
    func_8002AE50();
    func_80024734();
    if(p->blocked && p->action==func_8004703C)parries++;
    D_800B84F8=D_800B84F4.on;
    if(++ticks==1 || ticks==31 || (fight && (ticks%60==0 || ticks==150))){
        Actor *a=target?target->actor:NULL;
        if(a)printf("target %d,%d,%d label %d anim %d v1 %d   ",a->at.x,a->at.y,a->at.z,a->label,a->anim,a->vars[1]);
        printf("tick %u actors %d pos %d,%d,%d hp %d anim %d shots %u hits %d kills %d target hp/state %d/%d talk %d errors %d\n",
            ticks,actors.count,p->at.x,p->at.y,p->at.z,D_800B2F10->health,p->body->anim,fired,
            D_800B88A0[1],D_800B88A0[2],a?a->health:-1,a?a->state:-1,D_800B84F4.on,D_800B7818);
    }
}
static void checkFight(int garden){
    Player *p=D_8007A7A8;
    printf("Fighting: blocked %u jumped %u spoke %u dead %d\n",parries,jumped,spoke,p->dead);
    CHECK(!D_800B7818 && fired && D_800B2F10->health<100 && jumped && swings && parries);
    CHECK(garden?(D_800B88A0[2]>0 && p->dead && !D_800B2F10->health):spoke);
    CHECK(abs(p->at.z-target->z)<100);
}
static void text(int x,int y,const char *s){
    glRasterPos2i(x,y);glListBase(font);glCallLists(strlen(s),GL_UNSIGNED_BYTE,s);
}
static void overlay(int w,int h){
    glDisable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);
    glLineWidth(4);
    glBegin(GL_LINES);
    for(Shot *s=D_800B6DDC;s;s=s->next){
        glColor3f(1,.1f,.04f);glVertex3s(s->body->lastX,s->body->lastY,s->body->lastZ);
        glColor3f(1,.9f,.5f);glVertex3s(s->at.x,s->at.y,s->at.z);
    }
    glEnd();
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,w,h,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    int hp=D_800B2F10->health;
    glColor3f(.03f,.05f,.07f);glRecti(24,24,232,46);
    glColor3f(hp<25?1:.2f,hp<25?.25f:.85f,.35f);glRecti(28,28,28+hp*2,42);
    char label[32];snprintf(label,sizeof label,"%d",hp);
    glColor3f(1,1,1);text(242,43,label);
    if(D_8007A7A8->dead)text(w/2-75,h/2,"Mission failed");
    Talk *t=&D_800B84F4;
    if(t->on && !t->wait && t->text>=0 && t->end>D_8009A9A0->time){
        int count=t->answersNow?t->count:0;
        int y=h-50-26*max(1,t->lines);
        for(int i=-1;i<count;i++){
            int id=i<0?t->text:t->answers[i].text;
            char line[512];snprintf(line,sizeof line,"%s",(char*)TALK_TEXT(id)+1);
            for(char *s=strtok(line,"\r\n");s;s=strtok(NULL,"\r\n"),y+=26){
                int x=max(12,w/2-(int)strlen(s)*5);
                glColor3f(0,0,0);text(x+2,y+2,s);
                glColor3f(1,1,i==t->at?.15f:1);text(x,y,s);
            }
        }
    }
    glColor3f(1,1,1);glEnable(GL_DEPTH_TEST);glEnable(GL_TEXTURE_2D);glEnable(GL_ALPHA_TEST);
}
