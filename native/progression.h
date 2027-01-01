#ifndef NATIVE_PROGRESSION_H
#define NATIVE_PROGRESSION_H

#include "levels.h"
static int menuBattle,customExit;
static int originalFilesReady(const char *const files[]){
    for(unsigned i=0;files[i];i++){
        char path[64];
        snprintf(path,sizeof path,"modding/extracted/%s",files[i]);
        if(!worldHas(ASSET_PATH("world.tpr"),path))return 0;
    }
    size_t bytes;
    return assetBlock("HBAR",&bytes)!=NULL;
}
static int podRaceReady(void){
    const char *files[]={"RACE.LVL","RACE.VRM","RACE.VRJ","FRONT.VRM",NULL};
    return originalFilesReady(files);
}
static int spaceReady(void){
    const char *files[]={"QUEEN.LVL","QUEEN.VRM","FEDSHIP.LVL","FEDSHIP.VRM","FEDSHIP.VRJ","FRONT.VRM",NULL};
    return originalFilesReady(files);
}
static int defenceReady(int catwalks){
    const char *files[]={"ASSAULT.LVL","ASSAULT.VRM","FRONT.VRM",
                        catwalks?"FINAL.LVL":"FEDSHIP.LVL",catwalks?"FINAL.VRJ":"FEDSHIP.VRJ",NULL};
    return originalFilesReady(files);
}
static int riverReady(void){
    const char *files[]={"GARDEN.LVL","GARDEN.VRM","GARDEN.VRJ","FRONT.VRM","TPAGE1.BTP",NULL};
    return originalFilesReady(files);
}
static int customLevelReady(int id){
    const char *name=customLevelName(id);
    if(!name)return 0;
    int map=customMapId(id);
    static const char *const extensions[]={"LVL","VRM","VRJ","MIS"};
    for(unsigned i=0;i<sizeof extensions/sizeof extensions[0];i++){
        if(i==3 && map==1)continue;
        char path[MAX_PATH];
        snprintf(path,sizeof path,"modding/built/%s.%s",i?customLevelName(map):name,extensions[i]);
        if(i==3){
            DWORD attr=GetFileAttributesA(path);
            if(attr==INVALID_FILE_ATTRIBUTES || (attr&FILE_ATTRIBUTE_DIRECTORY))return 0;
        }else if(!worldHas(ASSET_PATH("world.tpr"),path))return 0;
    }
    return 1;
}

static const char riverTitle[]="Across the river";
static const char swampTitle[]="Swamp STAP";
static const struct {const char *name,*option;} lostRows[]={
    {swampTitle," --stap"},{riverTitle," --antitank"},{"Obi-Wan's AAT"," --aat"},{"Back",NULL}
};
static int lostLevel(int mode){
    return mode==1?swampLevelId:mode==2?riverLevelId:0;
}
static int lostReady(int mode){
    return mode==3?riverReady():customLevelReady(lostLevel(mode));
}
static int lostOption(const char *arg){
    for(int i=0;lostRows[i].option;i++)
        if(!strcmp(arg,lostRows[i].option+1))return i+1;
    return 0;
}

/* Recovered actor code indexes lighting tables with D_800B6AD4. Keep
   its default index for custom maps and track membership separately. */
static void progressionStart(const char *base){
    campaignMap=0;
    D_800B6AD4=0;
    for(int i=0;i<campaignCount;i++){
        if(!_stricmp(base,campaignLevels[i])){
            campaignMap=1;
            D_800B6AD4=i;
            return;
        }
    }
}

#include "carry.h"
// actor6.c finishes the death animation with outcome 5. The script
// action in hud.c can fail a mission while the player is still alive.
static int levelFailed(void){return D_800B6AD8>=5 && D_800B6AD8<=13;}
#include "rating.h"
static int transitionTest;

/* Pass the executable path separately. A menu load inherits just one
   event; the caller keeps the current level until the replay sets it. */
