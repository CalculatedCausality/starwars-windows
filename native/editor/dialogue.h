#ifndef ED_DIALOGUE_H
#define ED_DIALOGUE_H

#include "document.h"
#include "steps.h"

typedef struct {int step,text,then;} EdReply;
typedef struct {int script,step,text,fallback,count; EdReply replies[9];} EdTalk;

/* The offset skips to a row-count byte. Expanded levels can relocate the
   text past the original end pointer at 0x14. Bound each string separately. */
static const uint8_t *edLineRecord(const EdVersion *v,int id,size_t *length){
    if(!v || !v->lvl || v->size<440 || v->size>ED_MAX_LEVEL ||
       !edTable(v,8,4,65535) || id<0 || id>=edCount(v,8))return NULL;
    size_t base=edWord(v->lvl+16);
    const uint8_t *entry=v->lvl+edWord(v->lvl+12)+4*id;
    if(!edInRange(v,base,1))return NULL;
    size_t at=base+edStep16(entry+2);
    if(!edInRange(v,at,2))return NULL;
    const uint8_t *p=v->lvl+at;
    const uint8_t *end=memchr(p+1,0,v->size-at-1);
    if(!end)return NULL;
    *length=(size_t)(end-p)+1;
    return p;
}

/* Truncate for display only; the original Latin-1 bytes stay in the LVL. */
static int edLine(const EdVersion *v,int id,int *speech,char *out,size_t size){
    if(!out || !size)return 0;
    out[0]=0;
    size_t length;
    const uint8_t *p=edLineRecord(v,id,&length);
    if(!p)return 0;
    if(speech)*speech=edStep16(v->lvl+edWord(v->lvl+12)+4*id);
    size_t n=length-2<size ? length-2 : size-1;
    memcpy(out,p+1,n);
    for(size_t i=0;i<n;i++)if(out[i]=='\r' || out[i]=='\n')out[i]=' ';
    out[n]=0;
    return 1;
}

/* otherStep treats both 0 and 255 as null (already decoded by steps.h).
   runActorScript also clears a destination at a short END, even on success. */
static int edTalkDestination(const uint8_t *steps,int index){
    return index<0 || steps[4*index+1]==(10|128) ? -1 : index;
}

/* Caller frees *out. TALK with no replies follows fallback; with replies
   it waits for a selection unless the initial interaction checks fail.
   An isolated ANSWER (e.g. ESPA script 35) isn't a menu entry. */
static int edTalks(const EdVersion *v,int script,EdTalk **out,char error[160]){
    EdStep *rows=NULL;
    EdTalk *list=NULL;
    if(out)*out=NULL;
    if(!error)return -1;
    error[0]=0;
    int n=v && out ? edStepsRead(v->lvl,v->size,script,&rows) : 0;
    if(!n){edFail(error,"Cannot read script %d.",script);return -1;}
    const uint8_t *steps=v->lvl+edOffset(v,32,script)+12;
    int count=0;
    for(int i=1;i<n;i++)if(rows[i].op==56)count++;
    if(count && !(list=calloc((size_t)count,sizeof *list))){
        edFail(error,"Not enough memory to list conversations.");
        goto fail;
    }
    count=0;
    for(int i=1;i<n;i++){
        if(rows[i].op!=56)continue;
        EdTalk *t=list+count++;
        t->script=script;t->step=i;t->text=rows[i].args[2];
        t->fallback=edTalkDestination(steps,rows[i].target);
        size_t length;
        if(i+1>=n || !edLineRecord(v,t->text,&length)){
            edFail(error,"Check the prompt and next step at TALK %d.",i);
            goto fail;
        }
        /* talk() starts at step+1, follows each ANSWER's other link,
           and compares s->data itself, never the value in the pool. */
        for(int j=i+1;j>=0 && rows[j].op==57;j=rows[j].target){
            int id=edShort(steps+4*j+2);
            if(j+1>=n || t->count>=9 || !edLineRecord(v,id,&length)){
                edFail(error,"Check answer %d, its destination and the nine-answer limit.",j);
                goto fail;
            }
            /* ANSWER has no editable scalar fields. Reuse that flag in this
               private decode to reject chains shared between prompts. */
            if(rows[j].editable){
                edFail(error,"Answer %d belongs to multiple conversations.",j);
                goto fail;
            }
            rows[j].editable=1;
            t->replies[t->count++]=(EdReply){j,id,edTalkDestination(steps,j+1)};
        }
    }
    free(rows);
    *out=list;
    return count;
fail:
    free(rows);free(list);
    return -1;
}

