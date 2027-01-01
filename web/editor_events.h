#ifndef WEB_EDITOR_EVENTS_H
#define WEB_EDITOR_EVENTS_H
/* Preserve the browser's leading position controls. For a box these
   translate both corners; the extra fields edit the individual bounds. */
enum { EVENT_FIELDS=15 };
typedef struct {char values[EVENT_FIELDS][128];} EditorEventDraft;
typedef struct {
    char name[64];
    const char *type;
    int index,low,high;
} EditorEventField;
typedef struct {
    int count;
    EditorEventField fields[EVENT_FIELDS];
    EditorEventDraft original;
} EditorEventForm;

static int editorEventForm(const EdDoc *d,EditorEventForm *f){
    EdRef ref=d->now.selected;
    EdItem item;
    *f=(EditorEventForm){0};
    if(ref.type!=ED_EVENT || !edItem(d,ref,&item))return 0;
    const EdEvent *e=&d->events[ref.id];
    if(item.movable){
        int coords[]={item.x,item.y,item.z};
        for(int i=0;i<3;i++){
            f->fields[i]=(EditorEventField){{"XYZ"[i],0},"number",-1,-32768,32767};
            snprintf(f->original.values[i],128,"%d",coords[i]);
        }
        f->count=3;
    }
    for(int i=0;i<e->fields;i++){
        const char *name=e->labels[i],*suffix=strstr(name," (0/1)");
        if(item.movable && !name[1] && strchr("XYZ",*name))continue;
        int j=f->count++;
        EditorEventField *p=f->fields+j;
        *p=(EditorEventField){.type="number",.index=i,.low=-32768,.high=32767};
        snprintf(p->name,sizeof p->name,"%.*s",suffix?(int)(suffix-name):(int)strlen(name),name);
        strcpy(f->original.values[j],e->values[i]);
        if(suffix){
            if(edLiteralFlag(e->values[i]))p->type="checkbox";
            p->low=0;p->high=1;
        }
        else if(!strcmp(name,"Item flag")){p->type="select";p->low=ITEM_FIRST_FLAG;p->high=ITEM_LAST_FLAG;}
        else if(!strcmp(name,"Delay (ticks)")){p->low=0;p->high=INT32_MAX;}
        else if(strstr(name,"(ticks)"))p->low=!strcmp(name,"Pause (ticks)") || !strcmp(name,"Fall delay (ticks)")?0:1;
        else if(strstr(name,"material")){p->low=1;p->high=d->terrain.materials-1;}
        else if(!strcmp(name,"Size")){p->low=1;if(!strcmp(e->title,"do dust"))p->high=512;}
        else if(!strcmp(name,"Mover number")){p->low=1;p->high=d->terrain.movers;}
        else if(!strcmp(name,"Source actor")){p->low=0;p->high=edCount(&d->now,0x14c)-1;}
        else if(!strcmp(name,"Group") || !strcmp(name,"Piece") || strstr(name,"utton") ||
                !strcmp(name,"Destination map") || !strcmp(name,"Actor IDs") || strstr(name,"Colour"))
            p->type="text";
    }
    return f->count;
}
static int editorEventApply(EdDoc *d,const EditorEventDraft *draft,int count,char error[160]){
    EditorEventForm f;
    if(!count || editorEventForm(d,&f)!=count)return edFail(error,"Select the mission line again.");
    EdEvent event=d->events[d->now.selected.id];
    int delta[3]={0};
    for(int i=0;i<count;i++){
        const EditorEventField *p=f.fields+i;
        const char *value=draft->values[i];
        if(!memchr(value,0,128))return edFail(error,"Shorten %s to 127 bytes or fewer.",p->name);
        if(!strcmp(value,f.original.values[i]))continue;
        int n=0;
        if(strcmp(p->type,"text") && !edMisNumber(value,p->low,p->high,&n))
            return edFail(error,"Enter a whole number from %d to %d for %s.",p->low,p->high,p->name);
        if(p->index<0)delta[i]=n-atoi(f.original.values[i]);
    }
    if(event.shape && !edEventMove(&event,delta[0],delta[1],delta[2]))
        return edFail(error,"Keep the whole event inside the map.");
    for(int i=0;i<count;i++){
        int j=f.fields[i].index;
        if(j>=0 && strcmp(draft->values[i],f.original.values[i]))strcpy(event.values[j],draft->values[i]);
    }
    return edChangeMis(d,edEventEdit(d->now.mis,strlen(d->now.mis),&event,error),error);
}
#endif
