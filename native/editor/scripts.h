#ifndef ED_SCRIPTS_H
#define ED_SCRIPTS_H
#include "../items.h"
_Static_assert(ITEM_FIRST_FLAG==51 && ITEM_COUNT==34,"Keep inventory ranges in steps.h aligned with items.h");

/* One modal edit = one document revision. The step numbers stored in the
   list are interpreter indices, even when the search hides earlier rows. */
enum {
    ES_SCRIPT=4100, ES_FILTER, ES_STEPS, ES_INFO, ES_RESET,
    ES_SCRIPT_LABEL, ES_FILTER_LABEL, ES_SCOPE, ES_STEP_TITLE, ES_INFO_LABEL,
    ES_ITEM_LABEL, ES_ITEM, ES_ACTION, ES_ITEM_HELP,
    ES_ARG=4120, ES_NAME=4130, ES_RANGE=4140
};
typedef struct {
    EdDoc *doc;
    HWND win;
    HFONT font;
    int dpi,actor,home,script,users,count,step,filling,lockedRow;
    EdStep *rows;
    unsigned serial;
    void (*ready)(HWND);
} EdScriptUI;

static int edScriptPx(EdScriptUI *u,int n){return MulDiv(n,u->dpi,96);}

static void edScriptLayout(EdScriptUI *u){
    RECT r;
    GetClientRect(u->win,&r);
    int w=MulDiv(r.right,96,u->dpi),h=MulDiv(r.bottom,96,u->dpi);
    int x=w-336,split=68+(h-154)*3/5;
    if(split<302)split=302;
#define ED_PLACE(id,a,b,c,d) MoveWindow(GetDlgItem(u->win,id),edScriptPx(u,a), \
    edScriptPx(u,b),edScriptPx(u,c),edScriptPx(u,d),TRUE)
    ED_PLACE(ES_SCRIPT_LABEL,12,15,48,21);
    ED_PLACE(ES_SCRIPT,62,11,128,320);
    ED_PLACE(ES_FILTER_LABEL,206,15,76,21);
    ED_PLACE(ES_FILTER,284,10,w-296,25);
    ED_PLACE(ES_SCOPE,12,42,w-24,21);
    ED_PLACE(ES_STEPS,12,66,x-26,split-66);
    ED_PLACE(ES_STEP_TITLE,x,66,324,23);
    ED_PLACE(ES_ITEM_LABEL,x,94,324,21);
    ED_PLACE(ES_ITEM,x,116,324,300);
    ED_PLACE(ES_ACTION,x,149,324,100);
    ED_PLACE(ES_ITEM_HELP,x,183,324,78);
    for(int j=0;j<5;j++){
        int y=94+33*j;
        ED_PLACE(ES_NAME+j,x,y+4,129,21);
        ED_PLACE(ES_ARG+j,x+130,y,70,25);
        ED_PLACE(ES_RANGE+j,x+208,y+4,116,21);
    }
    ED_PLACE(ES_RESET,x,264,110,28);
    ED_PLACE(ES_INFO_LABEL,12,split+9,w-24,21);
    ED_PLACE(ES_INFO,12,split+32,w-24,h-split-84);
    ED_PLACE(IDOK,w-250,h-40,130,29);
    ED_PLACE(IDCANCEL,w-110,h-40,98,29);
#undef ED_PLACE
}

static void edScriptDirty(EdScriptUI *u,int dirty){
    HWND w=u->win;
    EnableWindow(GetDlgItem(w,ES_SCRIPT),!dirty);
    EnableWindow(GetDlgItem(w,ES_FILTER),!dirty);
    edLockList(GetDlgItem(w,ES_STEPS),dirty,&u->lockedRow);
    EnableWindow(GetDlgItem(w,ES_RESET),dirty);
    EnableWindow(GetDlgItem(w,IDOK),dirty);
    SetDlgItemTextA(w,IDCANCEL,dirty?"Cancel":"Close");
}

/* The list keeps the original opcode and operands. Replace the numeric
   edits only when the decoder permits a bounded, named selection. */
