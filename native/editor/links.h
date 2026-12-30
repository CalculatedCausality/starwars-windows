#ifndef ED_LINK_DIALOG_H
#define ED_LINK_DIALOG_H

/* One slot per edit. Browsing and following the current link never write. */
enum { ED_LINK_KIND=4100, ED_LINK_SLOTS, ED_LINK_TARGETS, ED_LINK_HELP,
       ED_LINK_GO, ED_LINK_READY=WM_APP+413 };
typedef struct {
    EdDoc *doc;
    int actor,kind,slot,current;
    EdRef *follow,ref;
    unsigned serial;
} edLinkDialog;

/* Optional Windows test driver, called once after the lists are ready.
   Select via CB/LB_SETCURSEL and send CBN/LBN_SELCHANGE to the dialog.
   Target item data is the LVL value (-1 for removal). Finish with
   WM_COMMAND: IDOK, IDCANCEL or ED_LINK_GO. */
static void (*edLinkTestHook)(HWND);

static const char *const edLinkHelp[ED_LINKS]={
    "Scripts use other[0] to other[11]. Zero can mean actor 0. Replacements must match the current model and starting state because MAKE can supply a different script.",
    "GO reads other[12] to other[15] as points on this actor's route. Point 0 is the first point. A stored value equal to the route length also leads to point 0.",
    "Trigger numbers start at 1. Zero leaves this slot unused. The script can switch the linked trigger on or off.",
    "The script switches an emitter on or off by its index. Zero leaves this slot unused, so emitter 0 cannot be selected.",
    "When this actor dies, the game enables the listed actors. Add one in the next free slot, up to eight. Removing a link shifts later entries up.",
    "PART signals a mover state. State 0 is the first entry, shown as mover 1 in 3D. Signal-only entries have no model or position."
};

static int edLinkLimit(const edLinkDialog *a){
    const EdVersion *v=&a->doc->now;
    int n;
    switch(a->kind){
    case ED_POINT_LINK:n=edShort(edSpawn(v,a->actor)+98);break;
    case ED_TRIGGER_LINK:n=1+edCount(v,0x158);break;
    case ED_SOUND_LINK:n=edCount(v,0x1b0);break;
    case ED_PART_LINK:n=a->doc->terrain.movers;break;
    case ED_DEATH:return edCount(v,0x14c);
    default:n=edCount(v,0x14c);break;
    }
    return n>256?256:n;
}

/* The mover reader also rejects malformed or overlapping motion data.
   Only a real state word with no header is a signal-only entry. */
static int edLinkSignal(const EdVersion *v,int id){
    size_t world=edWord(v->lvl+20);
    if(world>v->size-28)return 0;
    size_t at=world+28+edWord(v->lvl+world+24);
    if(at<world+28 || at>v->size || (size_t)id>=(v->size-at)/4)return 0;
    uint32_t word=edWord(v->lvl+at+4*id);
    return word && !(word>>15);
}

/* Return a spatial reference only when the target has a readable position. */
static int edLinkDescribe(const edLinkDialog *a,int id,char text[192],EdRef *ref){
    const EdVersion *v=&a->doc->now;
    EdItem item;
    *ref=(EdRef){ED_ACTOR,id,0};
    if(!id && (a->kind==ED_TRIGGER_LINK || a->kind==ED_SOUND_LINK)){
        strcpy(text,"0   Unused");
        return 0;
    }
    if(a->kind==ED_POINT_LINK){
        int points=edShort(edSpawn(v,a->actor)+98);
        *ref=(EdRef){ED_WAY,a->actor,id==points?0:id};
    }else if(a->kind==ED_TRIGGER_LINK)*ref=(EdRef){ED_TRIGGER,id-1,0};
    else if(a->kind==ED_SOUND_LINK)*ref=(EdRef){ED_EMITTER,id,0};
    else if(a->kind==ED_PART_LINK){
        *ref=(EdRef){ED_MOVER,id,0};
        if(id>=a->doc->terrain.movers)goto missing;
        if(edLinkSignal(v,id)){
            snprintf(text,192,"State %d   Signal only",id);
            return 0;
        }
    }
    if(!edItem(a->doc,*ref,&item) || !item.location)goto missing;
    char prefix[48]="";
    if(a->kind==ED_PART_LINK)snprintf(prefix,sizeof prefix,"State %d   ",id);
    if(a->kind==ED_POINT_LINK && id!=ref->point)snprintf(prefix,sizeof prefix,"%d wraps to ",id);
    snprintf(text,192,"%s%s   (%d, %d, %d)",prefix,item.title,item.x,item.y,item.z);
    return 1;
missing:
    snprintf(text,192,"%d   Target unavailable",id);
    return 0;
}

