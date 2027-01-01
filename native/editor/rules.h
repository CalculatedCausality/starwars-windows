#ifndef ED_RULES_H
#define ED_RULES_H

static int edRulesLine(const EdDoc *d,int event){
    return event>=0 && event<d->eventCount?d->events[event].line:0;
}
static int edRulesErrorLine(const char *error){
    int line=0;
    for(;*error;error++)
        if(sscanf(error,"Line %d",&line)==1 || sscanf(error,"line %d",&line)==1)return line;
    return 0;
}
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
enum { ER_SOURCE=4300,ER_NUMBERS,ER_LABEL,ER_ADD,ER_STATUS,ER_HELP,ER_SYNTAX,
       ER_READY=WM_APP+430 };
typedef struct {
    EdDoc *doc;
    unsigned serial;
    int line,dpi;
    HFONT font,mono;
    void (*ready)(HWND);
} EdRulesUI;

/* MIS is byte-oriented. Map bytes directly to UTF-16 code units to keep
   source offsets and original text independent of the Windows code page. */
static int edRulesLoad(HWND edit,const char *src){
    WCHAR *text=malloc((2*strlen(src)+1)*sizeof *text);
    if(!text)return 0;
    int n=0;
    for(;*src;src++){
        if(*src=='\r' && src[1]=='\n')continue;
        if(*src=='\n')text[n++]='\r';
        text[n++]=(unsigned char)*src;
    }
    text[n]=0;
    SendMessageW(edit,EM_SETLIMITTEXT,0x7ffffffe,0);
    int ok=SetWindowTextW(edit,text) && GetWindowTextLengthW(edit)==n;
    free(text);
    return ok;
}
#endif

/* Match unchanged lines from both ends around an insertion/deletion.
   Between them reuse separators by position, extending the local style
   for new lines. Preserve the file's final newline convention. */
static char *edRulesEncode(const char *src,const uint16_t *text,int web,char error[160]){
    if(!src || !*src || !text)return NULL;
    size_t len=strlen(src),left=len;
    const char *p=src;
    int old=0,lines=0,line=1;
    for(size_t i=0;i<len;i++)old+=src[i]=='\n';
    old+=src[len-1]!='\n';
    EdEventSpan *before=malloc(sizeof *before*old);
    char *buf=malloc(2*ED_MAX_MIS+2);
    if(!before || !buf)goto memory;
    for(int i=0;i<old;i++)before[i]=edEventLine(&p,&left);
    size_t n=0;
    for(;*text;text++){
        if(*text=='\r' && text[1]=='\n')continue;
        if(*text>255){
            edFail(error,"Line %d: Use characters in the mission's single-byte alphabet.",line);
            goto fail;
        }
        if(n>=ED_MAX_MIS){
            edFail(error,"Shorten the mission to 512 KB or less.");
            goto fail;
        }
        buf[n++]=(char)*text;
        if(*text=='\n')line++;
    }
    buf[n]=0;
    if(!n || strspn(buf," \t\r\n")==n){
        edFail(error,"Keep at least one mission command.");
        goto fail;
    }
    lines=line-(buf[n-1]=='\n');
    if(buf[n-1]=='\n')n--;
    int head=0,tail=0;
    size_t next=0;
    /* The textarea historically gives repeated lines at the end priority. */
    while(!web && head<old && head<lines){
        EdEventSpan s=before[head];
        if(s.n>n-next || memcmp(buf+next,s.p,s.n) ||
           (next+s.n<n && buf[next+s.n]!='\n'))break;
        next+=s.n+1;
        head++;
    }
    size_t end=n;
    while(tail<old-head && tail<lines-head){
        size_t start=end;
        while(start && buf[start-1]!='\n')start--;
        EdEventSpan s=before[old-1-tail];
        if(end-start!=s.n || memcmp(buf+start,s.p,s.n))break;
        tail++;
        end=start?start-1:0;
    }
    /* Expand in place backwards so a CR never overwrites unread text. */
    size_t out=2*ED_MAX_MIS+1;
    buf[out]=0;
    for(int i=lines-1;i>=0;i--){
        if(i<lines-1 || src[len-1]=='\n'){
            int j=i>=lines-tail?old-lines+i:i;
            if(j>=old)j=old-1;
            if(j==old-1 && src[len-1]!='\n' && j)j--;
            buf[--out]='\n';
            if(before[j].p[before[j].n]=='\r')buf[--out]='\r';
        }
        while(n && buf[n-1]!='\n'){n--;buf[--out]=buf[n];}
        if(n)n--;
    }
    if(out<ED_MAX_MIS+1){
        edFail(error,"Shorten the mission to 512 KB or less.");
        goto fail;
    }
    size_t bytes=2*ED_MAX_MIS+2-out;
    memmove(buf,buf+out,bytes);
    free(before);
    char *trimmed=realloc(buf,bytes);
    return trimmed?trimmed:buf;
memory:
    edFail(error,"Not enough memory to read the mission.");
fail:
    free(before);
    free(buf);
    return NULL;
}