static int edScriptItemArg(const EdStep *s){
    if(!s)return -1;
    if(s->op==54 && s->args[0]==18 && (s->editable&2))return 1;
    if((s->op==60 || s->op==61 || s->op==72 || s->op==73) && (s->editable&1))return 0;
    return -1;
}
static const char *edScriptItemVerb(const EdStep *s,int arg){
    if(arg)return s->args[1]<150?"Missing key message":"Pickup message";
    if(s->op==61)return "Check";
    return s->op==72 || (s->op==60 && s->args[1])?"Give":"Take";
}
static void edScriptItemSelect(EdScriptUI *u,const EdStep *s,int arg,int edit){
    HWND w=u->win,box=GetDlgItem(w,ES_ITEM),action=GetDlgItem(w,ES_ACTION);
    int show=arg>=0;
    if(show){
        char text[128];
        snprintf(text,sizeof text,"%s%s",s->op==60?"Inventory":edScriptItemVerb(s,arg),
                 arg?" only":" item");
        SetDlgItemTextA(w,ES_ITEM_LABEL,text);
        SendMessageA(box,CB_RESETCONTENT,0,0);
        for(int k=s->low[arg];k<=s->high[arg];k++){
            const char *name=arg?itemMessageName(k):itemName(k);
            if(!name)continue;
            snprintf(text,sizeof text,"%s (%d)",name,k);
            LRESULT row=SendMessageA(box,CB_ADDSTRING,0,(LPARAM)text);
            if(row<0 || SendMessageA(box,CB_SETITEMDATA,row,k)==CB_ERR){
                SendMessageA(box,CB_RESETCONTENT,0,0);
                break;
            }
            if(k==s->args[arg])SendMessageA(box,CB_SETCURSEL,row,0);
        }
        if(s->op==60)SendMessageA(action,CB_SETCURSEL,s->args[1],0);
        int ok=SendMessageA(box,CB_GETCURSEL,0,0)!=CB_ERR;
        EnableWindow(box,edit && ok);
        EnableWindow(action,edit && ok);
        SetDlgItemTextA(w,ES_ITEM_HELP,!ok?"Cannot load the item list. Reopen the script.":
            arg?"This changes the text the player sees. Inventory stays the same. Match the message to the related Give or Check step.":
            "Give adds the item. Take removes it. Check tests whether the player has it. Update related steps and messages separately.");
    }
    ShowWindow(GetDlgItem(w,ES_ITEM_LABEL),show?SW_SHOW:SW_HIDE);
    ShowWindow(box,show?SW_SHOW:SW_HIDE);
    ShowWindow(action,show && s->op==60?SW_SHOW:SW_HIDE);
    ShowWindow(GetDlgItem(w,ES_ITEM_HELP),show?SW_SHOW:SW_HIDE);
}

static void edScriptSelect(EdScriptUI *u){
    HWND w=u->win,list=GetDlgItem(w,ES_STEPS);
    edLockList(list,0,&u->lockedRow);
    int row=(int)SendMessageA(list,LB_GETCURSEL,0,0);
    int i=(int)SendMessageA(list,LB_GETITEMDATA,row,0);
    EdStep *s=i>=0 && i<u->count ? u->rows+i : NULL;
    u->step=s?i:-1;
    u->filling=1;
    char text[128];
    int mask=s && u->script==u->home ? (int)s->editable : 0;
    if(s)snprintf(text,sizeof text,"Step %d: %s%s",i,s->name,mask?"":" (read-only)");
    SetDlgItemTextA(w,ES_STEP_TITLE,s?text:u->count?"No steps match this filter.":"Cannot decode this script.");
    int arg=edScriptItemArg(s);
    for(int j=0;j<5;j++){
        int show=s && arg<0 && j<s->count,edit=show && (mask&(1<<j));
        HWND field=GetDlgItem(w,ES_ARG+j);
        SendMessageA(field,EM_SETREADONLY,!edit,0);
        if(show){
            SetDlgItemTextA(w,ES_NAME+j,s->fields[j]);
            SetDlgItemInt(w,ES_ARG+j,s->args[j],TRUE);
            if(edit)snprintf(text,sizeof text,"%d to %d",s->low[j],s->high[j]);
            SetDlgItemTextA(w,ES_RANGE+j,edit?text:"Read-only");
        }else SetWindowTextA(field,"");
        ShowWindow(GetDlgItem(w,ES_NAME+j),show?SW_SHOW:SW_HIDE);
        ShowWindow(field,show?SW_SHOW:SW_HIDE);
        ShowWindow(GetDlgItem(w,ES_RANGE+j),show?SW_SHOW:SW_HIDE);
    }
    edScriptItemSelect(u,s,arg,mask);
    edScriptDirty(u,0);
    u->filling=0;
}

