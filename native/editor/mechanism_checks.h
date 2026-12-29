#ifndef ED_MECHANISM_CHECKS_H
#define ED_MECHANISM_CHECKS_H

#include "mechanism_dialog.h"

/* --test-editor: exercise the real modal controls on a private revision.
   FEDSHIP has both a Use panel and a two-output pressure plate. */
static struct {
    int action,ready;
    uint32_t at;
} edMechTest;

static int edMechTestSelect(HWND h,int id,int row){
    HWND child=GetDlgItem(h,id);
    int list=id==EM_LINK_ROWS;
    if(row<0 || SendMessageA(child,list?LB_SETCURSEL:CB_SETCURSEL,row,0)!=row)return 0;
    SendMessageA(h,WM_COMMAND,MAKEWPARAM(id,list?LBN_SELCHANGE:CBN_SELCHANGE),(LPARAM)child);
    return 1;
}

static int edMechTestPick(HWND h,EdMechUI *u){
    int action=edMechTest.action;
    int filter=(int)SendDlgItemMessageA(h,EM_FILTER_LINKS,CB_GETCURSEL,0,0);
    if(filter!=ED_MECH_SELECTED || u->key<0 || IsWindowEnabled(GetDlgItem(h,IDOK)))return 0;
    const EdMechanism *m=u->rows+u->key/4;
    if(!edMechMatch(m,u->key%4,filter,u->selected))return 0;
    if(action==IDCANCEL){
        if(!edMechTestSelect(h,EM_FILTER_LINKS,ED_MECH_ALL))return 0;
        int n=(int)SendDlgItemMessageA(h,EM_LINK_ROWS,LB_GETCOUNT,0,0);
        for(int i=0;i<n;i++){
            int key=(int)SendDlgItemMessageA(h,EM_LINK_ROWS,LB_GETITEMDATA,i,0);
            if(key<0 || key/4>=u->count)return 0;
            if(!u->rows[key/4].shared)continue;
            if(!edMechTestSelect(h,EM_LINK_ROWS,i) || u->key!=key || u->editable ||
               IsWindowEnabled(GetDlgItem(h,EM_REPLACEMENT)) ||
               IsWindowEnabled(GetDlgItem(h,IDOK)))return 0;
            SendMessageA(h,WM_COMMAND,IDOK,0);
            return !u->doc->cursor;
        }
        return 0;
    }
    if(action==EM_SOURCE_3D)
        return u->selected.type==ED_MOVER && m->target[u->key%4]==20 &&
               IsWindowEnabled(GetDlgItem(h,EM_SOURCE_3D));
    if(action==EM_MOVER_3D){
        if(!edMechTestSelect(h,EM_FILTER_LINKS,ED_MECH_USE) || u->key<0)return 0;
        m=u->rows+u->key/4;
        return m->slot==696 && m->kind==509 && m->use && edMechChoice(h)==20 &&
               IsWindowEnabled(GetDlgItem(h,EM_MOVER_3D)) && edPicture(h,NULL,"mechanisms");
    }
    if(!edMechTestSelect(h,EM_FILTER_LINKS,ED_MECH_FLOOR))return 0;
    int n=(int)SendDlgItemMessageA(h,EM_LINK_ROWS,LB_GETCOUNT,0,0);
    for(int i=0;i<n;i++){
        int key=(int)SendDlgItemMessageA(h,EM_LINK_ROWS,LB_GETITEMDATA,i,0);
        if(key<0 || key/4>=u->count)return 0;
        m=u->rows+key/4;
        if(m->slot!=9545 || m->kind!=975 || key%4!=1)continue;
        int choice=0,count=(int)SendDlgItemMessageA(h,EM_REPLACEMENT,CB_GETCOUNT,0,0);
        while(choice<count && SendDlgItemMessageA(h,EM_REPLACEMENT,CB_GETITEMDATA,choice,0)!=20)choice++;
        if(!m->floor || !edMechTestSelect(h,EM_LINK_ROWS,i) || u->key!=key ||
           !u->editable || edMechChoice(h)!=41 || !edMechTestSelect(h,EM_REPLACEMENT,choice) ||
           edMechChoice(h)!=20 || !IsWindowEnabled(GetDlgItem(h,IDOK)))return 0;
        edMechTest.at=m->offset+1;
        return 1;
    }
    return 0;
}