static DWORD launchProcess(const char *next,int original,const char *option,const CampaignCarry *carry,
                           const CampaignRating *history,HANDLE ready,HANDLE *process){
    enum { capacity=96+carryChars+sizeof(" --rating=")+ratingChars };
#ifndef __EMSCRIPTEN__
    WCHAR exe[MAX_PATH],command[capacity];
    DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
    if(!n)return GetLastError();
    if(n>=MAX_PATH)return ERROR_FILENAME_EXCED_RANGE;
#endif
    char args[capacity];
    int len=snprintf(args,96,"level.exe %s%s%s%s",next,original?" --original":"",
                     option,carry?" --carry=":"");
    if(len<0 || len>=96)return ERROR_INSUFFICIENT_BUFFER;
    // Only menu loads inherit a ready event. Pass the attempt alongside
    // it without writing the slot or changing the paused parent's state.
    unsigned snapshot=ready && campaignMap?retrySnapshot():0;
    if(snapshot){
        int n=snprintf(args+len,96-len," --retry=%u",snapshot);
        if(n<0 || n>=96-len)return ERROR_INSUFFICIENT_BUFFER;
        len+=n;
    }
    if(carry)encodeState(args+len,carry,sizeof *carry);
    if(history){
        strcat(args," --rating=");
        encodeState(args+strlen(args),history,sizeof *history);
    }
#ifdef __EMSCRIPTEN__
    webLaunch(args,ready,process);
#else
    if(!MultiByteToWideChar(CP_UTF8,0,args,-1,command,capacity))return GetLastError();
    STARTUPINFOEXW startup={0};
    PROCESS_INFORMATION child={0};
    startup.StartupInfo.cb=ready?sizeof startup:sizeof startup.StartupInfo;
    DWORD error=ERROR_SUCCESS;
    if(ready){
        SIZE_T bytes=0;
        InitializeProcThreadAttributeList(NULL,1,0,&bytes);
        if(!bytes)return GetLastError();
        startup.lpAttributeList=malloc(bytes);
        if(!startup.lpAttributeList)return ERROR_OUTOFMEMORY;
        if(!InitializeProcThreadAttributeList(startup.lpAttributeList,1,0,&bytes)){
            error=GetLastError();
            free(startup.lpAttributeList);
            return error;
        }
        if(!UpdateProcThreadAttribute(startup.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                      &ready,sizeof ready,NULL,NULL))error=GetLastError();
    }
    if(!error && !CreateProcessW(exe,command,NULL,NULL,!!ready,ready?EXTENDED_STARTUPINFO_PRESENT:0,
                                 NULL,NULL,&startup.StartupInfo,&child))error=GetLastError();
    if(ready){
        DeleteProcThreadAttributeList(startup.lpAttributeList);
        free(startup.lpAttributeList);
    }
    if(error)return error;
    CloseHandle(child.hThread);
    *process=child.hProcess;
#endif
    return ERROR_SUCCESS;
}
static DWORD launchWithCarry(const char *next,int original,const char *option,
                             const CampaignCarry *carry,const CampaignRating *history){
    HANDLE process;
    DWORD error=launchProcess(next,original,option,carry,history,NULL,&process);
    if(error)return error;
    if(scenario==FINISH || transitionTest){
        DWORD code;
        CHECK(WaitForSingleObject(process,30000)==WAIT_OBJECT_0);
        CHECK(GetExitCodeProcess(process,&code) && !code);
        if(scenario==FINISH)printf("Next level %s passed startup\n",next);
        else if(menuBattle && !strcmp(option," --test-menu"))printf("Custom child passed: %s%s\n",next,option);
        else printf("Campaign child passed: %s%s\n",next,option);
    }
    CloseHandle(process);
    return ERROR_SUCCESS;
}
static DWORD launchGame(const char *next,int original,const char *option){
    // The title starts its own FEDSHIP in place. Selecting the same map
    // from Campaign Levels launches a child with no campaign history.
    if(original && !*option && !strcmp(next,campaignLevels[0])){
        CampaignRating selected=startRating(0,0);
        return launchWithCarry(next,original,option,NULL,&selected);
    }
    return launchWithCarry(next,original,option,NULL,NULL);
}
static DWORD restartGame(int original,int battle){
    if(battle){
        if(!customLevelReady(battle))return ERROR_FILE_NOT_FOUND;
        return launchGame(customLevelName(battle),0,transitionTest?" --capture":"");
    }
    CHECK(original);
    CampaignRating history=resultRating(0);
    return launchWithCarry(campaignLevels[D_800B6AD4],1,
                           transitionTest?(initialCarry.level?" --capture --test-restart":" --capture"):"",
                           initialCarry.level?&initialCarry:NULL,&history);
}

static void openFailure(HWND hwnd);

