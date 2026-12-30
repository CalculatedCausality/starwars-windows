#ifndef NATIVE_SPACE_CONTROLS_H
#define NATIVE_SPACE_CONTROLS_H

/* Share the menu coordinates between the original bitmap glyphs and
   Win32 hit testing. All positions are in 240-line HUD units. */
static int spaceRows(void){
    switch(sortie.page){
    case SB_SETUP:return SB_BACK+1;
    case SB_ADDRESS:return 2;
    case SB_WAIT:case SB_RESULTS:return sortie.role==SB_GUEST?1:2;
    case SB_MENU:return sortie.role==SB_SOLO?3:2;
    default:return 0;
    }
}
static int spaceRowY(int row){
    switch(sortie.page){
    case SB_SETUP:return 47+row*19+(row>=SB_START?7:0);
    case SB_ADDRESS:return 122+row*23;
    case SB_WAIT:return 134+row*22;
    case SB_MENU:return 85+row*23;
    default:return 208+row*21;
    }
}
static int spaceRowX(int width){
    return sortie.page<=SB_WAIT?20:width/2-72;
}
static void spaceChoose(void){
    int row=sortie.row;
    sortie.error[0]=0;
    switch(sortie.page){
    case SB_SETUP:
        if(row==SB_TEAM){sortie.team^=1;sortie.seat=sortie.team;}
        if(row==SB_MAP || row==SB_MODE){
            if(row==SB_MAP)sortie.map^=1;
            else sortie.assault^=1;
            spaceNewMatch(&sortie.match,sortie.map,sortie.assault);
        }
        if(row==SB_START)spaceNewRound();
        if(row==SB_CREATE && spaceHost(&sortie.net,sortie.team,sortie.testing,sortie.error)){
            sortie.role=SB_HOST;spaceNewRound();
        }
        if(row==SB_CONNECT)spacePage(SB_ADDRESS,0);
        if(row==SB_BACK)sortie.leave=1;
        break;
    case SB_ADDRESS:
        if(row)spacePage(SB_SETUP,SB_CONNECT);
        else if(spaceJoin(&sortie.net,sortie.address,sortie.team,sortie.error)){
            sortie.role=SB_GUEST;
            spacePage(SB_WAIT,0);
        }
        break;
    case SB_WAIT:
        if(sortie.role==SB_HOST && !row)spaceLaunch();
        else spaceSetup(sortie.role==SB_HOST?SB_CREATE:SB_CONNECT);
        break;
    case SB_MENU:
        if(!row)spaceResume();
        else if(row==1 && sortie.role==SB_SOLO)spaceNewRound();
        else if(sortie.story)sortie.leave=1;
        else spaceSetup(SB_START);
        break;
    case SB_RESULTS:
        if(!row && sortie.role!=SB_GUEST)spaceNewRound();
        else if(sortie.story)sortie.leave=1;
        else spaceSetup(SB_START);
        break;
    }
}
static void spaceKey(int key,int controller){
    padSpaceActive=controller;
    if(sortie.aftermath>0){
        if(key==VK_RETURN || key==VK_SPACE || key==VK_ESCAPE)sortie.aftermath=0;
        return;
    }
    if(sortie.page==SB_FLIGHT){
        if(key==VK_ESCAPE)spacePause();
        else if((unsigned)key<256){
            sortie.held[key]=1;
            if(key==VK_CONTROL)sortie.clicks|=SPACE_FIRE;
            if(key=='E' && sortie.match.assault)sortie.clicks|=SPACE_USE|SPACE_USE_TAP;
        }
        return;
    }
    if(sortie.page==SB_ADDRESS){
        int n=(int)strlen(sortie.address);
        if(key>=VK_NUMPAD0 && key<=VK_NUMPAD9)key+='0'-VK_NUMPAD0;
        int point=key==VK_DECIMAL || key==VK_OEM_PERIOD;
        if(key==VK_BACK || key==VK_DELETE || point || (key>='0' && key<='9')){
            if(key==VK_DELETE)sortie.address[0]=0;
            else if(key==VK_BACK){if(n)sortie.address[n-1]=0;}
            else if(n<15){sortie.address[n]=point?'.':(char)key;sortie.address[n+1]=0;}
            sortie.row=0;
            sortie.error[0]=0;
            return;
        }
    }
    int rows=spaceRows();
    if(key==VK_ESCAPE){
        sortie.row=sortie.page==SB_MENU?0:rows-1;
        spaceChoose();
    }else if(key==VK_RETURN)spaceChoose();
    else if(key==VK_DOWN || key=='S')sortie.row=(sortie.row+1)%rows;
    else if(key==VK_UP || key=='W')sortie.row=(sortie.row+rows-1)%rows;
    else if(key==VK_HOME)sortie.row=0;
    else if(key==VK_END)sortie.row=rows-1;
    else if((key==VK_LEFT || key==VK_RIGHT) && sortie.page==SB_SETUP && sortie.row<=SB_MODE)
        spaceChoose();
}

