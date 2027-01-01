// A paused game and the title share one menu. Keep a fixed aspect ratio so
// the disc artwork, text and mouse hit targets use the same coordinates.
enum { PLAYING, ROOT_MENU, LEVELS, BONUS_GAMES, ARMIES, LOADING, MOVIES, CREDITS, LOSS_MENU, RATING, INVENTORY_MENU, SHIP_LOG, DEFENCE_MAPS, DRILL_MENU, LOST_MISSIONS };
enum { MENU_W=1280,MENU_HEIGHT=720, MENU_MID=MENU_W/2, MENU_HALF=198 };
static int menuPage,menuRow,menuEnabled,titleScreen,menuOriginal,saveSuccess;
enum { LOST_WIN=LOST_MISSIONS+1 };
static const char *lostObjective(void);
static int lostNextRow(void){return menuBattle==swampLevelId?1:2;}
static int menuDirty,hasSave;
static int menuSlide;
static DWORD slideStart;
static int openEditor;
static int openMovie=-1;
static const char *menuNotice;
static const char missingPack[]="Files missing. Rebuild the level pack.";
static HANDLE loadWait[2]; // replay confirmed, child exited
static GLuint menuTexture;
static const char *currentLevelName(void){
    if(menuBattle==swampLevelId)return swampTitle;
    if(menuBattle==riverLevelId)return riverTitle;
    if(!menuBattle)return campaignMap?levelNames[D_800B6AD4]:NULL;
    for(int i=0;i<armyCount;i++)if(battleIds[i]==menuBattle){
        static char name[64];
        snprintf(name,sizeof name,"%s: %s",levelNames[campaignCount],armyOptions[i]);
        return name;
    }
    return levelNames[campaignCount+menuBattle-1];
}
enum { titleLevelsRow=1,titleBonusRow,titleLoadRow,moviesRow,creditsRow,
       pauseLoadRow=2,pauseDrillRow=4 };
static const char *const titleOptions[]={
    "New Game",[titleLevelsRow]="Campaign Levels",[titleBonusRow]="Bonus Games",
    [titleLoadRow]="Load Game",[moviesRow]="Movies",[creditsRow]="Credits","Quit"
};
static const char *const pauseOptions[]={
    "Resume","Save Game",[pauseLoadRow]="Load Game","Restart Level",
    [pauseDrillRow]="Performance Test","Inventory","Main Menu"
};
#include "drill_menu.h"
static int loadRow(void){return titleScreen?titleLoadRow:pauseLoadRow;}
static int listPage(void){return menuPage==LEVELS || menuPage==BONUS_GAMES || menuPage==MOVIES;}
static int bonusSubmenu(void){return menuPage==ARMIES || menuPage==DEFENCE_MAPS || menuPage==LOST_MISSIONS;}
static const char *playtestOptions[]={"Resume","Inventory","End playtest"};
static const char *lossOptions[]={"Load game","Restart level","Main menu"};
static WCHAR failureReason[64];
static char lossLabels[4][64];
static int lossLeaving,lossFirst;
enum { LOSS_TOP=84, LOSS_BASE=LOSS_TOP+16, LOSS_STEP=18, LOSS_X=160, LOSS_HALF=60,
       LOSS_ROWS=sizeof lossOptions/sizeof *lossOptions };
