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

#include "carry.h"
static int transitionTest;

/* Pass the exact executable path separately. The only variable argument
   besides fixed campaign names and options is hexadecimal campaign data. */
static DWORD launchWithCarry(const char *next,int original,const char *option,const CampaignCarry *carry){
    WCHAR exe[MAX_PATH],command[96+carryChars];
    DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
    if(!n)return GetLastError();
    if(n>=MAX_PATH)return ERROR_FILENAME_EXCED_RANGE;
    char args[96+carryChars];
    int len=snprintf(args,96,"level.exe %s%s%s%s",next,original?" --original":"",
                     option,carry?" --carry=":"");
    if(len<0 || len>=96)return ERROR_INSUFFICIENT_BUFFER;
    if(carry)encodeCarry(args+len,carry);
    if(!MultiByteToWideChar(CP_UTF8,0,args,-1,command,96+carryChars))return GetLastError();
    STARTUPINFOW startup={0};
    PROCESS_INFORMATION child={0};
    startup.cb=sizeof startup;
    if(!CreateProcessW(exe,command,NULL,NULL,FALSE,0,NULL,NULL,&startup,&child))
        return GetLastError();
    if(scenario==FINISH || transitionTest){
        DWORD code;
        CHECK(WaitForSingleObject(child.hProcess,30000)==WAIT_OBJECT_0);
        CHECK(GetExitCodeProcess(child.hProcess,&code) && !code);
        if(scenario==FINISH)printf("Next level %s passed startup\n",next);
        else printf("Campaign child passed: %s%s\n",next,option);
    }
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    return ERROR_SUCCESS;
}
static DWORD launchGame(const char *next,int original,const char *option){
    return launchWithCarry(next,original,option,NULL);
}
static DWORD restartGame(int original,int battle){
    return launchWithCarry(campaignLevels[D_800B6AD4],original,
                           transitionTest?" --capture --test-restart":battle?" --battle":"",
                           initialCarry.level?&initialCarry:NULL);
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
    if(scenario==FINISH){
        CHECK(D_800B8894==0);
        D_800B2F10->health=73;
        D_8007A7A8->force=2048;
        CHECK(D_800B2F10->first==1);
        D_800B2F10->ammo[1]=0;
        D_800B2F10->ammo[2]=37;
        D_800B7D0C[itemOffset]|=8; // menu2.c: FIRST_ITEM = bit 51
        D_800B8630[2].health=61;
        D_800B7D0C[1249]=0x52;
    }
    CampaignCarry carry=captureCarry(D_800B6AD4+1);
    CHECK(validCarry(&carry,D_800B6AD4+1));
    for(;;){
        const char *option=scenario==FINISH?" --capture --test-carry":transitionTest?" --test-menu":"";
        DWORD error=launchWithCarry(next,original,option,&carry);
        if(!error)return 1;
        CHECK(scenario!=FINISH && !transitionTest);
        char message[160];
        snprintf(message,sizeof message,"Could not start %s (Windows error %lu).\nRetry or cancel to exit.",
                 next,(unsigned long)error);
        if(MessageBoxA(hwnd,message,"Native",MB_RETRYCANCEL|MB_ICONERROR)!=IDRETRY)return 1;
    }
}

#endif
