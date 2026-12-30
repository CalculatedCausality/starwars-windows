#ifndef NATIVE_SPACE_CONTROLS_H
#define NATIVE_SPACE_CONTROLS_H

/* Share the menu coordinates between the original bitmap glyphs and
   Win32 hit testing. All positions are in 240-line HUD units. */
static int spaceRows(void){
    switch(sortie.page){
    case SB_SETUP:return SB_BACK+1;
    case SB_RESULTS:return 2;
    case SB_MENU:return 3;
    default:return 0;
    }
}
static int spaceRowY(int row){
    switch(sortie.page){
    case SB_SETUP:return 53+row*24+(row>=SB_START?12:0);
    case SB_MENU:return 85+row*23;
    default:return 208+row*21;
    }
}
static int spaceRowX(int width){
    return sortie.page==SB_SETUP?20:width/2-72;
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
        if(row==SB_BACK)sortie.leave=1;
        break;
    case SB_MENU:
        if(!row)spaceResume();
        else if(row==1)spaceNewRound();
        else if(sortie.story)sortie.leave=1;
        else spaceSetup(SB_START);
        break;
    case SB_RESULTS:
        if(!row)spaceNewRound();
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

static LRESULT CALLBACK spaceProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    /* Ignore gameplay input until the outermost Windows menu or move ends. */
    static unsigned modalDepth;
    if(msg==WM_CLOSE || msg==WM_DESTROY)modalDepth=0;
    if(msg==WM_CLOSE){PostQuitMessage(0);return 0;}
    if(msg==WM_GETMINMAXINFO){
        ((MINMAXINFO*)l)->ptMinTrackSize=(POINT){640,416};
        return 0;
    }
    if(!sortie.ready)return DefWindowProcA(hwnd,msg,w,l);
    if(msg==WM_ENTERSIZEMOVE || msg==WM_ENTERMENULOOP){
        if(!modalDepth++){gamepadDeactivate();spaceClearKeys();spacePause();}
        return 0;
    }
    if(msg==WM_EXITSIZEMOVE || msg==WM_EXITMENULOOP){
        if(modalDepth && !--modalDepth)sortie.resetClock=1;
        return 0;
    }
    if(msg==WM_KILLFOCUS || msg==WM_CANCELMODE || (msg==WM_ACTIVATEAPP && !w)){
        gamepadDeactivate();spacePause();
    }
    if(modalDepth)return DefWindowProcA(hwnd,msg,w,l);
    if(msg==WM_KEYDOWN){
        if(!(l&(1L<<30)))spaceKey((int)w,0);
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
            if(y<top || y>=top+(sortie.page==SB_SETUP?24:20))continue;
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
static void flightMouse(HWND hwnd,int *centreMouse,int *dx,int *dy){
    if(!hwnd || GetForegroundWindow()!=hwnd || IsIconic(hwnd))return;
    RECT box;GetClientRect(hwnd,&box);
    POINT centre={box.right/2,box.bottom/2},p;
    if(box.right && box.bottom && ClientToScreen(hwnd,&centre) && GetCursorPos(&p)){
        if(!*centreMouse){*dx=p.x-centre.x;*dy=p.y-centre.y;}
        if(*centreMouse || *dx || *dy){
            SetCursor(NULL);
            *centreMouse=!SetCursorPos(centre.x,centre.y);
        }
    }
}
static SpaceInput spaceControlsNow(HWND hwnd){
    if(sortie.page!=SB_FLIGHT)return (SpaceInput){0};
    int dx=0,dy=0;
    if(!sortie.testing)flightMouse(hwnd,&sortie.centreMouse,&dx,&dy);
    return spaceControlAxes(dx,dy);
}
#endif
