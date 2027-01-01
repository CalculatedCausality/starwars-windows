#ifndef ED_ITEM_RULES_H
#define ED_ITEM_RULES_H

#include "../items.h"
#include "document.h"

typedef struct {
    unsigned serial;
    int flag,button; /* button declaration index, or -1 for no lock */
} EdItemChoice;

static int edItemPlaced(const EdDoc *d,int flag){
    for(int i=0;i<d->eventCount;i++){
        const EdEvent *e=d->events+i;
        if(!strncmp(e->title,"item ",5) && atoi(e->values[0])==flag)return 1;
    }
    return 0;
}
static int edItemUnlocked(const EdDoc *d,int id){
    if(id<0 || id>=d->eventCount || strncmp(d->events[id].title,"button ",7))return 0;
    for(int i=0;i<d->eventCount;i++){
        const EdEvent *e=d->events+i;
        if(!strncmp(e->title,"lock ",5) && !strcmp(e->values[0],d->events[id].values[0]))return 0;
    }
    return 1;
}

static int edItemCheck(const EdDoc *d,EdItemChoice choice,int place,char error[160]){
    const char *src=d->now.mis;
    if(!src || !*src || d->now.serial!=choice.serial || !itemName(choice.flag))
        return edFail(error,"Choose the item again in the current Bonus map.");
    if(place && edItemPlaced(d,choice.flag))
        return edFail(error,"This item is already on the map. Select it in the object list to move it.");
    if((!place || choice.button!=-1) && !edItemUnlocked(d,choice.button))
        return edFail(error,"Choose a mission button without a lock.");
    return 1;
}
static int edItemApply(EdDoc *d,EdItemChoice choice,int place,int x,int y,int z,char error[160]){
    if(!edItemCheck(d,choice,place,error))return 0;
    if(place && (x<INT16_MIN || x>INT16_MAX || y<INT16_MIN || y>INT16_MAX ||
                 z<INT16_MIN || z>INT16_MAX))return edFail(error,"Keep the item inside the map.");
    const char *src=d->now.mis;

    /* The first rule follows all declarations. Keep the original line endings
       and select the first inserted row, even if the script has blank lines. */
    int row=0;
    while(row<d->eventCount && strcmp(d->events[row].title,"when"))row++;
    const char *at=src,*lf=strchr(src,'\n'),*nl=lf && lf>src && lf[-1]=='\r'?"\r\n":"\n";
    size_t len=strlen(src),left=len;
    if(row==d->eventCount)at=src+len;
    else for(int line=1;line<d->events[row].line;line++)edEventLine(&at,&left);
    char item[80]="",lock[160]="";
    if(place)snprintf(item,sizeof item,"item %d %d %d %d",choice.flag,x,y,z);
    if(choice.button>=0)
        snprintf(lock,sizeof lock,"lock %s %d",d->events[choice.button].values[0],choice.flag);
    int append=!*at && src[len-1]!='\n';
    size_t size=len+strlen(item)+strlen(lock)+(place+(choice.button>=0))*strlen(nl);
    if(size>ED_MAX_MIS)return edFail(error,"Shorten the mission to fit the new declarations in 512 KB.");
    char *mis=malloc(size+1);
    if(!mis)return edFail(error,"Not enough memory to update the mission.");
    snprintf(mis,size+1,"%.*s%s%s%s%s%s%s",(int)(at-src),src,append?nl:"",item,
             *item && *lock?nl:"",lock,append?"":nl,at);
    EdVersion next;
    if(!edDraft(d,&next,error)){free(mis);return 0;}
    free(next.mis);
    next.mis=mis;
    next.selected=(EdRef){ED_EVENT,row,0};
    return edCommit(d,&next,error);
}
#endif
