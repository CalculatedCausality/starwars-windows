#ifndef ED_BROWSER_H
#define ED_BROWSER_H

#include "records.h"

typedef struct {
    HWND list,filter,type;
    EdRef *rows;
    int count,capacity,filling;
    EdSlot *blocks;
    int cached;
} EdBrowser;

static int edBrowserInit(EdBrowser *b){
    const char *names[ED_TYPES+1]={
        "All objects","Player start","Actors","Selected actor's route",
        "Triggers","Cameras","Sound emitters","Movers","Terrain blocks","Mission events"
    };
    *b=(EdBrowser){.list=b->list,.filter=b->filter,.type=b->type};
    if(!b->list || !b->filter || !b->type)return 0;
    SendMessageA(b->type,CB_RESETCONTENT,0,0);
    for(int i=0;i<=ED_TYPES;i++)
        if(SendMessageA(b->type,CB_ADDSTRING,0,(LPARAM)names[i])!=i)return 0;
    int tab=52;
    SendMessageA(b->list,LB_SETTABSTOPS,1,(LPARAM)&tab);
    SendMessageA(b->filter,EM_SETLIMITTEXT,127,0);
    return SendMessageA(b->type,CB_SETCURSEL,0,0)==0;
}

static int edBrowserType(const EdBrowser *b){
    int row=(int)SendMessageA(b->type,CB_GETCURSEL,0,0);
    return row>0?row-1:-1;
}

static int edBrowserCurrent(const EdBrowser *b,EdRef *out){
    int row=(int)SendMessageA(b->list,LB_GETCURSEL,0,0);
    if(b->filling || row<0 || row>=b->count)return 0;
    *out=b->rows[row];
    return 1;
}

static void edBrowserFree(EdBrowser *b){
    free(b->rows);
    free(b->blocks);
    *b=(EdBrowser){0};
}

static int edBrowserCount(const EdDoc *d,int type){
    const EdVersion *v=&d->now;
    switch(type){
    case ED_PLAYER:return 1;
    case ED_ACTOR:return edCount(v,0x14c);
    case ED_WAY:{
        if(v->selected.type!=ED_ACTOR && v->selected.type!=ED_WAY)return 0;
        const uint8_t *s=edSpawn(v,v->selected.id);
        return s?edShort(s+98):0;
    }
    case ED_TRIGGER:return edCount(v,0x158);
    case ED_CAMERA:return 17;
    case ED_EMITTER:return edCount(v,0x1b0);
    case ED_MOVER:return d->terrain.movers;
    case ED_BLOCK:return d->terrain.slots;
    case ED_EVENT:return d->eventCount;
    default:return 0;
    }
}

/* A decimal query addresses the displayed ID, never a script, Z value
   or filtered row number. Mission events use their source line. */
static int edBrowserNumber(const EdDoc *d,EdRef r){
    switch(r.type){
    case ED_TRIGGER:case ED_MOVER:return r.id+1;
    case ED_EVENT:return d->events[r.id].line;
    case ED_WAY:return r.point;
    default:return r.id;
    }
}

static int edBrowserTitle(const EdDoc *d,EdRef r,char text[160]){
    if(r.type==ED_ACTOR){
        const uint8_t *s=edSpawn(&d->now,r.id);
        if(!s)return 0;
        snprintf(text,160,"Actor %d\t%s   Script %d",r.id,edModel(&d->now,r.id),s[64]);
    }else if(r.type==ED_EVENT){
        if((unsigned)r.id>=(unsigned)d->eventCount)return 0;
        snprintf(text,160,"Event %d\t%s",d->events[r.id].line,d->events[r.id].title);
    }else{
        EdItem item;
        if(!edItem(d,r,&item))return 0;
        strcpy(text,item.title);
        char *gap=strstr(text,"   ");
        if(gap){
            *gap='\t';
            memmove(gap+1,gap+3,strlen(gap+3)+1);
        }
    }
    return 1;
}

