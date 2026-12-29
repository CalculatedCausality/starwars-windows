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
    case SB_SETUP:return 56+row*20+(row>=SB_START?9:0);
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
        if(row==SB_MAP){sortie.map^=1;spaceReset(&sortie.match,sortie.map);}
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
        else spaceSetup(SB_START);
        break;
    case SB_RESULTS:
        if(!row && sortie.role!=SB_GUEST)spaceNewRound();
        else spaceSetup(SB_START);
        break;
    }
}
static void spaceKey(int key){
    if(sortie.page==SB_FLIGHT){
        if(key==VK_ESCAPE)spacePause();
        else if((unsigned)key<256){
            sortie.held[key]=1;
            if(key==VK_CONTROL)sortie.clicks|=SPACE_FIRE;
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
    else if((key==VK_LEFT || key==VK_RIGHT) && sortie.page==SB_SETUP && sortie.row<=SB_MAP)
        spaceChoose();
}
static LRESULT CALLBACK spaceProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_CLOSE){PostQuitMessage(0);return 0;}
    if(msg==WM_GETMINMAXINFO){
        ((MINMAXINFO*)l)->ptMinTrackSize=(POINT){640,416};
        return 0;
    }
    if(!sortie.ready)return DefWindowProcA(hwnd,msg,w,l);
    if(msg==WM_KILLFOCUS || msg==WM_CANCELMODE || (msg==WM_ACTIVATEAPP && !w)){
        gamepadDeactivate();spacePause();
    }
    if(msg==WM_KEYDOWN){
        if(!(l&(1L<<30)) || w==VK_BACK)spaceKey((int)w);
        return 0;
    }
    if(msg==WM_KEYUP && w<256){sortie.held[w]=0;return 0;}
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
            if(y<top || y>=top+20)continue;
            sortie.row=i;
            if(msg==WM_LBUTTONDOWN)spaceChoose();
            break;
        }
        return 0;
    }
    return DefWindowProcA(hwnd,msg,w,l);
}

static SpaceInput spaceControlAxes(int dx,int dy){
    const unsigned char *k=sortie.held;
    int pad=padPlaying?((padHeld&~padIgnore)|padTaps):0;
    padTaps=0;
    if(padFrames==1)padQuiet();
    else if(padFrames)padFrames--;
    int turn=(k[VK_RIGHT] || k['D'])-(k[VK_LEFT] || k['A']);
    int climb=k[VK_UP]-k[VK_DOWN];
    if(!turn && padPlaying)turn=-padX;
    if(!climb && padPlaying)climb=padY;
    int throttle=(k['W'] || (pad&XINPUT_GAMEPAD_RIGHT_SHOULDER))-
                 (k['S'] || (pad&XINPUT_GAMEPAD_LEFT_SHOULDER));
    int buttons=sortie.clicks;
    sortie.clicks=0;
    if(k[VK_LBUTTON] || k[VK_CONTROL] || (pad&PAD_RT))buttons|=SPACE_FIRE;
    if(k[VK_RBUTTON] || k['F'] || (pad&PAD_LT))buttons|=SPACE_MISSILE;
    if(k[VK_SPACE] || (pad&XINPUT_GAMEPAD_A))buttons|=SPACE_BOOST;
    return (SpaceInput){turn?100*turn:(int)sfClamp(dx*4.f,100),
                        climb?100*climb:(int)sfClamp(-dy*4.f,100),100*throttle,buttons};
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
