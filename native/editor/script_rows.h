#ifndef ED_SCRIPT_ROWS_H
#define ED_SCRIPT_ROWS_H
#include "dialogue.h"
#include "../items.h"
_Static_assert(ITEM_FIRST_FLAG==51 && ITEM_COUNT==34,"Keep inventory ranges in steps.h aligned with items.h");

typedef struct {int count,first,ids[12];} EdScriptUsers;
static EdScriptUsers edScriptUsers(const EdVersion *v,int script){
    EdScriptUsers users={.first=-1};
    for(int i=0;i<edCount(v,0x14c);i++){
        if(edSpawn(v,i)[64]!=script)continue;
        if(!users.count)users.first=i;
        if(users.count<12)users.ids[users.count]=i;
        users.count++;
    }
    return users;
}
static int edScriptHome(const EdVersion *v,int actor){
    const uint8_t *s=edSpawn(v,actor);
    return s?s[64]:-1;
}
static unsigned edScriptMask(const EdStep *s,int script,int home){
    return s && script==home?s->editable:0;
}
static int edScriptItemArg(const EdStep *s){
    if(!s)return -1;
    if(s->op==54 && s->args[0]==18 && (s->editable&2))return 1;
    if((s->op==60 || s->op==61 || s->op==72 || s->op==73) && (s->editable&1))return 0;
    return -1;
}
static const char *edScriptItemVerb(const EdStep *s,int arg){
    if(arg)return s->args[1]<150?"Missing key message":"Pickup message";
    if(s->op==61)return "Check";
    return s->op==72 || (s->op==60 && s->args[1])?"Give":"Take";
}
static const char *edScriptOption(int arg,int value){
    return arg?itemMessageName(value):itemName(value);
}
/* The desktop uses its native code page; browser rows use UTF-8 from the
   game's single-byte line table. Fold ASCII and Latin-1 capitals there. */
static unsigned edScriptFold(const char *s,int continuation){
    unsigned c=(unsigned char)*s;
    if(continuation)return c>=128 && c<=158 && c!=151?c+32:c;
    return c>='A' && c<='Z'?c+32:c;
}
static int edScriptMatch(const char *line,const char *query){
    if(!*query)return 1;
    for(;*line;line++){
#ifdef _WIN32
        if(!_strnicmp(line,query,strlen(query)))return 1;
#else
        size_t i=0;
        while(query[i] && line[i]){
            int latin=i && (unsigned char)query[i-1]==195;
            if(edScriptFold(line+i,latin)!=edScriptFold(query+i,latin))break;
            i++;
        }
        if(!query[i])return 1;
#endif
    }
    return 0;
}

/* Keep the two presentation formats while deriving the operands, branch,
   recording and inventory action from the same decoded step. */
enum { ED_SCRIPT_TEXT=2560 };
static void edScriptDescribe(const EdVersion *v,int script,const EdStep *s,int i,
                             int web,char *line,size_t size,size_t *detail){
    int arg=edScriptItemArg(s),speech=0,spokenId=edSpokenArg(s->op);
    const char *item=arg<0?NULL:edScriptOption(arg,s->args[arg]);
    const char *verb=item?edScriptItemVerb(s,arg):NULL;
    char branch[96]="",spoken[1024]="";
    int hasLine=spokenId>=0 && edLine(v,s->args[spokenId],&speech,spoken,web?sizeof spoken:256);
    if(!web && s->op==57)
        edReplyBranches(branch,v->lvl+edOffset(v,32,script)+12,s->steps,i);
    else if(s->target>=0)
        snprintf(branch,sizeof branch,web?(s->question?" (else step %d)":" → %d"):
                 (s->question?"   else -> %d":"   next -> %d"),s->target);
    else if(!web && s->op==16 && (s->args[0]==5 || s->args[0]==6))
        strcpy(branch,s->args[0]==5?"   random choice":"   next choice");
    else if(s->question)strcpy(branch,web?" (else stop)":"   else stop");
    if(web)snprintf(line,size,"%d: %s ",i,s->name);
    else if(item)snprintf(line,size,"%d    Inventory: %s %s    %s%s%s",i,
                           verb,item,s->name,s->question?"?":"",branch);
    else snprintf(line,size,"%d    %s%s%s",i,s->name,s->question?"?":"",branch);
    for(int j=0;j<s->count;j++){
        size_t at=strlen(line);
        snprintf(line+at,size-at,web?"%s%d":"    %s: %d",web?(j?" ":""):s->fields[j],s->args[j]);
    }
    size_t at=strlen(line);
    if(!web){
        if(hasLine)snprintf(line+at,size-at,"    Recording %d: %s",speech,spoken);
        return;
    }
    snprintf(line+at,size-at,"%s",branch);
    if(spokenId>=0){
        at=strlen(line);
        snprintf(line+at,size-at," #%d ",s->args[spokenId]);
        at=strlen(line);
        for(const unsigned char *p=(const unsigned char *)spoken;*p && at+2<size;p++){
            if(*p>=128)line[at++]=(char)(192|(*p>>6));
            line[at++]=(char)(*p<128?*p:128|(*p&63));
        }
        line[at]=0;
    }
    *detail=at=strlen(line);
    if(item)snprintf(line+at,size-at," %s%s: %s",arg?"":"Inventory ",arg?"Message only":verb,item);
}
#endif
