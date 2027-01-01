#ifndef ED_ACTOR_INFO_H
#define ED_ACTOR_INFO_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "steps.h"

/* Raw, unrelocated LVL offsets. Argument meanings and control flow
   follow native/src/actor1.c through actor4.c. */
enum { edInfoLimit=262144 };
typedef struct {
    const uint8_t *lvl, *spawn, *spawns, *scripts, *texts;
    size_t len, used;
    int actors, scriptCount, textCount, clipped;
    char *out;
} edInfoView;
typedef struct {
    const uint8_t *steps, *labels;
    int count, states;
    uint32_t data;
} edInfoScript;

static int edInfoU16(const uint8_t *p){ return p[0]+256*p[1]; }
static int edInfoSigned(const uint8_t *p){ return edInfoU16(p)-(p[1]>=128?65536:0); }
static uint32_t edInfoU32(const uint8_t *p){
    return (uint32_t)edInfoU16(p) | ((uint32_t)edInfoU16(p+2)<<16);
}
static const uint8_t *edInfoSpan(const edInfoView *v,uint64_t at,size_t bytes){
    if(at<440 || at>v->len || bytes>v->len-at)return NULL;
    return v->lvl+(size_t)at;
}
static const uint8_t *edInfoTable(const edInfoView *v,int word,uint32_t stride,int *count){
    uint32_t n=edInfoU32(v->lvl+4*word);
    if(n>65535)return NULL;
    if(count)*count=(int)n;
    return n?edInfoSpan(v,edInfoU32(v->lvl+4*word+4),n*stride):v->lvl;
}
static void edInfoAdd(edInfoView *v,const char *fmt,...){
    if(v->clipped)return;
    size_t room=edInfoLimit-v->used-64;
    va_list args;
    va_start(args,fmt);
    int n=vsnprintf(v->out+v->used,room,fmt,args);
    va_end(args);
    if(n<0 || (size_t)n>=room){
        strcpy(v->out+v->used,"\r\n[Listing clipped at the display limit.]\r\n");
        v->clipped=1;
    }else v->used+=(size_t)n;
}
/* Never allow a data byte to terminate the EDIT text or start a new command. */
static void edInfoBytes(edInfoView *v,const uint8_t *p,size_t n){
    for(size_t i=0;i<n && !v->clipped;i++){
        if(p[i]=='\r' || p[i]=='\n'){
            if(p[i]=='\r' && i+1<n && p[i+1]=='\n')i++;
            edInfoAdd(v," / ");
        }else if(p[i]<32)edInfoAdd(v,"\\x%02X",(unsigned)p[i]);
        else edInfoAdd(v,"%c",p[i]);
    }
}
static int edInfoString(edInfoView *v,uint64_t at,size_t limit){
    const uint8_t *p=edInfoSpan(v,at,1);
    if(!p)return 0;
    size_t room=v->len-(size_t)at;
    const uint8_t *end=memchr(p,0,room>65536?65536:room);
    if(!end)return 0;
    size_t n=(size_t)(end-p);
    edInfoBytes(v,p,n>limit?limit:n);
    if(n>limit)edInfoAdd(v," [clipped]");
    return 1;
}
static int edInfoDialogue(edInfoView *v,int id){
    edInfoAdd(v,"  #%d ",id);
    if(id<0 || id>=v->textCount){edInfoAdd(v,"[missing text]");return 1;}
    uint64_t base=edInfoU32(v->lvl+16);
    edInfoAdd(v,"\"");
    if(base<440 || !edInfoString(v,base+edInfoU16(v->texts+4*id+2)+1,4096))return 0;
    edInfoAdd(v,"\"");
    return 1;
}
static int edInfoLoad(const edInfoView *v,int id,edInfoScript *s){
    if(id>=v->scriptCount)return 0;
    uint32_t off=edInfoU32(v->scripts+4*id);
    const uint8_t *p=edInfoSpan(v,off,12);
    if(!p)return 0;
    s->count=edInfoU16(p);
    s->states=edInfoU16(p+2);
    if(!s->count)return 0;
    s->steps=edInfoSpan(v,(uint64_t)off+12,4*s->count);
    s->labels=edInfoSpan(v,edInfoU32(p+4),2*s->states);
    s->data=edInfoU32(p+8);
    return s->steps && (!s->states || s->labels);
}
static int edInfoDecode(const edInfoView *v,const edInfoScript *s,const uint8_t *step,int d[5]){
    int op=step[1]&127, n=edStepOps[op].count;
    if(!n)return 1;
    const uint8_t *args=step+2;
    if(step[1]&128){
        if(n>1)return 0;
    }else if(op!=17 && op!=57){ /* choose() and talk() read step->data directly */
        if(s->data<440)return 0;
        args=edInfoSpan(v,(uint64_t)s->data+2*edInfoU16(step+2),2*n);
        if(!args)return 0;
    }
    for(int i=0;i<n;i++)d[i]=edInfoSigned(args+2*i);
    return 1;
}
static void edInfoState(edInfoView *v,const edInfoScript *s,int id){
    if(id<0 || id>=s->states){edInfoAdd(v," [invalid state]");return;}
    int i=edInfoU16(s->labels+2*id);
    edInfoAdd(v,"  label at %d",i);
    if(i>=s->count || (s->steps[4*i+1]&127)!=1){
        edInfoAdd(v," [invalid label]");return;
    }
    edInfoAdd(v," \"");
    edInfoBytes(v,s->steps+4*i+2,2);
    edInfoAdd(v,"\"%s",i+1>=s->count?" [no following step]":"");
}
static void edInfoPoint(edInfoView *v,int slot){
    int n=edInfoU16(v->spawn+98), i=v->spawn[36+slot];
    edInfoAdd(v,"other[%d] -> waypoint %d",slot,i);
    if(!n || i>n){edInfoAdd(v," [unavailable]");return;}
    if(i==n){i=0;edInfoAdd(v," -> 0");}
    const uint8_t *p=v->spawn+100+8*i;
    edInfoAdd(v," (%d, %d, %d)",edInfoSigned(p),edInfoSigned(p+2),edInfoSigned(p+4));
}
/* GO uses movement goals, whereas NEAR, SEES and combat use WHO_ numbers. */
static int edInfoSlot(int op,const int *d){
    switch(op){
    case 3:return d[0]>=9 && d[0]<=20?d[0]-9:-1;
    case 5:case 6:case 22:case 23:case 30:case 55:return d[0]-4;
    case 21:return d[2]-4;
    case 24:return d[3]?d[1]-4:-1;
    case 35:case 36:case 66:return d[0];
    case 65:return d[1];
    default:return -1;
    }
}
static void edInfoOther(edInfoView *v,int slot){
    edInfoAdd(v,"other[%d]",slot);
    if(slot<0 || slot>=16){edInfoAdd(v," [invalid slot]");return;}
    int id=v->spawn[36+slot];
    edInfoAdd(v," -> actor %d%s",id,id>=v->actors?" [invalid actor]":"");
}
static void edInfoEffect(edInfoView *v,int trigger,int slot){
    edInfoAdd(v,"%s[%d]",trigger?"trigger":"emitter",slot);
    if(slot<0 || slot>=4){edInfoAdd(v," [invalid slot]");return;}
    int id=v->spawn[(trigger?32:28)+slot];
    if(!id){edInfoAdd(v," unused");return;}
    int index=id-trigger;
    edInfoAdd(v," -> %d",id);
    if(trigger)edInfoAdd(v," (index %d)",index);
    if((uint32_t)index>=edInfoU32(v->lvl+4*(trigger?86:108)))edInfoAdd(v," [out of range]");
}
static int edInfoExplain(edInfoView *v,const edInfoScript *s,int op,const int *d){
    static const char *const goals[]={"home","next waypoint","nearest waypoint","PLAYER","nearest side 2"};
    static const char *const who[]={"PLAYER","nearest side 1","nearest side 2","nearest side 3"};
    static const char *const ask[]={"button","armed","important","talk","told","answer","speech","skill","always","water","ammo"};
    static const char *const cmp[]={"==",">=","<=","!=",">","<"};
    static const char *const calc[]={"=","+=","-=","= random 0..","+= random 0.."};
    int a=d[0],b=d[1],c=d[2];
    switch(op){
    case 2:edInfoState(v,s,a);break;
    case 3:
        edInfoAdd(v,"  to ");
        if(a<0 || a>20)edInfoAdd(v,"[invalid goal]");
        else if(a<5)edInfoAdd(v,"%s",goals[a]);
        else if(a<9)edInfoPoint(v,a+7);
        else edInfoOther(v,a-9);
        edInfoAdd(v,", anim %d, within %d",b,c);
        break;
    case 5:case 6:case 21:case 22:case 23:case 24:case 30:case 55:{
        if(op==24 && !d[3])break;
        int target=edInfoSlot(op,d)+4;
        edInfoAdd(v,"  ");
        if(target<0)edInfoAdd(v,"[invalid target]");
        else if(target<4)edInfoAdd(v,"%s",who[target]);
        else edInfoOther(v,target-4);
        if(op==5)edInfoAdd(v," distance %s %d",(unsigned)b<6?cmp[b]:"?",c);
        if(op==6)edInfoAdd(v," direction %d width %d",b,c);
        break;
    }
    case 9:edInfoAdd(v,"  run current state");break;
    case 10:edInfoAdd(v,"  stop this frame");break;
    case 12:edInfoAdd(v,"  v%d = %d",a,b);break;
    case 15:edInfoAdd(v,"  v%d %s %d",a,(unsigned)b<6?cmp[b]:"?",c);break;
    case 16:if(a==5 || a==6)edInfoAdd(v,"  %s",a==5?"random choice":"next choice");break;
    case 20:edInfoAdd(v,"  world[%d] = %d for %.3f s",a,b,c/64.0);break;
    case 29:edInfoAdd(v,"  health %s %d",(unsigned)a<6?cmp[a]:"?",b);break;
    case 49:edInfoAdd(v,"  elapsed %s %.3f s",(unsigned)a<6?cmp[a]:"?",b/64.0);break;
    case 35:case 36:case 65:case 66:
        edInfoAdd(v,"  ");
        edInfoOther(v,edInfoSlot(op,d));
        if(op==66)edInfoAdd(v,", script %d%s",b,b==-1?" (actor default)":
                             b<0 || b>=v->scriptCount?" [invalid script]":"");
        break;
    case 38:{
        int count=edInfoU16(v->spawn+98);
        if(count<2)edInfoAdd(v,"  route unchanged");
        else edInfoAdd(v,"  waypoint index %d",a>0 && a<count?a-1:0);
        break;
    }
    case 46:case 47:
        edInfoAdd(v,"  ");
        edInfoEffect(v,op==46,a);
        edInfoAdd(v," %s",b?"on":"off");
        break;
    case 48:edInfoAdd(v,"  start timer");break;
    case 51:edInfoAdd(v,"  v%d %s %d",a,(unsigned)b<5?calc[b]:"?",c);break;
    case 54:if(a==1)edInfoAdd(v,"  LEVEL WON (level exit)");break;
    case 56:case 57:case 59:
        if(op==56)edInfoAdd(v,"  camera %d anim %d",a,b);
        if(op==59)edInfoAdd(v,"  camera %d",a);
        return edInfoDialogue(v,d[edSpokenArg(op)]);
    case 63:if((unsigned)a<11)edInfoAdd(v,"  %s",ask[a]);break;
    }
    return 1;
}
static int edInfoListing(edInfoView *v,const edInfoScript *s){
    edInfoAdd(v,"\r\nScript steps (start at 1 each frame)\r\n");
    for(int i=0;i<s->count;i++){
        const uint8_t *p=s->steps+4*i;
        int op=p[1]&127,d[5]={0};
        EdStepOp cmd=edStepOps[op];
        if(!edInfoDecode(v,s,p,d))return 0;
        edInfoAdd(v,"%5d  ",i);
        if(!cmd.name)edInfoAdd(v,"unknown opcode %d (data %d)",op,edInfoU16(p+2));
        else if(op==1){
            edInfoAdd(v,"LABEL \"");
            edInfoBytes(v,p+2,2);
            edInfoAdd(v,"\"");
        }else{
            edInfoAdd(v,"%s%s",cmd.name,cmd.question?"?":"");
            for(int j=0;j<cmd.count;j++)edInfoAdd(v," %d",d[j]);
            if(!edInfoExplain(v,s,op,d))return 0;
            if(op==16 && (d[0]==5 || d[0]==6))edInfoAdd(v,"  choice counter %d",p[0]);
            else if(op==57){
                char branches[96];
                edReplyBranches(branches,s->steps,s->count,i);
                edInfoAdd(v,"%s",branches);
            }else if(cmd.question || op==17){
                if(p[0] && p[0]!=255){
                    int dest=i+p[0];
                    edInfoAdd(v,"  %s -> %d%s",cmd.question?"else":"next",dest,
                              dest>=s->count?" [outside script]":"");
                }else if(cmd.question)edInfoAdd(v,"  else stop");
            }
        }
        edInfoAdd(v,"\r\n");
    }
    return 1;
}

