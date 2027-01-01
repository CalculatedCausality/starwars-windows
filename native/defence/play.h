#ifndef NATIVE_DEFENCE_PLAY_H
#define NATIVE_DEFENCE_PLAY_H
#include "sim.h"
#include "cast.h"
#include "debris.h"
#include "hangar.h"
#include "shaft.h"

static struct {
    TdMatch match;
    int ready,testing,mounted,focus,centre,fire,selected,cell;
    int paused,row,leave,resetClock,pad,notice;
    const char *message;
    unsigned char held[256];
} td;
#include "display.h"

static void tdRelease(void){
    td.focus=td.fire=0;
    td.centre=1;
    memset(td.held,0,sizeof td.held);
    if(!td.testing && !tourLast)SetCursor(LoadCursor(NULL,IDC_ARROW));
}
static void tdPause(int pause){
    tdRelease();
    td.paused=pause;td.row=0;td.resetClock=1;
    if(device){
        if(pause)waveOutPause(device);
        else waveOutRestart(device);
    }
}
static void tdNew(int mode){
    tdReset(&td.match,mode);
    tdClearDebris();
    td.selected=TD_GUN;td.cell=-1;
    td.mounted=td.notice=0;td.message=NULL;
    tdPause(0);
    if(device)waveOutReset(device);
    for(int i=FX_BUS;i<VOICE_COUNT;i++)stopVoice(i);
    setPriorityMusicTrack(89);
    if(voices[MUSIC_BUS].clip.data)voices[MUSIC_BUS].clip.loop=0;
}
static void tdChoose(void){
    int action=td.row+(td.match.phase==TD_LOST);
    if(!action)tdPause(0);
    else if(action==1)tdNew(td.match.mode);
    else td.leave=1;
}
static void tdBuild(int refund){
    TdMatch *m=&td.match;
    if((unsigned)td.cell>=TD_CELLS || m->mode==TD_GUNS || m->phase!=TD_PLAN)return;
    TdPost *p=m->post+td.cell;
    if(refund && !p->type)return;
    int result=tdPlace(m,td.cell,refund?TD_EMPTY:p->type?p->type:td.selected,1);
    td.message=tdReason(m,result);td.notice=55;
    spaceCue(result?103:111,.09f,0,result?.79f:refund?.94f:1.4f);
}
static void tdMount(void){
    TdMatch *m=&td.match;
    tdRelease();
    td.message=NULL;
    if(td.mounted && m->mode==TD_GUNS){tdPause(1);return;}
    td.mounted^=1;
    if(td.mounted && m->phase==TD_PLAN)tdStart(m);
}
static void tdKey(int key){
    TdMatch *m=&td.match;
    if(td.paused || m->phase==TD_LOST){
        int n=tdOptions();
        if(key==VK_ESCAPE){
            if(m->phase==TD_LOST)td.leave=1;
            else tdPause(0);
        }else if(key==VK_RETURN)tdChoose();
        else if(key==VK_UP || key==VK_DOWN)td.row=(td.row+n+(key==VK_UP?-1:1))%n;
        return;
    }
    if(key==VK_ESCAPE){
        if(m->mode==TD_GUNS && !td.mounted)td.leave=1;
        else tdPause(1);
    }else if(key=='E')tdMount();
    else if(key==VK_TAB)tdAim(m,!m->gun);
    else if(td.mounted){
        if((unsigned)key<256)td.held[key]=1;
        if(key==VK_CONTROL || key==VK_LBUTTON)td.fire=1;
    }else if(m->mode==TD_GUNS){
        if(key==VK_RETURN || key==VK_SPACE)tdMount();
        else if(key==VK_LEFT || key==VK_RIGHT || key==VK_UP || key==VK_DOWN)tdAim(m,!m->gun);
    }else if(m->phase==TD_PLAN){
        if(key>='1' && key<='7'){td.selected=key-'0';td.message=NULL;}
        else if(key=='R' && m->mode==TD_SHAFT && !m->travel){
            int result=tdSwitchBridge(m);
            td.message=tdReason(m,result);td.notice=55;
            if(!tdFloor(m,td.cell))td.cell=-1;
            spaceCue(result?103:109,.15f,0,.76f);
        }else if(key==VK_SPACE){tdStart(m);td.message=NULL;}
        else if(key==VK_RETURN || key==VK_DELETE)tdBuild(key==VK_DELETE);
        else if(key==VK_UP || key==VK_DOWN || key==VK_LEFT || key==VK_RIGHT){
            if(td.cell<0)td.cell=TD_CELLS/2;
            else{
                int x=td.cell%TD_W,y=td.cell/TD_W;
                for(;;){
                    x+=(key==VK_RIGHT)-(key==VK_LEFT);
                    y+=(key==VK_UP)-(key==VK_DOWN);
                    if((unsigned)x>=TD_W || (unsigned)y>=TD_H)break;
                    if(tdFloor(m,y*TD_W+x)){td.cell=y*TD_W+x;break;}
                }
            }
        }
    }
}
static void tdPointer(int x,int y,UINT msg){
    TdMatch *m=&td.match;
    int click=msg==WM_LBUTTONDOWN;
    if(td.paused || m->phase==TD_LOST){
        if(abs(x-640)<=220)for(int i=0;i<tdOptions();i++)if(abs(y-tdOptionY(i))<=24){
            td.row=i;if(click)tdChoose();return;
        }
        return;
    }
    if(td.mounted){
        if(click || msg==WM_RBUTTONDOWN)tdKey(click?VK_LBUTTON:VK_RBUTTON);
        return;
    }
    td.cell=tdPick(x,y);
    if(x>=TD_PANEL){
        if(!click)return;
        if(y>655)tdKey(VK_ESCAPE);
        else if(m->mode==TD_GUNS){
            if(abs(y-306)<=24)tdAim(m,0);
            else if(abs(y-362)<=24)tdAim(m,1);
            else if(abs(y-615)<=25)tdMount();
        }else if(abs(y-623)<=25)tdMount();
        else if(abs(y-566)<=25)tdKey(VK_SPACE);
        else for(int i=1;i<TD_TYPES;i++)if(abs(y-tdRowY(i))<21)tdKey('0'+i);
    }else if(click && x>=620 && y>=668)tdKey('R');
    else if(click && td.cell<0 && fabsf(y-tdScreenY(tdGunY(m)))<1.5f*tdScale() &&
             fabsf(abs(x-TD_MID)-tdGunX(m,1)*tdScale())<1.5f*tdScale()){
        tdAim(m,x>TD_MID);tdMount();
    }else if(click || msg==WM_RBUTTONDOWN)tdBuild(!click);
}
static LRESULT CALLBACK tdProc(HWND hwnd,UINT msg,WPARAM key,LPARAM l){
    if(msg==WM_CLOSE){PostQuitMessage(0);return 0;}
    if(msg==WM_GETMINMAXINFO){
        ((MINMAXINFO*)l)->ptMinTrackSize=(POINT){720,450};
        return 0;
    }
    if(!td.ready)return DefWindowProcA(hwnd,msg,key,l);
    if(msg==WM_KILLFOCUS || msg==WM_CANCELMODE || msg==WM_ENTERSIZEMOVE ||
       msg==WM_ENTERMENULOOP || (msg==WM_ACTIVATEAPP && !key)){
        gamepadDeactivate();td.pad=0;
        if(td.match.phase==TD_WAVE || td.mounted)tdPause(1);
        else tdRelease();
    }
    if(msg==WM_KEYDOWN){
        if(!(l&(1L<<30)) || (!td.mounted && key>=VK_LEFT && key<=VK_DOWN))tdKey((int)key);
        return 0;
    }
    if(msg==WM_KEYUP && key<256){td.held[key]=0;return 0;}
    if(msg==WM_LBUTTONUP || msg==WM_RBUTTONUP){
        td.held[msg==WM_LBUTTONUP?VK_LBUTTON:VK_RBUTTON]=0;return 0;
    }
    if(msg==WM_SETCURSOR && LOWORD(l)==HTCLIENT && td.mounted && !td.paused){
        SetCursor(NULL);return TRUE;
    }
    if(msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN){
        int x,y;
        if(menuPoint(hwnd,l,&x,&y))tdPointer(x,y,msg);
        return 0;
    }
    return DefWindowProcA(hwnd,msg,key,l);
}
static void tdPad(HWND hwnd,DWORD now){
    int menu=td.paused || td.match.phase==TD_LOST;
    int key=gamepadPoll(GetForegroundWindow()==hwnd,menu,now);
    int pressed=(padHeld&~padIgnore)&~td.pad;
    td.pad=padHeld;
    if(key){tdKey(key);return;}
    if(menu || !padPlaying)return;
    if(pressed&XINPUT_GAMEPAD_X)tdKey('E');
    else if(pressed&XINPUT_GAMEPAD_B)tdKey(td.mounted || td.match.mode==TD_GUNS?VK_ESCAPE:VK_DELETE);
    else if(pressed&XINPUT_GAMEPAD_Y)tdKey(td.mounted?VK_TAB:VK_SPACE);
    else if(!td.mounted){
        if(pressed&XINPUT_GAMEPAD_A)tdKey(VK_RETURN);
        if(pressed&XINPUT_GAMEPAD_RIGHT_THUMB)tdKey('R');
        if(pressed&XINPUT_GAMEPAD_DPAD_LEFT)tdKey(VK_LEFT);
        if(pressed&XINPUT_GAMEPAD_DPAD_RIGHT)tdKey(VK_RIGHT);
        if(pressed&XINPUT_GAMEPAD_DPAD_UP)tdKey(VK_UP);
        if(pressed&XINPUT_GAMEPAD_DPAD_DOWN)tdKey(VK_DOWN);
        if(pressed&XINPUT_GAMEPAD_LEFT_SHOULDER)tdKey('1'+(td.selected+5)%7);
        if(pressed&XINPUT_GAMEPAD_RIGHT_SHOULDER)tdKey('1'+td.selected%7);
    }
    if(td.mounted && (padTaps&PAD_RT))td.fire=1;
    padTaps=0;
}
static int tdControl(HWND hwnd){
    if(!td.mounted || (!td.testing && GetForegroundWindow()!=hwnd))return 0;
    RECT box;GetClientRect(hwnd,&box);
    POINT centre={box.right/2,box.bottom/2},p;
    int dx=0,dy=0;
    if(!td.testing && box.right && box.bottom && ClientToScreen(hwnd,&centre) && GetCursorPos(&p)){
        if(!td.centre){dx=p.x-centre.x;dy=p.y-centre.y;}
        if(td.centre || dx || dy){
            SetCursor(NULL);
            td.centre=!SetCursorPos(centre.x,centre.y);
        }
    }
    int pad=padPlaying?padHeld&~padIgnore:0;
    const unsigned char *k=td.held;
    td.focus=k[VK_RBUTTON] || (pad&PAD_LT);
    float speed=td.focus?.43f:1;
    float x=(k[VK_RIGHT] || k['D'])-(k[VK_LEFT] || k['A'])+(padPlaying?padLookX*.01f:0);
    float y=(k[VK_UP] || k['W'])-(k[VK_DOWN] || k['S'])+(padPlaying?padLookY*.01f:0);
    TdMatch *m=&td.match;
    m->yaw=sfClamp(m->yaw+speed*(dx*.0027f+x*.045f),1.49f);
    m->pitch=fmaxf(-.92f,fminf(m->mode==TD_SHAFT?1.15f:.17f,m->pitch+speed*(y*.034f-dy*.0027f)));
    int fire=td.fire || k[VK_CONTROL] || k[VK_LBUTTON] || (pad&PAD_RT);
    td.fire=0;
    return fire;
}
static void tdTick(int fire){
    TdMatch *m=&td.match;
    if(td.paused || m->phase==TD_LOST)return;
    unsigned previous=m->sparkIndex;
    int core=m->core,phase=m->phase;
    tdStep(m,fire);
    ticks=m->tick;
    tdDropPieces();
    eye=tdEffectEye(tdMainEye(m));
    tickCastShocks(m);
    if(m->mode==TD_SHAFT){
        D_8009A9A0->time+=tickDelta(m->tick);
        animateTerrain();
    }
    float width=m->mode==TD_SHAFT?34:23;
    if(td.notice && !--td.notice)td.message=NULL;
    /* FEDSHIP.PCV is loaded in both rooms. Use its mappings of the
       tripod (0x8111) and breakup (0x8116), even in FINAL's scenery. */
    if(m->fire==4)spaceCue(234,.17f,m->gun?.25f:-.25f,1);
    // The optional close-up is rendered last. Its camera must not affect
    // the next tick's spark velocities, including ticks with no redraw.
    for(int i=0;i<m->destroyedCount;i++){
        int index=m->destroyed[i];
        tdBreakDroid(m,index);
        if(m->enemy[index].kind==TD_ROLLER)spaceBankCue(&castBank,99,.14f,m->enemy[index].x/width,1);
        if(m->enemy[index].kind!=TD_MAUL)spaceCue(84,.12f,m->enemy[index].x/width,1);
    }
    for(int i=0;i<TD_WRECKS;i++){
        TdWreck *w=tdWreck+i;
        if(w->count && w->kind==TD_MAUL && ticks-w->born==24)
            spaceBankCue(&castBank,63,.14f,w->x/width,1);
    }
    emitAndUpdateParticles();
    for(int i=0;i<TD_CELLS;i++){
        TdPost *p=m->post+i;
        if(p->attack==12)spaceCue(tdJedi(p->type)?224:218,.082f,tdX(i)/width,tdJedi(p->type)?1.5f:1.14f);
    }
    for(int i=0;i<TD_CAP;i++){
        TdEnemy *e=m->enemy+i;
        if(e->hp && e->attack==66)spaceCue(e->kind==TD_MAUL?224:235,.1f,e->x/width,.93f);
    }
    for(unsigned j=0;j<m->sparkIndex-previous && j<32;j++){
        TdSpark *s=m->spark+(previous+j)%32;
        spaceCue(223,.056f,s->x/width,s->parry?1.55f:1);
    }
    if(core>m->core)spaceCue(103,.2f,0,.83f);
    if(phase!=m->phase && (m->phase==TD_LOST || m->mode!=TD_GUNS)){
        td.mounted=0;tdRelease();
        spaceCue(m->core?111:85,.2f,0,m->core?1.2f:.73f);
        if(!m->core)setPriorityMusicTrack(147);
    }
    if(voices[MUSIC_BUS].clip.data)voices[MUSIC_BUS].left=voices[MUSIC_BUS].right=.16f;
    spaceMix();
}
#include "checks.h"