static void offerCustomLevel(HWND hwnd,int next){
    static const char *const titles[]={NULL,"Gungan battle","Canyon assault","Relay defence",
        NULL,"Gungan battle: Large (512)","Gungan battle: Massive (1,024)",
        "Gungan battle: Maximum (2,048)"};
    _Static_assert(sizeof titles/sizeof *titles==customSlots,"custom level titles");
    CHECK(customLevelName(menuBattle) && customLevelName(next));
    char message[160];
    snprintf(message,sizeof message,"%s complete. Play %s?",titles[menuBattle],titles[next]);
    if(transitionTest){
        printf("Custom offer: %s\n",message);
        if(transitionTest==2){puts("Custom offer declined");return;}
    }else if(MessageBoxA(hwnd,message,"Bonus Games",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
    if(!customLevelReady(next))
        snprintf(message,sizeof message,"%s files are missing. Rebuild the level pack.",titles[next]);
    else if(launchGame(customLevelName(next),0,transitionTest?" --test-menu":""))
        snprintf(message,sizeof message,"Windows could not start %s.",titles[next]);
    else return;
    if(transitionTest)puts(message);
    else MessageBoxA(hwnd,message,"Bonus Games",MB_ICONERROR);
}

/* After runTick in interactive play: true means leave via viewer cleanup. */
static int progressionAfterTick(HWND hwnd,int original){
    if(playEdited){
        if(!levelFailed() && D_800B6AD8!=3)return 0;
        MessageBoxA(hwnd,levelFailed()?"Mission failed.":"Level complete.","Playtest",MB_OK|MB_ICONINFORMATION);
        return 1;
    }
    if(levelFailed()){
        openFailure(hwnd);
        return 0;
    }
    if(D_800B6AD8!=3)return 0; /* OVER_WON, set by script action 1 */
    if(drillStarted){
        MessageBoxA(hwnd,"Level complete. Your saved game is unchanged.","Performance Test",MB_OK|MB_ICONINFORMATION);
        return 1;
    }
    if(fixedLevel(menuBattle)){
        int next=menuBattle==swampLevelId?1:2;
        char message[128];
        snprintf(message,sizeof message,"%s complete. Play %s?",lostRows[next-1].name,lostRows[next].name);
        if(MessageBoxA(hwnd,message,"Lost missions",MB_YESNO|MB_ICONQUESTION)==IDYES &&
           (!lostReady(next+1) || launchGame("",0,lostRows[next].option)))
            MessageBoxA(hwnd,"Could not start the next mission. Check the game files.","Lost missions",MB_ICONERROR);
        return 1;
    }
    if(menuBattle && (customExit || menuBattle==2)){
        if(!D_8007A7A8->dead && !restoring)offerCustomLevel(hwnd,customExit?customExit:3);
        return 1;
    }
    if(menuBattle && transitionTest){puts("Custom level complete");return 1;}
    if(customMapId(menuBattle)==1){
        MessageBoxA(hwnd,"Gungan battle complete!","Gungan battle",MB_OK|MB_ICONINFORMATION);
        return 1;
    }
    if(menuBattle==3){
        MessageBoxA(hwnd,"Relay defence complete!","Bonus Games",MB_OK|MB_ICONINFORMATION);
        return 1;
    }
    if(campaignMap && D_800B6AD4==campaignCount-1){
        if(!transitionTest){
            if(device)waveOutReset(device);
            if(playMovie(hwnd,wglGetCurrentDC(),10)<0)return 1;
        }
        // The title always owns a fresh FEDSHIP. New game must never
        // resume the final level, inherit its items or replay the logos.
        CampaignRating history=resultRating(1);
        DWORD error=launchWithCarry("",1,transitionTest?" --credits --test-cinema":" --credits",
                                    NULL,&history);
        if(error){
            CHECK(!transitionTest);
            MessageBoxA(hwnd,"Campaign complete. Windows could not reopen the main menu.",
                        "The Final Battle",MB_OK|MB_ICONERROR);
        }
        return 1;
    }
    if(!campaignMap){
        MessageBoxW(hwnd,L"Level complete!",L"Native",MB_OK|MB_ICONINFORMATION);
        return 1;
    }
    const char *next=campaignLevels[D_800B6AD4+1];
    if(scenario==FINISH){
        CHECK(D_800B8894==0);
        D_800B2F10->health=73;
        D_8007A7A8->force=2048;
        CHECK(D_800B2F10->firstWeapon==1);
        D_800B2F10->ammo[1]=0;
        D_800B2F10->ammo[2]=37;
        D_800B7D0C[itemOffset]|=8; // menu2.c: FIRST_ITEM = bit 51
        characterStatus[2].health=61;
        D_800B7D0C[121]=0xff; // two active firing turns and six neighbouring flags
        D_800B7D0C[1249]=0x52;
    }
    CHECK(original);
    CampaignCarry carry=captureCarry(D_800B6AD4+1);
    if(scenario==FINISH){
        CHECK(D_800B7D0C[121]==0xff && carry.flags[121]==0xff);
    }
    CampaignRating history=resultRating(1);
    CHECK(validCarry(&carry,D_800B6AD4+1));
    const char *option=scenario==FINISH?" --capture --test-carry":transitionTest?" --test-menu":"";
    for(;;){
        DWORD error=launchWithCarry(next,1,option,&carry,&history);
        if(!error)return 1;
        CHECK(scenario!=FINISH && !transitionTest);
        char message[160];
        snprintf(message,sizeof message,"Could not start %s (Windows error %lu).\nRetry or cancel to exit.",
                 next,(unsigned long)error);
        if(MessageBoxA(hwnd,message,"Native",MB_RETRYCANCEL|MB_ICONERROR)!=IDRETRY)return 1;
    }
}

#endif