static int edLinkSelection(HWND h){
    HWND list=GetDlgItem(h,ED_LINK_TARGETS);
    int row=(int)SendMessageA(list,LB_GETCURSEL,0,0);
    return row<0?-2:(int)SendMessageA(list,LB_GETITEMDATA,row,0);
}
static void edLinkButtons(HWND h,const edLinkDialog *a){
    int id=edLinkSelection(h);
    EnableWindow(GetDlgItem(h,IDOK),id!=-2 && id!=a->current);
    SetDlgItemTextA(h,IDOK,id==-1?"&Remove link":
                    a->kind==ED_DEATH && a->slot==edShort(edSpawn(&a->doc->now,a->actor)+96)?
                    "&Add link":"&Change link");
}
/* Windows otherwise paints the disabled selection grey on blue. Keep the
   same row for Reset, even when the list is filtered or scrolled. */
static void edLockList(HWND list,int lock,int *row){
    if(lock && IsWindowEnabled(list)){
        *row=(int)SendMessageA(list,LB_GETCURSEL,0,0);
        SendMessageA(list,LB_SETCURSEL,-1,0);
        EnableWindow(list,FALSE);
    }else if(!lock && !IsWindowEnabled(list)){
        EnableWindow(list,TRUE);
        SendMessageA(list,LB_SETCURSEL,*row,0);
    }
}

static int edListRow(HWND list,const char *text,int value){
    int row=(int)SendMessageA(list,LB_ADDSTRING,0,(LPARAM)text);
    if(row<0 || SendMessageA(list,LB_SETITEMDATA,row,value)==LB_ERR)return -1;
    /* Measure full dialogue lines and long model names for scrolling. */
    if(strlen(text)>18){
        HDC dc=GetDC(list);
        if(dc){
            HGDIOBJ old=SelectObject(dc,(HFONT)SendMessageA(list,WM_GETFONT,0,0));
            int width=LOWORD(GetTabbedTextExtentA(dc,text,(int)strlen(text),0,NULL))+8;
            SelectObject(dc,old);
            ReleaseDC(list,dc);
            if(width>SendMessageA(list,LB_GETHORIZONTALEXTENT,0,0))
                SendMessageA(list,LB_SETHORIZONTALEXTENT,width,0);
        }
    }
    return row;
}
static int edLinkTargets(HWND h,edLinkDialog *a){
    const EdVersion *v=&a->doc->now;
    const uint8_t *s=edSpawn(v,a->actor);
    HWND list=GetDlgItem(h,ED_LINK_TARGETS);
    int slot=(int)SendDlgItemMessageA(h,ED_LINK_SLOTS,LB_GETCURSEL,0,0);
    if(slot<0 || slot>=edLinkCount(a->kind))return 0;
    a->slot=slot;
    int current=a->current=edGetLink(s,a->kind,slot);
    char text[192];
    EnableWindow(GetDlgItem(h,ED_LINK_GO),a->follow && current>=0 &&
                 edLinkDescribe(a,current,text,&a->ref));
    SendMessageA(list,LB_RESETCONTENT,0,0);
    SendMessageA(list,LB_SETHORIZONTALEXTENT,0,0);
    int selected=-1,n=edLinkLimit(a);
    const uint8_t *old=a->kind==ED_OTHER?edSpawn(v,current):NULL;
    /* An occupied 0xffff is malformed. edSetLink reads it as -1, so
       removal would silently do nothing. Allow replacement instead. */
    if(a->kind==ED_DEATH && current!=-1 && slot<edShort(s+96) &&
       edListRow(list,"Remove this link",-1)<0)return 0;
    for(int id=0;id<n;id++){
        if(a->kind==ED_DEATH && id==a->actor)continue;
        if(a->kind==ED_OTHER){
            const uint8_t *p=edSpawn(v,id);
            if(!old || !p || old[65]!=p[65] || old[4]!=p[4] ||
               ((edWord(old)^edWord(p))&0x2000))continue;
        }
        EdRef ref;
        if(!edLinkDescribe(a,id,text,&ref) && a->kind==ED_PART_LINK &&
           !edLinkSignal(v,id))continue;
        int row=edListRow(list,text,id);
        if(row<0)return 0;
        if(id==current)selected=row;
    }
    SendMessageA(list,LB_SETCURSEL,selected,0);
    const char *help=edLinkHelp[a->kind];
    if(a->kind==ED_DEATH && slot<edShort(s+96) && current<0)
        help="This slot contains an invalid actor ID. Select another actor to replace it.";
    else if(!SendMessageA(list,LB_GETCOUNT,0,0))
        help=a->kind==ED_OTHER?"The current actor is missing. The editor cannot check its model or starting state.":
             "This level has no available targets for this slot.";
    SetDlgItemTextA(h,ED_LINK_HELP,help);
    edLinkButtons(h,a);
    return 1;
}
static int edLinkSlots(HWND h,edLinkDialog *a){
    int kind=(int)SendDlgItemMessageA(h,ED_LINK_KIND,CB_GETCURSEL,0,0);
    if(kind<0 || kind>=ED_LINKS)return 0;
    a->kind=kind;
    const uint8_t *s=edSpawn(&a->doc->now,a->actor);
    HWND slots=GetDlgItem(h,ED_LINK_SLOTS);
    SendMessageA(slots,LB_RESETCONTENT,0,0);
    SendMessageA(slots,LB_SETHORIZONTALEXTENT,0,0);
    for(int i=0;i<edLinkCount(kind);i++){
        char label[192],row[224];
        EdRef ref;
        if(kind==ED_DEATH && i>edShort(s+96))break;
        if(kind==ED_DEATH && i==edShort(s+96))strcpy(label,"Next free slot");
        else{
            int id=edGetLink(s,kind,i);
            if(kind==ED_DEATH)id=(uint16_t)id;
            edLinkDescribe(a,id,label,&ref);
        }
        snprintf(row,sizeof row,"Slot %d\t%s",i,label);
        if(edListRow(slots,row,i)<0)return 0;
    }
    SendMessageA(slots,LB_SETCURSEL,0,0);
    return edLinkTargets(h,a);
}