static int tdPlay(HWND hwnd,HDC dc,int original,int mode,int test){
    char error[160]={0};
    loadTables();
    fxSourcesLoad();
    if(!fxPictures[0])fxLoadArt();
    tdTripod.speed=shotKinds[TD_SHOT].speed;
    tdTripod.life=shotKinds[TD_SHOT].lives;
    tdTripod.radius=shotKinds[TD_SHOT].radius;
    CHECK(tdTripod.speed>0 && tdTripod.life>0 && tdTripod.life<=TD_PAIRS*4*136);
    if(tdCastLoad(error)){
        if(mode==TD_SHAFT)tdShaftLoad();
        else{
            relocate("modding/extracted/FEDSHIP");
            if(!daLoad())strcpy(error,"Cannot load the hangar deck textures.");
        }
    }
    if(*error){
        const char *title=mode==TD_GUNS?"Hangar guns":"Tower defence";
        fprintf(stderr,"%s: %s\n",title,error);
        if(!test && !tourLast)MessageBoxA(hwnd,error,title,MB_ICONERROR);
        tdCastFree();spaceDeckFree();return 1;
    }
    initStatusArt();
    initAudio("FEDSHIP",!test && !tourLast);
    td.ready=1;td.testing=test;
    tdNew(mode);
    if(test)tdChecks(hwnd,dc);
    else if(tourLast)tdFilm(hwnd,dc);
    else{
        SetWindowTextA(hwnd,mode==TD_GUNS?"Hangar guns | The Phantom Menace":"Tower defence | The Phantom Menace");
        ShowWindow(hwnd,SW_SHOW);
        DWORD before=GetTickCount();
        unsigned pending=0;
        for(;;){
            MSG msg;
            while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
                if(msg.message==WM_QUIT)goto finished;
                TranslateMessage(&msg);DispatchMessageA(&msg);
            }
            DWORD now=GetTickCount();
            tdPad(hwnd,now);
            if(td.leave){
                if(!launchGame("",original," --title"))break;
                td.leave=0;
                MessageBoxA(hwnd,"Windows could not open the main menu.","Hangar",MB_ICONERROR);
            }
            if(td.resetClock || td.paused || td.match.phase==TD_LOST){
                pending=0;td.resetClock=0;
                if(!td.paused)pumpAudio();
            }else pending+=min(now-before,250u)*30;
            before=now;
            while(pending>=1000){tdTick(tdControl(hwnd));pending-=1000;}
            if(!IsIconic(hwnd)){
                tdDraw(hwnd);
                CHECK(SwapBuffers(dc));
            }
            MsgWaitForMultipleObjects(0,NULL,FALSE,10,QS_ALLINPUT);
        }
    }
finished:
    td.ready=0;
    if(mode==TD_SHAFT)daAtlas=0; /* released by worldFree */
    tdCastFree();spaceDeckFree();
    return 0;
}
#endif
