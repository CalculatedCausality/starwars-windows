#ifndef NATIVE_PROGRESSION_H
#define NATIVE_PROGRESSION_H

/* src/main.c: D_800792A4[].file, in disc/SLES_020.34 at 0x792d0-0xf800. */
static const char *const campaignLevels[]={
    "FEDSHIP","SWAMP","GUNGA","GARDEN","QUEEN","ESPA",
    "RACE","MAUL","BIGCITY","ASSAULT","FINAL"
};
enum { campaignCount=sizeof campaignLevels/sizeof campaignLevels[0] };

/* Recovered actor code indexes lighting tables with D_800B6AD4. Keep
   its default index for custom maps and track membership separately. */
static int campaignMap;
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

/* Pass the exact executable path separately. Only fixed campaign names
   enter the writable command line, and the child inherits the game cwd. */
static DWORD launchGame(const char *next,int original,const char *option){
    WCHAR exe[MAX_PATH],command[64];
    DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
    if(!n)return GetLastError();
    if(n>=MAX_PATH)return ERROR_FILENAME_EXCED_RANGE;
    char args[64];
    int len=snprintf(args,sizeof args,"level.exe %s%s%s",next,original?" --original":"",
                     option);
    if(len<0 || (size_t)len>=sizeof args)return ERROR_INSUFFICIENT_BUFFER;
    if(!MultiByteToWideChar(CP_UTF8,0,args,-1,command,64))return GetLastError();
    STARTUPINFOW startup={0};
    PROCESS_INFORMATION child={0};
    startup.cb=sizeof startup;
    if(!CreateProcessW(exe,command,NULL,NULL,FALSE,0,NULL,NULL,&startup,&child))
        return GetLastError();
    if(scenario==FINISH){
        DWORD code;
        CHECK(WaitForSingleObject(child.hProcess,30000)==WAIT_OBJECT_0);
        CHECK(GetExitCodeProcess(child.hProcess,&code) && !code);
        printf("Next level %s passed startup\n",next);
    }
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    return ERROR_SUCCESS;
}

/* After runTick in interactive play: true means leave via viewer cleanup. */
static int progressionAfterTick(HWND hwnd,int original){
    if(D_800B6AD8!=3)return 0; /* OVER_WON, set by src/hud.c script action 1 */
    if(!campaignMap || (unsigned)D_800B6AD4>=campaignCount-1){
        MessageBoxW(hwnd,D_800B6AD4==campaignCount-1?L"Campaign complete!":L"Level complete!",
                    L"Native",MB_OK|MB_ICONINFORMATION);
        return 1;
    }
    const char *next=campaignLevels[D_800B6AD4+1];
    for(;;){
        DWORD error=launchGame(next,original,scenario==FINISH?" --capture":"");
        if(!error)return 1;
        char message[160];
        snprintf(message,sizeof message,"Could not start %s (Windows error %lu).\nRetry or cancel to exit.",
                 next,(unsigned long)error);
        if(MessageBoxA(hwnd,message,"Native",MB_RETRYCANCEL|MB_ICONERROR)!=IDRETRY)return 1;
    }
}

#endif
