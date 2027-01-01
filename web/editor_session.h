#ifndef WEB_EDITOR_SESSION_H
#define WEB_EDITOR_SESSION_H
#include "../native/editor/records.h"
#include "../native/editor/item_rules.h"
#include "editor_objects.h"
#include "editor_camera.h"
#include "editor_events.h"

/* One generation per published state, including selection changes, reloads
   and undo back to the same document serial. Keep it outside the loaded map. */
typedef enum {
    NONE,VIEW,OPEN,SELECT,APPLY,MOVE,UNDO,REDO,SAVE,PLAY,CLONE,ADD_POINT,
    BLOCK,PASTE,CLEAR,EXIT_EDITOR,ACTIONS,SCENE,GUN,PROPERTY_DRAFT,DISMISS_DIALOGUE,SCRIPT_SEARCH,PLACEMENT,
    FILTER_OBJECTS,CHOOSE_OBJECT,COPY_BLOCK,NAVIGATE,EVENT_DRAFT
} EditorOp;
enum { PLACE_NONE,PLACE_GUN,PLACE_ITEM };
#include "editor_input.h"
typedef struct {EditorOp op;int count,args[16];} EditorCommand;
typedef struct {int active,dirty,script,step,values[10];} EditorTalkDraft;
typedef struct {
    EdDoc *doc; /* owns selection, history and saved serial */
    unsigned generation;
    EditorCommand draft;
    EditorEventDraft event;
    int eventInvalid;
    int pending;
    EditorTalkDraft talk;
    int placing;
    EdItemChoice item;
    EditorList list;
    unsigned publishedSerial;
    EdRef publishedSelection;
    EditorCamera camera;
    EditorInput input;
    char error[160];
} EditorSession;

static void sessionPublish(EditorSession *s){
    s->generation++;
    s->placing=PLACE_NONE;
    s->input=(EditorInput){0};
    s->camera.moving=0;
    s->draft=(EditorCommand){0};
    s->pending=0;
    s->eventInvalid=0;
}

/* Publish both transitions so a click in the same turn as input/reset
   sees the right confirmation even before the worker receives the draft. */
typedef struct {const char *status,*discard,*leave,*blocked,*dismiss;} EditorForm;
static EditorForm editorForm(const EdDoc *d,int revision,int pending){
    int dirty=d->saved!=d->now.serial;
    return (EditorForm){
        pending?"Unapplied values":dirty?"Unsaved changes":revision?"Saved in this browser":"Original map",
        pending?"Discard the values you haven't applied?":"",
        pending || dirty?"Leave this map and discard unsaved changes?":"",
        pending?"Apply or reset the property changes first.":"",
        pending?"Discard the changes you haven’t applied?":""
    };
}

static int propertyCount(EdDoc *d){
    EdItem item;
    if(!d->name || !edItem(d,d->now.selected,&item))return 0;
    return d->now.selected.type==ED_EVENT && item.movable?3:item.count;
}

