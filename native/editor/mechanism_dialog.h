#ifndef ED_MECHANISM_DIALOG_H
#define ED_MECHANISM_DIALOG_H

#include "mechanisms.h"

/* Include after links.h for edListRow and edLinkSignal. */
enum { EM_FILTER_LINKS=4800,EM_LINK_ROWS,EM_SOURCE_3D,EM_MOVER_3D,EM_CURRENT_LINK,
       EM_REPLACEMENT,EM_LINK_HELP,EM_LINK_TOTAL,EM_LINK_READY=WM_APP+449 };
typedef struct {
    EdDoc *doc;
    EdRef *follow,selected;
    unsigned serial;
    EdMechanism *rows;
    int count,key,editable;
    EdMechWorld world;
} EdMechUI;
static void (*edMechanismTestHook)(HWND);

static int edMechChoice(HWND h){
    int row=(int)SendDlgItemMessageA(h,EM_REPLACEMENT,CB_GETCURSEL,0,0);
    return row<0?0:(int)SendDlgItemMessageA(h,EM_REPLACEMENT,CB_GETITEMDATA,row,0);
}

static void edMechEnable(HWND h,const EdMechUI *u){
    int target=edMechChoice(h);
    EnableWindow(GetDlgItem(h,IDOK),u->editable && target>0 && u->key>=0 &&
                 u->rows[u->key/4].target[u->key%4]!=target);
}

static void edMechDescribe(char text[128],int id,const EdMover *move,int signal){
    if(!move->id){
        snprintf(text,128,"%d   %s",id,signal?"Signal only (no position)":"Target unavailable");
        return;
    }
    const char *mode=move->delay==0?"Loops":move->delay==1?"Stays at end":
                     move->delay==2?"Disappears":move->delay==3?"Returns on signal":"Timed return";
    snprintf(text,128,"Mover %d   (%d, %d, %d)   %d frames   %s",
             id,move->x,move->y,move->z,move->frames,mode);
}

static void edMechSelect(HWND h,EdMechUI *u){
    int row=(int)SendDlgItemMessageA(h,EM_LINK_ROWS,LB_GETCURSEL,0,0);
    int key=row<0?-1:(int)SendDlgItemMessageA(h,EM_LINK_ROWS,LB_GETITEMDATA,row,0);
    if(key<0 || key/4>=u->count || key%4>=u->rows[key/4].count)key=-1;
    u->key=key;
    const EdMechanism *m=key<0?NULL:u->rows+key/4;
    int index=key<0?0:key%4;
    EnableWindow(GetDlgItem(h,EM_SOURCE_3D),u->follow && m);
    EnableWindow(GetDlgItem(h,EM_MOVER_3D),u->follow && m && m->mover[index].id);
    char details[256]="No links match this filter. Choose All links to see the full list.";
    char help[160]="";
    int choice=-1;
    HWND combo=GetDlgItem(h,EM_REPLACEMENT);
    if(m){
        char target[128];
        edMechDescribe(target,m->target[index],m->mover+index,m->signalOnly[index]);
        const char *action=m->use?(m->floor?"Use or step on":"Face the button and press Use"):
                           m->floor?"Step on the floor switch":"Other face (activation unknown)";
        snprintf(details,sizeof details,"%s at (%d, %d, %d).\r\nCurrent target: %s",action,m->x,m->y,m->z,target);
        int n=(int)SendMessageA(combo,CB_GETCOUNT,0,0);
        for(int i=0;i<n;i++)
            if(SendMessageA(combo,CB_GETITEMDATA,i,0)==m->target[index]){choice=i;break;}
    }
    u->editable=m && edMechExclusive(u->doc,&u->world,m,help);
    if(u->editable)
        snprintf(help,sizeof help,"Change link replaces signal %d of %d on block %d, material %d. You can undo this change.",
                 index+1,m->count,m->slot,m->kind);
    SendMessageA(combo,CB_SETCURSEL,choice,0);
    EnableWindow(combo,u->editable);
    SetDlgItemTextA(h,EM_CURRENT_LINK,details);
    SetDlgItemTextA(h,EM_LINK_HELP,help);
    edMechEnable(h,u);
}

