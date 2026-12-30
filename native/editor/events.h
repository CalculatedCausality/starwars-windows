#ifndef ED_EVENTS_H
#define ED_EVENTS_H

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../items.h"

typedef struct {
    int line,rule,fields;
    const char *labels[12];
    char values[12][128];
    char title[96];
    int shape,x,y,z,x2,y2,z2;
} EdEvent;

/* Bind tokens in file order. Empty labels skip fixed operands. Axes index
   editable fields only: uppercase denotes the other corner or camera target.
   Full script checks (including references and ranges) belong to edValidateMis. */
typedef struct {
    const char *command;
    int subject,shape;
    const char *axes;
    const char *labels[12];
} EdEventSpec;

#define ED_EVENT_AREA "Low X","High X","Low Y","High Y"
#define ED_EVENT_DELAY "Delay (ticks)"
#define ED_EVENT_TIME "Duration (ticks)"
#define ED_EVENT_TRAVEL "Travel X","Travel Y","Travel Z"
static const EdEventSpec edEventSpecs[]={
    {"overlay",0,0,"",{NULL}},
    {"retain",0,0,"",{NULL}},
    {"endretain",0,0,"",{NULL}},
    {"cityEscort",0,0,"",{NULL}},
    {"floor",0,0,"",{"Floor Z"}},
    {"pit",0,2,"xXyYz",{ED_EVENT_AREA,"Floor Z"}},
    {"keep",1,2,".xXyY",{"Group",ED_EVENT_AREA}},
    {"piece",1,4,".xXyYzZ",{"Piece",ED_EVENT_AREA,"Low Z","High Z","Top material",
        "Side material","Hidden (0/1)","Restores (0/1)","Crushes (0/1)"}},
    {"button",1,0,"",{"Piece"}},
    {"rock",1,0,"",{"Piece"}},
    {"shuttle",1,0,"",{"Piece",ED_EVENT_TRAVEL,"Travel time (ticks)","Pause (ticks)","Running (0/1)"}},
    {"pickup",1,1,".xyz",{"","Source actor","X","Y","Z"}},
    {"item",1,1,".xyz",{"Item flag","X","Y","Z"}},
    {"lock",1,0,"",{"Button","Item flag"}},
    {"group",1,0,"",{"Group","Actor IDs"}},
    {"smoke",0,1,"xyz",{"X","Y","Z","Interval (ticks)","Size","Colour (BBGGRR)"}},
    {"embers",0,1,"xyz",{"X","Y","Z","Interval (ticks)","","Colour (BBGGRR)"}},
    {"when",0,0,"",{NULL}},
    {"if start",0,0,"",{NULL}},
    {"if enter",0,2,"xXyY",{ED_EVENT_AREA}},
    {"if dead",2,0,"",{"Group"}},
    {"if marked",2,0,"",{"Group"}},
    {"if stand",2,0,"",{"Piece"}},
    {"if hold",2,0,"",{"Piece","Hold time (ticks)"}},
    {"if press",2,0,"",{"Button"}},
    {"if sequence",2,0,"",{"First button","Second button","Time limit (ticks)"}},
    {"do say",0,0,"",{NULL}},
    {"do log",0,0,"",{NULL}},
    {"do win",0,0,"",{ED_EVENT_DELAY}},
    {"do exit",3,0,"",{ED_EVENT_DELAY,"Destination map"}},
    {"do signal",3,0,"",{ED_EVENT_DELAY,"Mover number"}},
    {"do wake",3,0,"",{ED_EVENT_DELAY,"Group"}},
    {"do bombard",3,0,"",{ED_EVENT_DELAY,"Group"}},
    {"do move",3,0,"",{ED_EVENT_DELAY,"Piece",ED_EVENT_TRAVEL,ED_EVENT_TIME}},
    {"do fall",3,0,"",{ED_EVENT_DELAY,"Piece","Fall delay (ticks)"}},
    {"do show",3,0,"",{ED_EVENT_DELAY,"Piece"}},
    {"do hide",3,0,"",{ED_EVENT_DELAY,"Piece"}},
    {"do run",3,0,"",{ED_EVENT_DELAY,"Piece"}},
    {"do shake",0,0,"",{ED_EVENT_DELAY,ED_EVENT_TIME}},
    {"do checkpoint",0,1,".xy",{ED_EVENT_DELAY,"X","Y","Facing angle"}},
    {"do checkpoint3",0,1,".xyz",{ED_EVENT_DELAY,"X","Y","Z","Facing angle"}},
    {"do blast",0,1,".xyz",{ED_EVENT_DELAY,"X","Y","Z"}},
    {"do dust",0,1,".xyz",{ED_EVENT_DELAY,"X","Y","Z","Size"}},
    {"do camera",0,3,".xyzXYZ",{ED_EVENT_DELAY,"X","Y","Z","Target X","Target Y","Target Z",ED_EVENT_TIME}}
};
#undef ED_EVENT_AREA
#undef ED_EVENT_DELAY
#undef ED_EVENT_TIME
#undef ED_EVENT_TRAVEL