#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
static int edRulesApply(HWND edit,EdRulesUI *u,char error[160]){
    EdDoc *d=u->doc;
    if(d->now.serial!=u->serial || !d->now.mis || !*d->now.mis)
        return edFail(error,"The level changed. Copy your edits before reopening the mission.");
    int n=GetWindowTextLengthW(edit);
    if(n>2*ED_MAX_MIS)return edFail(error,"Shorten the mission to 512 KB or less.");
    WCHAR *text=malloc((n+1)*sizeof *text);
    if(!text || GetWindowTextW(edit,text,n+1)!=n){
        free(text);
        return edFail(error,"Windows could not read the complete mission. Try again.");
    }
    char *mis=edRulesEncode(d->now.mis,text,0,error);
    free(text);
    if(!mis)return 0;
    if(!strcmp(mis,d->now.mis)){
        free(mis);
        return edFail(error,"No changes to apply. Edit a rule or close this window.");
    }
    if(!edValidateMis(mis,strlen(mis),d->now.lvl,d->now.size,d->terrain.materials,
                      d->terrain.movers,d->name,error)){
        free(mis);
        return 0;
    }
    int line=edChangedRecord(d->now.mis,mis);
    if(line){
        free(mis);
        return edFail(error,"Line %d: Keep protected lines unchanged in their original rules.",line);
    }
    return edChangeMis(d,mis,error);
}

static void edRulesJump(HWND edit,int line){
    SetFocus(edit);
    if(line<1)return;
    LRESULT at=SendMessageW(edit,EM_LINEINDEX,line-1,0);
    if(at<0)return;
    SendMessageW(edit,EM_SETSEL,at,at+SendMessageW(edit,EM_LINELENGTH,at,0));
    SendMessageW(edit,EM_SCROLLCARET,0,0);
}

static void edRulesNumbers(HWND edit,DRAWITEMSTRUCT *draw){
    HDC dc=draw->hDC;
    HGDIOBJ prev=SelectObject(dc,(HFONT)SendMessageW(edit,WM_GETFONT,0,0));
    TEXTMETRICA tm;
    GetTextMetricsA(dc,&tm);
    FillRect(dc,&draw->rcItem,GetSysColorBrush(COLOR_3DFACE));
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,GetSysColor(COLOR_BTNTEXT));
    RECT r;
    SendMessageW(edit,EM_GETRECT,0,(LPARAM)&r);
    POINT pt={0,r.top};
    MapWindowPoints(edit,draw->hwndItem,&pt,1);
    int first=(int)SendMessageW(edit,EM_GETFIRSTVISIBLELINE,0,0);
    int total=(int)SendMessageW(edit,EM_GETLINECOUNT,0,0);
    SetTextAlign(dc,TA_RIGHT|TA_TOP);
    for(int i=first;i<total && pt.y<draw->rcItem.bottom;i++,pt.y+=tm.tmHeight){
        char s[16];
        int n=snprintf(s,sizeof s,"%d",i+1);
        TextOutA(dc,draw->rcItem.right-5,pt.y,s,n);
    }
    SelectObject(dc,prev);
}

static int edRulePx(EdRulesUI *u,int n){return MulDiv(n,u->dpi,96);}
static void edRulesLayout(HWND h,EdRulesUI *u){
    RECT r;
    GetClientRect(h,&r);
    int w=MulDiv(r.right,96,u->dpi),height=MulDiv(r.bottom,96,u->dpi);
    int split=height-204;
#define ER_PLACE(id,x,y,a,b) MoveWindow(GetDlgItem(h,id),edRulePx(u,x),edRulePx(u,y), \
    edRulePx(u,a),edRulePx(u,b),TRUE)
    ER_PLACE(ER_LABEL,12,14,w-164,24);
    ER_PLACE(ER_ADD,w-146,8,134,28);
    ER_PLACE(ER_NUMBERS,4,43,60,split-51);
    ER_PLACE(ER_SOURCE,64,43,w-76,split-51);
    ER_PLACE(ER_SYNTAX,12,split,w-24,21);
    ER_PLACE(ER_HELP,12,split+21,w-24,91);
    ER_PLACE(ER_STATUS,12,split+119,w-24,42);
    ER_PLACE(IDOK,w-246,height-40,128,29);
    ER_PLACE(IDCANCEL,w-110,height-40,98,29);
#undef ER_PLACE
    InvalidateRect(GetDlgItem(h,ER_NUMBERS),NULL,TRUE);
}