static void edScriptFilter(EdScriptUI *u){
    HWND list=GetDlgItem(u->win,ES_STEPS);
    char filter[128],line[640],branch[96];
    GetDlgItemTextA(u->win,ES_FILTER,filter,sizeof filter);
    size_t len=strlen(filter);
    SendMessageA(list,WM_SETREDRAW,FALSE,0);
    SendMessageA(list,LB_RESETCONTENT,0,0);
    HDC dc=GetDC(list);
    HGDIOBJ old=SelectObject(dc,u->font);
    int width=0,selected=0,failed=0;
    for(int i=0;i<u->count;i++){
        EdStep *s=u->rows+i;
        branch[0]=0;
        if(s->op==57){
            const EdVersion *v=&u->doc->now;
            edReplyBranches(branch,v->lvl+edOffset(v,32,u->script)+12,u->count,i);
        }else if(s->target>=0)snprintf(branch,sizeof branch,"   %s -> %d",s->question?"else":"next",s->target);
        else if(s->op==16 && (s->args[0]==5 || s->args[0]==6))
            strcpy(branch,s->args[0]==5?"   random choice":"   next choice");
        else if(s->question)strcpy(branch,"   else stop");
        int arg=edScriptItemArg(s);
        const char *item=arg<0?NULL:arg?itemMessageName(s->args[1]):itemName(s->args[0]);
        if(item)snprintf(line,sizeof line,"%d    Inventory: %s %s    %s%s%s",i,
                         edScriptItemVerb(s,arg),item,s->name,s->question?"?":"",branch);
        else snprintf(line,sizeof line,"%d    %s%s%s",i,s->name,s->question?"?":"",branch);
        for(int j=0;j<s->count;j++){
            size_t at=strlen(line);
            snprintf(line+at,sizeof line-at,"    %s: %d",s->fields[j],s->args[j]);
        }
        if(s->op==56 || s->op==57 || s->op==59){
            char spoken[256];int speech;
            if(edLine(&u->doc->now,s->args[s->count-1],&speech,spoken,sizeof spoken)){
                size_t at=strlen(line);
                snprintf(line+at,sizeof line-at,"    Recording %d: %s",speech,spoken);
            }
        }
        const char *p=line;
        while(*p && len && _strnicmp(p,filter,len))p++;
        if(!*p)continue;
        int row=(int)SendMessageA(list,LB_ADDSTRING,0,(LPARAM)line);
        if(row<0 || SendMessageA(list,LB_SETITEMDATA,row,i)==LB_ERR){failed=1;break;}
        if(i==u->step)selected=row;
        SIZE size;
        if(GetTextExtentPoint32A(dc,line,(int)strlen(line),&size) && size.cx>width)width=size.cx;
    }
    SelectObject(dc,old);
    ReleaseDC(list,dc);
    if(failed)SendMessageA(list,LB_RESETCONTENT,0,0);
    SendMessageA(list,LB_SETHORIZONTALEXTENT,width+12,0);
    SendMessageA(list,LB_SETCURSEL,selected,0);
    SendMessageA(list,WM_SETREDRAW,TRUE,0);
    InvalidateRect(list,NULL,TRUE);
    edScriptSelect(u);
    if(failed)SetDlgItemTextA(u->win,ES_STEP_TITLE,"Not enough memory to list the steps.");
}

static void edScriptLoad(EdScriptUI *u,int id){
    EdVersion *v=&u->doc->now;
    HWND w=u->win;
    int actor=id==u->home?u->actor:-1;
    u->script=id;
    u->users=0;
    for(int i=0;i<edCount(v,0x14c);i++){
        if(edSpawn(v,i)[64]!=id)continue;
        u->users++;
        if(actor<0)actor=i;
    }
    char text[192];
    snprintf(text,sizeof text,"%d actor%s start%s with script %d. %s",u->users,u->users==1?"":"s",
             u->users==1?"s":"",id,id==u->home?"Select a step to see its values.":
             actor<0?"Read-only.":"Read-only. Open an actor that uses this script to edit it.");
    SetDlgItemTextA(w,ES_SCOPE,text);
    free(u->rows);
    u->count=edStepsRead(v->lvl,v->size,id,&u->rows);
    u->step=-1;
    u->filling=1;
    SetDlgItemTextA(w,ES_FILTER,"");
    u->filling=0;
    edScriptFilter(u);
    char *info=edActorInfo(v->lvl,v->size,actor);
    if(actor>=0)snprintf(text,sizeof text,"Actor %d: &dialogue, references and script (read-only)",actor);
    SetDlgItemTextA(w,ES_INFO_LABEL,actor>=0?text:"Actor references (read-only)");
    SetDlgItemTextA(w,ES_INFO,info?info:actor<0?"No actor starts with this script.":"Cannot read this actor's references.");
    free(info);
}

