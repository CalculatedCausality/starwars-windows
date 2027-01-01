// Re-run the recovered game from a clean level, never serialise pointers.
#include <stddef.h>
// V3 keeps the V2 layout. Older readers must reject the slot before
// interpreting skill, destroyer and tank flags as guard input, or missing
// the SLING_SHOCK flag (pad bit 32 after frame zero, fix/real-deaths).
enum { SAVE_V1=0x504d0001, SAVE_V2=0x504d0002, SAVE_VERSION=0x504d0003 };
typedef struct {s8 x,y;u8 actions,block;u16 buttons;u8 combo,pad;} InputFrame;
_Static_assert(sizeof(InputFrame)==8,"Windows replay frame layout");
// Older frames sent 1 to block. Keep their original close-range behaviour
// when replaying, even after saving again with extra native guard inputs.
enum { NATIVE_GUARD=2, GUARD_MASK=3 };
// Frame zero reserves pad for the campaign rating. On later frames the
// flags keep older input streams intact when the player resumes and saves.
enum { KEEP_BURST=1, BREAK_RIFLE=2, SWIM_WALLS=4, HOLD_PERIMETER=8, SHIMMY_AXIS=16, SLING_SHOCK=32 };
// combo used to be a boolean. Keep bit zero for the attack. Mark each
// affected frame, so resuming and resaving an old replay keeps its timing.
enum { COMBO_ATTACK=1, COMBO_SPIDER=2, COMBO_SCATTER=4, COMBO_FADE=8, COMBO_TALK_INPUT=16, COMBO_DIALOG=32, COMBO_WIDE_DISTANCE=64, COMBO_SHOCK=128 };
typedef struct {
    unsigned version,level,original,battle,count,levelHash;
    SVec at;
    int health,actors,kills;
    float viewYaw,viewPitch;
    CampaignCarry initial;
} SaveHeader;
static SaveHeader saved;
static InputFrame *inputs;
static unsigned inputCapacity;
static int recording,saveTest,missingSaveFiles;
static wchar_t savePath[MAX_PATH],tempPath[MAX_PATH];
static void saveLocation(void){
    if(saveTest){
        wcscpy(savePath,L"native\\build\\menu-test.sav");
#ifndef __EMSCRIPTEN__
    }else if(packedGame){
        // A portable copy owns its slot, also when started from Explorer.
        CreateDirectoryW(L"saves",NULL);
        wcscpy(savePath,L"saves\\game.sav");
#endif
    }else{
        DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",savePath,MAX_PATH);
        if(!n || n>MAX_PATH-48){savePath[0]=0;return;}
        wcscat(savePath,L"\\PhantomMenaceNative");
        CreateDirectoryW(savePath,NULL);
        wcscat(savePath,L"\\game.sav");
    }
    wcscpy(tempPath,savePath);wcscat(tempPath,L".tmp");
}
static unsigned extendFingerprint(unsigned hash,const u8 *p,unsigned size){
    for(unsigned i=0;i<size;i++)hash=(hash^p[i])*16777619u;
    return hash;
}
static unsigned fingerprint(const u8 *p,unsigned size){
    return extendFingerprint(2166136261u,p,size);
}
#include "rating_save.h"
static void recordInput(unsigned tick,int *actions,int *buttons,int *block,Player *p){
    if(restoring){
        InputFrame f=inputs[tick];
        // A partial shimmy and a fighter turn can have the same signed
        // byte. Only marked frames use the original stick's 32-unit steps.
        stickX=f.x*(tick && (f.pad&SHIMMY_AXIS)?32:4096);stickY=f.y*4096;
        *actions=f.actions;*buttons=f.buttons;*block=f.block&GUARD_MASK;
        if(f.combo&COMBO_ATTACK)p->attackIdle=1;
    }else if(recording){
        if(tick>=inputCapacity){
            unsigned n=inputCapacity?inputCapacity*2:4096;
            InputFrame *more=realloc(inputs,n*sizeof *inputs);
            if(!more){recording=0;return;}
            inputs=more;inputCapacity=n;
        }
        int partial=tick && stickX%4096;
        inputs[tick]=(InputFrame){stickX/(partial?32:4096),stickY/4096,*actions,
            *block?NATIVE_GUARD:0,*buttons,p->attackIdle==1,partial?SHIMMY_AXIS:0};
    }
}
static int replayEffect(u8 bit){
    if(restoring)return (inputs[ticks].combo&bit)!=0;
    if(recording)inputs[ticks].combo|=bit;
    return 1;
}
#include "rule_frame.h"
static int replayPad(u8 bit){
    if(!ticks)return 0;
    if(restoring)return (inputs[ticks].pad&bit)!=0;
    if(recording)inputs[ticks].pad|=bit;
    return 1;
}
static int swimWallSweep(const SVec *from,const SVec *to){
    Player *p=D_8007A7A8;
    return p && from==&p->at && to==&p->to && p->state==STATE_SWIM && replayPad(SWIM_WALLS);
}
static int useHoldPerimeters(void){
    return replayPad(HOLD_PERIMETER);
}
// Keep the same handle across both renames. A second game must not truncate
// our temporary files or choose a tag while the companion is still pending.
// Windows drops the exclusive handle even if the writer exits unexpectedly.
static HANDLE lockSaveSlot(void){
    WCHAR path[MAX_PATH];
    wcscpy(path,savePath);
    wcscat(path,L".lock");
    return CreateFileW(path,GENERIC_WRITE,0,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
}
static int writeSave(unsigned count,int original,int battle){
    SaveHeader h={SAVE_VERSION,D_800B6AD4,original,battle,count,levelHash,
        D_8007A7A8->at,D_800B2F10->health,actors.count,combatStats.kills,yaw,pitch,initialCarry};
    FILE *f=_wfsopen(tempPath,L"wb",_SH_DENYRW);if(!f)return 0;
    inputs[0].pad=battle?0:nextRatingTag();
    unsigned check=fingerprint((u8*)inputs,count*sizeof *inputs)^fingerprint((u8*)&h,sizeof h);
    int ok=fwrite(&h,sizeof h,1,f)==1 && fwrite(inputs,sizeof *inputs,count,f)==count &&
        fwrite(&check,sizeof check,1,f)==1;
    if(fclose(f) || !ok || !MoveFileExW(tempPath,savePath,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return 0;
    ratingSaveMissed=!battle && !writeRatingFile(check);
    if(ratingSaveMissed)fprintf(stderr,"Campaign rating not saved\n");
    return 1;
}
static int saveGame(unsigned count,int original,int battle){
    if(!recording || !savePath[0] || !count || count>2000000 || D_8007A7A8->dead || levelFailed())return 0;
    if(battle && (!customLevelName(battle) || original || D_800B6AD4!=3 || initialCarry.level))return 0;
    HANDLE lock=lockSaveSlot();
    if(lock==INVALID_HANDLE_VALUE)return 0;
    int ok=writeSave(count,original,battle);
#ifdef __EMSCRIPTEN__
    if(ok && !saveTest)ok=webPersist();
#endif
    CloseHandle(lock);
    return ok;
}
static int readSaveChecked(int load,const CampaignCarry *expected){
    missingSaveFiles=0;
    if(!savePath[0])return 0;
    FILE *f=_wfopen(savePath,L"rb");if(!f)return 0;
    // Version 1 always started with fresh status and flags. Hash only the
    // original prefix for those saves; menu probes must never change carry.
    SaveHeader h={0};unsigned check;
    size_t headerBytes=offsetof(SaveHeader,initial);
    int ok=fread(&h,headerBytes,1,f)==1 && h.version>=SAVE_V1 && h.version<=SAVE_VERSION && h.level<campaignCount &&
        h.battle<customSlots && h.original<=1 && (!h.battle || (h.level==3 && !h.original)) &&
        h.count && h.count<=2000000 && isfinite(h.viewYaw) && isfinite(h.viewPitch);
    if(ok && h.version>=SAVE_V2){
        headerBytes=sizeof h;
        ok=fread(&h.initial,sizeof h.initial,1,f)==1 && validCarry(&h.initial,h.level) &&
            !(h.battle && h.initial.level);
    }
    if(ok && expected)ok=!memcmp(&h.initial,expected,sizeof h.initial);
    InputFrame *data=ok?malloc(h.count*sizeof *data):NULL;
    ok=data && fread(data,sizeof *data,h.count,f)==h.count && fread(&check,sizeof check,1,f)==1 &&
        fgetc(f)==EOF && check==(fingerprint((u8*)data,h.count*sizeof *data)^fingerprint((u8*)&h,headerBytes));
    // Keep overwrite confirmation for an archived campaign or missing bonus
    // map. An Expanded input stream cannot be replayed on a Base level.
    if(ok && !h.battle && !h.original){
        missingSaveFiles=2;
        if(load)ok=0;
    }
    if(ok && h.battle && !customLevelReady(h.battle)){
        missingSaveFiles=1;
        if(load)ok=0;
    }
    if(ok && load){
        saved=h;initialCarry=h.initial;inputs=data;inputCapacity=h.count;restoring=1;
        if(!h.battle)rating=loadRating(&h,data,check);
    }else free(data);
    // Keep the replay open until its companion is read so another writer
    // cannot replace the replay between the two reads.
    fclose(f);
    return ok;
}
static int readSave(int load){
    return readSaveChecked(load,NULL);
}

// Only offer a fresh start for a known disc replay on its restored map.
// A changed script, a damaged map or the reverse transition still fails.
static int restartChangedSave(HWND hwnd){
    static const unsigned hashes[campaignCount][2]={
        [6]={0xce0e7332u,0xf2f14dd0u}, // Mos Espa Arena
        [8]={0xf61722ebu,0x3463835eu}, // Coruscant
        [10]={0x93186f02u,0xc00fe171u} // The Final Battle
    };
    const unsigned *pair=hashes[saved.level];
    if(!saved.original || saved.battle || !pair[0] ||
       saved.levelHash!=pair[0] || levelHash!=pair[1])return 0;
    const char *message="This level has new content. You need to start it again. "
                        "Your save will stay unchanged. Restart the level now?";
    fprintf(stderr,"%s\n",message);
    if(saveTest || MessageBoxA(hwnd,message,levelNames[saved.level],
                              MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return -1;
    // readSaveChecked already validated initialCarry and the rating. Discard
    // the replay before spawn so recording starts at tick zero.
    free(inputs);inputs=NULL;inputCapacity=0;restoring=0;
    ratingEntry();
    return 1;
}

static void checkRestartEntry(void){
    CHECK(initialCarry.level && !saveTest);
    saveTest=1;
    saveLocation();
    CHECK(readSaveChecked(0,&initialCarry));
    saveTest=0;
    puts("Restart matched saved campaign entry");
}

// Called only after an input route wins. Exercise the interactive launch
// path, then compare its child's test save with the actual winning state.
static void testCampaignTransition(HWND hwnd,int original){
    CHECK(campaignMap && (unsigned)D_800B6AD4<campaignCount && D_800B6AD8==3);
    transitionTest=1;
    if(D_800B6AD4==campaignCount-1){
        CHECK(progressionAfterTick(hwnd,original));
        puts("Campaign ending returned to title");
        return;
    }
    CampaignCarry expected=captureCarry(D_800B6AD4+1);
    saveTest=1;
    saveLocation();
    CHECK(progressionAfterTick(hwnd,original));
    CHECK(readSaveChecked(0,&expected));
    CHECK(!launchGame("",0," --test-load"));
    puts("Campaign transition, save and replay passed");
}

// After replay the live state has advanced. Restart must use the original
// entry snapshot even if a pause-menu save probe runs first.
static void testCampaignRestart(int original){
    CHECK(saveTest==2 && initialCarry.level);
    CHECK(readSave(0) && !memcmp(&initialCarry,&saved.initial,sizeof initialCarry));
    transitionTest=1;
    CHECK(!restartGame(original,0));
}
