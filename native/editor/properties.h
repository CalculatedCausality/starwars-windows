#ifndef ED_PROPERTIES_H
#define ED_PROPERTIES_H

#include <windows.h>
#include "records.h"

enum { ED_PROP_TITLE=5000, ED_PROP_LABEL=5010, ED_PROP_EDIT=5030, ED_PROP_CHECK=5050 };
typedef struct {
    HWND title,label[ED_MAX_FIELDS],edit[ED_MAX_FIELDS],check[ED_MAX_FIELDS];
    HWND field[ED_MAX_FIELDS]; /* Active control in record or event order. */
    char original[ED_MAX_FIELDS][128];
    EdRef ref;
    const EdDoc *doc;
    unsigned serial;
    int count;
} EdProperties;

static HWND edPropsChild(HWND parent,HFONT font,int id,const char *cls,DWORD style,DWORD ex){
    HWND child=CreateWindowExA(ex,cls,"",WS_CHILD|style,0,0,0,0,parent,
                               (HMENU)(INT_PTR)id,GetModuleHandleA(NULL),NULL);
    if(child)SendMessageA(child,WM_SETFONT,(WPARAM)font,FALSE);
    return child;
}

static int edPropsInit(EdProperties *p,HWND parent,HFONT font){
    *p=(EdProperties){0};
    DWORD text=SS_NOPREFIX|SS_CENTERIMAGE|SS_ENDELLIPSIS;
    p->title=edPropsChild(parent,font,ED_PROP_TITLE,"STATIC",text|WS_VISIBLE,0);
    if(!p->title)return 0;
    for(int i=0;i<ED_MAX_FIELDS;i++){
        p->label[i]=edPropsChild(parent,font,ED_PROP_LABEL+i,"STATIC",text,0);
        p->edit[i]=edPropsChild(parent,font,ED_PROP_EDIT+i,"EDIT",
                                WS_TABSTOP|ES_AUTOHSCROLL,WS_EX_CLIENTEDGE);
        p->check[i]=edPropsChild(parent,font,ED_PROP_CHECK+i,"BUTTON",
                                 WS_TABSTOP|BS_AUTOCHECKBOX,0);
        if(!p->label[i] || !p->edit[i] || !p->check[i]){
            for(int j=0;j<=i;j++){
                if(p->label[j])DestroyWindow(p->label[j]);
                if(p->edit[j])DestroyWindow(p->edit[j]);
                if(p->check[j])DestroyWindow(p->check[j]);
            }
            DestroyWindow(p->title);
            *p=(EdProperties){0};
            return 0;
        }
    }
    return 1;
}

/* Keep the columns fixed across selections. Even a twelve-field piece fits
   at 350 logical pixels; compute boundaries before rounding at fractional DPI. */
static void edPropsLayout(EdProperties *p,int x,int y,int w,int h,int dpi){
    int head=MulDiv(30,dpi,96),gap=MulDiv(8,dpi,96),col=w*46/100;
    int rows=h-head,limit=MulDiv(34*ED_MAX_FIELDS,dpi,96);
    if(rows>limit)rows=limit;
    if(rows<0)rows=0;
    MoveWindow(p->title,x,y,w,head,TRUE);
    for(int i=0;i<ED_MAX_FIELDS;i++){
        int top=MulDiv(rows,i,ED_MAX_FIELDS);
        int step=MulDiv(rows,i+1,ED_MAX_FIELDS)-top;
        int height=MulDiv(24,dpi,96);
        if(height>step)height=step;
        int at=y+head+top+(step-height)/2;
        MoveWindow(p->label[i],x,at,col-gap,height,TRUE);
        MoveWindow(p->edit[i],x+col,at,w-col,height,TRUE);
        MoveWindow(p->check[i],x,at,w,height,TRUE);
    }
}