static int edLinkInit(HWND h,edLinkDialog *a){
    char title[128];
    snprintf(title,sizeof title,"Links for actor %d   %.55s   Script %u",a->actor,
             edModel(&a->doc->now,a->actor),(unsigned)edSpawn(&a->doc->now,a->actor)[64]);
    SetWindowTextA(h,title);
    const DWORD list=WS_TABSTOP|WS_BORDER|WS_VSCROLL|WS_HSCROLL|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT;
    const struct {const char *cls,*label; int id,x,y,w,height; DWORD style;} controls[]={
        {"STATIC","&Link type:",-1,10,12,48,11,0},
        {"COMBOBOX","",ED_LINK_KIND,60,9,136,114,WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL},
        {"STATIC","&Slot and current target:",-1,10,32,230,11,0},
        {"LISTBOX","",ED_LINK_SLOTS,10,45,382,75,list|LBS_USETABSTOPS},
        {"BUTTON","&Go to current target in 3D",ED_LINK_GO,264,124,128,16,WS_TABSTOP},
        {"STATIC","&New target:",-1,10,128,160,11,0},
        {"LISTBOX","",ED_LINK_TARGETS,10,144,382,80,list},
        {"STATIC","",ED_LINK_HELP,10,230,382,32,SS_NOPREFIX},
        {"BUTTON","&Change link",IDOK,240,268,78,17,WS_TABSTOP|BS_DEFPUSHBUTTON},
        {"BUTTON","Cancel",IDCANCEL,324,268,68,17,WS_TABSTOP}
    };
    HFONT font=(HFONT)SendMessageA(h,WM_GETFONT,0,0);
    for(size_t i=0;i<sizeof controls/sizeof *controls;i++){
        RECT r={controls[i].x,controls[i].y,controls[i].w,controls[i].height};
        MapDialogRect(h,&r);
        HWND child=CreateWindowExA(0,controls[i].cls,controls[i].label,
            WS_VISIBLE|WS_CHILD|controls[i].style,r.left,r.top,r.right,r.bottom,
            h,(HMENU)(INT_PTR)controls[i].id,GetModuleHandleA(NULL),NULL);
        if(!child)return 0;
        SendMessageA(child,WM_SETFONT,(WPARAM)font,TRUE);
    }
    for(int i=0;i<ED_LINKS;i++)
        if(SendDlgItemMessageA(h,ED_LINK_KIND,CB_ADDSTRING,0,(LPARAM)edLinkNames[i])<0)return 0;
    SendDlgItemMessageA(h,ED_LINK_KIND,CB_SETCURSEL,0,0);
    SendMessageA(h,DM_SETDEFID,IDOK,0);
    return edLinkSlots(h,a);
}
static INT_PTR CALLBACK edLinkProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    edLinkDialog *a=(edLinkDialog *)GetWindowLongPtrA(h,DWLP_USER);
    if(msg==WM_INITDIALOG){
        a=(edLinkDialog *)l;
        SetWindowLongPtrA(h,DWLP_USER,l);
        if(!edLinkInit(h,a)){EndDialog(h,-1);return TRUE;}
        if(edLinkTestHook)PostMessageA(h,ED_LINK_READY,0,0);
        SetFocus(GetDlgItem(h,ED_LINK_KIND));
        return FALSE;
    }
    if(!a)return FALSE;
    if(msg==ED_LINK_READY){
        if(edLinkTestHook)edLinkTestHook(h);
        return TRUE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)){
        EndDialog(h,0);
        return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    int id=LOWORD(w),code=HIWORD(w);
    // EndDialog can send a final focus notification after Apply changed
    // the revision. Only check the snapshot when acting on a user command.
    if(!((id==ED_LINK_KIND && code==CBN_SELCHANGE) ||
         ((id==ED_LINK_SLOTS || id==ED_LINK_TARGETS) && code==LBN_SELCHANGE) ||
         id==ED_LINK_GO || id==IDOK))return FALSE;
    if(a->doc->now.serial!=a->serial){
        MessageBoxA(h,"The level changed. Reopen the actor's links.","Actor links",MB_ICONWARNING);
        EndDialog(h,0);
    }else if(id==ED_LINK_KIND && code==CBN_SELCHANGE){
        if(!edLinkSlots(h,a))EndDialog(h,-1);
    }else if(id==ED_LINK_SLOTS && code==LBN_SELCHANGE){
        if(!edLinkTargets(h,a))EndDialog(h,-1);
    }else if(id==ED_LINK_TARGETS && code==LBN_SELCHANGE)edLinkButtons(h,a);
    else if(id==ED_LINK_GO && IsWindowEnabled(GetDlgItem(h,id))){
        *a->follow=a->ref;
        EndDialog(h,2);
    }else if(id==IDOK){
        int target=edLinkSelection(h);
        if(target==-2 || target==a->current)return TRUE;
        char error[160];
        if(edSetLink(a->doc,a->actor,a->kind,a->slot,target,error))EndDialog(h,1);
        else SetDlgItemTextA(h,ED_LINK_HELP,error);
    }else return FALSE;
    return TRUE;
}
static int edLinks(HWND parent,EdDoc *doc,int actor,EdRef *follow){
    char error[160];
    if(!doc || !doc->now.mis)return 0;
    if(!edRecordsValid(&doc->now,error) || !edSpawn(&doc->now,actor)){
        MessageBoxA(parent,"Select an actor in a valid level.","Actor links",MB_ICONWARNING);
        return 0;
    }
    /* Standard DLGTEMPLATE followed by menu, class, title and font. */
    static const struct {
        DLGTEMPLATE dlg;
        WORD menu,cls,title,points;
        WCHAR face[9];
    } template __attribute__((aligned(4)))={
        {WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER|DS_SETFONT,0,0,0,0,402,295},
        0,0,0,9,L"Segoe UI"
    };
    edLinkDialog a={.doc=doc,.actor=actor,.follow=follow,.serial=doc->now.serial};
    INT_PTR result=DialogBoxIndirectParamA(GetModuleHandleA(NULL),&template.dlg,parent,edLinkProc,(LPARAM)&a);
    if(result<0)MessageBoxA(parent,"Windows could not load the actor links.","Actor links",MB_ICONERROR);
    return result==1 || result==2?(int)result:0;
}
#endif
