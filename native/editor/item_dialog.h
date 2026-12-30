#ifndef ED_ITEM_DIALOG_H
#define ED_ITEM_DIALOG_H

#include "item_rules.h"

enum { EDI_ITEM=4800,EDI_BUTTON,EDI_HELP,EDI_LOCK,EDI_READY=WM_APP+438 };
typedef struct {EdDoc *doc;EdItemChoice choice;} EdItemUI;
static void (*edItemTestHook)(HWND);

static void edItemOptions(HWND h,EdItemUI *ui){
    int row=(int)SendDlgItemMessageA(h,EDI_ITEM,CB_GETCURSEL,0,0);
    ui->choice.flag=ITEM_FIRST_FLAG+row;
    ui->choice.button=edMotionSelected(h,EDI_BUTTON);
    int placed=edItemPlaced(ui->doc,ui->choice.flag),lock=ui->choice.button>=0;
    EnableWindow(GetDlgItem(h,IDOK),!placed);
    EnableWindow(GetDlgItem(h,EDI_LOCK),lock);
    SetDlgItemTextA(h,EDI_HELP,placed?
        "This item is already on the map. Select it in the object list to move it.":
        lock?"Click the floor to place the item and lock the button together. Choose Lock only if the player gets the item elsewhere.":
        "Choose Place on floor, then click a surface in the 3D view. Press Esc to cancel placement.");
}
static int edItemInit(HWND h,EdItemUI *ui){
    char title[96];
    snprintf(title,sizeof title,"Keycards and quest items   %s",ui->doc->name);
    SetWindowTextA(h,title);
    const DWORD combo=WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL;
    const struct {const char *cls,*label;int id,x,y,w,height;DWORD style;} controls[]={
        {"STATIC","&Item:",-1,10,13,62,11,0},
        {"COMBOBOX","",EDI_ITEM,76,10,224,160,combo},
        {"STATIC","Lock &button:",-1,10,35,62,11,0},
        {"COMBOBOX","",EDI_BUTTON,76,32,224,120,combo},
        {"STATIC","",EDI_HELP,10,55,290,32,SS_NOPREFIX},
        {"BUTTON","&Place on floor",IDOK,68,90,86,17,WS_TABSTOP|BS_DEFPUSHBUTTON},
        {"BUTTON","&Lock only",EDI_LOCK,160,90,72,17,WS_TABSTOP},
        {"BUTTON","Cancel",IDCANCEL,238,90,62,17,WS_TABSTOP}
    };
    HFONT font=(HFONT)SendMessageA(h,WM_GETFONT,0,0);
    for(size_t i=0;i<sizeof controls/sizeof *controls;i++){
        RECT r={controls[i].x,controls[i].y,controls[i].w,controls[i].height};
        MapDialogRect(h,&r);
        HWND child=edPropsChild(h,font,controls[i].id,controls[i].cls,WS_VISIBLE|controls[i].style,0);
        if(!child || (*controls[i].label && !SetWindowTextA(child,controls[i].label)) ||
           !MoveWindow(child,r.left,r.top,r.right,r.bottom,TRUE))return 0;
    }
    for(int i=0;i<ITEM_COUNT;i++){
        int flag=ITEM_FIRST_FLAG+i;
        char label[80];
        snprintf(label,sizeof label,"%s (flag %d)",itemName(flag),flag);
        if(SendDlgItemMessageA(h,EDI_ITEM,CB_ADDSTRING,0,(LPARAM)label)!=i)return 0;
    }
    SendDlgItemMessageA(h,EDI_ITEM,CB_SETCURSEL,0,0);
    HWND list=GetDlgItem(h,EDI_BUTTON);
    if(SendMessageA(list,CB_ADDSTRING,0,(LPARAM)"None")!=0)return 0;
    for(int i=0;i<ui->doc->eventCount;i++){
        if(!edItemUnlocked(ui->doc,i))continue;
        int row=(int)SendMessageA(list,CB_ADDSTRING,0,(LPARAM)ui->doc->events[i].values[0]);
        if(row<0 || SendMessageA(list,CB_SETITEMDATA,row,i+1)==CB_ERR)return 0;
    }
    if(SendMessageA(list,CB_GETCOUNT,0,0)==1){
        SendMessageA(list,CB_RESETCONTENT,0,0);
        if(SendMessageA(list,CB_ADDSTRING,0,(LPARAM)"No unlocked mission buttons")!=0)return 0;
        EnableWindow(list,FALSE);
    }
    SendMessageA(list,CB_SETCURSEL,0,0);
    SendMessageA(h,DM_SETDEFID,IDOK,0);
    edItemOptions(h,ui);
    return 1;
}
static INT_PTR CALLBACK edItemProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    EdItemUI *ui=(EdItemUI *)GetWindowLongPtrA(h,DWLP_USER);
    if(msg==WM_INITDIALOG){
        SetWindowLongPtrA(h,DWLP_USER,l);
        if(!edItemInit(h,(EdItemUI *)l) || (edItemTestHook && !PostMessageA(h,EDI_READY,0,0))){
            EndDialog(h,-1);return TRUE;
        }
        SetFocus(GetDlgItem(h,EDI_ITEM));
        return FALSE;
    }
    if(!ui)return FALSE;
    if(msg==EDI_READY){
        if(edItemTestHook)edItemTestHook(h);
        return TRUE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)){
        EndDialog(h,0);return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w);
    if((id==EDI_ITEM || id==EDI_BUTTON) && HIWORD(w)==CBN_SELCHANGE)edItemOptions(h,ui);
    else if(id==IDOK || id==EDI_LOCK){
        if(!IsWindowEnabled(GetDlgItem(h,id)))return TRUE;
        char error[160];
        if(id==IDOK)EndDialog(h,1);
        else if(edItemApply(ui->doc,ui->choice,0,0,0,0,error))EndDialog(h,2);
        else SetDlgItemTextA(h,EDI_HELP,error);
    }else return FALSE;
    return TRUE;
}
static int edItemDialog(HWND parent,EdDoc *d,EdItemChoice *pending,char error[160]){
    static const struct {
        DLGTEMPLATE dlg;
        WORD menu,cls,title,points;
        WCHAR face[9];
    } template __attribute__((aligned(4)))={
        {WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER|DS_SETFONT,0,0,0,0,310,117},
        0,0,0,9,L"Segoe UI"
    };
    EdItemUI ui={.doc=d,.choice.serial=d->now.serial};
    INT_PTR result=DialogBoxIndirectParamA(GetModuleHandleA(NULL),&template.dlg,parent,edItemProc,(LPARAM)&ui);
    if(result<0)return edFail(error,"Windows could not open the item list.");
    if(result==1)*pending=ui.choice;
    return (int)result;
}
#endif