static void edPropsShow(EdProperties *p,const EdDoc *d,EdRef ref){
    EdItem item={0};
    int valid=d && d->now.lvl && edItem(d,ref,&item);
    const EdEvent *event=valid && ref.type==ED_EVENT?d->events+ref.id:NULL;
    int count=event?event->fields:item.count;
    p->count=0; /* SetWindowText sends synchronous edit notifications. */
    p->doc=d;
    p->serial=d?d->now.serial:0;
    p->ref=ref;
    SetWindowTextA(p->title,valid?item.title:"Select a record to see its properties");
    for(int i=0;i<ED_MAX_FIELDS;i++){
        p->field[i]=NULL;
        if(i<count){
            const char *label=event?event->labels[i]:item.field[i].label;
            char *value=p->original[i];
            if(event)strcpy(value,event->values[i]);
            else snprintf(value,sizeof p->original[i],"%d",item.field[i].value);
            /* Return at also has a mask, but its value spans eleven bits. */
            const char *suffix=strstr(label," (0/1)");
            int flag=event?suffix!=NULL:
                     item.field[i].low==0 && item.field[i].high==1;
            if(flag && (!strcmp(value,"0") || !strcmp(value,"1"))){
                p->field[i]=p->check[i];
                SendMessageA(p->check[i],BM_SETCHECK,*value=='1'?BST_CHECKED:BST_UNCHECKED,0);
                char name[64];
                snprintf(name,sizeof name,"%.*s",suffix?(int)(suffix-label):(int)strlen(label),label);
                SetWindowTextA(p->check[i],name);
            }else{
                p->field[i]=p->edit[i];
                SetWindowTextA(p->label[i],label);
                SetWindowTextA(p->edit[i],value);
            }
        }
        ShowWindow(p->label[i],p->field[i]==p->edit[i]?SW_SHOWNA:SW_HIDE);
        ShowWindow(p->edit[i],p->field[i]==p->edit[i]?SW_SHOWNA:SW_HIDE);
        ShowWindow(p->check[i],p->field[i]==p->check[i]?SW_SHOWNA:SW_HIDE);
    }
    p->count=count;
}

/* Let the user correct an overlong paste instead of accepting its prefix. */
static int edPropsRead(const EdProperties *p,int i,char value[128]){
    HWND field=p->field[i];
    if(field==p->check[i]){
        strcpy(value,SendMessageA(field,BM_GETCHECK,0,0)==BST_CHECKED?"1":"0");
        return 1;
    }
    int n=GetWindowTextLengthA(field);
    return n<128 && GetWindowTextA(field,value,128)==n;
}

static int edPropsDirty(const EdProperties *p){
    char value[128];
    for(int i=0;i<p->count;i++)
        if(!edPropsRead(p,i,value) || strcmp(value,p->original[i]))return 1;
    return 0;
}

static int edPropsApply(EdProperties *p,EdDoc *d,int wholeRoute,char error[160]){
    EdItem item;
    EdRef ref=p->ref;
    error[0]=0;
    if(!p->count)return edFail(error,"Select a record with editable fields.");
    if(!d || d!=p->doc || !d->now.lvl || d->now.serial!=p->serial || !edItem(d,ref,&item))
        return edFail(error,"The level has changed. Select the record again before applying edits.");
    EdEvent event={0};
    int mission=ref.type==ED_EVENT;
    if(mission)event=d->events[ref.id];
    if(p->count!=(mission?event.fields:item.count))
        return edFail(error,"The fields have changed. Select the record again.");
    int values[ED_MAX_FIELDS]={0},changed=0;
    for(int i=0;i<p->count;i++){
        EdField f=item.field[i];
        const char *label=mission?event.labels[i]:f.label;
        char value[128];
        values[i]=f.value;
        if(!edPropsRead(p,i,value)){
            SetFocus(p->field[i]);
            return edFail(error,"Shorten %s to 127 bytes or fewer.",label);
        }
        if(!strcmp(value,p->original[i]))continue;
        if(mission)strcpy(event.values[i],value);
        else if(!edMisNumber(value,f.low,f.high,&values[i])){
            SetFocus(p->field[i]);
            return edFail(error,"Enter a whole number from %d to %d for %s.",f.low,f.high,label);
        }
        changed=1;
    }
    if(!changed)return 1;
    if(mission){
        char *mis=edEventEdit(d->now.mis,strlen(d->now.mis),&event,error);
        if(!edChangeMis(d,mis,error))return 0;
    }else if(!edApply(d,ref,values,wholeRoute,error))return 0;
    edPropsShow(p,d,ref);
    return 1;
}

#endif