static int edBrowserMatch(const EdDoc *d,EdRef r,const char *text,const char *query){
    if(!*query)return 1;
    if(!query[strspn(query,"0123456789")])
        return strtol(query,NULL,10)==edBrowserNumber(d,r);
    while(*query){
        size_t n=strcspn(query," \t");
        while(*text && _strnicmp(text,query,n))text++;
        if(!*text)return 0;
        text+=n;
        query+=n;
        query+=strspn(query," \t");
    }
    return 1;
}

static int edBrowserFill(EdBrowser *b,const EdDoc *d,int type,int reveal){
    if(b->filling)return 1; /* Clearing the edit sends EN_CHANGE synchronously. */
    if(type< -1 || type>=ED_TYPES)return 0;
    b->filling=1;
    SendMessageA(b->type,CB_SETCURSEL,type+1,0);
    char input[128]={0},text[160];
    GetWindowTextA(b->filter,input,sizeof input);
    char *query=input+strspn(input," \t");
    size_t len=strlen(query);
    while(len && (query[len-1]==' ' || query[len-1]=='\t'))query[--len]=0;
    EdRef selected=d->now.selected;
    int counts[ED_TYPES]={0},total=0;
    if(d->now.lvl)for(int t=0;t<ED_TYPES;t++){
        if(type==-1?(t==ED_WAY || t==ED_BLOCK):t!=type)continue;
        counts[t]=edBrowserCount(d,t);
        total+=counts[t];
    }
    if(reveal && *query && (unsigned)selected.type<ED_TYPES && counts[selected.type] &&
       edBrowserTitle(d,selected,text) && !edBrowserMatch(d,selected,text,query)){
        SetWindowTextA(b->filter,"");
        *query=0;
    }

    /* Selection changes on the map should not send 40,000 LB_ADDSTRINGs.
       Compare the actual slots: different documents can reuse serials. */
    int cache=type==ED_BLOCK && !*query && total;
    size_t bytes=total*sizeof(EdSlot);
    if(cache && b->cached==total && !memcmp(b->blocks,d->terrain.slot,bytes)){
        int index=selected.type==ED_BLOCK?selected.id:-1;
        SendMessageA(b->list,LB_SETCURSEL,index,0);
        b->filling=0;
        return 1;
    }
    b->cached=0;
    int ok=0,selection=-1;
    SendMessageA(b->list,WM_SETREDRAW,FALSE,0);
    SendMessageA(b->list,LB_RESETCONTENT,0,0);
    b->count=0;
    if(total>b->capacity){
        EdRef *rows=realloc(b->rows,total*sizeof *rows);
        if(!rows)goto done;
        b->rows=rows;b->capacity=total;
    }
    if(!*query && total)SendMessageA(b->list,LB_INITSTORAGE,total,total*64);
    for(int t=0;t<ED_TYPES;t++){
        int start=0,end=counts[t];
        if(t==ED_BLOCK && end && *query && !query[strspn(query,"0123456789")]){
            long id=strtol(query,NULL,10);
            if(id>=end)continue;
            start=(int)id;
            end=start+1;
        }
        for(int i=start;i<end;i++){
            EdRef r=t==ED_WAY?(EdRef){t,selected.id,i}:(EdRef){t,i,0};
            if(!edBrowserTitle(d,r,text) || !edBrowserMatch(d,r,text,query))continue;
            if(SendMessageA(b->list,LB_ADDSTRING,0,(LPARAM)text)!=b->count)goto done;
            if(t==selected.type && r.id==selected.id && (t!=ED_WAY || i==selected.point))
                selection=b->count;
            b->rows[b->count++]=r;
        }
    }
    if(cache){
        EdSlot *slots=realloc(b->blocks,bytes);
        if(slots){
            b->blocks=slots;
            memcpy(slots,d->terrain.slot,bytes);
            b->cached=total;
        }
    }
    SendMessageA(b->list,LB_SETCURSEL,selection,0);
    ok=1;
done:
    if(!ok){
        SendMessageA(b->list,LB_RESETCONTENT,0,0);
        b->count=0;
    }
    SendMessageA(b->list,WM_SETREDRAW,TRUE,0);
    InvalidateRect(b->list,NULL,TRUE);
    b->filling=0;
    return ok;
}

#endif
