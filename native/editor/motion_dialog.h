#ifndef ED_MOTION_DIALOG_H
#define ED_MOTION_DIALOG_H

#include "motion_rules.h"

enum {
    EDM_PLATFORM=4700,EDM_BOUNDS,EDM_KIND,EDM_BUTTON_LABEL,EDM_BUTTON,
    EDM_BASE,EDM_X_LABEL,EDM_X,EDM_Y_LABEL,EDM_Y,EDM_Z_LABEL,EDM_Z,
    EDM_TRAVEL,EDM_DX_LABEL,EDM_DX,EDM_DY_LABEL,EDM_DY,EDM_DZ_LABEL,EDM_DZ,
    EDM_PERIOD_LABEL,EDM_PERIOD,EDM_PAUSE_LABEL,EDM_PAUSE,
    EDM_DELAY_LABEL,EDM_DELAY,EDM_MARGIN_LABEL,EDM_MARGIN,
    EDM_HELP,EDM_READY=WM_APP+437
};
typedef struct {
    EdDoc *doc;
    unsigned serial;
    int preferred;
} EdMotionUI;
static void (*edMotionTestHook)(HWND);

/* The combo stores event+1 so the new button (0) is distinct from CB_ERR. */
static int edMotionSelected(HWND h,int id){
    int row=(int)SendDlgItemMessageA(h,id,CB_GETCURSEL,0,0);
    return row<0?-2:(int)SendDlgItemMessageA(h,id,CB_GETITEMDATA,row,0)-1;
}
static int edMotionList(HWND h,EdMotionUI *u,int id){
    int ids[192],buttons=id==EDM_BUTTON,selected=-1;
    int n=edMotionChoices(u->doc,buttons,ids);
    HWND combo=GetDlgItem(h,id);
    for(int i=0;i<n+buttons;i++){
        int event=i<n?ids[i]:-1;
        const char *label=event<0?"Create a new button":u->doc->events[event].values[0];
        int row=(int)SendMessageA(combo,CB_ADDSTRING,0,(LPARAM)label);
        if(row<0 || SendMessageA(combo,CB_SETITEMDATA,row,event+1)==CB_ERR)return 0;
        if(event>=0 && event==u->preferred)selected=row;
    }
    if(selected<0 && (buttons || u->preferred<0))selected=0;
    SendMessageA(combo,CB_SETCURSEL,selected,0);
    return 1;
}

/* Keep hidden fields intact across changes of trigger. The template reserves
   the largest form so its top and the two main choices stay in place. */
