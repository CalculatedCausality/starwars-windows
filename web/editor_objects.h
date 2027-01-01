#ifndef WEB_EDITOR_OBJECTS_H
#define WEB_EDITOR_OBJECTS_H
#include "../native/editor/script_rows.h"

typedef struct {
    EdRef ref;
    char title[96];
    int x,y,z,located,shown;
} EditorObject;
typedef struct {
    EditorObject *rows;
    int count,shown,index,request,donor;
    int blocks[200],matches;
    char hint[160];
} EditorList;

static int editorCollect(EditorList *list,EdDoc *d){
    EdVersion *v=&d->now;
    EdItem selected;
    if(!edItem(d,v->selected,&selected))v->selected=(EdRef){ED_PLAYER,0,0};
    EdRef s=v->selected;
    int counts[]={1,edCount(v,0x14c),0,edCount(v,0x158),17,edCount(v,0x1b0),
                  d->terrain.movers,0,d->eventCount};
    if(s.type==ED_ACTOR || s.type==ED_WAY)counts[ED_WAY]=edShort(edSpawn(v,s.id)+98);
    size_t n=0;
    for(int t=0;t<ED_TYPES;t++)n+=counts[t];
    free(list->rows);
    list->count=list->request=0;
    list->rows=calloc(n,sizeof *list->rows);
    if(!list->rows)return 0;
    for(int t=0;t<ED_TYPES;t++)for(int i=0;i<counts[t];i++){
        EdRef ref=t==ED_WAY?(EdRef){t,s.id,i}:(EdRef){t,i,0};
        EdItem r;
        if(!edItem(d,ref,&r))continue;
        EditorObject *o=list->rows+list->count++;
        *o=(EditorObject){.ref=ref,.x=r.x,.y=r.y,.z=r.z,.located=r.location};
        strcpy(o->title,r.title);
    }
    return 1;
}
static void editorFilter(EditorList *list,EdRef selected,int type,int scene,int touch,const char *query){
    list->index=-1;list->shown=list->matches=0;
    for(int i=0;i<list->count;i++){
        EditorObject *o=list->rows+i;
        EdRef r=o->ref;
        o->shown=(type==-1 || type==r.type) && query && edScriptMatch(o->title,query);
        if(!o->shown)continue;
        if(r.type==selected.type && r.id==selected.id && r.point==selected.point)list->index=list->shown;
        list->shown++;
    }
    const char *hint=scene?(touch?"Tap to select. Pinch to zoom. Choose Fly to travel or Move to drag an arrow.":
        "Right drag orbits, middle drag pans. WASD flies, Q/E changes height. Shift-click snaps to the floor."):
        type==ED_BLOCK?"Select a floor block on the map.":list->shown?NULL:
        type==ED_WAY?"Select an actor to see its route.":"No matches";
    if(hint)strcpy(list->hint,hint);
    else snprintf(list->hint,sizeof list->hint,"%d shown. Drag the selected marker to move it.",list->shown);
}
static void editorBlocks(EditorList *list,const EdDoc *d,const char *query){
    for(int i=0;query && i<d->terrain.slots;i++){
        EdItem item;
        if(!edItem(d,(EdRef){ED_BLOCK,i},&item) || !edScriptMatch(item.title,query))continue;
        if(list->matches<200){
            if(d->now.selected.type==ED_BLOCK && d->now.selected.id==i)list->index=list->matches;
            list->blocks[list->matches]=i;
        }
        list->matches++;
    }
    snprintf(list->hint,sizeof list->hint,list->matches>200?
        "First 200 of %d blocks. Search by block number, Z, Empty or Shared.":
        "%d blocks. Search by block number, Z, Empty or Shared.",list->matches);
}
static void editorFields(EdRef ref,EdItem *item){
    if(ref.type==ED_EVENT && item->movable){
        int values[]={item->x,item->y,item->z};
        const char *labels[]={"X","Y","Z"};
        item->count=3;
        for(int i=0;i<3;i++)item->field[i]=(EdField){labels[i],values[i],-32768,32767};
    }
    for(int i=0;i<item->count;i++){
        EdField *f=&item->field[i];
        if(f->value<f->low)f->low=f->value;
        if(f->value>f->high)f->high=f->value;
    }
}
#endif
