#ifndef ED_PROPERTY_CHECKS_H
#define ED_PROPERTY_CHECKS_H

#include "properties.h"

static int edPropOriginal(const EdDoc *d,const EdVersion *base){
    return d->now.serial==base->serial && d->now.size==base->size &&
           !memcmp(d->now.lvl,base->lvl,base->size) && !strcmp(d->now.mis,base->mis);
}

static int edPropReject(EdProperties *p,EdDoc *d,const EdVersion *base,
                        const char *what,char error[160]){
    unsigned last=d->last;
    int cursor=d->cursor,total=d->total;
    char reason[160];
    if(!edPropsDirty(p) || edPropsApply(p,d,1,reason) || !reason[0] ||
       !edPropsDirty(p) || d->last!=last || d->cursor!=cursor || d->total!=total ||
       !edPropOriginal(d,base))
        return edFail(error,"Properties: expected rejection without changes (%s).",what);
    return 1;
}

static int edPropCommitOne(EdProperties *p,EdDoc *d,int whole,char error[160]){
    unsigned last=d->last;
    int cursor=d->cursor;
    if(!edPropsDirty(p))return edFail(error,"Properties: edit was not detected.");
    if(!edPropsApply(p,d,whole,error))return 0;
    if(d->cursor!=cursor+1 || d->total!=d->cursor || d->last!=last+1 ||
       d->now.serial!=d->last || p->serial!=d->last || edPropsDirty(p))
        return edFail(error,"Properties: expected one revision and refreshed fields.");
    return 1;
}

static int edPropRoute(EdProperties *p,EdDoc *d,const EdVersion *base,int whole,char error[160]){
    int id=0;
    const uint8_t *s;
    while((s=edSpawn(base,id)) && edShort(s+98)<2)id++;
    if(!s)return edFail(error,"Properties: no multi-point route.");
    edPropsShow(p,d,(EdRef){ED_ACTOR,id,0});
    int x=edShort(s+68),n=edShort(s+98),delta=1;
    for(int i=0;i<n;i++)if(edShort(s+100+8*i)==32767)delta=-1;
    if(x==32767)delta=-1;
    int flag=edWord(s)&1;
    if(p->count!=11 || p->field[0]!=p->edit[0] || p->field[10]!=p->check[10] ||
       SendMessageA(p->check[10],BM_GETCHECK,0,0)!=flag || edPropsDirty(p))
        return edFail(error,"Properties: actor controls did not load.");
    unsigned last=d->last;
    int cursor=d->cursor,total=d->total;
    if(!edPropsApply(p,d,whole,error) || d->last!=last || d->cursor!=cursor ||
       d->total!=total || !edPropOriginal(d,base))
        return edFail(error,"Properties: unchanged Apply altered the document.");

    char text[129];
    snprintf(text,sizeof text,"%d",x+delta);
    SetWindowTextA(p->edit[0],text);
    if(!edPropsDirty(p))return edFail(error,"Properties: X edit was missed.");
    SetWindowTextA(p->edit[1],"32768");
    if(!edPropReject(p,d,base,"Y out of range",error))return 0;
    memset(text,'0',128);text[128]=0;
    SetWindowTextA(p->edit[1],text);
    if(!edPropReject(p,d,base,"overlong paste",error))return 0;
    SetWindowTextA(p->edit[1],p->original[1]);
    SendMessageA(p->check[10],BM_SETCHECK,!flag,0);
    if(!edPropCommitOne(p,d,whole,error))return 0;
    const uint8_t *after=edSpawn(&d->now,id);
    if(!after || edShort(after+98)!=n || edShort(after+68)!=x+delta ||
       edWord(after)!=(edWord(s)^1u) || strcmp(d->now.mis,base->mis))
        return edFail(error,"Properties: actor position or flags incorrect.");
    for(int i=0;i<n;i++){
        int at=100+8*i;
        if(edShort(after+at)!=edShort(s+at)+((whole || !i)?delta:0) ||
           memcmp(after+at+2,s+at+2,6))
            return edFail(error,"Properties: wrong translation at route point %d.",i);
    }
    if(!edHistory(d,1,error))return 0;
    /* Undo leaves the controls bound to the newer revision. */
    SetWindowTextA(p->edit[0],x>=0?"-2":"2");
    return edPropReject(p,d,base,"stale actor",error);
}

static int edPropMission(EdProperties *p,EdDoc *d,const EdVersion *base,int flag,char error[160]){
    const char *label=flag?"Restores (0/1)":"Delay (ticks)";
    for(int i=0;i<d->eventCount;i++){
        EdEvent e=d->events[i];
        for(int j=0;j<e.fields;j++){
            if(strcmp(e.labels[j],label))continue;
            int value=atoi(e.values[j]);
            snprintf(e.values[j],sizeof e.values[j],"%d",value?value-1:1);
            char *expected=edEventEdit(base->mis,strlen(base->mis),&e,error);
            if(!expected)return 0;
            /* Some ending delays cannot be reduced. */
            if(!edValidateMis(expected,strlen(expected),base->lvl,base->size,
                              d->terrain.materials,d->terrain.movers,d->name,error)){
                free(expected);
                continue;
            }
            edPropsShow(p,d,(EdRef){ED_EVENT,i,0});
            if(p->count!=e.fields || p->field[j]!=(flag?p->check[j]:p->edit[j]) || edPropsDirty(p)){
                free(expected);
                return edFail(error,"Properties: wrong mission control for %s.",label);
            }
            if(flag)SendMessageA(p->check[j],BM_SETCHECK,!value,0);
            else{
                SetWindowTextA(p->edit[j],"-1");
                if(!edPropReject(p,d,base,"negative delay",error)){free(expected);return 0;}
                SetWindowTextA(p->edit[j],e.values[j]);
            }
            int ok=edPropCommitOne(p,d,0,error);
            if(ok && (strcmp(d->now.mis,expected) || d->now.size!=base->size ||
                      memcmp(d->now.lvl,base->lvl,base->size) || strcmp(p->original[j],e.values[j])))
                ok=edFail(error,"Properties: incorrect mission edit for %s.",label);
            free(expected);
            return ok && edHistory(d,1,error);
        }
    }
    return flag || edFail(error,"Properties: no editable mission delay.");
}

/* UI thread only. The disposable document's redo branch is replaced. */
static int edCheckProperties(EdProperties *p,EdDoc *d,char error[160]){
    if(!p || !p->title || !d || !d->now.lvl || !d->now.mis || d->cursor>=ED_HISTORY)
        return edFail(error,"Properties: need controls and an expanded test document.");
    EdVersion base;
    if(!edDraft(d,&base,error))return 0;
    int cursor=d->cursor,ok=1;
    for(int i=0;i<4 && ok;i++){
        ok=i<2?edPropRoute(p,d,&base,i,error):edPropMission(p,d,&base,i-2,error);
        if(ok && (d->cursor!=cursor || !edPropOriginal(d,&base)))
            ok=edFail(error,"Properties: Undo did not restore the original revision.");
    }
    while(d->cursor>cursor && edHistory(d,1,error)){}
    edVersionFree(&base);
    edPropsShow(p,d,d->now.selected);
    if(ok)error[0]=0;
    return ok;
}

#endif