static int edMechFill(HWND h,EdMechUI *u){
    int filter=(int)SendDlgItemMessageA(h,EM_FILTER_LINKS,CB_GETCURSEL,0,0);
    HWND list=GetDlgItem(h,EM_LINK_ROWS);
    SendMessageA(list,LB_RESETCONTENT,0,0);
    SendMessageA(list,LB_SETHORIZONTALEXTENT,0,0);
    int selected=-1,first=-1,n=0;
    for(int i=0;i<u->count;i++){
        const EdMechanism *m=u->rows+i;
        for(int j=0;j<m->count;j++){
            if(!edMechMatch(m,j,filter,u->selected))continue;
            const char *kind=m->use?(m->floor?"Use / floor":"Use button"):m->floor?"Floor switch":"Other face";
            const char *target=m->mover[j].id?"Mover":m->signalOnly[j]?"Signal only":"Unavailable";
            char text[160];
            snprintf(text,sizeof text,"%s\tBlock %d\tMaterial %d\t%d of %d\t%s %d",
                     kind,m->slot,m->kind,j+1,m->count,target,m->target[j]);
            int key=i*4+j,row=edListRow(list,text,key);
            if(row<0)return 0;
            if(key==u->key)selected=row;
            if(first<0 && (m->use || m->floor))first=row;
            n++;
        }
    }
    char total[48];
    snprintf(total,sizeof total,"%d %s",n,n==1?"link":"links");
    SetDlgItemTextA(h,EM_LINK_TOTAL,total);
    if(n)SendMessageA(list,LB_SETCURSEL,selected>=0?selected:first>=0?first:0,0);
    edMechSelect(h,u);
    return 1;
}

static int edMechInit(HWND h,EdMechUI *u){
    char title[128];
    snprintf(title,sizeof title,"Buttons and floor switches   %s",u->doc->name);
    SetWindowTextA(h,title);
    const DWORD combo=WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL;
    const DWORD list=WS_TABSTOP|WS_BORDER|WS_VSCROLL|WS_HSCROLL|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT|LBS_USETABSTOPS;
    const struct {const char *cls,*label; int id,x,y,w,height; DWORD style;} controls[]={
        {"STATIC","&Show:",-1,10,12,34,11,0},
        {"COMBOBOX","",EM_FILTER_LINKS,46,9,190,95,combo},
        {"STATIC","",EM_LINK_TOTAL,248,12,144,11,SS_RIGHT},
        {"STATIC","&Source, signal and current target:",-1,10,31,382,11,0},
        {"LISTBOX","",EM_LINK_ROWS,10,44,382,100,list},
        {"STATIC","",EM_CURRENT_LINK,10,150,382,25,SS_NOPREFIX},
        {"BUTTON","Go to &block in 3D",EM_SOURCE_3D,10,178,102,17,WS_TABSTOP},
        {"BUTTON","Go to current &mover in 3D",EM_MOVER_3D,118,178,132,17,WS_TABSTOP},
        {"STATIC","&New target:",-1,10,207,60,11,0},
        {"COMBOBOX","",EM_REPLACEMENT,72,204,320,136,combo},
        {"STATIC","",EM_LINK_HELP,10,226,382,28,SS_NOPREFIX},
        {"BUTTON","&Change link",IDOK,240,258,78,17,WS_TABSTOP|BS_DEFPUSHBUTTON},
        {"BUTTON","Cancel",IDCANCEL,324,258,68,17,WS_TABSTOP}
    };
    HFONT font=(HFONT)SendMessageA(h,WM_GETFONT,0,0);
    for(size_t i=0;i<sizeof controls/sizeof *controls;i++){
        RECT r={controls[i].x,controls[i].y,controls[i].w,controls[i].height};
        MapDialogRect(h,&r);
        HWND child=CreateWindowExA(0,controls[i].cls,controls[i].label,WS_VISIBLE|WS_CHILD|controls[i].style,
            r.left,r.top,r.right,r.bottom,h,(HMENU)(INT_PTR)controls[i].id,GetModuleHandleA(NULL),NULL);
        if(!child)return 0;
        SendMessageA(child,WM_SETFONT,(WPARAM)font,TRUE);
    }
    int stops[]={70,148,229,277};
    if(!SendDlgItemMessageA(h,EM_LINK_ROWS,LB_SETTABSTOPS,4,(LPARAM)stops))return 0;
    HWND filter=GetDlgItem(h,EM_FILTER_LINKS);
    const char *labels[]={"All links","Use buttons","Floor switches","Other faces"};
    for(int i=0;i<ED_MECH_SELECTED;i++)
        if(SendMessageA(filter,CB_ADDSTRING,0,(LPARAM)labels[i])<0)return 0;
    int start=ED_MECH_ALL;
    for(int i=0;i<u->count && start==ED_MECH_ALL;i++)
        for(int j=0;j<u->rows[i].count;j++)
            if(edMechMatch(u->rows+i,j,ED_MECH_SELECTED,u->selected)){
                start=ED_MECH_SELECTED;
                break;
            }
    if(start==ED_MECH_SELECTED){
        char label[64];
        if(u->selected.type==ED_BLOCK)snprintf(label,sizeof label,"From selected block %d",u->selected.id);
        else snprintf(label,sizeof label,"To selected mover %d",u->selected.id+1);
        if(SendMessageA(filter,CB_ADDSTRING,0,(LPARAM)label)<0)return 0;
    }
    SendMessageA(filter,CB_SETCURSEL,start,0);
    HWND targets=GetDlgItem(h,EM_REPLACEMENT);
    for(int i=0;i<u->doc->terrain.movers;i++){
        EdMover move={0};
        int signal=edLinkSignal(&u->doc->now,i);
        if(!signal && !edGetMover(u->doc->now.lvl,u->doc->now.size,i,u->doc->city,&move))continue;
        char text[128];
        edMechDescribe(text,i+1,&move,signal);
        int row=(int)SendMessageA(targets,CB_ADDSTRING,0,(LPARAM)text);
        if(row<0 || SendMessageA(targets,CB_SETITEMDATA,row,i+1)==CB_ERR)return 0;
    }
    SendMessageA(h,DM_SETDEFID,IDOK,0);
    return edMechFill(h,u);
}

