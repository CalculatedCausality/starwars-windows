#ifndef ED_MOTION_RULES_H
#define ED_MOTION_RULES_H

#include "document.h"

/* Event indices belong to one revision. New buttons use world coordinates
   at the centre of the base. Times are mission ticks (30 per second). */
enum { ED_MOTION_SHUTTLE, ED_MOTION_MOVE, ED_MOTION_ENTER, ED_MOTION_STAND };
static int edMotionTravel(int kind){
    return kind==ED_MOTION_SHUTTLE || kind==ED_MOTION_MOVE;
}
static int edMotionApproach(int kind){return kind==ED_MOTION_ENTER;}
typedef struct {
    unsigned serial;
    int kind,platform,button; /* button -1 creates a console */
    int x,y,z;
    int dx,dy,dz,period,pause; /* pause before a move, at each shuttle end */
    int delay,margin; /* fall delay; XY margin for enter only */
} EdMotion;

/* A switch may already sink when pressed. Reuse its signal without
   changing that action. Never compete with a platform's existing path. */
static const char *edMotionCheck(const EdDoc *d,int id,int button){
    if(id<0 || id>=d->eventCount || d->events[id].shape!=4)
        return button?"Select a button.":"Select a platform.";
    const EdEvent *p=d->events+id;
    int hidden,isButton=0;
    if(!edMisNumber(p->values[9],0,1,&hidden) || hidden)
        return button?"Select a visible button.":"Select a visible platform.";
    for(int i=0;i<d->eventCount;i++){
        const EdEvent *e=d->events+i;
        if(!strcmp(e->values[0],p->values[0])){
            if(!strncmp(e->title,"button ",7))isButton=1;
            if(!strncmp(e->title,"shuttle ",8))
                return "This piece already has a shuttle path. Edit that path in Mission rules.";
        }
        if(!button && !strcmp(e->values[1],p->values[0]) &&
           (!strncmp(e->title,"do move ",8) || !strncmp(e->title,"do fall ",8) ||
            !strncmp(e->title,"do run ",7)))
            return "This platform already has a motion rule. Choose a stationary piece.";
    }
    if(button!=isButton)return button?"Select a piece declared as a button.":"Choose a platform without a button.";
    return NULL;
}

/* Fill with piece event indices. Use events[id].values[0] for the name. */
static int edMotionChoices(const EdDoc *d,int buttons,int ids[192]){
    int n=0;
    if(!d || !d->now.mis || !*d->now.mis || !d->events)return 0;
    for(int i=0;i<d->eventCount && n<192;i++)
        if(!edMotionCheck(d,i,!!buttons))ids[n++]=i;
    return n;
}

static void edMotionName(const EdDoc *d,char name[24]){
    for(int k=1;;k++){
        snprintf(name,24,"switch%d",k);
        int i=0;
        for(;i<d->eventCount;i++){
            const EdEvent *e=d->events+i;
            if((e->shape==4 || !strncmp(e->title,"group ",6)) && !strcmp(e->values[0],name))break;
        }
        if(i==d->eventCount)return;
    }
}