/* DefWindowProc runs its own message pump during window moves and menus.
   Share one timer across nested loops. Windows can coalesce timer messages,
   so accumulate elapsed time just as the outer game loop does. */
enum { SB_MODAL_TIMER=0x53ba, SB_MODAL_MAX_MS=100 };
static struct {
    unsigned depth,pending;
    DWORD before;
    UINT_PTR timer;
} spaceModal;

static void spaceModalEnd(HWND hwnd){
    if(spaceModal.timer)KillTimer(hwnd,SB_MODAL_TIMER);
    spaceModal.timer=spaceModal.depth=spaceModal.pending=0;
    sortie.resetClock=1;
}
static void spaceModalTick(HWND hwnd){
    if(!spaceModal.timer)return;
    DWORD now=GetTickCount();
    spaceModal.pending+=min(now-spaceModal.before,SB_MODAL_MAX_MS)*SPACE_HZ;
    spaceModal.before=now;
    while(spaceModal.pending>=1000 && sortie.net.started && sortie.role!=SB_SOLO){
        spaceModal.pending-=1000;
        spaceTick((SpaceInput){0});
    }
    if(!sortie.net.started || sortie.role==SB_SOLO){
        KillTimer(hwnd,SB_MODAL_TIMER);
        spaceModal.timer=0;
    }
}
static LRESULT CALLBACK spaceProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    if((msg==WM_CLOSE || msg==WM_DESTROY) && spaceModal.depth)spaceModalEnd(hwnd);
    if(msg==WM_CLOSE){PostQuitMessage(0);return 0;}
    if(msg==WM_GETMINMAXINFO){
        ((MINMAXINFO*)l)->ptMinTrackSize=(POINT){640,416};
        return 0;
    }
    if(!sortie.ready)return DefWindowProcA(hwnd,msg,w,l);
    if(msg==WM_ENTERSIZEMOVE || msg==WM_ENTERMENULOOP){
        if(!spaceModal.depth++){
            gamepadDeactivate();spaceClearKeys();
            if(sortie.role==SB_SOLO)spacePause();
            else if(sortie.net.started){
                spaceModal.before=GetTickCount();
                spaceModal.timer=SetTimer(hwnd,SB_MODAL_TIMER,500/SPACE_HZ,NULL);
            }
        }
        return 0;
    }
    if(msg==WM_EXITSIZEMOVE || msg==WM_EXITMENULOOP){
        if(spaceModal.depth && !--spaceModal.depth)spaceModalEnd(hwnd);
        return 0;
    }
    if(msg==WM_TIMER && w==SB_MODAL_TIMER){spaceModalTick(hwnd);return 0;}
    if(msg==WM_KILLFOCUS || msg==WM_CANCELMODE || (msg==WM_ACTIVATEAPP && !w)){
        gamepadDeactivate();spacePause();
    }
    if(spaceModal.depth)return DefWindowProcA(hwnd,msg,w,l);
    if(msg==WM_KEYDOWN){
        if(!(l&(1L<<30)) || w==VK_BACK)spaceKey((int)w,0);
        return 0;
    }
    if(msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN)padSpaceActive=0;
    if(msg==WM_KEYUP && w<256){sortie.held[w]=0;return 0;}
    if(sortie.aftermath>0 && (msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN)){
        if(msg==WM_LBUTTONDOWN)sortie.aftermath=0;
        return 0;
    }
    if(sortie.page==SB_FLIGHT){
        if(msg==WM_SETCURSOR && LOWORD(l)==HTCLIENT){SetCursor(NULL);return TRUE;}
        if(msg==WM_LBUTTONDOWN){sortie.held[VK_LBUTTON]=1;sortie.clicks|=SPACE_FIRE;return 0;}
        if(msg==WM_RBUTTONDOWN){sortie.held[VK_RBUTTON]=1;return 0;}
        if(msg==WM_LBUTTONUP || msg==WM_RBUTTONUP){
            sortie.held[msg==WM_LBUTTONUP?VK_LBUTTON:VK_RBUTTON]=0;
            return 0;
        }
    }else if(msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN){
        RECT box;GetClientRect(hwnd,&box);
        if(!box.right || !box.bottom)return 0;
        int width=hudWidth(box.right,box.bottom);
        int x=(short)LOWORD(l)*width/box.right-spaceRowX(width);
        int y=(short)HIWORD(l)*240/box.bottom;
        if(x>=-12 && x<152)for(int i=0;i<spaceRows();i++){
            int top=spaceRowY(i)-16;
            if(y<top || y>=top+(sortie.page==SB_SETUP?19:20))continue;
            sortie.row=i;
            if(msg==WM_LBUTTONDOWN)spaceChoose();
            break;
        }
        return 0;
    }
    return DefWindowProcA(hwnd,msg,w,l);
}