static void edRulesFonts(HWND h,EdRulesUI *u,int dpi){
    HFONT old=u->font,mono=u->mono;
    u->dpi=dpi;
    u->font=CreateFontA(-MulDiv(9,dpi,72),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,
                        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,"Segoe UI");
    u->mono=CreateFontA(-MulDiv(10,dpi,72),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,
                        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,FIXED_PITCH,"Consolas");
    for(HWND c=GetWindow(h,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT))
        SendMessageW(c,WM_SETFONT,(WPARAM)(GetDlgCtrlID(c)==ER_SOURCE?u->mono:u->font),TRUE);
    if(old)DeleteObject(old);
    if(mono)DeleteObject(mono);
}

static int edRulesInit(HWND h,EdRulesUI *u){
    char title[128];
    snprintf(title,sizeof title,"%s.MIS - Mission rules",u->doc->name);
    SetWindowTextA(h,title);
    const DWORD edit=WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL;
    const struct {int id;const WCHAR *cls,*text;DWORD style;} controls[]={
        {ER_NUMBERS,L"STATIC",L"",SS_OWNERDRAW},
        {ER_LABEL,L"STATIC",L"&Mission source   Keep say and log lines unchanged in their original rules.",0},
        {ER_SOURCE,L"EDIT",L"",edit|WS_HSCROLL|ES_AUTOHSCROLL|ES_WANTRETURN|ES_NOHIDESEL},
        {ER_ADD,L"BUTTON",L"&New rule",WS_TABSTOP},
        {ER_SYNTAX,L"STATIC",L"&Syntax   Start with when, then 1 to 4 if lines, then one or more do lines. Delays are in ticks.",0},
        {ER_HELP,L"EDIT",
         L"if start   |   if enter lowX highX lowY highY   |   if dead group   |   if marked group (BATTLE overlay)\r\n"
         L"if stand piece   |   if hold piece ticks   |   if press button   |   if sequence firstButton secondButton ticks\r\n"
         L"do delay move piece dx dy dz ticks   |   do delay fall piece ticks   |   do delay show piece   |   do delay hide piece\r\n"
         L"do delay run shuttle   |   do delay wake group   |   do delay bombard group (BATTLE overlay)   |   do delay shake ticks\r\n"
         L"do delay signal number   |   Trigger a level mover by its number in Switches (overlay only).\r\n"
         L"do delay checkpoint x y angle   |   do delay checkpoint3 x y z angle   |   do delay camera x y z targetX targetY targetZ ticks\r\n"
         L"do delay blast x y z   |   do delay dust x y z size   |   End a rule with do delay win or do delay exit map.",edit|ES_READONLY},
        {ER_STATUS,L"STATIC",L"New rule adds a one-tick camera shake at the start. Edit the example before applying it.",SS_NOPREFIX},
        {IDOK,L"BUTTON",L"&Apply rules",WS_TABSTOP|BS_DEFPUSHBUTTON},
        {IDCANCEL,L"BUTTON",L"Close",WS_TABSTOP}
    };
    for(size_t i=0;i<sizeof controls/sizeof *controls;i++){
        int id=controls[i].id;
        if(!CreateWindowExW(id==ER_SOURCE || id==ER_HELP?WS_EX_CLIENTEDGE:0,
            controls[i].cls,controls[i].text,WS_CHILD|WS_VISIBLE|controls[i].style,
            0,0,1,1,h,(HMENU)(INT_PTR)id,GetModuleHandleA(NULL),NULL))return 0;
    }
    SendMessageW(h,DM_SETDEFID,IDOK,0);
    HDC dc=GetDC(h);
    edRulesFonts(h,u,GetDeviceCaps(dc,LOGPIXELSY));
    ReleaseDC(h,dc);
    MONITORINFO m={.cbSize=sizeof m};
    if(!GetMonitorInfoA(MonitorFromWindow(GetParent(h),MONITOR_DEFAULTTONEAREST),&m))return 0;
    RECT r=m.rcWork;
    int width=r.right-r.left,height=r.bottom-r.top;
    int cx=edRulePx(u,960),cy=edRulePx(u,720);
    if(cx>width)cx=width;
    if(cy>height)cy=height;
    MoveWindow(h,r.left+(width-cx)/2,r.top+(height-cy)/2,cx,cy,TRUE);
    edRulesLayout(h,u);
    HWND source=GetDlgItem(h,ER_SOURCE);
    if(!edRulesLoad(source,u->doc->now.mis))return 0;
    edRulesJump(source,u->line);
    InvalidateRect(GetDlgItem(h,ER_NUMBERS),NULL,FALSE);
    return 1;
}