static int edMotionApply(EdDoc *d,const EdMotion *m,char error[160]){
    if(!d || !d->now.mis || !*d->now.mis || !d->now.lvl)
        return edFail(error,"Open a Bonus map with a mission script.");
    if(!m || m->serial!=d->now.serial || !d->events)
        return edFail(error,"Select the platform again in the current level.");
    const char *why=edMotionCheck(d,m->platform,0);
    if(why)return edFail(error,"%s",why);
    const EdEvent *p=d->events+m->platform;
    const char *name=p->values[0],*src=d->now.mis;
    size_t len=strlen(src);
    const char *lf=strchr(src,'\n'),*nl=lf && lf>src && lf[-1]=='\r'?"\r\n":"\n";
    char console[192]="",path[256]="",condition[256],action[256];
    if(edMotionTravel(m->kind)){
        if(m->dx<INT16_MIN || m->dx>INT16_MAX || m->dy<INT16_MIN || m->dy>INT16_MAX ||
           m->dz<INT16_MIN || m->dz>INT16_MAX)return edFail(error,"Keep travel inside the map.");
        if(!m->dx && !m->dy && !m->dz)return edFail(error,"Set travel on at least one axis.");
        if(m->period<1 || m->period>32767 || m->pause<0 || m->pause>32767)
            return edFail(error,"Use 1 to 32767 travel ticks and 0 to 32767 pause ticks.");
        char fresh[24];
        const char *button;
        if(m->button==-1){
            if(m->x< -32768+64 || m->x>32767-64 || m->y< -32768+64 || m->y>32767-64 ||
               m->z< -32768 || m->z>32767-160)
                return edFail(error,"Keep the entire 128 by 128 by 160 button inside the map.");
            edMotionName(d,fresh);
            button=fresh;
            /* mission.py console dimensions. Reuse the platform's checked
               materials; material IDs vary across levels. */
            int top,side;
            if(!edMisNumber(p->values[7],1,d->terrain.materials-1,&top) ||
               !edMisNumber(p->values[8],1,d->terrain.materials-1,&side))
                return edFail(error,"Choose a platform with valid materials.");
            snprintf(console,sizeof console,"piece %s %d %d %d %d %d %d %d %d 0 0 0%sbutton %s%s",
                     button,m->x-64,m->x+64,m->y-64,m->y+64,m->z,m->z+160,top,side,nl,button,nl);
        }else{
            why=edMotionCheck(d,m->button,1);
            if(why)return edFail(error,"%s",why);
            button=d->events[m->button].values[0];
        }
        snprintf(condition,sizeof condition,"if press %s",button);
        if(m->kind==ED_MOTION_SHUTTLE){
            snprintf(path,sizeof path,"shuttle %s %d %d %d %d %d 0%s",name,m->dx,m->dy,m->dz,m->period,m->pause,nl);
            snprintf(action,sizeof action,"do 0 run %s",name);
        }else{
            snprintf(action,sizeof action,"do %d move %s %d %d %d %d",m->pause,name,m->dx,m->dy,m->dz,m->period);
        }
    }else if(m->kind==ED_MOTION_ENTER || m->kind==ED_MOTION_STAND){
        if(m->delay<0 || m->delay>32767)return edFail(error,"Use a fall delay from 0 to 32767.");
        if(edMotionApproach(m->kind)){
            if(m->margin<0 || m->margin>32767)return edFail(error,"Use an approach margin from 0 to 32767.");
            snprintf(condition,sizeof condition,"if enter %d %d %d %d",
                     p->x-m->margin,p->x2+m->margin,p->y-m->margin,p->y2+m->margin);
        }else snprintf(condition,sizeof condition,"if stand %s",name);
        snprintf(action,sizeof action,"do 0 fall %s %d",name,m->delay);
    }else return edFail(error,"Choose a motion type.");

    /* Append declarations after all original pieces (rock orientation
       depends on ordinal). Append the independent rule after all actions. */
    const char *at=src;
    size_t left=len;
    while(left){
        const char *start=at,*last;
        EdEventSpan t[13];
        if(edEventTokens(edEventLine(&at,&left),t,&last)>0 && edEventIs(t[0],"when")){
            at=start;
            break;
        }
    }
    int terminated=src[len-1]=='\n';
    size_t size=len+strlen(console)+strlen(path)+strlen(condition)+strlen(action)+4+3*strlen(nl);
    if(size>ED_MAX_MIS)return edFail(error,"Shorten the mission to fit the new rule in 512 KB.");
    char *mis=malloc(size+1);
    if(!mis)return edFail(error,"Not enough memory to add the motion rule.");
    const char *separator=terminated?"":nl;
    int n=snprintf(mis,size+1,"%.*s%s%s%s%s%swhen%s%s%s%s%s",(int)(at-src),src,
                   *at?"":separator,console,path,at,*at?separator:"",
                   nl,condition,nl,action,terminated?nl:"");
    if(n<0 || (size_t)n!=size){
        free(mis);
        return edFail(error,"Could not format the motion rule.");
    }
    EdVersion next;
    if(!edDraft(d,&next,error)){free(mis);return 0;}
    free(next.mis);
    next.mis=mis;
    next.selected=(EdRef){ED_EVENT,m->platform,0};
    /* edCommit checks signed coordinates, destination bounds, delay,
       materials, table capacities and locked records before swapping. */
    return edCommit(d,&next,error);
}
#endif