static int edScriptApply(EdScriptUI *u,char error[160]){
    HWND w=u->win;
    if(u->serial!=u->doc->now.serial)return edFail(error,"The level changed. Close this window and reopen the script.");
    if(u->script!=u->home || u->step<0 || !u->rows[u->step].editable)
        return edFail(error,"This step is read-only.");
    EdStep *s=u->rows+u->step;
    int arg=edScriptItemArg(s);
    int args[5]={0},changed=0;
    for(int j=0;j<s->count;j++){
        args[j]=s->args[j];
        if(!(s->editable&(1u<<j)))continue;
        if(arg>=0){
            int id=j==arg?ES_ITEM:ES_ACTION;
            LRESULT row=SendDlgItemMessageA(w,id,CB_GETCURSEL,0,0);
            if(row==CB_ERR)return edFail(error,"Choose an item and action before applying the step.");
            args[j]=j==arg?(int)SendDlgItemMessageA(w,id,CB_GETITEMDATA,row,0):(int)row;
            changed|=args[j]!=s->args[j];
            continue;
        }
        char value[32],*end;
        GetDlgItemTextA(w,ES_ARG+j,value,sizeof value);
        long n=strtol(value,&end,10);
        if(end==value || *end || n<s->low[j] || n>s->high[j]){
            SendDlgItemMessageA(w,ES_ARG+j,EM_SETSEL,0,-1);
            SetFocus(GetDlgItem(w,ES_ARG+j));
            return edFail(error,"Enter a whole number from %d to %d for %s.",s->low[j],s->high[j],s->fields[j]);
        }
        args[j]=(int)n;
        changed|=args[j]!=s->args[j];
    }
    if(!changed){edScriptSelect(u);SetFocus(GetDlgItem(w,ES_STEPS));return 0;}
    EdVersion next;
    if(!edDraft(u->doc,&next,error))return 0;
    if(!edStepSet(next.lvl,next.size,u->script,u->step,args,error)){
        edVersionFree(&next);
        return 0;
    }
    char text[512],detail[240]="";
    if(arg>=0){
        EdStep nextStep=*s;
        memcpy(nextStep.args,args,sizeof args);
        const char *from=arg?itemMessageName(s->args[arg]):itemName(s->args[arg]);
        const char *to=arg?itemMessageName(args[arg]):itemName(args[arg]);
        if(!from || !to){
            edVersionFree(&next);
            return edFail(error,"Choose a listed item.");
        }
        snprintf(detail,sizeof detail,"From: %s %.64s (%d)\r\nTo: %s %.64s (%d)\r\n\r\n",
                 edScriptItemVerb(s,arg),from,s->args[arg],edScriptItemVerb(&nextStep,arg),to,args[arg]);
    }
    snprintf(text,sizeof text,"Change step %d (%s) in script %d?\r\n\r\n%s"
             "This affects %s%d actor%s. Other actors can switch to this script during play.",
             u->step,s->name,u->script,detail,u->users>1?"all ":"",u->users,u->users==1?"":"s");
    int yes=MessageBoxA(w,text,u->users>1?"Change shared script?":"Change script?",
                        MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2);
    if(yes!=IDYES || u->serial!=u->doc->now.serial){
        edVersionFree(&next);
        if(yes==IDYES)return edFail(error,"The level changed. Reopen the script before editing.");
        return 0;
    }
    return edCommit(u->doc,&next,error);
}

