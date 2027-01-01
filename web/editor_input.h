#ifndef WEB_EDITOR_INPUT_H
#define WEB_EDITOR_INPUT_H

/* One input yields at most one camera operation or page request. */
enum { INPUT_IDLE=-1,INPUT_DRAW,INPUT_FOCUS,INPUT_ZOOM,INPUT_PAN,INPUT_FLIGHT,
       INPUT_START,INPUT_DRAG,INPUT_DROP,INPUT_SCENE,INPUT_PICK,INPUT_BUTTON };
enum { TOOL_ORBIT,TOOL_PAN,TOOL_FLY,TOOL_EDIT,TOOL_SNAP,TOOL_GUN };
typedef struct {int id;double x,y;} EditorPointer;
typedef struct {
    EditorPointer touch[16],start,last;
    int touches,active,moved,tool,locked,keys,picking;
    double previous;
} EditorInput;
typedef struct {int kind;double a[7];const char *button;} EditorEffect;

static EditorEffect editorKey(EditorInput *g,int scene,int op,const double *a,const char *source){
    static const char *codes[]={"KeyW","KeyA","KeyS","KeyD","KeyQ","KeyE","ArrowUp","ArrowDown",
                                "ArrowLeft","ArrowRight","ShiftLeft","ShiftRight"};
    const char *key=strchr(source,'\n');
    if(!key)return (EditorEffect){INPUT_IDLE};
    size_t n=key-source;
    key++;
    if(op==NAV_KEY){
        const char *button=NULL;
        if(!strcmp(key,"Escape")){
            *g=(EditorInput){0};
            button="escape";
        }else if(!a[1] && !strcmp(key,"F5"))button="play";
        else if(!a[1] && !strcmp(key,"F1"))button="help";
        else if(a[0] && !a[1] && !a[2]){
            if(!strcmp(key,"f"))button="focus";
            if(!strcmp(key,"t"))button="top";
            if(!strcmp(key,"["))button="lower";
            if(!strcmp(key,"]"))button="higher";
        }
        else if(a[1] && !a[3] && key[0] && !key[1]){
            switch(key[0]){
            case 's':case 'S':button="save";break;
            case 'z':case 'Z':button=a[2]?"redo":"undo";break;
            case 'y':case 'Y':button="redo";break;
            }
        }
        if(button)return (EditorEffect){.kind=INPUT_BUTTON,.button=button};
        if(a[1])return (EditorEffect){INPUT_IDLE};
    }
    if(op==NAV_RELEASE || (scene && a[0]))for(int i=0;i<12;i++){
        if(strlen(codes[i])!=n || memcmp(source,codes[i],n))continue;
        if(op==NAV_RELEASE)g->keys&=~(1<<i);
        else{
            if(!g->keys)g->previous=a[4];
            g->keys|=1<<i;
        }
        return (EditorEffect){INPUT_IDLE};
    }
    if(a[0] && op==NAV_KEY){
        if(!strcmp(key,"+") || !strcmp(key,"="))return (EditorEffect){INPUT_ZOOM,{1.4}};
        if(!strcmp(key,"-"))return (EditorEffect){INPUT_ZOOM,{1/1.4}};
        int x=!strcmp(key,"ArrowRight")-!strcmp(key,"ArrowLeft");
        int y=!strcmp(key,"ArrowUp")-!strcmp(key,"ArrowDown");
        if(x || y)return (EditorEffect){INPUT_PAN,{x,y}};
    }
    return (EditorEffect){INPUT_IDLE};
}
static int editorAxis(int keys,int positive,int negative){
    return !!(keys&(1<<positive))-!!(keys&(1<<negative));
}
static int editorCrossed(const EditorInput *g,double x,double y){
    return hypot(x-g->start.x,y-g->start.y)>=4;
}
static EditorEffect editorInput(EditorInput *g,const EditorCamera *c,int placing,
                                int op,const double *a,const char *source){
    EditorEffect idle={INPUT_IDLE},draw={INPUT_DRAW};
    if(op==NAV_LOCK || op==NAV_BLUR){
        int redraw=g->active;
        *g=(EditorInput){.locked=op==NAV_LOCK?(int)a[0]:g->locked,.picking=g->picking};
        return redraw?draw:idle;
    }
    if(op==NAV_REFRESH)return draw;
    if(op==NAV_FOCUS)return (EditorEffect){INPUT_FOCUS};
    if(g->locked)return idle;
    if(op==NAV_ZOOM)return (EditorEffect){INPUT_ZOOM,{a[0]>0?1.4:1/1.4}};
    if(op==NAV_WHEEL)return (EditorEffect){INPUT_ZOOM,{exp(a[0]>0?-.2:a[0]<0?.2:0),a[1],a[2],1}};
    if(op==NAV_KEY || op==NAV_RELEASE)return editorKey(g,c->scene,op,a,source);
    if(op==NAV_TICK){
        if(!c->scene || g->active)g->keys=0;
        int k=g->keys;
        if(!k)return idle;
        double elapsed=a[0]-g->previous;
        g->previous=a[0];
        return (EditorEffect){INPUT_FLIGHT,{elapsed,!!(k&3072),editorAxis(k,3,1),editorAxis(k,0,2),
                             editorAxis(k,5,4),editorAxis(k,9,8),editorAxis(k,6,7)}};
    }
    EditorPointer p={(int)a[0],a[1],a[2]};
    int button=a[3],i=0;
    while(i<g->touches && g->touch[i].id!=p.id)i++;
    if(op==NAV_DOWN){
        if(button<0 || button>(c->scene?2:1))return idle;
        if(!button && placing==PLACE_ITEM){
            if(g->picking || !c->scene)return idle;
            g->picking=1;
            return (EditorEffect){INPUT_PICK,{fmin(65535,fmax(0,floor(p.x*65536/c->w))),
                                             fmin(65535,fmax(0,floor(p.y*65536/c->h)))}};
        }
        if(a[4]){
            if(i!=g->touches || i==16)return idle;
            g->touch[g->touches++]=p;
            /* Never turn a surviving pinch contact into a new drag. */
            if(g->touches>1){g->active=0;return draw;}
        }
        if(g->active)return idle;
        g->start=g->last=p;g->moved=0;g->active=1;
        g->tool=button==2?TOOL_ORBIT:button==1?TOOL_PAN:placing==PLACE_GUN?TOOL_GUN:
                a[5]?TOOL_SNAP:(int)a[6];
        return c->scene?idle:(EditorEffect){INPUT_START,{p.x,p.y,button}};
    }
    if(i<g->touches){
        EditorPointer old=g->touch[i];
        if(op==NAV_MOVE){
            g->touch[i]=p;
            if(g->touches==2){
                EditorPointer q=g->touch[1-i];
                double before=hypot(old.x-q.x,old.y-q.y),after=hypot(p.x-q.x,p.y-q.y);
                if(before<=8 || after<=8)return idle;
                return (EditorEffect){INPUT_ZOOM,{after/before,(old.x+q.x)/2,(old.y+q.y)/2,1}};
            }
        }else g->touch[i]=g->touch[--g->touches];
    }
    if(!g->active || g->start.id!=p.id)return idle;
    if(op==NAV_CANCEL){g->active=0;return draw;}
    double x=g->start.x,y=g->start.y;
    if(op==NAV_UP){
        g->active=0;
        if(!c->scene)return (EditorEffect){INPUT_DROP,{x,y,button}};
        if(button || (g->moved && g->tool!=TOOL_EDIT))return idle;
        return (EditorEffect){INPUT_SCENE,{g->tool==TOOL_GUN?9:g->tool==TOOL_SNAP?8:7,
                             x,y,g->moved?p.x:x,g->moved?p.y:y}};
    }
    if(!c->scene)return (EditorEffect){INPUT_DRAG,{p.x-x,p.y-y}};
    if(!g->moved && !editorCrossed(g,p.x,p.y))return idle;
    double dx=p.x-g->last.x,dy=p.y-g->last.y;
    g->moved=1;g->last=p;
    switch(g->tool){
    case TOOL_ORBIT:return (EditorEffect){INPUT_SCENE,{2,dx,dy}};
    case TOOL_PAN:return (EditorEffect){INPUT_SCENE,{3,dx,dy}};
    case TOOL_FLY:return (EditorEffect){INPUT_SCENE,{5,2*dx,-2*dy}};
    case TOOL_EDIT:return (EditorEffect){INPUT_SCENE,{6,x,y,p.x,p.y}};
    default:return idle;
    }
}
#endif
