// The paused mission owns the records. Page zero is the latest discovery.
static int logParent,logPage;
static const MissionLog *shipLogEntry(void){
    return mission.log[mission.logs-1-logPage];
}
static void openShipLog(void){
    logParent=menuPage;
    logPage=0;
    if(logParent==PLAYING && device)waveOutPause(device);
    // Keep the pause selection, notice and inventory scroll position intact.
    menuPage=SHIP_LOG;
    resetMouse();
}
static void closeShipLog(void){
    if(logParent==PLAYING)resumeGame();
    else{
        menuPage=logParent;
        resetMouse();
    }
}
static void pageShipLog(int step){
    logPage=max(0,min(mission.logs-1,logPage+step));
}
static int shipLogInput(HWND hwnd,UINT msg,WPARAM key,LPARAM l){
    if(msg==WM_KEYDOWN){
        switch(key){
        case VK_ESCAPE:case VK_RETURN:case 'J':case VK_TAB:
            if(!(l&(1L<<30))){
                if(key==VK_RETURN)movieHeld[VK_RETURN]=1;
                closeShipLog();
            }
            break;
        case VK_HOME:logPage=0;break;
        case VK_END:logPage=mission.logs-1;break;
        case VK_LEFT:case VK_UP:case VK_PRIOR:case 'A':case 'W':pageShipLog(-1);break;
        case VK_RIGHT:case VK_DOWN:case VK_NEXT:case 'D':case 'S':pageShipLog(1);break;
        }
    }else if(msg==WM_RBUTTONDOWN)closeShipLog();
    else if(msg==WM_MOUSEWHEEL)pageShipLog((short)HIWORD(key)>0?-1:1);
    else if(msg==WM_LBUTTONDOWN){
        int x,y;
        if(!menuPoint(hwnd,l,&x,&y))return 1;
        if(x>=158 && x<442 && y>=593 && y<655)closeShipLog();
        else if(y>=496 && y<554){
            if(x>=64 && x<284)pageShipLog(-1);
            if(x>=316 && x<536)pageShipLog(1);
        }
    }else return msg==WM_MOUSEMOVE;
    return 1;
}
static void drawShipLog(void){
    const MissionLog *entry=shipLogEntry();
    inventoryPortrait("Ship log",logParent==PLAYING,
                      mission.logs>1?"Arrows to browse     Esc to exit":"Esc to exit");
    char page[40];
    snprintf(page,sizeof page,"Entry %d of %d",logPage+1,mission.logs);
    frontLine(page,300,456,2.7f,2.7f,460,FONT_SMALL,HUD_ICE);
    if(logPage){
        frontPicture(7,64,498,220,54,0,10);
        frontLine("Newer",174,525,3,2.6f,200,FONT_BIG,0xffff42);
    }
    if(logPage+1<mission.logs){
        frontPicture(7,316,498,220,54,0,10);
        frontLine("Older",426,525,3,2.6f,200,FONT_BIG,0xffff42);
    }
    glPushMatrix();
    glTranslatef(BAG_X,0,0);glScalef(BAG_SCALE,BAG_SCALE,1);
    int detail=entry->detail[0][0] || entry->detail[1][0];
    inventoryFrame(16,detail?148:216,14);
    hudDrawLabel(entry->title,108,44,-1,181,FONT_BIG,HUD_GOLD,1);
    for(int i=0;i<6;i++)
        hudDrawLabel(entry->body[i],108,68+16*i,-1,181,FONT_SMALL,HUD_ICE,1);
    if(detail){
        inventoryFrame(166,66,13);
        for(int i=0;i<2;i++)
            hudDrawLabel(entry->detail[i],108,195+16*i,-1,181,FONT_SMALL,HUD_GOLD,1);
    }
    glPopMatrix();
}