static int edScriptControls(EdScriptUI *u){
    HWND w=u->win;
    DWORD tab=WS_TABSTOP,scroll=WS_VSCROLL|WS_HSCROLL;
#define ED_CONTROL(id,cls,label,style,ex) do { \
    HWND child=CreateWindowExA(ex,cls,label,WS_CHILD|WS_VISIBLE|(style),0,0,1,1, \
        w,(HMENU)(INT_PTR)(id),GetModuleHandleA(NULL),NULL); \
    if(!child)return 0; \
    SendMessageA(child,WM_SETFONT,(WPARAM)u->font,FALSE); \
} while(0)
    ED_CONTROL(ES_SCRIPT_LABEL,"STATIC","&Script",0,0);
    ED_CONTROL(ES_SCRIPT,"COMBOBOX","",tab|CBS_DROPDOWNLIST|WS_VSCROLL,0);
    ED_CONTROL(ES_FILTER_LABEL,"STATIC","&Filter steps",0,0);
    ED_CONTROL(ES_FILTER,"EDIT","",tab|ES_AUTOHSCROLL,WS_EX_CLIENTEDGE);
    ED_CONTROL(ES_SCOPE,"STATIC","",0,0);
    ED_CONTROL(ES_STEPS,"LISTBOX","",tab|scroll|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT,WS_EX_CLIENTEDGE);
    ED_CONTROL(ES_STEP_TITLE,"STATIC","",0,0);
    ED_CONTROL(ES_ITEM_LABEL,"STATIC","",0,0);
    ED_CONTROL(ES_ITEM,"COMBOBOX","",tab|CBS_DROPDOWNLIST|WS_VSCROLL,0);
    ED_CONTROL(ES_ACTION,"COMBOBOX","",tab|CBS_DROPDOWNLIST,0);
    ED_CONTROL(ES_ITEM_HELP,"STATIC","",0,0);
    if(SendDlgItemMessageA(w,ES_ACTION,CB_ADDSTRING,0,(LPARAM)"Take from player")!=0 ||
       SendDlgItemMessageA(w,ES_ACTION,CB_ADDSTRING,0,(LPARAM)"Give to player")!=1)return 0;
    for(int j=0;j<5;j++){
        ED_CONTROL(ES_NAME+j,"STATIC","",0,0);
        ED_CONTROL(ES_ARG+j,"EDIT","",tab|ES_AUTOHSCROLL,WS_EX_CLIENTEDGE);
        ED_CONTROL(ES_RANGE+j,"STATIC","",0,0);
        SendDlgItemMessageA(w,ES_ARG+j,EM_SETLIMITTEXT,15,0);
    }
    ED_CONTROL(ES_RESET,"BUTTON","&Reset step",tab,0);
    ED_CONTROL(ES_INFO_LABEL,"STATIC","",0,0);
    ED_CONTROL(ES_INFO,"EDIT","",tab|scroll|ES_MULTILINE|ES_AUTOHSCROLL|ES_READONLY,WS_EX_CLIENTEDGE);
    ED_CONTROL(IDOK,"BUTTON","&Apply step",tab|BS_DEFPUSHBUTTON,0);
    ED_CONTROL(IDCANCEL,"BUTTON","Close",tab,0);
#undef ED_CONTROL
    SendMessageA(w,DM_SETDEFID,IDOK,0);
    SendDlgItemMessageA(w,ES_FILTER,EM_SETLIMITTEXT,127,0);
    SendDlgItemMessageA(w,ES_INFO,EM_SETLIMITTEXT,edInfoLimit,0);
    for(int i=0;i<edCount(&u->doc->now,0x20);i++){
        char label[48];
        snprintf(label,sizeof label,"%d%s",i,i==u->home?" (selected actor)":"");
        if(SendDlgItemMessageA(w,ES_SCRIPT,CB_ADDSTRING,0,(LPARAM)label)!=i)return 0;
    }
    SendDlgItemMessageA(w,ES_SCRIPT,CB_SETCURSEL,u->home,0);
    edScriptLoad(u,u->home);
    return 1;
}

