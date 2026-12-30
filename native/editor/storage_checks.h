#ifndef ED_STORAGE_CHECKS_H
#define ED_STORAGE_CHECKS_H
#include "storage.h"

static int edCheckPair(const char *name,int original,char error[160]){
    EdFiles f,stale,reader;
    EdDoc d={0},other={0},reopened={0};
    EdVersion draft={0},disk={0};
    char root[64],dir[96],path[MAX_PATH],why[160]={0};
    int ok=0;
    snprintf(root,sizeof root,"%s/%s",edTestRoot,original?"base":"expanded");
    snprintf(dir,sizeof dir,"%s/%s",root,name);
    if(!edTestRoot[0] || !edLocate(&f,name,original,error) || strcmp(root,f.root) ||
       strcmp(dir,f.dir) || !edMissing(dir))return edFail(error,"Unsafe test path for %s.",name);
    if(!edOpen(&f,&d,name,original,NULL,error) || f.exists || !edSave(&f,&d,error) ||
       !edOpen(&stale,&other,name,original,NULL,error) || !stale.exists ||
       !edSame(edStamp(&other.now),f.initial))goto done;
    for(int i=0;i<2;i++){
        const char *bad=i?" \t\r\n":original?"floor 0\n":"";
        const char *message=original?"Base levels":"Bonus maps";
        if(!edDraft(&d,&draft,error))goto done;
        char *p=realloc(draft.mis,strlen(bad)+1);
        if(!p)goto done;
        draft.mis=p;strcpy(p,bad);
        char *valid=d.now.mis;
        d.now.mis=p;
        int saved=edSave(&f,&d,why);
        d.now.mis=valid;
        if(saved || !strstr(why,message) || edCommit(&d,&draft,why) ||
           !strstr(why,message) || d.total || !edSame(edStamp(&d.now),f.initial))goto done;
    }
    if(!edDraft(&d,&draft,error))goto done;
    draft.lvl[0x3c]^=1; /* Opening camera X */
    if(!original){
        size_t n=strlen(draft.mis);
        char *p=realloc(draft.mis,n+2);
        if(!p){edFail(error,"Cannot extend test mission.");goto done;}
        draft.mis=p;p[n]='\n';p[n+1]=0;
    }
    if(!edCommit(&d,&draft,error))goto done;
    /* Save, reopen and recover a real branch reassignment as well as the
       coordinate edit. Only the two script operands may have changed. */
    if(!strcmp(name,"FEDSHIP")){
        EdTalk *talks;
        int n=edTalks(&d.now,12,&talks,error),ids[9]={1,0,2};
        int changed=n>0 && talks[0].step==53 && talks[0].count==3 &&
                    edTalkSet(&d,talks,72,ids,error);
        free(talks);
        if(!changed || !edHistory(&d,1,error) || !edHistory(&d,0,error))goto done;
    }
    EdStamp edited=edStamp(&d.now);
    if(edSame(edited,f.initial))goto done;
    while(d.cursor)if(!edHistory(&d,1,error))goto done;
    if(!edSame(edStamp(&d.now),f.initial))goto done;
    while(d.cursor<d.total)if(!edHistory(&d,0,error))goto done;
    if(!edSame(edStamp(&d.now),edited))goto done;
    snprintf(path,sizeof path,"%s/notes.txt",dir);
    if(!edWritePart(dir,"notes.txt","keep",4) || edSave(&f,&d,why) ||
       !strstr(why,"extra files") || d.saved==d.now.serial || !DeleteFileA(path))goto done;
    if(!CreateDirectoryA(path,NULL) || edSave(&f,&d,why) ||
       !strstr(why,"extra files") || !RemoveDirectoryA(path))goto done;
    if(!edSave(&f,&d,error) || *error || !edSave(&f,&d,error) || *error ||
       d.saved!=d.now.serial)goto done;
    if(edSave(&stale,&other,why) || !strstr(why,"Another window"))goto done;
    if(edCount(&d.now,8)){
        const uint8_t *entry=d.now.lvl+edWord(d.now.lvl+12);
        uint8_t *line=d.now.lvl+edWord(d.now.lvl+16)+(uint16_t)edShort(entry+2);
        line[1]^=1;
        int saved=edSave(&f,&d,why);
        line[1]^=1;
        if(saved || !strstr(why,"source changed"))goto done;
    }
    reader=f;
    if(!edReadCopy(&reader,&other.now,&disk,NULL,error) || !reader.exists ||
       disk.size!=d.now.size || memcmp(disk.lvl,d.now.lvl,disk.size) ||
       strcmp(disk.mis,d.now.mis) || !edDialoguesMatch(&other.now,&disk))goto done;
    edVersionFree(&disk);
    snprintf(path,sizeof path,"%s.previous",dir);
    if(!MoveFileExA(dir,path,MOVEFILE_WRITE_THROUGH) ||
       edOpen(&reader,&reopened,name,original,NULL,why) || !strstr(why,"needs recovery") ||
       !MoveFileExA(path,dir,MOVEFILE_WRITE_THROUGH))goto done;
    for(int i=0;i<2;i++){
        snprintf(path,sizeof path,"%s.%s",dir,i?"pending":"previous");
        if(!CreateDirectoryA(path,NULL) || !edOpen(&reader,&reopened,name,original,NULL,why) ||
           !strstr(why,"needs recovery") || !edSame(edStamp(&reopened.now),edited) ||
           !edHistory(&d,1,error) || edSave(&f,&d,why) || !strstr(why,"needs recovery") ||
           d.saved==d.now.serial || !edHistory(&d,0,error) || !RemoveDirectoryA(path))goto done;
        edDocumentFree(&reopened);
    }
    snprintf(path,sizeof path,"%s/source.txt",dir);
    HANDLE h=CreateFileA(path,FILE_APPEND_DATA,0,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)goto done;
    DWORD n;
    int wrote=WriteFile(h,"!",1,&n,NULL) && n==1;
    if(!CloseHandle(h) || !wrote || edReadCopy(&reader,&other.now,&disk,NULL,why) ||
       !strstr(why,"changed outside"))goto done;
    char lvl[32],mis[32];
    snprintf(lvl,sizeof lvl,"%s.LVL",name);
    snprintf(mis,sizeof mis,"%s.MIS",name);
    const char *parts[]={lvl,"source.txt",mis};
    ok=edRemoveParts(dir,parts,original?2:3) && RemoveDirectoryA(root);
done:
    edVersionFree(&draft);edVersionFree(&disk);
    edDocumentFree(&reopened);edDocumentFree(&other);edDocumentFree(&d);
    if(!ok && !*error)edFail(error,"Storage check failed in %s.",dir);
    return ok;
}

static int edCheckStorage(char error[160]){
    char path[48];
    snprintf(path,sizeof path,"native/build/ed-%lu-%lu",GetCurrentProcessId(),GetTickCount());
    if(edTestRoot[0] || !edFolder("native",0) || !edFolder("native/build",0) ||
       !CreateDirectoryA(path,NULL))return edFail(error,"Cannot create isolated folder %s.",path);
    strcpy(edTestRoot,path);
    *error=0;
    int ok=1;
    for(int i=0;ok && i<campaignCount+customCount;i++){
        const char *name=edLevelAt(i);
        EdFiles rejected;
        char reason[160];
        if(edLocate(&rejected,name,i>=campaignCount,reason))
            ok=edFail(error,"Wrong storage mode accepted for %s.",name);
        else ok=edCheckPair(name,i<campaignCount,error);
    }
    *edTestRoot=0;
    if(ok && !RemoveDirectoryA(path))return edFail(error,"Cannot remove test folder %s.",path);
    return ok;
}
#endif