/* Most zero slots are empty. Count actor 0 only when a command uses that
   slot. Cache by script so shared scripts are scanned once for reverse links. */
static int edInfoSlots(const edInfoView *v,int id){
    edInfoScript s;
    if(!edInfoLoad(v,id,&s))return -1;
    int mask=0;
    for(int i=1;i<s.count;i++){
        const uint8_t *p=s.steps+4*i;
        int d[5]={0};
        if(!edInfoDecode(v,&s,p,d))return -1;
        int slot=edInfoSlot(p[1]&127,d);
        if(slot>=0 && slot<16)mask|=1<<slot;
    }
    return mask;
}
static int edInfoLinks(edInfoView *v,int selected){
    int slots[256]={0},found=0;
    edInfoAdd(v,"\r\nLinks from actor %d\r\n",selected);
    for(int pass=0;pass<2;pass++){
        if(pass)edInfoAdd(v,"\r\nLinks to actor %d\r\n",selected);
        for(int i=0;i<v->actors;i++){
            if(!pass && i!=selected)continue;
            const uint8_t *p=edInfoSpan(v,edInfoU32(v->spawns+4*i),100);
            if(!p || edInfoU16(p+96)>8)return 0;
            int id=p[64];
            int needMask=!pass || !selected;
            for(int j=12;j<16;j++)if(p[36+j]==selected)needMask=1;
            if(needMask && !slots[id]){
                int mask=edInfoSlots(v,id);
                if(mask<0)return 0;
                slots[id]=mask|65536;
            }
            for(int j=0;j<16;j++){
                int target=p[36+j],used=slots[id]&(1<<j);
                if(!pass && j>=12){
                    edInfoAdd(v,"  ");
                    edInfoPoint(v,j);
                    edInfoAdd(v,"\r\n");
                }
                if((!target || j>=12) && !used)continue;
                if(!pass){
                    edInfoAdd(v,"  ");
                    edInfoOther(v,j);
                    edInfoAdd(v,"\r\n");
                }else if(target==selected){
                    edInfoAdd(v,"  Actor %d, other[%d] (script %d)\r\n",i,j,id);
                    found=1;
                }
            }
            for(int j=0;j<edInfoU16(p+96);j++){
                int target=edInfoU16(p+80+2*j);
                if(!pass)edInfoAdd(v,"  On death: enable actor %d%s\r\n",target,target>=v->actors?" [invalid actor]":"");
                else if(target==selected){
                    edInfoAdd(v,"  Enabled on death of actor %d\r\n",i);
                    found=1;
                }
            }
            if(!pass)for(int j=0;j<8;j++)if(p[28+j]){
                edInfoAdd(v,"  ");
                edInfoEffect(v,j>=4,j%4);
                edInfoAdd(v,"\r\n");
            }
        }
    }
    if(!found)edInfoAdd(v,"  None\r\n");
    return 1;
}
static char *edActorInfo(const uint8_t *lvl,size_t len,int spawnID){
    if(!lvl || len<440 || spawnID<0)return NULL;
    edInfoView v={0};
    v.lvl=lvl;
    v.len=len;
    int models;
    const uint8_t *names=edInfoTable(&v,6,4,&models);
    v.texts=edInfoTable(&v,2,4,&v.textCount);
    v.scripts=edInfoTable(&v,8,4,&v.scriptCount);
    v.spawns=edInfoTable(&v,83,4,&v.actors);
    if(!names || !v.texts || !v.scripts || !v.spawns || spawnID>=v.actors)return NULL;
    if(!edInfoTable(&v,86,12,NULL) || !edInfoTable(&v,108,32,NULL))return NULL;
    uint32_t at=edInfoU32(v.spawns+4*spawnID);
    v.spawn=edInfoSpan(&v,at,100);
    if(!v.spawn)return NULL;
    int points=edInfoU16(v.spawn+98),id=v.spawn[64],model=v.spawn[65];
    edInfoScript s;
    if(points>32767 || !edInfoSpan(&v,at,100+8*points) || model>=models || !edInfoLoad(&v,id,&s))return NULL;
    v.out=malloc(edInfoLimit);
    if(!v.out)return NULL;
    edInfoAdd(&v,"Actor %d  |  Model %d: ",spawnID,model);
    if(!edInfoString(&v,edInfoU32(names+4*model),128))goto fail;
    edInfoAdd(&v,"\r\nScript %d  |  %d steps  |  %d waypoints",id,s.count,points);
    if(!(s.steps[1]&127)){
        edInfoAdd(&v,"  |  Script tag \"");
        edInfoBytes(&v,s.steps+2,2);
        edInfoAdd(&v,"\"");
    }
    edInfoAdd(&v,"\r\n");
    edInfoAdd(&v,"\r\nStates and labels (%d)\r\n",s.states);
    if(s.states)edInfoAdd(&v,"  Initial state: %d%s\r\n",v.spawn[4],v.spawn[4]>=s.states?" [invalid state]":"");
    for(int i=0;i<s.states;i++){
        edInfoAdd(&v,"  State %d",i);
        edInfoState(&v,&s,i);
        edInfoAdd(&v,"\r\n");
    }
    if(!edInfoLinks(&v,spawnID) || !edInfoListing(&v,&s))goto fail;
    return v.out;
fail:
    free(v.out);
    return NULL;
}
#endif
