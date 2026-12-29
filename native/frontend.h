// A paused game and the title share one menu. Keep a fixed aspect ratio so
// the disc artwork, text and mouse hit targets use the same coordinates.
enum { PLAYING, ROOT_MENU, LEVELS, ARMIES, LOADING, MOVIES, CREDITS, LOSS_MENU, RATING };
enum { MENU_W=1280,MENU_HEIGHT=720 };
static int menuPage,menuRow,menuEnabled,titleScreen,menuOriginal,saveSuccess;
static int menuDirty,hasSave;
static int openGallery,openEditor;
static int openMovie=-1;
static const char *menuNotice;
static const char missingPack[]="Files missing. Rebuild the level pack.";
static HANDLE loadWait[2]; // replay confirmed, child exited
static GLuint menuTexture;
static const char *currentLevelName(void){
    if(!menuBattle)return campaignMap?levelNames[D_800B6AD4]:NULL;
    for(int i=0;i<armyCount;i++)if(battleIds[i]==menuBattle){
        static char name[64];
        snprintf(name,sizeof name,"%s: %s",levelNames[campaignCount],armyOptions[i]);
        return name;
    }
    return levelNames[campaignCount+menuBattle-1];
}
static const char *titleOptions[]={"New game","Level select","Load game","Movies","Credits","Quit"};
static const char *pauseOptions[]={"Resume","Save game","Load game","Restart level","Level select","Quit"};
static const char *playtestOptions[]={"Resume","End playtest"};
static const char *lossOptions[]={"Load game","Restart level","Main menu"};
static WCHAR failureReason[64];
// The EU menu's string pointers refer to Latin-1 data. Resolve only the
// requested label, keeping file offsets and CPU addresses out of the UI.
static int discLabel(unsigned index,WCHAR text[64]){
    text[0]=0;
    FILE *f=fopen("disc/SLES_020.34","rb");
    if(!f)return 0;
    u32 address;
    int n=0;
    if(index<=TEXT_LOAD_GAME && !fseek(f,0x68844+index*4,SEEK_SET) &&
       fread(&address,sizeof address,1,f)==1 && address>=0x8000f800 &&
       !fseek(f,address-0x8000f800,SEEK_SET)){
        for(;n<64;n++){
            int c=fgetc(f);
            if(c==0)break;
            if(c<32){n=0;break;}
            text[n]=(WCHAR)c;
        }
    }
    fclose(f);
    if(n==64)n=0;
    text[n]=0;
    return n;
}
// The original title menu plays the behind-the-scenes reel. Also let the
// player revisit individual campaign clips in story order.
static const struct {int id,level;const char *name;} movieRows[]={
    {11,0,"Behind the scenes"},{3,0,"Opening"},{4,1},{5,2},{6,3},{7,5},
    {1,6},{8,8},{9,9},{10,0,"Ending"},{2,0,"LucasArts"},{0,0,"Big Ape Productions"},
    {-1,0,"Back"}
};
_Static_assert(sizeof movieRows/sizeof *movieRows==MOVIE_COUNT+1,"movie menu");
static int menuRows(void){
    if(playEdited)return sizeof playtestOptions/sizeof *playtestOptions;
    if(menuPage==LOSS_MENU)return sizeof lossOptions/sizeof *lossOptions;
    if(menuPage==LEVELS)return levelRows;
    if(menuPage==ARMIES)return armyCount+1;
    if(menuPage==MOVIES)return MOVIE_COUNT+1;
    return titleScreen?sizeof titleOptions/sizeof *titleOptions:sizeof pauseOptions/sizeof *pauseOptions;
}
static int rowTop(void){
    if(menuPage==LOSS_MENU)return 310;
    return menuPage==LEVELS?89:menuPage==MOVIES?127:menuPage==ARMIES || titleScreen?252:195;
}
static int rowStep(void){return menuPage==LEVELS?28:menuPage==MOVIES?40:56;}
static const char *menuText(int i){
    if(playEdited)return playtestOptions[i];
    if(menuPage==LOSS_MENU)return lossOptions[i];
    if(menuPage==MOVIES)return movieRows[i].name?movieRows[i].name:levelNames[movieRows[i].level];
    if(menuPage==LEVELS)return levelNames[i];
    if(menuPage==ARMIES)return armyOptions[i];
    return titleScreen?titleOptions[i]:pauseOptions[i];
}
static void menuShow(int page){
    menuPage=page;menuRow=0;menuDirty=1;menuNotice=NULL;
    resetMouse();
    if(page==ROOT_MENU && !playEdited)hasSave=readSave(0);
}
static void openFailure(HWND hwnd){
    if(device)waveOutPause(device);
    if(GetCapture()==hwnd)ReleaseCapture();
    menuShow(LOSS_MENU);
    failureReason[0]=0;
    if(D_800B6AD8>=6)discLabel(TEXT_KILLED+D_800B6AD8-6,failureReason);
    hasSave=readSave(0) && !missingSaveFiles;
    if(!hasSave)menuRow=campaignMap || menuBattle?1:2;
}
#include "credits.h"
#include "rating_screen.h"
static void backToBattleRow(void){
    menuShow(LEVELS);
    menuRow=campaignCount;
}
static void backToMoviesRow(void){
    menuShow(ROOT_MENU);
    menuRow=3;
}
static int menuPlayMovie(HWND hwnd,HDC dc){
    int id=openMovie;
    openMovie=-1;
    if(device)waveOutReset(device);
    int result=playMovie(hwnd,dc,id);
    menuNotice=result?NULL:"Movie missing or unreadable.";
    menuDirty=1;
    return result;
}
static void menuInit(int title,int original,int battle,int enabled){
    menuEnabled=enabled;menuOriginal=original;menuBattle=battle;titleScreen=title;
    if(restoring)menuShow(LOADING);
    else if(title){menuShow(ROOT_MENU);setPriorityMusicTrack(145);}
}
static void resumeGame(void){
    if(titleScreen){
        setPriorityMusicTrack(-1);
        if(device)waveOutReset(device);
        titleScreen=0;
    }else if(device)waveOutRestart(device);
    menuShow(PLAYING);
}
// Capture the actual launch request without replacing the menu test process.
static int armyTestLaunches;
static void menuLaunch(HWND hwnd,const char *level,int original,const char *option){
    if(saveTest==1 && menuBattle==7){
        CHECK(menuPage==ARMIES && !original && !*option);
        CHECK(level && !strcmp(level,"BATTLE2048") && customLevelId(level)==7);
        armyTestLaunches++;
        return;
    }
    DWORD error=launchGame(level,original,option);
    if(error)MessageBoxA(hwnd,"Windows could not start the level.","Level select",MB_ICONERROR);
    else PostQuitMessage(0);
}
static void menuLoad(void){
    SECURITY_ATTRIBUTES sa={sizeof sa,NULL,TRUE};
    HANDLE ready=CreateEventW(&sa,TRUE,FALSE,NULL);
    char option[64];
    snprintf(option,sizeof option," %s --restored=%lu",saveTest?"--test-load":"--load",
             (unsigned long)(uintptr_t)ready);
    if(!ready || launchProcess("",0,option,NULL,NULL,ready,&loadWait[1])){
        if(ready)CloseHandle(ready);
        menuNotice="Windows could not start the saved game.";
    }else{
        loadWait[0]=ready;
        menuNotice="Restoring saved game...";
    }
    menuDirty=1;
}
static void closeLoadWait(void){
    if(!loadWait[0])return;
    CloseHandle(loadWait[0]);CloseHandle(loadWait[1]);
    loadWait[0]=loadWait[1]=NULL;
}
// Called by the ordinary menu loop. Keep repainting and handling messages
// while the new window restores the level. Cancellation also leaves us here.
static int menuLoadResult(void){
    DWORD result=WaitForMultipleObjects(2,loadWait,FALSE,0);
    if(result==WAIT_TIMEOUT)return 0;
    closeLoadWait();
    if(result==WAIT_OBJECT_0)return 1;
    menuNotice=titleScreen || menuPage==LOSS_MENU?"Could not load the saved game.":"Load failed. Your game is still paused.";
    menuDirty=1;
    return -1;
}
static void chooseLoad(void){
    if(!readSave(0)){menuNotice="No readable save";menuDirty=1;}
    else if(missingSaveFiles){menuNotice=missingPack;menuDirty=1;}
    else menuLoad();
}
static void chooseRestart(void){
    if(!campaignMap && !menuBattle){
        menuNotice="This map has no restart point.";menuDirty=1;return;
    }
    DWORD error=restartGame(menuOriginal,menuBattle);
    if(!error){PostQuitMessage(0);return;}
    menuNotice=menuBattle && error==ERROR_FILE_NOT_FOUND?missingPack:"Windows could not restart the level.";
    menuDirty=1;
}
static void menuChoose(HWND hwnd){
    if(playEdited){
        if(!menuRow)resumeGame();
        else PostQuitMessage(0);
    }else if(menuPage==LOSS_MENU){
        if(menuRow==0)chooseLoad();
        else if(menuRow==1)chooseRestart();
        else if(launchGame("",menuOriginal,transitionTest?" --title --test-cinema":" --title")){
            menuNotice="Windows could not open the main menu.";menuDirty=1;
        }else PostQuitMessage(0);
    }else if(menuPage==MOVIES){
        if(menuRow==MOVIE_COUNT)backToMoviesRow();
        else openMovie=movieRows[menuRow].id;
    }else if(menuPage==LEVELS || menuPage==ARMIES){
        int id;
        if(menuPage==ARMIES){
            if(menuRow==armyCount){backToBattleRow();return;}
            id=battleIds[menuRow];
        }else{
            if(menuRow==backRow){menuShow(ROOT_MENU);return;}
            if(menuRow==editorRow){openEditor=1;return;}
            if(menuRow==galleryRow){
                if(!unitsReady(UNIT_COUNT)){menuNotice=missingPack;menuDirty=1;return;}
                openGallery=1;return;
            }
            if(menuRow==spaceRow){
                if(!spaceReady()){menuNotice="Space battle files missing.";menuDirty=1;return;}
                menuLaunch(hwnd,"",menuOriginal," --space --assault");return;
            }
            if(menuRow==podRow){
                if(!podRaceReady()){menuNotice="Mos Espa Arena files missing.";menuDirty=1;return;}
                menuLaunch(hwnd,"",menuOriginal," --podrace");return;
            }
            if(menuRow<campaignCount){menuLaunch(hwnd,campaignLevels[menuRow],menuOriginal,"");return;}
            if(menuRow==campaignCount){menuShow(ARMIES);return;}
            id=menuRow-campaignCount+1;
        }
        if(!customLevelReady(id)){menuNotice=missingPack;menuDirty=1;return;}
        menuLaunch(hwnd,customLevelName(id),0,"");
    }else if(!menuRow)resumeGame();
    else if(menuRow==2)chooseLoad();
    else if(menuRow==menuRows()-1)PostQuitMessage(0);
    else if(titleScreen && menuRow==3)menuShow(MOVIES);
    else if(titleScreen && menuRow==4)openCredits(0);
    else if(!titleScreen && menuRow==1){
        if(hasSave && !saveTest && MessageBoxA(hwnd,"Replace your saved game?","Save game",
               MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
        if(saveTest==1){
            HANDLE competing=lockSaveSlot();
            CHECK(competing!=INVALID_HANDLE_VALUE);
            CHECK(!saveGame(ticks,menuOriginal,menuBattle) && GetLastError()==ERROR_SHARING_VIOLATION);
            CHECK(CloseHandle(competing));
            puts("Competing save refused before writing");
        }
        saveSuccess=saveGame(ticks,menuOriginal,menuBattle);
        menuNotice=saveSuccess?"Game saved":D_8007A7A8->dead?"Cannot save after death":"Could not save";
        if(saveSuccess && ratingSaveMissed)menuNotice="Game saved without the rating.";
        hasSave=readSave(0);menuDirty=1;
    }else if(!titleScreen && menuRow==3)chooseRestart();
    else menuShow(LEVELS);
}
static RECT menuBounds(HWND hwnd){
    RECT r;GetClientRect(hwnd,&r);
    int w=min(r.right,r.bottom*MENU_W/MENU_HEIGHT),h=w*MENU_HEIGHT/MENU_W;
    int x=(r.right-w)/2,y=(r.bottom-h)/2;
    return (RECT){x,y,x+w,y+h};
}
static int menuInput(HWND hwnd,UINT msg,WPARAM key,LPARAM l){
    if(!menuEnabled)return 0;
    if(loadWait[0] || openMovie>=0 || openEditor)return msg==WM_KEYDOWN || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN;
    if(menuPage==CREDITS)return creditsInput(msg,key,l);
    if(menuPage==RATING)return ratingInput(msg,key,l);
    if(msg==WM_KEYDOWN && key==VK_ESCAPE){
        if(l&(1L<<30))return 1;
        if(!menuPage){
            if(device)waveOutPause(device);
            menuShow(ROOT_MENU);
        }else if(menuPage==ARMIES)backToBattleRow();
        else if(menuPage==MOVIES)backToMoviesRow();
        else if(menuPage==LEVELS)menuShow(ROOT_MENU);
        else if(menuPage==ROOT_MENU && !titleScreen)resumeGame();
        return 1;
    }
    if(!menuPage)return 0;
    if(menuPage==LOADING)return msg==WM_KEYDOWN || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN;
    if(msg==WM_KEYDOWN){
        int n=menuRows();
        if(key==VK_UP || key=='W')menuRow=(menuRow+n-1)%n;
        else if(key==VK_DOWN || key=='S')menuRow=(menuRow+1)%n;
        else if(key==VK_HOME)menuRow=0;
        else if(key==VK_END)menuRow=n-1;
        else if(key==VK_RETURN && !(l&(1L<<30))){movieHeld[VK_RETURN]=1;menuChoose(hwnd);return 1;}
        menuDirty=1;menuNotice=NULL;return 1;
    }
    if(msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN){
        RECT r=menuBounds(hwnd);
        if(r.right<=r.left || r.bottom<=r.top)return 1;
        int x=((short)LOWORD(l)-r.left)*MENU_W/(r.right-r.left);
        int y=((short)HIWORD(l)-r.top)*MENU_HEIGHT/(r.bottom-r.top)-rowTop();
        if(x>=825 && x<1260 && y>=0 && y<rowStep()*menuRows()){
            int row=y/rowStep();
            if(row!=menuRow){menuRow=row;menuDirty=1;menuNotice=NULL;}
            if(msg==WM_LBUTTONDOWN)menuChoose(hwnd);
        }
        return 1;
    }
    return msg==WM_RBUTTONDOWN;
}
static void drawOptions(HDC dc,u32 *pixels,const u16 art[240][320]){
    for(int y=0;y<MENU_HEIGHT;y++)for(int x=0;x<MENU_W;x++){
        int a=x<825?min(256, min(825-x,min(y,719-y))*3):0;
        unsigned c=x<825?art[y/3][x*320/825]:0;
        unsigned red=(c&31)*8,green=((c>>5)&31)*8,blue=((c>>10)&31)*8;
        pixels[y*MENU_W+x]=RGB((a*blue+(256-a)*24)/256,(a*green+(256-a)*12)/256,
            (a*red+(256-a)*4)/256);
    }
    SetBkMode(dc,TRANSPARENT);
    HFONT heading=CreateFontA(-47,0,0,0,FW_BOLD,0,0,0,ANSI_CHARSET,0,0,ANTIALIASED_QUALITY,0,"Georgia");
    HFONT item=CreateFontA(menuPage==LEVELS?-25:-29,0,0,0,FW_NORMAL,0,0,0,ANSI_CHARSET,0,0,ANTIALIASED_QUALITY,0,"Segoe UI");
    HFONT hint=CreateFontA(-22,0,0,0,FW_NORMAL,0,0,0,ANSI_CHARSET,0,0,ANTIALIASED_QUALITY,0,"Segoe UI");
    HGDIOBJ prev=SelectObject(dc,heading);
    const char *label=playEdited?"Playtest paused":menuPage==LOADING?"Restoring game":menuPage==LEVELS?"Level select":menuPage==MOVIES?"Movies":
        menuPage==ARMIES?"Gungan battle":menuPage==LOSS_MENU?"Mission failed":titleScreen?"Main menu":"Paused";
    SetTextColor(dc,RGB(170,226,250));
    TextOutA(dc,850,rowTop()-(menuPage==LOSS_MENU?131:74),label,strlen(label));
    if(menuPage==LOSS_MENU){
        SelectObject(dc,hint);
        SetTextColor(dc,RGB(218,230,240));
        if(failureReason[0])TextOutW(dc,855,rowTop()-65,failureReason,lstrlenW(failureReason));
        else{
            const char *level=currentLevelName();
            if(level)TextOutA(dc,855,rowTop()-65,level,strlen(level));
        }
    }
    SelectObject(dc,item);
    TEXTMETRICA metrics;
    CHECK(GetTextMetricsA(dc,&metrics));
    for(int i=0;menuPage!=LOADING && i<menuRows();i++){
        int y=rowTop()+i*rowStep()+(rowStep()-metrics.tmHeight)/2;
        const char *s=menuText(i);
        if(i==menuRow){
            SetTextColor(dc,RGB(255,220,108));TextOutA(dc,827,y,">",1);
        }else SetTextColor(dc,RGB(218,230,240));
        if(!hasSave && ((menuPage==ROOT_MENU && i==2) || (menuPage==LOSS_MENU && i==0)))
            SetTextColor(dc,RGB(136,150,166));
        TextOutA(dc,860,y,s,strlen(s));
    }
    SelectObject(dc,hint);
    char progress[60];
    snprintf(progress,sizeof progress,"Loading %s  %u%%",menuBattle?customLevelName(menuBattle):campaignLevels[D_800B6AD4],
        saved.count?100*ticks/saved.count:0);
    const char *hintText=menuPage==LOADING?progress:menuNotice?menuNotice:
        menuPage==ARMIES?"Counts include reinforcements":menuPage==LEVELS || menuPage==MOVIES?"Esc to go back":
        titleScreen || menuPage==LOSS_MENU?"Click or use arrows and Enter":"Esc to resume";
    SetTextColor(dc,RGB(155,204,228));TextOutA(dc,850,670,hintText,strlen(hintText));
    SelectObject(dc,prev);
    DeleteObject(heading);DeleteObject(item);DeleteObject(hint);
}
static void menuImage(void){
    BITMAPINFO bi={0};
    bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=MENU_W;bi.bmiHeader.biHeight=-MENU_HEIGHT;
    bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
    void *pixels;
    HDC dc=CreateCompatibleDC(NULL);
    HBITMAP image=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,NULL,0);
    CHECK(dc && image && pixels);
    HGDIOBJ old=SelectObject(dc,image);
    static u16 art[240][320];
    if(!menuTexture){
        FILE *f=fopen("modding/extracted/ETITLE.VRM","rb");
        CHECK(f && fread(art,sizeof art,1,f)==1);fclose(f);
        glGenTextures(1,&menuTexture);
    }
    if(menuPage==CREDITS)drawCredits(dc,pixels,art);
    else if(menuPage==RATING)drawRating(dc,pixels,art);
    else drawOptions(dc,pixels,art);
    GdiFlush();
    glBindTexture(GL_TEXTURE_2D,menuTexture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,MENU_W,MENU_HEIGHT,0,GL_BGRA_EXT,GL_UNSIGNED_BYTE,pixels);
    SelectObject(dc,old);
    DeleteObject(image);DeleteDC(dc);
    menuDirty=0;
}
static void drawMenu(HWND hwnd,HDC dc){
    RECT r=menuBounds(hwnd);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glViewport(r.left,r.top,r.right-r.left,r.bottom-r.top);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);glDisable(GL_ALPHA_TEST);glDisable(GL_BLEND);glEnable(GL_TEXTURE_2D);
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    if(menuDirty || restoring)menuImage();
    glBindTexture(GL_TEXTURE_2D,menuTexture);glColor3f(1,1,1);
    glBegin(GL_QUADS);
    glTexCoord2i(0,0);glVertex2i(-1,1);glTexCoord2i(0,1);glVertex2i(-1,-1);
    glTexCoord2i(1,1);glVertex2i(1,-1);glTexCoord2i(1,0);glVertex2i(1,1);
    glEnd();
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glPopAttrib();
    if(cinemaCapture){
        RECT client;GetClientRect(hwnd,&client);
        captureTo(cinemaCapture,client.right,client.bottom);cinemaCapture=NULL;
    }
    if(saveTest==1){
        RECT client;GetClientRect(hwnd,&client);capture(client.right,client.bottom);
        CopyFileA("native/build/level.bmp",menuPage==LEVELS?"native/build/select.bmp":menuPage==ARMIES?"native/build/army.bmp":
            titleScreen?"native/build/title.bmp":"native/build/pause.bmp",FALSE);
    }
    CHECK(glGetError()==GL_NO_ERROR && SwapBuffers(dc));
}