static INT_PTR CALLBACK edRulesProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    EdRulesUI *u=(EdRulesUI *)GetWindowLongPtrW(h,DWLP_USER);
    if(msg==WM_INITDIALOG){
        u=(EdRulesUI *)lp;
        SetWindowLongPtrW(h,DWLP_USER,lp);
        if(!edRulesInit(h,u)){EndDialog(h,-1);return TRUE;}
        if(u->ready)PostMessageW(h,ER_READY,0,0);
        return FALSE;
    }
    if(!u)return FALSE;
    HWND edit=GetDlgItem(h,ER_SOURCE);
    switch(msg){
    case ER_READY:
        if(u->ready){void (*fn)(HWND)=u->ready;u->ready=NULL;fn(h);}
        return TRUE;
    case WM_GETMINMAXINFO:{
        MINMAXINFO *m=(MINMAXINFO *)lp;
        m->ptMinTrackSize.x=edRulePx(u,664);
        m->ptMinTrackSize.y=edRulePx(u,432);
        return TRUE;
    }
    case WM_DPICHANGED:{
        RECT *r=(RECT *)lp;
        edRulesFonts(h,u,HIWORD(wp));
        MoveWindow(h,r->left,r->top,r->right-r->left,r->bottom-r->top,TRUE);
        edRulesLayout(h,u);
        return TRUE;
    }
    case WM_SIZE:
        if(u->dpi && wp!=SIZE_MINIMIZED)edRulesLayout(h,u);
        return TRUE;
    case WM_DRAWITEM:
        if(wp!=ER_NUMBERS || !edit)return FALSE;
        edRulesNumbers(edit,(DRAWITEMSTRUCT *)lp);
        return TRUE;
    case WM_CLOSE:EndDialog(h,0);return TRUE;
    case WM_COMMAND:{
        int id=LOWORD(wp),code=HIWORD(wp);
        if(id==IDCANCEL){EndDialog(h,0);return TRUE;}
        if(id==IDOK){
            char error[160]={0};
            if(edRulesApply(edit,u,error))EndDialog(h,1);
            else{
                int line=edRulesErrorLine(error);
                SetDlgItemTextA(h,ER_STATUS,error);
                if(line)edRulesJump(edit,line);
            }
        }else if(id==ER_ADD){
            int n=GetWindowTextLengthW(edit);
            int count=(int)SendMessageW(edit,EM_GETLINECOUNT,0,0);
            int start=(int)SendMessageW(edit,EM_LINEINDEX,count-1,0);
            SendMessageW(edit,EM_SETSEL,n,n);
            SendMessageW(edit,EM_REPLACESEL,TRUE,(LPARAM)(start==n?
                L"when\r\nif start\r\ndo 0 shake 1\r\n":L"\r\nwhen\r\nif start\r\ndo 0 shake 1"));
            edRulesJump(edit,count+(start==n?2:3));
        }else if(id==ER_SOURCE){
            if(code==EN_CHANGE){
                SetDlgItemTextA(h,ER_STATUS,"Apply rules checks the whole mission. Cancel discards your edits.");
                SetDlgItemTextA(h,IDCANCEL,"Cancel");
            }
            if(code==EN_VSCROLL || code==EN_UPDATE || code==EN_CHANGE)
                InvalidateRect(GetDlgItem(h,ER_NUMBERS),NULL,FALSE);
        }else return FALSE;
        return TRUE;
    }
    }
    return FALSE;
}

/* The callback runs once in the modal loop. Edit ER_SOURCE, invoke IDOK,
   inspect ER_STATUS on rejection, then retry or send IDCANCEL. */
static int edRulesRun(HWND parent,EdDoc *d,int event,void (*ready)(HWND)){
    /* Base levels have an empty MIS. Bonus files must be nonempty. */
    if(!d || !d->now.mis || !*d->now.mis)return 0;
    EdRulesUI u={.doc=d,.serial=d->now.serial,.ready=ready,
                 .line=edRulesLine(d,event)};
    union {DWORD align;struct {DLGTEMPLATE t;WORD menu,cls,title;} dlg;} box={0};
    box.dlg.t.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_MAXIMIZEBOX|DS_MODALFRAME;
    box.dlg.t.cx=440;
    box.dlg.t.cy=300;
    INT_PTR result=DialogBoxIndirectParamW(GetModuleHandleA(NULL),&box.dlg.t,parent,edRulesProc,(LPARAM)&u);
    if(u.font)DeleteObject(u.font);
    if(u.mono)DeleteObject(u.mono);
    if(result==-1)MessageBoxA(parent,"Windows could not open the mission source.","Mission rules",MB_ICONERROR);
    return result==1;
}

static int edRules(HWND parent,EdDoc *d,int event){
    return edRulesRun(parent,d,event,NULL);
}
#endif
#endif