static INT_PTR CALLBACK edScriptProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    EdScriptUI *u=(EdScriptUI *)GetWindowLongPtrA(w,DWLP_USER);
    if(msg==WM_INITDIALOG){
        u=(EdScriptUI *)lp;
        u->win=w;
        SetWindowLongPtrA(w,DWLP_USER,lp);
        char title[80];
        snprintf(title,sizeof title,"Actor %d - Scripts",u->actor);
        SetWindowTextA(w,title);
        if(!edScriptControls(u)){EndDialog(w,-1);return TRUE;}
        MONITORINFO m={.cbSize=sizeof m};
        GetMonitorInfoA(MonitorFromWindow(GetParent(w),MONITOR_DEFAULTTONEAREST),&m);
        RECT r=m.rcWork;
        int width=r.right-r.left,height=r.bottom-r.top;
        int cx=edScriptPx(u,980),cy=edScriptPx(u,740);
        if(cx>width)cx=width;
        if(cy>height)cy=height;
        MoveWindow(w,r.left+(width-cx)/2,r.top+(height-cy)/2,cx,cy,TRUE);
        edScriptLayout(u);
        SetFocus(GetDlgItem(w,ES_STEPS));
        if(u->ready)PostMessageA(w,WM_APP+1,0,0);
        return FALSE;
    }
    if(!u)return FALSE;
    switch(msg){
    case WM_APP+1:
        if(u->ready)u->ready(w);
        return TRUE;
    case WM_GETMINMAXINFO:{
        MINMAXINFO *mm=(MINMAXINFO *)lp;
        mm->ptMinTrackSize.x=edScriptPx(u,740);
        mm->ptMinTrackSize.y=edScriptPx(u,530);
        return TRUE;
    }
    case WM_SIZE:
        if(wp!=SIZE_MINIMIZED)edScriptLayout(u);
        return TRUE;
    case WM_CLOSE:EndDialog(w,0);return TRUE;
    case WM_COMMAND:{
        int id=LOWORD(wp),code=HIWORD(wp);
        if(u->filling)return FALSE;
        if(id==IDCANCEL){EndDialog(w,0);return TRUE;}
        if(id==IDOK){
            char error[160]={0};
            if(IsWindowEnabled(GetDlgItem(w,IDOK))){
                if(edScriptApply(u,error))EndDialog(w,1);
                else if(*error)MessageBoxA(w,error,"Cannot change step",MB_ICONWARNING);
            }
        }else if(id==ES_RESET){
            edScriptSelect(u);
            SetFocus(GetDlgItem(w,ES_STEPS));
        }else if((id==ES_ITEM || id==ES_ACTION) && code==CBN_SELCHANGE){
            if(u->script==u->home && IsWindowEnabled(GetDlgItem(w,id)))edScriptDirty(u,1);
        }else if(id>=ES_ARG && id<ES_ARG+5 && code==EN_CHANGE){
            if(u->script==u->home && u->step>=0 && (u->rows[u->step].editable&(1u<<(id-ES_ARG))))
                edScriptDirty(u,1);
        }else if(id==ES_SCRIPT && code==CBN_SELCHANGE){
            int script=(int)SendDlgItemMessageA(w,id,CB_GETCURSEL,0,0);
            if(script>=0)edScriptLoad(u,script);
        }else if(id==ES_FILTER && code==EN_CHANGE)edScriptFilter(u);
        else if(id==ES_STEPS && code==LBN_SELCHANGE)edScriptSelect(u);
        else return FALSE;
        return TRUE;
    }
    }
    return FALSE;
}

/* Optional test callback runs once in the real modal loop. Select a row
   with LB_SETCURSEL + LBN_SELCHANGE, edit ES_ARG+j and invoke IDOK or
   IDCANCEL. Confirmation and document validation are never bypassed. */
static int edScriptsRun(HWND parent,EdDoc *doc,int actor,void (*ready)(HWND)){
    const uint8_t *spawn=edSpawn(&doc->now,actor);
    if(!spawn)return 0;
    EdScriptUI u={.doc=doc,.actor=actor,.home=spawn[64],.serial=doc->now.serial,.ready=ready};
    HDC dc=GetDC(parent);
    u.dpi=GetDeviceCaps(dc,LOGPIXELSY);
    ReleaseDC(parent,dc);
    u.font=CreateFontA(-MulDiv(9,u.dpi,72),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,"Segoe UI");
    /* Standard empty dialog template, followed by menu, class and title. */
    union {
        DWORD align;
        struct {DLGTEMPLATE t; WORD menu,cls,title;} dlg;
    } box={0};
    box.dlg.t.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_MAXIMIZEBOX|DS_MODALFRAME;
    box.dlg.t.cx=450;
    box.dlg.t.cy=300;
    INT_PTR result=DialogBoxIndirectParamA(GetModuleHandleA(NULL),&box.dlg.t,parent,edScriptProc,(LPARAM)&u);
    free(u.rows);
    DeleteObject(u.font);
    if(result==-1)MessageBoxA(parent,"Could not open the script editor.","Scripts",MB_ICONERROR);
    return result==1;
}

static int edScripts(HWND parent,EdDoc *doc,int actor){
    return edScriptsRun(parent,doc,actor,NULL);
}
#endif