// Exercise both ways into the submenu and leave the current game intact.
static void checkArmyMenu(HWND hwnd,HDC dc){
    CHECK(customLevelId("BATTLE2048")==7);
    for(int i=0;i<campaignCount;i++)SendMessageA(hwnd,WM_KEYDOWN,VK_DOWN,0);
    CHECK(menuPage==LEVELS && !strcmp(menuText(menuRow),"Gungan battle"));
    SendMessageA(hwnd,WM_KEYDOWN,VK_RETURN,0);
    CHECK(menuPage==ARMIES && !menuRow);
    for(int i=0;i<armyCount && battleIds[menuRow]!=menuBattle;i++)
        SendMessageA(hwnd,WM_KEYDOWN,VK_DOWN,0);
    CHECK(menuRow<armyCount && battleIds[menuRow]==menuBattle && customLevelReady(menuBattle));
    drawMenu(hwnd,dc);
    if(menuBattle==7){
        CHECK(!strcmp(menuText(menuRow),"Maximum (2,048)") && !armyTestLaunches);
        SendMessageA(hwnd,WM_KEYDOWN,VK_RETURN,0);
        CHECK(armyTestLaunches==1 && !menuNotice);
    }
    SendMessageA(hwnd,WM_KEYDOWN,VK_ESCAPE,0);
    CHECK(menuPage==LEVELS && menuRow==campaignCount);
    RECT r=menuBounds(hwnd);
    int x=r.left+900*(r.right-r.left)/MENU_W;
    int y=r.top+(rowTop()+rowStep()*campaignCount+12)*(r.bottom-r.top)/MENU_HEIGHT;
    SendMessageA(hwnd,WM_LBUTTONDOWN,0,MAKELPARAM(x,y));
    CHECK(menuPage==ARMIES && !menuRow);
    SendMessageA(hwnd,WM_KEYDOWN,VK_END,0);
    CHECK(menuRow==armyCount && !strcmp(menuText(menuRow),"Back"));
    SendMessageA(hwnd,WM_KEYDOWN,VK_RETURN,0);
    CHECK(menuPage==LEVELS && menuRow==campaignCount);
    if(menuBattle==7){
        CHECK(armyTestLaunches==1);
        puts("Maximum (2,048) menu launch: BATTLE2048 deployment 7; Escape and Back passed");
    }
}