static INT_PTR CALLBACK edMechProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    EdMechUI *u=(EdMechUI *)GetWindowLongPtrA(h,DWLP_USER);
    if(msg==WM_INITDIALOG){
        u=(EdMechUI *)l;
        SetWindowLongPtrA(h,DWLP_USER,l);
        if(!edMechInit(h,u)){EndDialog(h,-1);return TRUE;}
        if(edMechanismTestHook)PostMessageA(h,EM_LINK_READY,0,0);
        SetFocus(GetDlgItem(h,EM_LINK_ROWS));
        return FALSE;
    }
    if(!u)return FALSE;
    if(msg==EM_LINK_READY){
        if(edMechanismTestHook)edMechanismTestHook(h);
        return TRUE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)){
        EndDialog(h,0);
        return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w),code=HIWORD(w);
    if(!((id==EM_FILTER_LINKS && code==CBN_SELCHANGE) || (id==EM_LINK_ROWS && code==LBN_SELCHANGE) ||
         (id==EM_REPLACEMENT && code==CBN_SELCHANGE) || id==EM_SOURCE_3D || id==EM_MOVER_3D || id==IDOK))
        return FALSE;
    if(u->serial!=u->doc->now.serial){
        if(!edMechanismTestHook)MessageBoxA(h,"The level changed. Reopen the switch list.","Buttons and floor switches",MB_ICONWARNING);
        EndDialog(h,0);
    }else if(id==EM_FILTER_LINKS){
        if(!edMechFill(h,u))EndDialog(h,-1);
    }else if(id==EM_LINK_ROWS)edMechSelect(h,u);
    else if(id==EM_REPLACEMENT)edMechEnable(h,u);
    else if(u->key>=0 && IsWindowEnabled(GetDlgItem(h,id))){
        const EdMechanism *m=u->rows+u->key/4;
        int index=u->key%4;
        if(id==IDOK){
            int target=edMechChoice(h);
            if(!u->editable || target<=0 || target==m->target[index])return TRUE;
            char error[160];
            if(edRetargetMechanism(u->doc,m,index,target,error))EndDialog(h,1);
            else SetDlgItemTextA(h,EM_LINK_HELP,error);
        }else if(edMechFollow(m,index,id==EM_MOVER_3D,u->follow))EndDialog(h,2);
    }
    return TRUE;
}

/* 1: committed one signal, 2: follow an existing link, 0: no change. */
static int edMechanismDialog(HWND parent,EdDoc *d,EdRef *follow){
    if(!d || !d->now.mis)return 0;
    EdMechUI u={.doc=d,.follow=follow,.selected=d->now.selected,.serial=d->now.serial,.key=-1};
    char error[160]="This level has no original button or floor switch links.";
    u.count=edMechanisms(d,&u.rows,error);
    int links=0;
    for(int i=0;i<u.count;i++)links+=u.rows[i].count;
    if(!links || !edMechWorld(d,&u.world)){
        if(!edMechanismTestHook)MessageBoxA(parent,error,"Buttons and floor switches",u.count<0?MB_ICONWARNING:MB_ICONINFORMATION);
        free(u.rows);
        return 0;
    }
    static const struct {
        DLGTEMPLATE dlg;
        WORD menu,cls,title,points;
        WCHAR face[9];
    } template __attribute__((aligned(4)))={
        {WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER|DS_SETFONT,0,0,0,0,402,285},
        0,0,0,9,L"Segoe UI"
    };
    INT_PTR result=DialogBoxIndirectParamA(GetModuleHandleA(NULL),&template.dlg,parent,edMechProc,(LPARAM)&u);
    free(u.rows);
    if(result<0 && !edMechanismTestHook)
        MessageBoxA(parent,"Windows could not open the switch list.","Buttons and floor switches",MB_ICONERROR);
    return result==1 || result==2?(int)result:0;
}
#endif
