#ifndef ED_MOTION_CHECKS_H
#define ED_MOTION_CHECKS_H

#include "motion_dialog.h"

extern void editorDialogPicture(HWND dialog,const char *name);

/* --test-editor only. Drive the same controls as the modal loop and keep
   the open document (including its redo history) out of the experiment. */
static struct {
    int kind,platform,button,ready;
    char *error;
} edMotionTest;

static int edMotionPickRow(HWND h,int id,int row){
    if(row<0 || SendDlgItemMessageA(h,id,CB_SETCURSEL,row,0)!=row)return 0;
    SendMessageA(h,WM_COMMAND,MAKEWPARAM(id,CBN_SELCHANGE),(LPARAM)GetDlgItem(h,id));
    return 1;
}
static int edMotionShown(HWND h,int id){
    return !!(GetWindowLongA(GetDlgItem(h,id),GWL_STYLE)&WS_VISIBLE);
}
static int edMotionEditCheck(HWND h,EdMotionUI *u){
    int kind=edMotionTest.kind;
    if(edMotionSelected(h,EDM_PLATFORM)!=edMotionTest.platform ||
       !IsWindowEnabled(GetDlgItem(h,IDOK)))return 0;
    if(kind<0)return SetDlgItemTextA(h,EDM_DZ,"900");
    if(!edMotionPickRow(h,EDM_KIND,kind))return 0;
    if(kind==ED_MOTION_ENTER || kind==ED_MOTION_STAND){
        if(edMotionShown(h,EDM_BUTTON) || edMotionShown(h,EDM_DX) ||
           !edMotionShown(h,EDM_DELAY) || edMotionShown(h,EDM_MARGIN)!=(kind==ED_MOTION_ENTER))return 0;
        SetDlgItemTextA(h,EDM_DELAY,"19");
        SetDlgItemTextA(h,EDM_MARGIN,kind==ED_MOTION_ENTER?"96":"ignored");
        return 1;
    }
    if(!edMotionShown(h,EDM_BUTTON) || !edMotionShown(h,EDM_DX) || edMotionShown(h,EDM_DELAY))return 0;
    int count=(int)SendDlgItemMessageA(h,EDM_BUTTON,CB_GETCOUNT,0,0);
    int row=kind==ED_MOTION_MOVE?count-1:1;
    if(!edMotionPickRow(h,EDM_BUTTON,row))return 0;
    if(kind==ED_MOTION_MOVE){
        if(edMotionSelected(h,EDM_BUTTON)!=-1 || !edMotionShown(h,EDM_X))return 0;
        SetDlgItemTextA(h,EDM_X,"-512");
        SetDlgItemTextA(h,EDM_Y,"208");
        SetDlgItemTextA(h,EDM_Z,"-24576");
    }else if(edMotionSelected(h,EDM_BUTTON)!=edMotionTest.button || edMotionShown(h,EDM_X))return 0;
    SetDlgItemTextA(h,EDM_DX,"-144");
    SetDlgItemTextA(h,EDM_DY,"64");
    SetDlgItemTextA(h,EDM_DZ,"300");
    SetDlgItemTextA(h,EDM_PAUSE,"12");
    SetDlgItemTextA(h,EDM_PERIOD,"0");
    SendMessageA(h,WM_COMMAND,IDOK,0);
    char text[160];
    if(u->doc->now.serial!=u->serial || u->doc->cursor || GetFocus()!=GetDlgItem(h,EDM_PERIOD) ||
       !GetDlgItemTextA(h,EDM_HELP,text,sizeof text) || !strstr(text,"32767"))return 0;
    SetDlgItemTextA(h,EDM_PERIOD,"45");
    /* Re-select the action to restore the normal explanation for capture. */
    return edMotionPickRow(h,EDM_KIND,kind);
}
static void edMotionReady(HWND h){
    static const char *const pictures[]={"motion-shuttle","motion-move","motion-approach","motion-stand"};
    EdMotionUI *u=(EdMotionUI *)GetWindowLongPtrA(h,DWLP_USER);
    int kind=edMotionTest.kind;
    if(!edMotionEditCheck(h,u)){
        edFail(edMotionTest.error,"Motion %d: selection, fields or invalid input recovery failed.",kind);
        EndDialog(h,0);return;
    }
    edMotionTest.ready=1;
    if(kind>=0)editorDialogPicture(h,pictures[kind]);
    int id=kind<0?IDCANCEL:IDOK;
    SendMessageA(h,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),(LPARAM)GetDlgItem(h,id));
    if(kind>=0 && u->doc->now.serial==u->serial){
        GetDlgItemTextA(h,EDM_HELP,edMotionTest.error,160);
        EndDialog(h,0);
    }
}
static int edMotionChecks(HWND parent,EdDoc *d,char error[160]){
    if(!d || !d->name || strcmp(d->name,"CANYON") || !d->now.mis || !*d->now.mis || edMotionTestHook)
        return edFail(error,"Motion checks need the Expanded CANYON level.");
    static const char *const rules[][2]={
        {"if press south","do 0 run southleft"},
        {"if press switch1","do 12 move southleft -144 64 300 45"},
        {"if enter 2848 3296 416 3168","do 0 fall southleft 19"},
        {"if stand southleft","do 0 fall southleft 19"}
    };
    EdDoc copy={.name=d->name,.last=d->last,.city=d->city};
    if(!edDraft(d,&copy.now,error))return 0;
    int ok=edViewVersion(&copy,&copy.now,error);
    edMotionTest.error=error;
    edMotionTest.platform=edMotionTest.button=-1;
    for(int i=0;i<copy.eventCount;i++){
        const EdEvent *e=copy.events+i;
        if(e->shape!=4)continue;
        if(!strcmp(e->values[0],"southleft"))edMotionTest.platform=i;
        if(!strcmp(e->values[0],"south"))edMotionTest.button=i;
    }
    if(ok && (edMotionTest.platform<0 || edMotionTest.button<0))
        ok=edFail(error,"CANYON needs southleft and south for the motion checks.");
    for(int kind=-1;ok && kind<=ED_MOTION_STAND;kind++){
        edMotionTest.kind=kind;
        edMotionTest.ready=0;
        edMotionTestHook=edMotionReady;
        int result=edMotionDialog(parent,&copy,edMotionTest.platform);
        edMotionTestHook=NULL;
        if(!edMotionTest.ready || result!=(kind>=0)){
            if(!*error)edFail(error,"Motion %d: dialog did not finish as expected.",kind);
            ok=0;break;
        }
        if(kind>=0){
            EdVersion *v=&copy.now;
            const char *lf=strchr(v->mis,'\n'),*nl=lf && lf>v->mis && lf[-1]=='\r'?"\r\n":"\n";
            char rule[128];
            snprintf(rule,sizeof rule,"when%s%s%s%s",nl,rules[kind][0],nl,rules[kind][1]);
            if(copy.cursor!=1 || copy.total!=1 || v->selected.type!=ED_EVENT ||
               v->selected.id!=edMotionTest.platform || v->size!=d->now.size ||
               memcmp(v->lvl,d->now.lvl,v->size) || !edEventsPreserved(d->now.mis,v->mis) ||
               !strstr(v->mis,rule) ||
               (kind==ED_MOTION_SHUTTLE && !strstr(v->mis,"shuttle southleft -144 64 300 45 12 0")) ||
               (kind==ED_MOTION_MOVE && !strstr(v->mis,"piece switch1 -576 -448 144 272 -24576 -24416 "))){
                ok=edFail(error,"Motion %d: expected one revision with the chosen trigger and action.",kind);
                break;
            }
            if(!edHistory(&copy,1,error)){ok=0;break;}
        }
        if(copy.cursor || (kind<0 && (copy.total || copy.last!=d->last)) ||
           copy.now.serial!=d->now.serial || copy.now.size!=d->now.size ||
           memcmp(copy.now.lvl,d->now.lvl,copy.now.size) || strcmp(copy.now.mis,d->now.mis) ||
           memcmp(&copy.now.selected,&d->now.selected,sizeof(EdRef)))
            ok=edFail(error,"Motion %d: Cancel or Undo left changes in CANYON.",kind);
    }
    edMotionTest.error=NULL;
    edDocumentFree(&copy);
    return ok;
}
#endif