// The original title menu plays the behind-the-scenes reel. Also let the
// player revisit individual campaign clips in story order.
static const struct {int id,level;const char *name;} movieRows[]={
    {11,0,"Behind the scenes"},{3,0,"Opening"},{4,1},{5,2},{6,3},{7,5},
    {1,6},{8,8},{9,9},{10,0,"Ending"},{2,0,"LucasArts"},{0,0,"Big Ape Productions"},
    {-1,0,"Back"}
};
_Static_assert(sizeof movieRows/sizeof *movieRows==MOVIE_COUNT+1,"movie menu");
static int menuRows(void){
    if(menuPage==LOST_WIN)return 3;
    if(menuPage==LOADING)return 0;
    if(menuPage==DRILL_MENU)return DR_ROWS;
    if(playEdited)return sizeof playtestOptions/sizeof *playtestOptions;
    if(menuPage==LOSS_MENU)return LOSS_ROWS;
    if(menuPage==LEVELS)return campaignCount+1;
    if(menuPage==BONUS_GAMES)return bonusRows;
    if(menuPage==LOST_MISSIONS)return sizeof lostRows/sizeof *lostRows;
    if(menuPage==ARMIES)return armyCount+1;
    if(menuPage==DEFENCE_MAPS)return sizeof defenceOptions/sizeof *defenceOptions;
    if(menuPage==MOVIES)return MOVIE_COUNT+1;
    return titleScreen?sizeof titleOptions/sizeof *titleOptions:sizeof pauseOptions/sizeof *pauseOptions;
}
static int rowTop(void){
    if(liveLoss)return LOSS_TOP*3;
    if(menuPage==DRILL_MENU)return 263;
    if(listPage())return 182;
    if(menuPage==LOSS_MENU || menuPage==LOST_WIN || playEdited)return 320;
    if(bonusSubmenu())return 280;
    return 252;
}
static int rowStep(void){
    if(liveLoss)return LOSS_STEP*3;
    if(menuPage==DRILL_MENU)return 43;
    if(listPage())return 468/menuRows();
    if(menuPage==ROOT_MENU && !playEdited)return 52;
    return titleScreen?60:56;
}
static void selectRow(int row,int slide){
    int distance=menuRow-row;
    menuSlide=slide && abs(distance)==1?distance*18:0;
    slideStart=GetTickCount();
    menuRow=row;menuDirty=1;menuNotice=NULL;
}
static float slideOffset(DWORD now){
    // As in menu1.c, cross one row by two of the original 18 units per update.
    if(!menuSlide)return 0;
    DWORD elapsed=now-slideStart;
    if(elapsed>=180){menuSlide=0;return 0;}
    return (menuSlide>0?1:-1)*(18-2*(int)(elapsed/20))*rowStep()/18.f;
}
static const char *menuText(int i){
    if(menuPage==LOST_WIN)return !i?lostRows[lostNextRow()].name:i==1?"Start over":"Main menu";
    if(menuPage==DRILL_MENU)return drillOption(i);
    if(playEdited)return playtestOptions[i];
    if(menuPage==LOSS_MENU)return liveLoss?lossLabels[i]:lossOptions[i];
    if(menuPage==MOVIES)return movieRows[i].name?movieRows[i].name:levelNames[movieRows[i].level];
    if(menuPage==LEVELS)return i==campaignCount?"Back":levelNames[i];
    if(menuPage==BONUS_GAMES)return levelNames[campaignCount+i];
    if(menuPage==LOST_MISSIONS)return lostRows[i].name;
    if(menuPage==ARMIES)return armyOptions[i];
    if(menuPage==DEFENCE_MAPS)return defenceOptions[i];
    return titleScreen?titleOptions[i]:pauseOptions[i];
}
static int menuDisabled(int i){
    if(!hasSave && !playEdited && ((menuPage==ROOT_MENU && i==loadRow()) ||
       (menuPage==LOSS_MENU && !i)))return 1;
    return (drillStarted || fixedLevel(menuBattle)) && menuPage==ROOT_MENU && i==1;
}
static void menuShow(int page){
    menuPage=page;selectRow(0,0);
    if(page && drill){
        drill->updated=drill->frames=drill->elapsed=0;
        if(page==DRILL_MENU)drillMeasure();
    }
    resetMouse();
    if(page==ROOT_MENU && !playEdited)hasSave=readSave(0);
}
static int lossReason(int why){
    return why>=6 && why<=13?TEXT_KILLED+why-6:0;
}
static void menuAudioPause(int pause){
    if(!device)return;
    if(pause)waveOutPause(device);
    else waveOutRestart(device);
}
static void openLostWin(void){
    menuAudioPause(1);
    menuShow(LOST_WIN);
}
static void openFailure(HWND hwnd){
    liveLoss=campaignMap || menuBattle;
    if(liveLoss){
        static const unsigned labels[]={TEXT_LOAD_GAME,TEXT_RESTART,TEXT_QUIT,TEXT_SELECT};
        for(int i=0;i<4;i++)CHECK(noticeLabel(labels[i],lossLabels[i]));
        CHECK(!restoring);
        recording=0;
        lossFirst=1;
        memset(&saber,0,sizeof saber);
        setCinematicLetterbox(0);
        endDialog(0);
        D_80086814=D_80086374=stickX=stickY=0;
    }else menuAudioPause(1);
    if(GetCapture()==hwnd)ReleaseCapture();
    menuShow(LOSS_MENU);
    failureReason[0]=0;
    if(lossReason(D_800B6AD8))discLabel(lossReason(D_800B6AD8),failureReason);
    hasSave=readSave(0) && !missingSaveFiles;
    if(!hasSave)menuRow=campaignMap || menuBattle?1:2;
}
static void lossTick(void){
    // Keep the entrance carry and the real death count for restart. A
    // script can still write another result while its actors wind down.
    int why=D_800B6AD8,deaths=combatStats.deaths;
    D_8007774C=2; // INPUT_MENU
    stickX=stickY=D_80086814=D_80086374=0;
    advanceMoving();
    noticeTick();
    advanceLevel(0,0,0,0);
    audioTick();
    D_800B6AD8=why;
    combatStats.deaths=deaths;
}
#include "credits.h"
#include "rating_screen.h"
static void menuBack(void){
    int parent=ROOT_MENU,row;
    switch(menuPage){
    case LOST_MISSIONS:parent=BONUS_GAMES;row=lostRow;break;
    case DEFENCE_MAPS:parent=BONUS_GAMES;row=defenceRow;break;
    case ARMIES:parent=BONUS_GAMES;row=0;break;
    case LEVELS:row=titleLevelsRow;break;
    case BONUS_GAMES:row=titleBonusRow;break;
    case MOVIES:row=moviesRow;break;
    case DRILL_MENU:row=pauseDrillRow;break;
    default:return;
    }
    menuShow(parent);
    selectRow(row,0);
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
    }else menuAudioPause(0);
    menuShow(PLAYING);
}
#include "inventory.h"
// Capture the actual launch request without replacing the menu test process.
static struct { const char *level,*option; int original; } testLaunch;
static void menuLaunch(HWND hwnd,const char *level,int original,const char *option){
    if(saveTest==1){
        CHECK(!testLaunch.level);
        testLaunch.level=level;testLaunch.option=option;testLaunch.original=original;
        return;
    }
    DWORD error=launchGame(level,original,option);
    if(error)MessageBoxA(hwnd,"Windows could not start the level.",
                         menuPage==LEVELS?"Campaign Levels":"Bonus Games",MB_ICONERROR);
    else PostQuitMessage(0);
}
static void checkLaunch(const char *level,int original,const char *option){
    CHECK(testLaunch.level && !strcmp(testLaunch.level,level) && testLaunch.original==original &&
          !strcmp(testLaunch.option,option) && !menuNotice);
    testLaunch.level=NULL;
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
enum { LOAD_CANCELLED=3 };
static int menuLoadResult(void){
    DWORD result=WaitForMultipleObjects(2,loadWait,FALSE,0);
    if(result==WAIT_TIMEOUT)return 0;
    DWORD code=0;
    if(result==WAIT_OBJECT_0+1)GetExitCodeProcess(loadWait[1],&code);
    closeLoadWait();
    if(result==WAIT_OBJECT_0)return 1;
    menuNotice=code==LOAD_CANCELLED?NULL:
        titleScreen || menuPage==LOSS_MENU?"Could not load the saved game.":"Load failed. Your game is still paused.";
    menuDirty=1;
    return -1;
}
static void chooseLoad(void){
    if(!readSave(0)){menuNotice="No readable save";menuDirty=1;}
    else if(missingSaveFiles==2){menuNotice="This version cannot load Expanded saves.";menuDirty=1;}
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
static void returnToTitle(HWND hwnd){
    if(saveTest==1){menuLaunch(hwnd,"",1," --title");return;}
    if(launchGame("",1,transitionTest?" --title --test-cinema":" --title")){
        menuNotice="Windows could not open the main menu.";menuDirty=1;
    }else PostQuitMessage(0);
}
static void menuChoose(HWND hwnd){
    if(menuPage==LOST_WIN){
        int next=lostNextRow();
        if(menuRow==1)chooseRestart();
        else if(menuRow==2)returnToTitle(hwnd);
        else if(!lostReady(next+1)){menuNotice=missingPack;menuDirty=1;}
        else menuLaunch(hwnd,"",0,lostRows[next].option);
    }else if(menuPage==DRILL_MENU){
        if(menuRow==DR_BACK)menuBack();
        else if(menuRow==DR_RESUME)resumeGame();
        else drillChoose(1);
    }else if(menuPage==ROOT_MENU && !titleScreen && menuRow==inventoryRow())openInventory(0);
    else if(playEdited){
        if(!menuRow)resumeGame();
        else PostQuitMessage(0);
    }else if(menuPage==LOSS_MENU){
        if(liveLoss && !lossLeaving){
            lossTone(0);
            if(menuRow){
                // main.c: Restart and Quit darken after confirmation.
                menuNotice=NULL;lossLeaving=1;
                D_8008897C=-1;D_80088A10=0;D_80088A0C=32;
                return;
            }
        }
        if(menuRow==0)chooseLoad();
        else if(menuRow==1)chooseRestart();
        else returnToTitle(hwnd);
        if(lossLeaving && menuNotice){
            lossLeaving=0;
            D_8008897C=1;D_80088A10=0;
        }
    }else if((listPage() || bonusSubmenu()) && menuRow==menuRows()-1){
        menuBack();
    }else if(menuPage==MOVIES){
        openMovie=movieRows[menuRow].id;
    }else if(menuPage==LEVELS){
        menuLaunch(hwnd,campaignLevels[menuRow],1,"");
    }else if(menuPage==LOST_MISSIONS){
        if(!lostReady(menuRow+1)){menuNotice="Mission files missing.";menuDirty=1;return;}
        menuLaunch(hwnd,"",0,lostRows[menuRow].option);
    }else if(menuPage==DEFENCE_MAPS){
        if(!defenceReady(!menuRow)){
            menuNotice=menuRow?"Hangar files missing.":"Generator files missing.";menuDirty=1;
        }
        else menuLaunch(hwnd,"",0,menuRow?" --defence":" --catwalks");
    }else if(menuPage==BONUS_GAMES || menuPage==ARMIES){
        int id;
        if(menuPage==ARMIES){
            id=battleIds[menuRow];
        }else{
            if(menuRow==editorRow){openEditor=1;return;}
            if(menuRow==lostRow){menuShow(LOST_MISSIONS);return;}
            if(menuRow==spaceRow){
                if(!spaceReady()){menuNotice="Space battle files missing.";menuDirty=1;return;}
                menuLaunch(hwnd,"",0," --space --assault");return;
            }
            if(menuRow==defenceRow){menuShow(DEFENCE_MAPS);return;}
            if(menuRow==hangarRow){
                if(!defenceReady(0)){menuNotice="Hangar files missing.";menuDirty=1;return;}
                menuLaunch(hwnd,"",0," --hangar");
                return;
            }
            if(menuRow==riverRow){
                if(!riverReady()){menuNotice="Gardens of Theed files missing.";menuDirty=1;return;}
                menuLaunch(hwnd,"",0," --river");return;
            }
            if(menuRow==podRow){
                if(!podRaceReady()){menuNotice="Mos Espa Arena files missing.";menuDirty=1;return;}
                menuLaunch(hwnd,"",0," --podrace");return;
            }
            if(!menuRow){menuShow(ARMIES);return;}
            id=customIdAt(menuRow);
        }
        if(!customLevelReady(id)){menuNotice=missingPack;menuDirty=1;return;}
        menuLaunch(hwnd,customLevelName(id),0,"");
    }else if(!menuRow)resumeGame();
    else if(menuRow==loadRow())chooseLoad();
    else if(menuRow==menuRows()-1){
        if(titleScreen)PostQuitMessage(0);
        else returnToTitle(hwnd);
    }
    else if(titleScreen && menuRow==titleLevelsRow)menuShow(LEVELS);
    else if(titleScreen && menuRow==titleBonusRow)menuShow(BONUS_GAMES);
    else if(!titleScreen && menuRow==pauseDrillRow)menuShow(DRILL_MENU);
    else if(titleScreen && menuRow==moviesRow)menuShow(MOVIES);
    else if(titleScreen && menuRow==creditsRow)openCredits(0);
    else if(!titleScreen && menuRow==1){
        if(fixedLevel(menuBattle))return;
        if(drillStarted){menuNotice="Restart or load a game to save again.";menuDirty=1;return;}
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
}
static RECT menuBounds(HWND hwnd){
    RECT r;GetClientRect(hwnd,&r);
    if(liveLoss){
        int w=min(r.right,r.bottom*4/3),h=w*3/4;
        int x=(r.right-w)/2,y=(r.bottom-h)/2;
        return (RECT){x,y,x+w,y+h};
    }
    int w=min(r.right,r.bottom*MENU_W/MENU_HEIGHT),h=w*MENU_HEIGHT/MENU_W;
    int x=(r.right-w)/2,y=(r.bottom-h)/2;
    return (RECT){x,y,x+w,y+h};
}
static int menuPoint(HWND hwnd,LPARAM l,int *x,int *y){
    RECT r=menuBounds(hwnd);
    if(r.right<=r.left || r.bottom<=r.top)return 0;
    *x=((short)LOWORD(l)-r.left)*MENU_W/(r.right-r.left);
    *y=((short)HIWORD(l)-r.top)*MENU_HEIGHT/(r.bottom-r.top);
    return *x>=0 && *x<MENU_W && *y>=0 && *y<MENU_HEIGHT;
}
#include "ship_log.h"
static int menuDirection(WPARAM key,int letters){
    if(key==VK_UP || (letters && key=='W'))return -1;
    if(key==VK_DOWN || (letters && key=='S'))return 1;
    return 0;
}
static int menuNextRow(int row,int count,int direction){
    return (row+count+direction)%count;
}
static int menuInput(HWND hwnd,UINT msg,WPARAM key,LPARAM l){
    if(!menuEnabled)return 0;
    if(!menuPage && fixedLevel(menuBattle) && (msg==WM_KILLFOCUS || (msg==WM_ACTIVATEAPP && !key))){
        menuAudioPause(1);
        menuShow(ROOT_MENU);
        return 1;
    }
    if(lossLeaving || loadWait[0] || openMovie>=0 || openEditor)return msg==WM_KEYDOWN || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN;
    if(menuPage==CREDITS)return creditsInput(msg,key,l);
    if(menuPage==RATING)return ratingInput(msg,key,l);
    if(menuPage==SHIP_LOG)return shipLogInput(hwnd,msg,key,l);
    if(msg==WM_KEYDOWN && key=='J' && mission.logs>0 && !titleScreen &&
       (menuPage==PLAYING || menuPage==ROOT_MENU || menuPage==INVENTORY_MENU)){
        if(!(l&(1L<<30)))openShipLog();
        return 1;
    }
    if(menuPage==INVENTORY_MENU){
        int x,y;
        if(msg==WM_KEYDOWN){
            if(mission.logs>0 && (key==VK_TAB || (key==VK_RETURN && inventory.logFocus))){
                if(!(l&(1L<<30)))openShipLog();
            }else if(key==VK_ESCAPE || key=='I' || key==VK_RETURN){
                if(!(l&(1L<<30)))closeInventory();
            }else inventoryMove(key);
        }else if(msg==WM_RBUTTONDOWN)closeInventory();
        else if(msg==WM_MOUSEWHEEL)inventoryMove((short)HIWORD(key)>0?VK_UP:VK_DOWN);
        else if(msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN){
            if(menuPoint(hwnd,l,&x,&y))inventoryMouse(x,y,msg==WM_LBUTTONDOWN);
        }else return 0;
        return 1;
    }
    if(msg==WM_KEYDOWN && key=='I' && !titleScreen && (!menuPage || menuPage==ROOT_MENU)){
        if(!(l&(1L<<30)))openInventory(!menuPage);
        return 1;
    }
    if(msg==WM_KEYDOWN && key==VK_ESCAPE){
        if(l&(1L<<30))return 1;
        if(!menuPage){
            menuAudioPause(1);
            menuShow(ROOT_MENU);
        }else if(menuPage==ROOT_MENU && !titleScreen)resumeGame();
        else menuBack();
        return 1;
    }
    if(!menuPage)return 0;
    if(menuPage==LOADING)return msg==WM_KEYDOWN || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN;
    if(msg==WM_KEYDOWN){
        int n=menuRows();
        if(liveLoss && (l&(1L<<30)))return 1;
        int direction=menuDirection(key,1);
        if(liveLoss && direction)lossTone(1);
        if(menuPage==DRILL_MENU && menuRow<=DR_WHERE && (key==VK_LEFT || key==VK_RIGHT))
            drillChoose(key==VK_RIGHT?1:-1);
        else if(direction)selectRow(menuNextRow(menuRow,n,direction),1);
        else if(key==VK_HOME)selectRow(0,0);
        else if(key==VK_END)selectRow(n-1,0);
        else if(key==VK_RETURN && !(l&(1L<<30))){movieHeld[VK_RETURN]=1;menuChoose(hwnd);return 1;}
        return 1;
    }
    if(msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN){
        int x,y;
        if(!menuPoint(hwnd,l,&x,&y))return 1;
        y-=rowTop();
        int half=liveLoss?LOSS_HALF*4:MENU_HALF;
        if(x>=MENU_MID-half && x<MENU_MID+half && y>=0 && y<rowStep()*menuRows()){
            int row=y/rowStep();
            if(row!=menuRow)selectRow(row,0);
            if(msg==WM_LBUTTONDOWN)menuChoose(hwnd);
        }
        return 1;
    }
    return msg==WM_RBUTTONDOWN;
}
#include "title_art.h"
static void menuImage(void){
    // The scrolling credits and rating include their own text. For ordinary
    // menus only the background lives in this texture, so hovering, sliding
    // and updating the load percentage never resample the whole illustration.
    static int previous=-1;
    int title=menuPage==ROOT_MENU && titleScreen;
    int backdrop=menuPage==CREDITS || menuPage==RATING?-1:title?ROOT_MENU:
                 listPage()?MOVIES:LOADING;
    menuDirty=0;
    if(backdrop>=0 && previous==backdrop)return;
    previous=backdrop;
#ifdef __EMSCRIPTEN__
    HDC dc=wglGetCurrentDC();
    void *pixels=malloc(MENU_W*MENU_HEIGHT*4);
    CHECK(pixels);
    if(backdrop<0)webCreditsBegin();
#else
    BITMAPINFO bi={0};
    bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=MENU_W;bi.bmiHeader.biHeight=-MENU_HEIGHT;
    bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
    void *pixels;
    HDC dc=CreateCompatibleDC(NULL);
    HBITMAP image=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,NULL,0);
    CHECK(dc && image && pixels);
    HGDIOBJ old=SelectObject(dc,image);
#endif
    static u16 art[240][320];
    if(!menuTexture){
        size_t n;
        unsigned char *data=gameResource("modding/extracted/ETITLE.VRM",163840,&n);
        CHECK(data && n==163840);
        memcpy(art,data,sizeof art);
        free(data);
        glGenTextures(1,&menuTexture);
    }
    if(menuPage==CREDITS)drawCredits(dc,pixels,art);
    else if(menuPage==RATING)drawRating(dc,pixels,art);
    else titleBackdrop(pixels,art,title);
#ifdef __EMSCRIPTEN__
    if(backdrop<0)webCreditsEnd(pixels);
#else
    GdiFlush();
#endif
    glBindTexture(GL_TEXTURE_2D,menuTexture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,MENU_W,MENU_HEIGHT,0,GL_BGRA_EXT,GL_UNSIGNED_BYTE,pixels);
#ifdef __EMSCRIPTEN__
    free(pixels);
#else
    SelectObject(dc,old);
    DeleteObject(image);DeleteDC(dc);
#endif
}
#include "failure_overlay.h"
static void drawFrame(int w,int h,int battle,int shieldTest,const CameraView *inspect);
static void drawMenuPage(RECT r,RECT client){
    hudBegin(MENU_W);
    glViewport(r.left,client.bottom-r.bottom,r.right-r.left,r.bottom-r.top);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    glScalef(1,240.f/MENU_HEIGHT,1);
    if(menuPage==INVENTORY_MENU)drawInventory();
    else if(menuPage==SHIP_LOG)drawShipLog();
    else{
        if(menuDirty)menuImage();
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D,menuTexture);glColor3f(1,1,1);
        glBegin(GL_QUADS);
        glTexCoord2i(0,0);glVertex2i(0,0);glTexCoord2i(0,1);glVertex2i(0,MENU_HEIGHT);
        glTexCoord2i(1,1);glVertex2i(MENU_W,MENU_HEIGHT);glTexCoord2i(1,0);glVertex2i(MENU_W,0);
        glEnd();
        if(menuPage!=CREDITS && menuPage!=RATING)drawOptions();
    }
    hudEnd();
}
static void drawMenu(HWND hwnd,HDC dc){
    RECT r=menuBounds(hwnd),client;
    GetClientRect(hwnd,&client);
    if(!liveLoss)drawMenuPage(r,client);
    else{
        if(!client.right || !client.bottom)return;
        if(following)follow();
        drawFrame(client.right,client.bottom,customMapId(menuBattle),0,NULL);
        if(!lossLeaving){
            hudBegin(320);
            glViewport(r.left,client.bottom-r.bottom,r.right-r.left,r.bottom-r.top);
            drawLoss();
            hudEnd();
        }
    }
    if(cinemaCapture){
        captureTo(cinemaCapture,client.right,client.bottom);cinemaCapture=NULL;
    }else if(saveTest==1){
        capture(client.right,client.bottom);
        CopyFileA("native/build/level.bmp",menuPage==LEVELS?"native/build/select.bmp":menuPage==BONUS_GAMES?"native/build/bonus.bmp":
            menuPage==ARMIES?"native/build/army.bmp":
            titleScreen?"native/build/title.bmp":"native/build/pause.bmp",FALSE);
    }
    CHECK(glGetError()==GL_NO_ERROR && SwapBuffers(dc));
}

// Exercise both ways into the submenu and leave the current game intact.
static void checkArmyMenu(HWND hwnd,HDC dc){
    CHECK(customLevelId("BATTLE2048")==7);
    CHECK(menuPage==BONUS_GAMES && !menuRow && !strcmp(menuText(menuRow),"Gungan battle"));
    SendMessageA(hwnd,WM_KEYDOWN,VK_RETURN,0);
    CHECK(menuPage==ARMIES && !menuRow);
    for(int i=0;i<armyCount && battleIds[menuRow]!=menuBattle;i++)
        SendMessageA(hwnd,WM_KEYDOWN,VK_DOWN,0);
    CHECK(menuRow<armyCount && battleIds[menuRow]==menuBattle && customLevelReady(menuBattle));
    drawMenu(hwnd,dc);
    if(menuBattle==7)CHECK(!strcmp(menuText(menuRow),"Maximum (2,048)"));
    SendMessageA(hwnd,WM_KEYDOWN,VK_RETURN,0);
    checkLaunch(customLevelName(menuBattle),0,"");
    SendMessageA(hwnd,WM_KEYDOWN,VK_ESCAPE,0);
    CHECK(menuPage==BONUS_GAMES && !menuRow);
    RECT r=menuBounds(hwnd);
    int x=r.left+MENU_MID*(r.right-r.left)/MENU_W;
    int y=r.top+(rowTop()+rowStep()/2)*(r.bottom-r.top)/MENU_HEIGHT;
    SendMessageA(hwnd,WM_LBUTTONDOWN,0,MAKELPARAM(x,y));
    CHECK(menuPage==ARMIES && !menuRow);
    SendMessageA(hwnd,WM_KEYDOWN,VK_END,0);
    CHECK(menuRow==armyCount && !strcmp(menuText(menuRow),"Back"));
    SendMessageA(hwnd,WM_KEYDOWN,VK_RETURN,0);
    CHECK(menuPage==BONUS_GAMES && !menuRow);
    if(menuBattle==7){
        puts("Maximum (2,048) menu launch: BATTLE2048 deployment 7; Escape and Back passed");
    }
}
