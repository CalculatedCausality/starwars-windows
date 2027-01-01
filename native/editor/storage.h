#ifndef ED_STORAGE_H
#define ED_STORAGE_H

#include <share.h>
#include <io.h>
#include "../levels.h"
#include "document.h"
#include "source.h"
#include "steps.h"

/* Keep actual LVL and MIS files together. The receipt prevents accidentally
   applying a copy to a different pack or mixing two revisions. It is for
   local change detection, not authentication of third-party content. */
typedef struct {uint32_t lvl,mis;} EdStamp;
/* Only set while running the isolated storage check in native/build. */
static char edTestRoot[64];
static const char *edRoot(void){return edTestRoot[0]?edTestRoot:"modding/edited";}
typedef struct {
    const char *name,*art,*source;
    int original,exists;
    char root[80],dir[112];
    EdStamp initial,published;
} EdFiles;
static EdStamp edStamp(const EdVersion *v){
    return (EdStamp){edCheck(v->lvl,v->size),edCheck(v->mis,strlen(v->mis))};
}
static int edSame(EdStamp a,EdStamp b){return a.lvl==b.lvl && a.mis==b.mis;}
static int edLocate(EdFiles *f,const char *name,int original,char error[160]){
    if(!name)return edFail(error,"Choose a level.");
    int id=customLevelId(name);
    *f=(EdFiles){.original=original};
    if(!original && id){
        f->name=customLevelName(id);
        f->art=customLevelName(customMapId(id));
    }else if(original==1)for(int i=0;i<campaignCount;i++)if(!_stricmp(name,campaignLevels[i]))
        f->art=f->name=campaignLevels[i];
    if(!f->name)return edFail(error,"Choose a Base level or a Bonus map from the list.");
    f->source=original?"modding/extracted":"modding/built";
    /* Existing Bonus copies use the legacy directory and receipt label.
       Only custom map names can reach that directory. */
    snprintf(f->root,sizeof f->root,"%s/%s",edRoot(),original?"base":"expanded");
    snprintf(f->dir,sizeof f->dir,"%s/%s",f->root,f->name);
    return 1;
}
static uint8_t *edReadFile(const char *path,size_t limit,size_t *size,FILE **keep,char error[160]){
    FILE *file=_fsopen(path,"rb",_SH_DENYWR);
    if(!file){edFail(error,"Could not open %s.",path);return NULL;}
    long len=-1;
    uint8_t *bytes=NULL;
    if(!fseek(file,0,SEEK_END))len=ftell(file);
    if(len<0 || (size_t)len>limit || fseek(file,0,SEEK_SET) ||
       !(bytes=malloc((size_t)len+1)) || fread(bytes,1,len,file)!=(size_t)len ||
       ferror(file) || (keep && fseek(file,0,SEEK_SET))){
        free(bytes);fclose(file);
        edFail(error,"Could not read %s completely.",path);
        return NULL;
    }
    if(keep)*keep=file;else fclose(file);
    bytes[len]=0;*size=(size_t)len;
    return bytes;
}
static int edReadPair(const EdFiles *f,const char *dir,EdVersion *v,FILE **keep,char error[160]){
    char path[MAX_PATH];
    snprintf(path,sizeof path,"%s/%s.LVL",dir?dir:f->source,f->name);
    v->lvl=dir?edReadFile(path,ED_MAX_LEVEL,&v->size,NULL,error):
               edReadSource(path,ED_MAX_LEVEL,&v->size,error);
    if(!v->lvl)return 0;
    if(f->original){
        v->mis=calloc(1,1);
        if(!v->mis)return edFail(error,"Not enough memory for the level.");
    }else{
        size_t len;
        snprintf(path,sizeof path,"%s/%s.MIS",dir?dir:"modding/built",dir?f->name:f->art);
        v->mis=(char *)edReadFile(path,ED_MAX_MIS,&len,keep,error);
        if(!v->mis)return 0;
        if(memchr(v->mis,0,len))return edFail(error,"The mission contains a null byte.");
        if(!edMissionMode(v->mis,0,error))return 0;
    }
    return edRecordsValid(v,error);
}
static void edReceipt(const EdFiles *f,EdStamp stamp,char text[160]){
    snprintf(text,160,"%s %s\nSource %08x %08x\nEdited %08x %08x\n",
             f->original?"Base":"Expanded",f->name,f->initial.lvl,f->initial.mis,stamp.lvl,stamp.mis);
}
#include "tripod_files.h"
static int edDialoguesMatch(const EdVersion *a,const EdVersion *b){
    if(memcmp(a->lvl+8,b->lvl+8,12))return 0;
    size_t table=edWord(a->lvl+12),base=edWord(a->lvl+16);
    for(int i=0;i<edCount(a,8);i++){
        const uint8_t *p=a->lvl+table+4*i;
        if(memcmp(p,b->lvl+table+4*i,4))return 0;
        uint64_t at=(uint64_t)base+(uint16_t)edShort(p+2);
        if(at+1>=a->size || at+1>=b->size)return 0;
        const uint8_t *end=memchr(a->lvl+at+1,0,a->size-(size_t)at-1);
        if(!end)return 0;
        size_t bytes=(size_t)(end-(a->lvl+at))+1;
        if(bytes>b->size-at || memcmp(a->lvl+at,b->lvl+at,bytes))return 0;
    }
    return 1;
}
static int edFolder(const char *path,int create){
    if(create && CreateDirectoryA(path,NULL))return 1;
    DWORD attr=GetFileAttributesA(path);
    return attr!=INVALID_FILE_ATTRIBUTES && (attr&FILE_ATTRIBUTE_DIRECTORY) && !(attr&FILE_ATTRIBUTE_REPARSE_POINT);
}
static int edMissing(const char *path){
    if(GetFileAttributesA(path)!=INVALID_FILE_ATTRIBUTES)return 0;
    DWORD code=GetLastError();
    return code==ERROR_FILE_NOT_FOUND || code==ERROR_PATH_NOT_FOUND;
}
static int edRecovery(const EdFiles *f,char error[160]){
    const char *suffix[]={"previous","pending"};
    for(int i=0;i<2;i++){
        char path[MAX_PATH];
        snprintf(path,sizeof path,"%s.%s",f->dir,suffix[i]);
        if(!edMissing(path)){
            edFail(error,"Saving blocked. An interrupted save needs recovery. Keep all folders and check %s.",path);
            return 1;
        }
    }
    return 0;
}
static int edReadCopy(EdFiles *f,const EdVersion *source,EdVersion *out,FILE **keep,char error[160]){
    char name[MAX_PATH],expected[160];
    f->exists=!edMissing(f->dir);
    if(!f->exists)return !edRecovery(f,error);
    if(!edFolder(edRoot(),0) || !edFolder(f->root,0) || !edFolder(f->dir,0))
        return edFail(error,"Check the editor folder %s. Use a normal folder inside the project.",f->dir);
    if(!edReadPair(f,f->dir,out,keep,error))return 0;
    f->published=edStamp(out);
    edReceipt(f,f->published,expected);
    snprintf(name,sizeof name,"%s/source.txt",f->dir);
    size_t n;
    uint8_t *text=edReadFile(name,sizeof expected,&n,NULL,error);
    if(!text)return 0;
    int verified=n==strlen(expected) && !memcmp(expected,text,n);
    free(text);
    if(!verified || !edDialoguesMatch(source,out) || !edEventsPreserved(source->mis,out->mis))
        return edFail(error,"The source or copy changed outside the editor. Restore the matching files or move %s aside.",f->dir);
    return edModelChange(f,source,out,error);
}
static int edOpen(EdFiles *f,EdDoc *d,const char *name,int original,FILE **keep,char error[160]){
    EdVersion source={0};
    if(keep)*keep=NULL;
    if(!edLocate(f,name,original,error) || !edReadPair(f,NULL,&source,NULL,error))goto fail;
    f->initial=edStamp(&source);
    if(!edReadCopy(f,&source,&d->now,keep,error))goto fail;
    if(!f->exists){
        if(keep){edFail(error,"Save a copy of %s before playing.",f->name);goto fail;}
        d->now=source;source=(EdVersion){0};
    }
    d->name=f->name;d->city=!strcmp(f->name,"BIGCITY");
    for(int i=0;i<edCount(&d->now,32);i++){
        EdStep first;
        if(!edStepRead(d->now.lvl,d->now.size,i,0,&first)){
            edFail(error,"Check script %d in %s. Its offsets or branches are invalid.",i,f->name);
            goto fail;
        }
    }
    if(!edViewVersion(d,&d->now,error))goto fail;
    edVersionFree(&source);
    /* A verified publication is usable even if cleanup was interrupted.
       On success a nonempty error is a warning for the editor. */
    *error=0;
    edRecovery(f,error);
    return 1;
fail:
    if(keep && *keep){fclose(*keep);*keep=NULL;}
    edVersionFree(&source);edDocumentFree(d);
    return 0;
}
static int edWritePart(const char *dir,const char *name,const void *data,size_t len){
    char path[MAX_PATH];
    snprintf(path,sizeof path,"%s/%s",dir,name);
    HANDLE h=CreateFileA(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return 0;
    DWORD written;
    int ok=WriteFile(h,data,(DWORD)len,&written,NULL) && written==len && FlushFileBuffers(h);
    if(!CloseHandle(h))ok=0;
    return ok;
}
static int edOnlyParts(const char *dir,const char *parts[],int n){
    char pattern[MAX_PATH];
    snprintf(pattern,sizeof pattern,"%s/*",dir);
    WIN32_FIND_DATAA entry;
    HANDLE h=FindFirstFileA(pattern,&entry);
    if(h==INVALID_HANDLE_VALUE)return 0;
    int seen=0,ok=0;
    do{
        const char *name=entry.cFileName;
        if(!strcmp(name,".") || !strcmp(name,".."))continue;
        if(entry.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))goto done;
        int i=0;
        while(i<n && _stricmp(name,parts[i]))i++;
        if(i==n || (seen&(1<<i)))goto done;
        seen|=1<<i;
    }while(FindNextFileA(h,&entry));
    ok=GetLastError()==ERROR_NO_MORE_FILES && seen==(1<<n)-1;
done:
    return FindClose(h) && ok;
}
/* A directory rename publishes matching files. Keep an old directory
   around only during that handoff. Never recurse into a user's folder. */