typedef struct {const char *p;size_t n;} EdEventSpan;

static int edEventIs(EdEventSpan token,const char *word){
    return token.n==strlen(word) && !memcmp(token.p,word,token.n);
}

static EdEventSpan edEventLine(const char **cursor,size_t *left){
    const char *p=*cursor,*end=memchr(p,'\n',*left);
    size_t n=end?(size_t)(end-p):*left;
    *cursor=p+n+(end!=NULL);
    *left-=n+(end!=NULL);
    if(end && n && p[n-1]=='\r')n--;
    return (EdEventSpan){p,n};
}

/* Keep the first tokens and the end of the last one. A group list spans
   all remaining IDs, including the original tabs and spaces between IDs. */
static int edEventTokens(EdEventSpan line,EdEventSpan t[13],const char **last){
    int count=0;
    *last=line.p;
    for(size_t i=0;i<line.n;){
        if(line.p[i]==' ' || line.p[i]=='\t'){i++;continue;}
        size_t start=i;
        while(i<line.n && line.p[i]!=' ' && line.p[i]!='\t'){
            unsigned char c=(unsigned char)line.p[i++];
            if(c<32 || c==127)return -1;
        }
        if(count<13)t[count]=(EdEventSpan){line.p+start,i-start};
        if(count<14)count++;
        *last=line.p+i;
    }
    return count;
}

static int edEventLocked(const EdEventSpan *t,int n){
    return (n>0 && (edEventIs(t[0],"overlay") || edEventIs(t[0],"cityEscort") ||
                    edEventIs(t[0],"retain") || edEventIs(t[0],"endretain"))) ||
           (n>=3 && edEventIs(t[0],"do") && (edEventIs(t[2],"say") || edEventIs(t[2],"log")));
}

typedef struct {const char *p;size_t left,line,rule;int sawRetain;} EdEventCursor;

static int edEventNextLocked(EdEventCursor *c,EdEventSpan *line){
    while(c->left){
        EdEventSpan t[13];
        const char *last;
        *line=edEventLine(&c->p,&c->left);
        c->line++;
        int n=edEventTokens(*line,t,&last);
        if(n<0)return -1;
        if(!n)continue;
        if(edEventIs(t[0],"when"))c->rule++;
        /* missionOpen probes the second physical line for old saves. */
        if(!c->sawRetain && edEventIs(t[0],"retain")){
            if(c->line!=2)return -1;
            c->sawRetain=1;
        }
        if(edEventLocked(t,n))return 1;
    }
    return 0;
}

/* Zero means all protected records still belong to the same rules. */
static int edChangedRecord(const char *before,const char *after){
    if(!before || !after)return 1;
    EdEventCursor a={before,strlen(before),0,0,0},b={after,strlen(after),0,0,0};
    for(;;){
        EdEventSpan x,y;
        int n=edEventNextLocked(&a,&x),m=edEventNextLocked(&b,&y);
        if(!n && !m)return 0;
        if(n!=1 || m!=1 || a.rule!=b.rule || x.n!=y.n || memcmp(x.p,y.p,x.n))
            return b.line?(int)b.line:1;
    }
}
static int edEventsPreserved(const char *before,const char *after){
    return !edChangedRecord(before,after);
}