static void edMechTestReady(HWND h){
    EdMechUI *u=(EdMechUI *)GetWindowLongPtrA(h,DWLP_USER);
    if(!edMechTestPick(h,u)){EndDialog(h,0);return;}
    edMechTest.ready=1;
    int id=edMechTest.action;
    if(id==EM_SOURCE_3D)edMechTest.at=u->rows[u->key/4].slot;
    SendMessageA(h,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),(LPARAM)GetDlgItem(h,id));
    if(id==IDOK && !u->doc->cursor)EndDialog(h,0);
}

static int edMechanismChecks(HWND parent,EdDoc *d,char error[160]){
    if(!d || !d->name || strcmp(d->name,"FEDSHIP") || !d->now.mis || !*d->now.mis || edMechanismTestHook)
        return edFail(error,"Switch checks need Expanded FEDSHIP.");
    EdDoc copy={.name=d->name,.city=d->city,.last=d->last};
    if(!edDraft(d,&copy.now,error))return 0;
    int ok=edViewVersion(&copy,&copy.now,error);
    const int actions[]={IDCANCEL,EM_MOVER_3D,EM_SOURCE_3D,IDOK};
    for(unsigned i=0;ok && i<sizeof actions/sizeof *actions;i++){
        int action=actions[i],edit=action==IDOK;
        EdRef selection=action==EM_SOURCE_3D?(EdRef){ED_MOVER,19,0}:(EdRef){ED_BLOCK,edit?9545:696,0};
        copy.now.selected=selection;
        EdRef follow={-1,-1,0};
        edMechTest.action=action;
        edMechTest.ready=0;
        edMechanismTestHook=edMechTestReady;
        int result=edMechanismDialog(parent,&copy,&follow);
        edMechanismTestHook=NULL;
        if(!edMechTest.ready || result!=(edit?1:action==IDCANCEL?0:2) ||
           (action==EM_MOVER_3D && (follow.type!=ED_MOVER || follow.id!=19)) ||
           (action==EM_SOURCE_3D && (follow.type!=ED_BLOCK || follow.id!=(int)edMechTest.at)) ||
           (result!=2 && follow.type!=-1) || copy.cursor!=edit || copy.total!=edit){
            ok=edFail(error,"FEDSHIP switch check %u failed: selection, action or history.",i+1);
            break;
        }
        if(edit){
            size_t at=edMechTest.at;
            if(copy.now.size!=d->now.size || at>=copy.now.size || d->now.lvl[at]!=41 || copy.now.lvl[at]!=20 ||
               memcmp(copy.now.lvl,d->now.lvl,at) ||
               memcmp(copy.now.lvl+at+1,d->now.lvl+at+1,copy.now.size-at-1) ||
               strcmp(copy.now.mis,d->now.mis)){
                ok=edFail(error,"Expected only the second floor switch signal to change.");
                break;
            }
            if(!edHistory(&copy,1,error)){ok=0;break;}
        }
        if(copy.cursor || copy.now.serial!=d->now.serial || copy.now.size!=d->now.size ||
           memcmp(copy.now.lvl,d->now.lvl,copy.now.size) || strcmp(copy.now.mis,d->now.mis) ||
           copy.now.selected.type!=selection.type || copy.now.selected.id!=selection.id)
            ok=edFail(error,"Following, cancelling or undoing a switch edit changed FEDSHIP.");
    }
    edDocumentFree(&copy);
    return ok;
}
#endif