static void edMotionLayout(HWND h,EdMotionUI *u){
    int platform=edMotionSelected(h,EDM_PLATFORM);
    int kind=(int)SendDlgItemMessageA(h,EDM_KIND,CB_GETCURSEL,0,0);
    int move=kind==ED_MOTION_MOVE || kind==ED_MOTION_SHUTTLE;
    int create=move && edMotionSelected(h,EDM_BUTTON)==-1;
    int enter=kind==ED_MOTION_ENTER;
    char bounds[160]="Select a stationary platform.";
    if(platform>=0){
        const EdEvent *p=u->doc->events+platform;
        snprintf(bounds,sizeof bounds,"X %d to %d     Y %d to %d     Top Z %d",p->x,p->x2,p->y,p->y2,p->z2);
    }else if(!SendDlgItemMessageA(h,EDM_PLATFORM,CB_GETCOUNT,0,0))
        strcpy(bounds,"This level has no visible, stationary platforms.");
    else if(u->preferred>=0 && u->preferred<u->doc->eventCount && u->doc->events[u->preferred].shape==4){
        const char *why=edMotionCheck(u->doc,u->preferred,0);
        if(why)snprintf(bounds,sizeof bounds,"%s",why);
    }
    SetDlgItemTextA(h,EDM_BOUNDS,bounds);
    EnableWindow(GetDlgItem(h,IDOK),platform>=0);
    SetDlgItemTextA(h,EDM_PAUSE_LABEL,kind==ED_MOTION_MOVE?"&Wait before moving:":"&Wait at each end:");
    SetDlgItemTextA(h,EDM_HELP,enter?
        "The margin extends each side of the platform in X and Y. Entering this area at any height starts the delay. 30 ticks = 1 second.":
        !move?"The delay starts when the player stands on the platform. Stepping off won't stop the fall. 30 ticks = 1 second.":
        create?"Enter the world coordinates of the centre of the button's base. The button is 128 units wide and 160 high. 30 ticks = 1 second.":
        "Travel is relative to the starting position. Use positive Z to lift the platform. Times are in ticks. 30 ticks = 1 second.");
    for(int i=EDM_BUTTON_LABEL;i<=EDM_MARGIN;i++){
        int show=i<=EDM_BUTTON?move:i<=EDM_Z?create:i<=EDM_PAUSE?move:i<=EDM_DELAY?!move:enter;
        ShowWindow(GetDlgItem(h,i),show?SW_SHOWNA:SW_HIDE);
    }
    /* Remove the height of unused rows, always from the original positions
       to avoid rounding drift when changing options at fractional scales. */
    int trim=create?0:move?22:64;
    RECT height={0,0,0,211-trim},client,frame;
    MapDialogRect(h,&height);
    GetWindowRect(h,&frame);
    GetClientRect(h,&client);
    SetWindowPos(h,NULL,0,0,frame.right-frame.left,frame.bottom-frame.top-client.bottom+height.bottom,
                 SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    for(HWND child=GetWindow(h,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
        int id=GetDlgCtrlID(child);
        if(id!=EDM_HELP && id!=IDOK && id!=IDCANCEL && !(move && id>=EDM_TRAVEL && id<=EDM_PAUSE))continue;
        RECT box,pos={0,(int)GetWindowLongPtrA(child,GWLP_USERDATA)-trim,0,0};
        GetWindowRect(child,&box);
        MapWindowPoints(NULL,h,(POINT *)&box,2);
        MapDialogRect(h,&pos);
        SetWindowPos(child,NULL,box.left,pos.top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    }
}

static int edMotionInit(HWND h,EdMotionUI *u){
    char title[96];
    snprintf(title,sizeof title,"Platform motion   %s",u->doc->name);
    SetWindowTextA(h,title);
    const DWORD combo=WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL;
    const DWORD edit=WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL;
    const struct {const char *cls,*label; int id,x,y,w,height; DWORD style;} controls[]={
        {"STATIC","&Platform:",-1,10,13,72,11,0},
        {"COMBOBOX","",EDM_PLATFORM,84,10,256,138,combo},
        {"STATIC","",EDM_BOUNDS,10,28,330,12,SS_NOPREFIX},
        {"STATIC","&Action:",-1,10,42,72,11,0},
        {"COMBOBOX","",EDM_KIND,84,39,256,92,combo},
        {"STATIC","&Button:",EDM_BUTTON_LABEL,10,63,72,11,0},
        {"COMBOBOX","",EDM_BUTTON,84,60,256,128,combo},
        {"STATIC","Button base:",EDM_BASE,10,84,70,11,0},
        {"STATIC","&X:",EDM_X_LABEL,84,84,13,11,0},
        {"EDIT","",EDM_X,98,81,62,15,edit},
        {"STATIC","&Y:",EDM_Y_LABEL,174,84,13,11,0},
        {"EDIT","",EDM_Y,188,81,62,15,edit},
        {"STATIC","&Z:",EDM_Z_LABEL,264,84,13,11,0},
        {"EDIT","",EDM_Z,278,81,62,15,edit},
        {"STATIC","Travel:",EDM_TRAVEL,10,106,70,11,0},
        {"STATIC","X:",EDM_DX_LABEL,84,106,13,11,0},
        {"EDIT","0",EDM_DX,98,103,62,15,edit},
        {"STATIC","Y:",EDM_DY_LABEL,174,106,13,11,0},
        {"EDIT","0",EDM_DY,188,103,62,15,edit},
        {"STATIC","Z:",EDM_DZ_LABEL,264,106,13,11,0},
        {"EDIT","256",EDM_DZ,278,103,62,15,edit},
        {"STATIC","&Travel ticks:",EDM_PERIOD_LABEL,10,128,84,11,0},
        {"EDIT","60",EDM_PERIOD,98,125,62,15,edit},
        {"STATIC","",EDM_PAUSE_LABEL,174,128,102,11,0},
        {"EDIT","30",EDM_PAUSE,278,125,62,15,edit},
        {"STATIC","Fall &delay (ticks):",EDM_DELAY_LABEL,10,63,86,11,0},
        {"EDIT","15",EDM_DELAY,98,60,62,15,edit},
        {"STATIC","Approach &margin:",EDM_MARGIN_LABEL,174,63,102,11,0},
        {"EDIT","128",EDM_MARGIN,278,60,62,15,edit},
        {"STATIC","",EDM_HELP,10,148,330,33,SS_NOPREFIX},
        {"BUTTON","Add &rule",IDOK,190,184,78,17,WS_TABSTOP|BS_DEFPUSHBUTTON},
        {"BUTTON","Cancel",IDCANCEL,274,184,66,17,WS_TABSTOP}
    };
    HFONT font=(HFONT)SendMessageA(h,WM_GETFONT,0,0);
    for(size_t i=0;i<sizeof controls/sizeof *controls;i++){
        RECT r={controls[i].x,controls[i].y,controls[i].w,controls[i].height};
        MapDialogRect(h,&r);
        HWND child=CreateWindowExA(0,controls[i].cls,controls[i].label,WS_VISIBLE|WS_CHILD|controls[i].style,
            r.left,r.top,r.right,r.bottom,h,(HMENU)(INT_PTR)controls[i].id,GetModuleHandleA(NULL),NULL);
        if(!child)return 0;
        SetWindowLongPtrA(child,GWLP_USERDATA,controls[i].y);
        SendMessageA(child,WM_SETFONT,(WPARAM)font,TRUE);
    }
    static const char *const actions[]={
        "Press a button to move back and forth","Press a button to move once",
        "Fall when the player approaches","Fall when the player stands on it"
    };
    for(int i=0;i<4;i++)
        if(SendDlgItemMessageA(h,EDM_KIND,CB_ADDSTRING,0,(LPARAM)actions[i])<0)return 0;
    SendDlgItemMessageA(h,EDM_KIND,CB_SETCURSEL,0,0);
    if(!edMotionList(h,u,EDM_PLATFORM) || !edMotionList(h,u,EDM_BUTTON))return 0;
    SendMessageA(h,DM_SETDEFID,IDOK,0);
    edMotionLayout(h,u);
    return 1;
}

static int edMotionRead(HWND h,int id,int low,int high,int *out){
    char text[32],message[128];
    HWND field=GetDlgItem(h,id);
    if(GetWindowTextLengthA(field)<(int)sizeof text &&
       GetWindowTextA(field,text,sizeof text) && edMisNumber(text,low,high,out))return 1;
    snprintf(message,sizeof message,"Enter a whole number from %d to %d in the selected field.",low,high);
    SetDlgItemTextA(h,EDM_HELP,message);
    SendMessageA(h,WM_NEXTDLGCTL,(WPARAM)field,TRUE);
    SendMessageA(field,EM_SETSEL,0,-1);
    return 0;
}
static void edMotionSubmit(HWND h,EdMotionUI *u){
    EdMotion m={.serial=u->serial,.platform=edMotionSelected(h,EDM_PLATFORM),
                .kind=(int)SendDlgItemMessageA(h,EDM_KIND,CB_GETCURSEL,0,0)};
    if(m.platform<0)return;
    if(m.kind==ED_MOTION_MOVE || m.kind==ED_MOTION_SHUTTLE){
        m.button=edMotionSelected(h,EDM_BUTTON);
        if(m.button==-1 && (!edMotionRead(h,EDM_X,-32704,32703,&m.x) ||
            !edMotionRead(h,EDM_Y,-32704,32703,&m.y) || !edMotionRead(h,EDM_Z,-32768,32607,&m.z)))return;
        if(!edMotionRead(h,EDM_DX,-32768,32767,&m.dx) || !edMotionRead(h,EDM_DY,-32768,32767,&m.dy) ||
           !edMotionRead(h,EDM_DZ,-32768,32767,&m.dz) || !edMotionRead(h,EDM_PERIOD,1,32767,&m.period) ||
           !edMotionRead(h,EDM_PAUSE,0,32767,&m.pause))return;
    }else if(!edMotionRead(h,EDM_DELAY,0,32767,&m.delay) ||
             (m.kind==ED_MOTION_ENTER && !edMotionRead(h,EDM_MARGIN,0,32767,&m.margin)))return;
    char error[160];
    if(edMotionApply(u->doc,&m,error))EndDialog(h,1);
    else SetDlgItemTextA(h,EDM_HELP,error);
}
static INT_PTR CALLBACK edMotionProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    EdMotionUI *u=(EdMotionUI *)GetWindowLongPtrA(h,DWLP_USER);
    if(msg==WM_INITDIALOG){
        u=(EdMotionUI *)l;
        SetWindowLongPtrA(h,DWLP_USER,l);
        if(!edMotionInit(h,u) || (edMotionTestHook && !PostMessageA(h,EDM_READY,0,0))){
            EndDialog(h,-1);return TRUE;
        }
        SetFocus(GetDlgItem(h,EDM_PLATFORM));
        return FALSE;
    }
    if(!u)return FALSE;
    if(msg==EDM_READY){
        if(edMotionTestHook)edMotionTestHook(h);
        return TRUE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)){
        EndDialog(h,0);return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w);
    if(id!=IDOK && !(HIWORD(w)==CBN_SELCHANGE &&
       (id==EDM_PLATFORM || id==EDM_BUTTON || id==EDM_KIND)))return FALSE;
    if(u->doc->now.serial!=u->serial){
        SetDlgItemTextA(h,EDM_HELP,"The level changed. Close this window and select the platform again.");
        EnableWindow(GetDlgItem(h,IDOK),FALSE);
    }else if(id==IDOK)edMotionSubmit(h,u);
    else edMotionLayout(h,u);
    return TRUE;
}

static int edMotionDialog(HWND parent,EdDoc *d,int preferredEvent){
    if(!d || !d->now.mis || !*d->now.mis){
        if(!edMotionTestHook)MessageBoxA(parent,"Open an Expanded level to add a motion rule.",
                                         "Platform motion",MB_ICONWARNING);
        return 0;
    }
    static const struct {
        DLGTEMPLATE dlg;
        WORD menu,cls,title,points;
        WCHAR face[9];
    } template __attribute__((aligned(4)))={
        {WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER|DS_SETFONT,0,0,0,0,350,211},
        0,0,0,9,L"Segoe UI"
    };
    EdMotionUI u={d,d->now.serial,preferredEvent};
    INT_PTR result=DialogBoxIndirectParamA(GetModuleHandleA(NULL),&template.dlg,parent,edMotionProc,(LPARAM)&u);
    if(result<0 && !edMotionTestHook)
        MessageBoxA(parent,"Windows could not open the platform controls.","Platform motion",MB_ICONERROR);
    return result==1;
}
#endif