static int edRemoveParts(const char *dir,const char *parts[],int n){
    for(int i=0;i<n;i++){
        char path[MAX_PATH];
        snprintf(path,sizeof path,"%s/%s",dir,parts[i]);
        if(!DeleteFileA(path) && GetLastError()!=ERROR_FILE_NOT_FOUND)return 0;
    }
    return RemoveDirectoryA(dir)!=0;
}
static int edWriteCopy(EdFiles *f,EdDoc *d,char error[160]){
    char pending[MAX_PATH],previous[MAX_PATH],receipt[160],lvl[32],mis[32];
    snprintf(pending,sizeof pending,"%s.pending",f->dir);
    snprintf(previous,sizeof previous,"%s.previous",f->dir);
    snprintf(lvl,sizeof lvl,"%s.LVL",f->name);
    snprintf(mis,sizeof mis,"%s.MIS",f->name);
    const char *parts[]={lvl,"source.txt",mis};
    int n=f->original?2:3;
    if(!edMissionMode(d->now.mis,f->original,error) || edRecovery(f,error))return 0;
    EdStamp stamp=edStamp(&d->now);
    edReceipt(f,stamp,receipt);
    /* Detect a rebuilt pack and two editor windows saving the same level. */
    EdVersion source={0},disk={0};
    EdFiles current=*f;
    int ok=edReadPair(f,NULL,&source,NULL,error);
    if(ok && (!edSame(edStamp(&source),f->initial) || !edDialoguesMatch(&source,&d->now) ||
              !edEventsPreserved(source.mis,d->now.mis)))
        ok=edFail(error,"The source changed. Reopen the level before saving.");
    if(ok)ok=edModelChange(f,&source,&d->now,error);
    if(ok)ok=edReadCopy(&current,&source,&disk,NULL,error);
    edVersionFree(&source);edVersionFree(&disk);
    if(!ok)return 0;
    if(current.exists!=f->exists || (f->exists && !edSame(current.published,f->published)))
        return edFail(error,"Another window saved this level. Your changes are still open here.");
    if(f->exists && edSame(f->published,stamp)){d->saved=d->now.serial;return 1;}
    if(f->exists && !edOnlyParts(f->dir,parts,n))
        return edFail(error,"Cannot replace %s. Check for extra files or folders and move them aside.",f->dir);
    if(!CreateDirectoryA(pending,NULL))return edFail(error,"Could not create %s. Check for an interrupted save.",pending);
    if(!edWritePart(pending,lvl,d->now.lvl,d->now.size) ||
       !edWritePart(pending,parts[1],receipt,strlen(receipt)) ||
       (!f->original && !edWritePart(pending,mis,d->now.mis,strlen(d->now.mis)))){
        edRemoveParts(pending,parts,n);
        return edFail(error,"Windows could not write the complete level. The previous save is unchanged.");
    }
    if(f->exists && !MoveFileExA(f->dir,previous,MOVEFILE_WRITE_THROUGH)){
        edRemoveParts(pending,parts,n);
        return edFail(error,"Close files open in %s and try saving again.",f->dir);
    }
    if(!MoveFileExA(pending,f->dir,MOVEFILE_WRITE_THROUGH)){
        if(f->exists && !MoveFileExA(previous,f->dir,MOVEFILE_WRITE_THROUGH))
            return edFail(error,"The last save is in %s. The new one is in the .pending folder.",previous);
        edRemoveParts(pending,parts,n);
        return edFail(error,"Could not put the new copy in %s. Your changes are still open.",f->dir);
    }
    int cleanup=!f->exists || edRemoveParts(previous,parts,n);
    f->exists=1;f->published=stamp;d->saved=d->now.serial;
    if(!cleanup)edFail(error,"Saved the new copy. Further saves blocked. Check the remaining files in %s.",previous);
    return 1;
}
static int edSave(EdFiles *f,EdDoc *d,char error[160]){
    *error=0;
    if(!edFolder("modding",0) || !edFolder(edRoot(),!edTestRoot[0]) || !edFolder(f->root,1))
        return edFail(error,"Could not create the editor folder %s.",f->root);
    char lock[MAX_PATH];
    snprintf(lock,sizeof lock,"%s.lock",f->dir);
    HANDLE h=CreateFileA(lock,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_FLAG_DELETE_ON_CLOSE,NULL);
    if(h==INVALID_HANDLE_VALUE)return edFail(error,"Cannot lock %s for saving. Close any other editor and try again.",f->name);
    int ok=edWriteCopy(f,d,error);
    CloseHandle(h);
    return ok;
}
#endif