static int sessionRead(EditorSession *s,EditorCommand *cmd,int op,double token,
                       const double *raw,int n){
    static const int counts[]={-1,7,2,3,1,4,0,0,0,0,0,0,3,0,0,0,0,-1,3,-1,0,2,3,4,2,0};
    *cmd=(EditorCommand){.op=op,.count=n};
    s->error[0]=0;
    if(op<=NONE || op>EVENT_DRAFT)goto bad;
    if(token!=s->generation){
        if(op==OPEN)return edFail(s->error,"Choose a Base or Bonus map.");
        goto bad;
    }
    /* Even a malformed current replacement supersedes the previous values.
       A delayed input from a different selection must never clear them. */
    if(op==PROPERTY_DRAFT || op==EVENT_DRAFT){
        s->draft=(EditorCommand){0};s->pending=n!=0 || op==EVENT_DRAFT;
        s->eventInvalid=op==EVENT_DRAFT;
    }
    if(n<0 || n>16 || (n && !raw))goto bad;
    if(op==NAVIGATE){
        if(!s->doc->name || !cameraSetup(&s->camera,raw,n))goto bad;
        return 1;
    }
    for(int i=0;i<n;i++){
        double x=raw[i];
        if(!(x>=INT32_MIN && x<=INT32_MAX) || x!=(int)x)goto bad;
        cmd->args[i]=(int)x;
    }
    int *a=cmd->args;
    if(s->talk.dirty && op!=ACTIONS && op!=DISMISS_DIALOGUE && op!=VIEW &&
       op!=SCRIPT_SEARCH && op!=FILTER_OBJECTS && !(op==SCENE && a[0]<7))goto bad;
    if((op==MOVE || op==PROPERTY_DRAFT) && s->doc->now.selected.type==ED_EVENT &&
       !edEventPosition(a[0],a[1],a[2]))
        return edFail(s->error,"Keep the whole event inside the map.");
    if(op==EVENT_DRAFT){
        EditorEventForm f;
        if(n!=1 || a[0]<1 || a[0]!=editorEventForm(s->doc,&f))goto bad;
        return 1;
    }else if(op==SCENE){
        static const int sizes[]={7,7,9,9,8,12,11,11,11,11};
        if((unsigned)a[0]>=10 || sizes[a[0]]!=n || a[1]<1 || a[2]<1 ||
           a[3]<-1 || a[3]>=ED_TYPES || (unsigned)a[4]>1 || (unsigned)a[6]>1 ||
           a[5]<1 || a[5]>256 || (a[5] & (a[5]-1)) || (a[5]!=1 && a[5]<8))goto bad;
    }else if(op==PROPERTY_DRAFT){
        if(n && n!=propertyCount(s->doc))goto bad;
        s->draft=*cmd;
    }else if(counts[op]!=n)goto bad;
    if(s->pending && (op==SAVE || op==PLAY || op==ACTIONS))
        return edFail(s->error,"%s",editorForm(s->doc,0,1).blocked);
    if(op==FILTER_OBJECTS && (a[0]<-1 || a[0]>=ED_TYPES || (unsigned)a[1]>1 ||
       (unsigned)a[2]>1 || a[3]<=s->list.request))goto bad;
    if(op==CHOOSE_OBJECT){
        if(a[0]<0 || a[1]!=s->list.request)goto bad;
        EdRef ref;
        if(s->list.matches){
            if(a[0]>=200 || a[0]>=s->list.matches)goto bad;
            ref=(EdRef){ED_BLOCK,s->list.blocks[a[0]]};
        }else{
            if(a[0]>=s->list.count || !s->list.rows[a[0]].shown)goto bad;
            ref=s->list.rows[a[0]].ref;
        }
        *cmd=(EditorCommand){SELECT,3,{ref.type,ref.id,ref.point}};
    }
    if(op==COPY_BLOCK && s->doc->now.selected.type!=ED_BLOCK)goto bad;
    if(op==PASTE)a[0]=s->list.donor;
    if(op==APPLY && s->eventInvalid)
        return edFail(s->error,"Use up to 127 single-byte characters in each mission field.");
    if(op==PLACEMENT){
        if((unsigned)a[0]>PLACE_ITEM || (a[0] && (!s->doc->now.mis || !*s->doc->now.mis)))goto bad;
        EdItemChoice choice={s->doc->now.serial,a[1],a[2]};
        if(a[0]==PLACE_ITEM && !edItemCheck(s->doc,choice,1,s->error))return 0;
        s->placing=a[0];s->item=choice;
        s->input.picking=s->input.active=0;
        s->camera.moving=0;
    }
    if(op==GUN && (s->placing!=PLACE_GUN || !edEventPosition(a[0],a[1],0) ||
       (a[2]!=100000 && (a[2]<-65536 || a[2]>65536))))goto bad;
    if(op==SCENE && a[0]==9 && (s->placing!=PLACE_GUN || a[7]<0 || a[8]<0 ||
       a[7]>=a[1] || a[8]>=a[2] || a[7]>=1440 || a[8]>=1024))goto bad;
    if((op==SCRIPT_SEARCH && (!s->doc->name || a[0]<0 || a[0]>=edCount(&s->doc->now,32) || a[1]<1)) ||
       (op==APPLY && ((unsigned)a[0]>1 || !s->draft.count)) ||
       (op==MOVE && (unsigned)a[3]>1) || (op==PASTE && a[0]<0) ||
       (op==SELECT && ((unsigned)a[0]>=ED_TYPES || a[1]<0 || a[2]<0 ||
                       (a[0]!=ED_WAY && a[2]))))goto bad;
    return 1;
bad:
    return edFail(s->error,"Check the values or reopen the tool for the current selection.");
}
#endif