static int edTalkSame(const EdTalk *a,const EdTalk *b){
    if(a->step!=b->step || a->text!=b->text || a->fallback!=b->fallback ||
       a->count!=b->count)return 0;
    for(int i=0;i<a->count;i++){
        const EdReply *x=a->replies+i,*y=b->replies+i;
        if(x->step!=y->step || x->text!=y->text || x->then!=y->then)return 0;
    }
    return 1;
}

/* Reject malformed aliases before committing, including speech IDs, row
   counts and terminators. This is independent of the on-disk save guard. */
static int edTalkLinesIntact(const EdVersion *v,const EdVersion *draft){
    size_t table=edWord(v->lvl+12);
    if(memcmp(v->lvl+table,draft->lvl+table,4*edCount(v,8)))return 0;
    for(int i=0;i<edCount(v,8);i++){
        size_t length;
        const uint8_t *p=edLineRecord(v,i,&length);
        if(!p || memcmp(p,draft->lvl+(p-v->lvl),length))return 0;
    }
    return 1;
}

static int edTalkSet(EdDoc *d,const EdTalk *selected,int prompt,const int replies[9],char error[160]){
    if(!error)return 0;
    if(!d || !selected || (!replies && selected->count))
        return edFail(error,"Select a conversation and its replies.");
    const EdVersion *v=&d->now;
    int script=selected->script;
    EdTalk *list;
    int n=edTalks(v,script,&list,error);
    if(n<0)return 0;
    int i=0;
    while(i<n && !edTalkSame(list+i,selected))i++;
    free(list);
    if(i==n)return edFail(error,"The conversation changed. Select it again.");
    size_t length;
    if(prompt>INT16_MAX || !edLineRecord(v,prompt,&length))
        return edFail(error,"Choose an existing prompt line that fits in a script.");
    size_t start=edOffset(v,32,script),steps=start+12;
    for(int j=0;j<selected->count;j++){
        const EdReply *r=selected->replies+j;
        if(replies[j]>INT16_MAX || !edLineRecord(v,replies[j],&length))
            return edFail(error,"Choose an existing line for reply %d.",j+1);
        /* wasDialogAnswerChosen matches by line ID, not by slot. */
        for(int k=0;k<j;k++)if(replies[k]==replies[j])
            return edFail(error,"Replies %d and %d need different lines.",k+1,j+1);
        if(replies[j]==prompt)return edFail(error,"Reply %d repeats the prompt.",j+1);
        /* A non-short ANSWER's raw ID doubles as a packed pool offset. */
        if(replies[j]!=r->text && !(v->lvl[steps+4*r->step+1]&128))
            return edFail(error,"Reply %d also indexes script data and cannot change.",j+1);
    }
    for(int j=0;j<edCount(v,32);j++){
        EdStep other;
        if(j!=script && !edStepRead(v->lvl,v->size,j,0,&other))
            return edFail(error,"Check the offsets in script %d.",j);
    }
    EdVersion next;
    if(!edDraft(d,&next,error))return 0;
    size_t pool=edWord(v->lvl+start+8);
    size_t args=pool+2*edStep16(v->lvl+steps+4*selected->step+2);
    edPutShort(next.lvl+args+4,prompt);
    for(int j=0;j<selected->count;j++)
        edPutShort(next.lvl+steps+4*selected->replies[j].step+2,replies[j]);
    if(!edTalkLinesIntact(v,&next)){
        edVersionFree(&next);
        return edFail(error,"The script overlaps or has incomplete dialogue records.");
    }
    return edCommit(d,&next,error);
}

#endif