/* Translate atomically. A two-dimensional checkpoint inherits its height
   in the game; its third argument is the facing angle. */
static int edEventTranslate(EdEvent *e,const EdEventSpec *spec,int dx,int dy,int dz){
    int delta[]={dx,dy,dz};
    int *coords[]={&e->x,&e->y,&e->z,&e->x2,&e->y2,&e->z2};
    const char *axes="xyzXYZ";
    for(int i=0;spec->axes[i];i++){
        if(spec->axes[i]=='.')continue;
        if(i>=e->fields || !memchr(e->values[i],0,128))return 0;
        int k=(int)(strchr(axes,spec->axes[i])-axes);
        char *end;
        long v=strtol(e->values[i],&end,10);
        if(end==e->values[i] || *end || v < -32768 || v>32767)return 0;
        int d=delta[k%3];
        if(d < -32768L-v || d>32767L-v)return 0;
        *coords[k]=(int)v+d;
        if(d)snprintf(e->values[i],128,"%d",*coords[k]);
    }
    return 1;
}

static int edEventMove(EdEvent *event,int dx,int dy,int dz){
    if(!event || !event->shape || !memchr(event->title,0,96))return 0;
    for(size_t i=0;i<sizeof edEventSpecs/sizeof *edEventSpecs;i++){
        const EdEventSpec *s=edEventSpecs+i;
        size_t n=strlen(s->command);
        if(s->shape!=event->shape || strncmp(event->title,s->command,n) ||
           (event->title[n] && event->title[n]!=' '))continue;
        EdEvent copy=*event;
        if(!edEventTranslate(&copy,s,dx,dy,dz))return 0;
        *event=copy;
        return 1;
    }
    return 0;
}

static int edEventBind(EdEventSpan line,int number,int *rule,EdEvent *e,EdEventSpan fields[12]){
    EdEventSpan t[13];
    const char *last;
    if(line.n>509)return -1;
    int n=edEventTokens(line,t,&last);
    if(n<=0)return n;
    int action=edEventIs(t[0],"do"),condition=edEventIs(t[0],"if");
    int verb=action?2:condition?1:0;
    if(n<=verb)return -1;
    const EdEventSpec *s=NULL;
    for(size_t i=0;i<sizeof edEventSpecs/sizeof *edEventSpecs;i++){
        const char *cmd=edEventSpecs[i].command;
        if(action || condition){
            if(strncmp(cmd,action?"do ":"if ",3))continue;
            cmd+=3;
        }
        if(edEventIs(t[verb],cmd)){s=edEventSpecs+i;break;}
    }
    if(!s || s->subject>=n)return -1;
    *e=(EdEvent){0};
    e->line=number;
    int when=edEventIs(t[0],"when");
    if(when)++*rule;
    if(when || action || condition)e->rule=*rule;
    e->shape=s->shape;
    if(s->subject){
        EdEventSpan name=t[s->subject];
        snprintf(e->title,sizeof e->title,"%s %.*s",s->command,(int)name.n,name.p);
    }else snprintf(e->title,sizeof e->title,"%s",s->command);
    if(edEventLocked(t,n))return 1;
    int token=verb+1;
    for(int i=0;i<12 && s->labels[i];i++){
        EdEventSpan value;
        if(action && i==0)value=t[1];
        else if(i==1 && edEventIs(t[0],"group")){
            const char *start=n>2?t[2].p:last;
            value=(EdEventSpan){start,(size_t)(last-start)};
            token=n;
        }else{
            if(token>=n)return -1;
            value=t[token++];
        }
        if(!*s->labels[i])continue;
        int j=e->fields++;
        if(value.n>=sizeof e->values[j])return -1;
        fields[j]=value;
        e->labels[j]=s->labels[i];
        memcpy(e->values[j],value.p,value.n);
    }
    if(token!=n || !edEventTranslate(e,s,0,0,0))return -1;
    int lock=edEventIs(t[0],"lock");
    if(lock || edEventIs(t[0],"item")){
        char *end;
        long flag=strtol(e->values[lock],&end,10);
        if(*end || flag<ITEM_FIRST_FLAG || flag>ITEM_LAST_FLAG)return -1;
        if(lock)snprintf(e->title,sizeof e->title,"lock %.23s: %s",e->values[0],itemName((int)flag));
        else snprintf(e->title,sizeof e->title,"item %s",itemName((int)flag));
    }
    return 1;
}