static int spacePadPrompts(void){
    return padSpaceActive;
}
static SpaceInput spaceControlAxes(int dx,int dy){
    const unsigned char *k=sortie.held;
    int pad=padPlaying?((padHeld&~padIgnore)|padTaps):0;
    int padUse=padPlaying && (padTaps&XINPUT_GAMEPAD_X);
    padTaps=0;
    if(padFrames==1)padQuiet();
    else if(padFrames)padFrames--;
    int foot=sortie.match.ship[sortie.seat].mode==SPACE_FOOT;
    int turn=(k[VK_RIGHT] || (!foot && k['D']))-(k[VK_LEFT] || (!foot && k['A']));
    int climb=k[VK_UP]-k[VK_DOWN];
    if(dx || dy || turn || climb || sortie.clicks || k['W'] || k['S'] || k['A'] || k['D'] ||
       k['E'] || k['F'] || k[VK_SPACE] || k[VK_CONTROL] || k[VK_LBUTTON] || k[VK_RBUTTON] || k[VK_TAB])
        padSpaceActive=0;
    else if(pad&(XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT|XINPUT_GAMEPAD_DPAD_UP|
                 XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_RIGHT_SHOULDER|
                 XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_Y|PAD_LT|PAD_RT|PAD_SIDE|
                 (foot?PAD_LOOK_Y:0)))padSpaceActive=1;
    if(!foot && padPlaying){
        if(!turn)turn=-padX;
        if(!climb)climb=padY;
    }
    int throttle=(k['W'] || (pad&XINPUT_GAMEPAD_RIGHT_SHOULDER))-
                 (k['S'] || (pad&XINPUT_GAMEPAD_LEFT_SHOULDER));
    int buttons=sortie.clicks;
    sortie.clicks=0;
    if(k[VK_LBUTTON] || k[VK_CONTROL] || (pad&PAD_RT))buttons|=SPACE_FIRE;
    if(k[VK_RBUTTON] || k['F'] || (pad&PAD_LT))buttons|=SPACE_MISSILE;
    if(k[VK_SPACE] || (pad&XINPUT_GAMEPAD_A))buttons|=SPACE_BOOST;
    if(sortie.match.assault && (k['E'] || (pad&XINPUT_GAMEPAD_X)))buttons|=SPACE_USE;
    if(sortie.match.assault && padUse)buttons|=SPACE_USE_TAP;
    turn=turn?100*turn:(int)sfClamp(dx*4.f,100);
    climb=climb?100*climb:(int)sfClamp(-dy*4.f,100);
    if(foot){
        if(k['A'] || (pad&XINPUT_GAMEPAD_DPAD_LEFT))buttons|=SPACE_LEFT;
        if(k['D'] || (pad&XINPUT_GAMEPAD_DPAD_RIGHT))buttons|=SPACE_RIGHT;
        if(!k['W'] && !k['S'] && (pad&(XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN)))
            throttle=!!(pad&XINPUT_GAMEPAD_DPAD_UP)-!!(pad&XINPUT_GAMEPAD_DPAD_DOWN);
        if(!turn && (pad&PAD_SIDE))turn=padLookX;
        if(!climb && (pad&PAD_LOOK_Y))climb=padLookY;
    }
    return (SpaceInput){turn,climb,100*throttle,buttons};
}
static SpaceInput spaceControlsNow(HWND hwnd){
    if(sortie.page!=SB_FLIGHT)return (SpaceInput){0};
    int dx=0,dy=0;
    if(!sortie.testing && GetForegroundWindow()==hwnd && !IsIconic(hwnd)){
        RECT box;GetClientRect(hwnd,&box);
        POINT centre={box.right/2,box.bottom/2},p;
        if(box.right && box.bottom && ClientToScreen(hwnd,&centre) && GetCursorPos(&p)){
            if(!sortie.centreMouse){dx=p.x-centre.x;dy=p.y-centre.y;}
            if(sortie.centreMouse || dx || dy){
                SetCursor(NULL);
                sortie.centreMouse=!SetCursorPos(centre.x,centre.y);
            }
        }
    }
    return spaceControlAxes(dx,dy);
}
#endif