static int edEvents(const char *mis,size_t len,EdEvent **out){
    if(!out)return -1;
    *out=NULL;
    if(!mis && len)return -1;
    int number=0,rule=0,count=0;
    size_t capacity=0;
    EdEvent *rows=NULL;
    while(len){
        EdEvent row;
        EdEventSpan fields[12];
        if(number==INT_MAX)goto fail;
        int ok=edEventBind(edEventLine(&mis,&len),++number,&rule,&row,fields);
        if(ok<0)goto fail;
        if(!ok)continue;
        if((size_t)count==capacity){
            if(capacity>SIZE_MAX/sizeof *rows/2)goto fail;
            capacity=capacity?2*capacity:16;
            EdEvent *more=realloc(rows,capacity*sizeof *rows);
            if(!more)goto fail;
            rows=more;
        }
        rows[count++]=row;
    }
    *out=rows;
    return count;
fail:
    free(rows);
    return -1;
}

static char *edEventEdit(const char *mis,size_t len,const EdEvent *event,char error[160]){
    snprintf(error,160,"Select the mission line again.");
    if(!mis || !event || event->line<1 || !memchr(event->title,0,96) || memchr(mis,0,len))return NULL;
    const char *cursor=mis;
    size_t left=len;
    EdEvent row;
    EdEventSpan fields[12];
    int rule=0;
    for(int i=0;i<event->line;i++){
        if(!left)return NULL;
        int ok=edEventBind(edEventLine(&cursor,&left),i+1,&rule,&row,fields);
        if(ok<0 || (!ok && i+1==event->line))return NULL;
    }
    if(row.rule!=event->rule || row.fields!=event->fields || row.shape!=event->shape ||
       strcmp(row.title,event->title))return NULL;
    if(!row.fields){
        snprintf(error,160,"This line is read-only.");
        return NULL;
    }
    /* Replace only changed spans. A missing group list has a zero-width
       insertion point immediately after the name, before trailing spaces. */
    size_t size=len;
    for(int i=0;i<row.fields;i++){
        const char *v=event->values[i];
        int list=i==1 && !strncmp(row.title,"group ",6);
        if(!memchr(v,0,128))return NULL;
        if(!strcmp(v,row.values[i]))continue;
        if(list){
            if(v[strspn(v,"0123456789 \t")]){
                snprintf(error,160,"Separate actor IDs with spaces.");
                return NULL;
            }
        }else{
            const unsigned char *p=(const unsigned char *)v;
            while(*p>32 && *p!=127)p++;
            if(!*v || *p){
                snprintf(error,160,"Enter one value for %s without spaces or control characters.",row.labels[i]);
                return NULL;
            }
        }
        size-=fields[i].n;
        size_t extra=strlen(v)+(!fields[i].n);
        if(size>=SIZE_MAX-extra)return NULL;
        size+=extra;
    }
    if(size==SIZE_MAX)return NULL;
    char *result=malloc(size+1);
    if(!result){
        snprintf(error,160,"Not enough memory to edit this line.");
        return NULL;
    }
    char *dst=result;
    cursor=mis;
    for(int i=0;i<row.fields;i++){
        const char *v=event->values[i];
        if(!strcmp(v,row.values[i]))continue;
        size_t n=(size_t)(fields[i].p-cursor);
        memcpy(dst,cursor,n);
        dst+=n;
        if(!fields[i].n)*dst++=' ';
        n=strlen(v);
        memcpy(dst,v,n);
        dst+=n;
        cursor=fields[i].p+fields[i].n;
    }
    memcpy(dst,cursor,len-(size_t)(cursor-mis));
    result[size]=0;
    error[0]=0;
    return result;
}
#endif
