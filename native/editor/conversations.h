#ifndef ED_CONVERSATIONS_H
#define ED_CONVERSATIONS_H

#include "dialogue.h"

/* Keep one draft for the entire question, including all replies. A swap
   must never create an intermediate duplicate in the running document. */
enum {
    ET_FIND_LABEL=4600, ET_FIND, ET_QUESTIONS, ET_SCOPE, ET_REPLIES, ET_DETAIL,
    ET_FOLLOW, ET_INFO, ET_SEARCH_LABEL, ET_SEARCH, ET_LINES, ET_PREVIEW,
    ET_ASSIGN, ET_RESET, ET_COUNT, ET_DRAFT_PLAY, ET_LINE_PLAY, ET_READY=WM_APP+435
};
typedef struct {
    EdDoc *doc;
    EdTalk *talks;
    EdStep *steps;
    HWND win;
    int dpi,count,index,script,nsteps,slot,follow,home,values[10],filling;
    int playing,recording,lockedRow;
    unsigned serial;
    void (*ready)(HWND);
} EdConversation;

static int edTalkPx(const EdConversation *u,int x){return MulDiv(x,u->dpi,96);}
static void edTalkLayout(EdConversation *u){
    RECT r;
    GetClientRect(u->win,&r);
    int w=MulDiv(r.right,96,u->dpi),h=MulDiv(r.bottom,96,u->dpi);
    int x=12+w/3,rw=w-x-12,y=174+(h-565)/5;
    int detail=102+(h-565)/6,library=y+detail+44;
#define PLACE_TALK(id,a,b,c,d) MoveWindow(GetDlgItem(u->win,id),edTalkPx(u,a),edTalkPx(u,b), \
                                          edTalkPx(u,c),edTalkPx(u,d),TRUE)
    PLACE_TALK(ET_FIND_LABEL,12,12,105,23);
    PLACE_TALK(ET_FIND,118,9,x-130,25);
    PLACE_TALK(ET_QUESTIONS,12,41,x-24,h-115);
    PLACE_TALK(ET_COUNT,12,h-68,x-24,27);
    PLACE_TALK(ET_SCOPE,x,12,rw-143,23);
    PLACE_TALK(ET_DRAFT_PLAY,x+rw-132,7,132,28);
    PLACE_TALK(ET_REPLIES,x,41,rw,y-48);
    PLACE_TALK(ET_DETAIL,x,y,rw,detail);
    PLACE_TALK(ET_FOLLOW,x+rw-132,y+detail+7,132,28);
    PLACE_TALK(ET_SEARCH_LABEL,x,y+detail+11,93,23);
    PLACE_TALK(ET_SEARCH,x+95,y+detail+8,rw-239,25);
    PLACE_TALK(ET_LINES,x,library,rw,h-library-134);
    PLACE_TALK(ET_PREVIEW,x,h-128,rw-254,70);
    PLACE_TALK(ET_LINE_PLAY,x+rw-243,h-123,100,28);
    PLACE_TALK(ET_ASSIGN,x+rw-132,h-123,132,28);
    PLACE_TALK(ET_RESET,x+rw-132,h-89,132,28);
    PLACE_TALK(ET_INFO,12,h-42,w-309,36);
    PLACE_TALK(IDOK,w-282,h-42,165,30);
    PLACE_TALK(IDCANCEL,w-110,h-42,98,30);
#undef PLACE_TALK
}
static int edTalkSelected(HWND w,int id){
    HWND list=GetDlgItem(w,id);
    int row=(int)SendMessageA(list,LB_GETCURSEL,0,0);
    return row<0?-1:(int)SendMessageA(list,LB_GETITEMDATA,row,0);
}
static int edTalkMatch(const char *s,const char *filter){
    size_t n=strlen(filter);
    if(!n)return 1;
    for(;*s;s++)if(!_strnicmp(s,filter,n))return 1;
    return 0;
}
static int edTalkValue(const EdTalk *t,int slot){
    return slot?t->replies[slot-1].text:t->text;
}
static int edTalkDirty(EdConversation *u){
    if(u->index<0)return 0;
    const EdTalk *t=u->talks+u->index;
    for(int j=0;j<=t->count;j++)if(u->values[j]!=edTalkValue(t,j))return 1;
    return 0;
}
static int edTalkRecording(EdConversation *u,int button){
    int line=button==ET_LINE_PLAY?edTalkSelected(u->win,ET_LINES):
             u->index>=0 && u->slot>=0?u->values[u->slot]:-1;
    int speech;
    char text[2];
    return line>=0 && edLine(&u->doc->now,line,&speech,text,sizeof text)?speech:-1;
}
static void edTalkPlayLabels(EdConversation *u){
    HWND w=u->win;
    const char *role=u->slot==0?"&Play prompt":"&Play reply";
    SetDlgItemTextA(w,ET_DRAFT_PLAY,u->playing==ET_DRAFT_PLAY?"Sto&p":role);
    SetDlgItemTextA(w,ET_LINE_PLAY,u->playing==ET_LINE_PLAY?"Stop &line":"Play &line");
    EnableWindow(GetDlgItem(w,ET_DRAFT_PLAY),u->index>=0 && u->slot>=0);
    EnableWindow(GetDlgItem(w,ET_LINE_PLAY),edTalkSelected(w,ET_LINES)>=0);
}
static void edTalkStop(EdConversation *u){
    KillTimer(u->win,ET_DRAFT_PLAY);
    u->playing=0;
    if(!editorRecordingStop())
        SetDlgItemTextA(u->win,ET_INFO,"Windows could not stop the recording. Try again.");
    edTalkPlayLabels(u);
}
static void edTalkButtons(EdConversation *u){
    HWND w=u->win;
    int dirty=edTalkDirty(u),id=edTalkSelected(w,ET_LINES),slot=u->slot;
    int edit=u->index>=0 && slot>=0 && id>=0 && id!=u->values[slot],swap=0;
    char line[256],text[384]="";
    if(edit){
        const EdTalk *t=u->talks+u->index;
        for(int j=0;j<=t->count;j++)if(u->values[j]==id){
            if(!slot || !j)edit=0;
            else swap=j;
        }
    }
    int speech;
    if(id>=0 && edLine(&u->doc->now,id,&speech,line,sizeof line))
        snprintf(text,sizeof text,"Line #%d, recording %d\r\n%s",id,speech,line);
    SetDlgItemTextA(w,ET_PREVIEW,id<0?"No matching lines.":text);
    SetDlgItemTextA(w,ET_ASSIGN,swap?"S&wap replies":slot==0?"&Use as prompt":"&Use as reply");
    EnableWindow(GetDlgItem(w,ET_ASSIGN),edit);
    EnableWindow(GetDlgItem(w,ET_RESET),dirty);
    EnableWindow(GetDlgItem(w,ET_FIND),!dirty);
    edLockList(GetDlgItem(w,ET_QUESTIONS),dirty,&u->lockedRow);
    EnableWindow(GetDlgItem(w,ET_FOLLOW),!dirty && u->follow>=0);
    EnableWindow(GetDlgItem(w,IDOK),dirty);
    SetDlgItemTextA(w,IDCANCEL,dirty?"Cancel":"Close");
    SetDlgItemTextA(w,ET_INFO,dirty?
        "Only the lines change. Each reply keeps its script steps. Apply changes this conversation for every actor using its script.":
        "Select a prompt or reply, then choose a recorded line below. Search conversations by words in either the prompt or its replies.");
    if(u->playing && edTalkRecording(u,u->playing)!=u->recording)edTalkStop(u);
    else edTalkPlayLabels(u);
}
static void edTalkPlay(EdConversation *u,int button){
    edTalkButtons(u);
    if(u->playing==button){edTalkStop(u);return;}
    int speech=edTalkRecording(u,button);
    const char *error=editorRecordingPlay(speech,u->ready!=NULL);
    if(!error && !SetTimer(u->win,ET_DRAFT_PLAY,80,NULL))
        error="Windows could not start the preview timer. Try again.";
    if(error){
        edTalkStop(u);
        SetDlgItemTextA(u->win,ET_INFO,error);
        return;
    }
    u->playing=button;
    u->recording=speech;
    edTalkPlayLabels(u);
}
static void edTalkListBegin(HWND list){
    SendMessageA(list,WM_SETREDRAW,FALSE,0);
    SendMessageA(list,LB_RESETCONTENT,0,0);
    SendMessageA(list,LB_SETHORIZONTALEXTENT,0,0);
}
static void edTalkListEnd(HWND list,int row){
    SendMessageA(list,LB_SETCURSEL,row,0);
    SendMessageA(list,WM_SETREDRAW,TRUE,0);
    InvalidateRect(list,NULL,TRUE);
}
static void edTalkLibrary(EdConversation *u){
    HWND list=GetDlgItem(u->win,ET_LINES);
    char filter[128],text[320],line[256];
    GetDlgItemTextA(u->win,ET_SEARCH,filter,sizeof filter);
    int select=0;
    edTalkListBegin(list);
    for(int id=0;id<edCount(&u->doc->now,8);id++){
        if(!edLine(&u->doc->now,id,NULL,line,sizeof line) || !*line)continue;
        snprintf(text,sizeof text,"#%d    %s",id,line);
        if(!edTalkMatch(text,filter))continue;
        int row=edListRow(list,text,id);
        if(row<0){EndDialog(u->win,-1);return;}
        if(u->slot>=0 && u->index>=0 && u->values[u->slot]==id)select=row;
    }
    edTalkListEnd(list,select);
    edTalkButtons(u);
}

/* A frequent pattern is CHOOSE v, CHOICE n, TALK, then SET v and END
   for each reply. Link to the matching case of the *same* switch only.
   The script can still gate entry next frame. For other control flow
   show the actual instructions and leave the follow button disabled. */
static int edTalkNext(const EdConversation *u,const EdTalk *t,int dest){
    const EdStep *s=u->steps;
    if(dest<0 || dest+1>=u->nsteps || s[dest].op!=12 || s[dest+1].op!=10)return -1;
    int variable=s[dest].args[0],value=s[dest].args[1];
    if(variable<0 || variable>=5)return -1;
    for(int i=t->step-2;i>0;i--){
        if(s[i].op==1)break;
        if(s[i].op!=16 || s[i].args[0]!=variable)continue;
        int hit=0,match=-1;
        for(int j=i+1;j>=0 && j<u->nsteps && s[j].op==17;j=s[j].target){
            if(j+1==t->step)hit=1;
            if(s[j].args[0]==value && match<0)match=j+1;
        }
        if(!hit)continue;
        for(int k=0;k<u->count;k++)
            if(u->talks[k].script==t->script && u->talks[k].step==match)return k;
        return -1;
    }
    return -1;
}
static void edTalkDetail(EdConversation *u){
    HWND w=u->win;
    int slot=u->slot=edTalkSelected(w,ET_REPLIES);
    u->follow=-1;
    char detail[1536]="",line[256];
    if(u->index>=0 && slot>=0){
        const EdTalk *t=u->talks+u->index;
        int speech,id=u->values[slot];
        if(!edLine(&u->doc->now,id,&speech,line,sizeof line)){EndDialog(w,-1);return;}
        snprintf(detail,sizeof detail,"Line #%d, recording %d: %s\r\n",id,speech,line);
        int dest=slot?t->replies[slot-1].then:t->fallback;
        size_t n=strlen(detail);
        if(!slot){
            EdStep *s=u->steps+t->step;
            snprintf(detail+n,sizeof detail-n,"Camera %d, animation %d. If the conversation cannot start: ",
                     s->args[0],s->args[1]);
        }else snprintf(detail+n,sizeof detail-n,"On choosing reply %d: ",slot);
        if(dest<0)strcat(detail,"stop for this frame.");
        for(int i=dest;i>=0 && i<u->nsteps && i<dest+8;i++){
            const EdStep *s=u->steps+i;
            n=strlen(detail);
            if(n+180>=sizeof detail)break;
            snprintf(detail+n,sizeof detail-n,"%s%d  %s",i==dest?"":"  /  ",i,
                     s->op==58?"End conversation":s->name);
            for(int j=0;j<s->count;j++){
                n=strlen(detail);
                snprintf(detail+n,sizeof detail-n," %d",s->args[j]);
            }
            if(s->question){
                n=strlen(detail);
                if(s->target<0)snprintf(detail+n,sizeof detail-n," (else stop)");
                else snprintf(detail+n,sizeof detail-n," (else step %d)",s->target);
                break;
            }
            if(s->op==10 || s->op==9)break;
        }
        if(slot)u->follow=edTalkNext(u,t,dest);
        if(u->follow>=0){
            const EdTalk *to=u->talks+u->follow;
            edLine(&u->doc->now,to->text,NULL,line,sizeof line);
            n=strlen(detail);
            snprintf(detail+n,sizeof detail-n,"\r\nMatching prompt at step %d: %s",to->step,line);
        }
    }
    SetDlgItemTextA(w,ET_DETAIL,detail);
    edTalkButtons(u);
}
static void edTalkShow(EdConversation *u,int reset){
    HWND w=u->win,list=GetDlgItem(w,ET_REPLIES);
    const EdVersion *v=&u->doc->now;
    int slot=0;
    edTalkListBegin(list);
    if(u->index>=0){
        const EdTalk *t=u->talks+u->index;
        if(u->script!=t->script){
            free(u->steps);
            u->nsteps=edStepsRead(v->lvl,v->size,t->script,&u->steps);
            if(!u->nsteps){EndDialog(w,-1);return;}
            u->script=t->script;
        }
        char scope[256],line[256],row[384];
        int actors=0,first=-1;
        for(int i=0;i<edCount(v,0x14c);i++)if(edSpawn(v,i)[64]==t->script){
            if(!actors)first=i;
            actors++;
        }
        snprintf(scope,sizeof scope,"Script %d, step %d    |    %d %s    |    ",t->script,t->step,
                 t->count,t->count==1?"reply":"replies");
        size_t n=strlen(scope);
        if(!actors)strcat(scope,"No starting actor");
        else{
            snprintf(scope+n,sizeof scope-n,"Actor %d: %.55s",first,edModel(v,first));
            if(actors>1)snprintf(scope+strlen(scope),sizeof scope-strlen(scope)," and %d more",actors-1);
        }
        SetDlgItemTextA(w,ET_SCOPE,scope);
        for(int j=0;j<=t->count;j++){
            if(reset)u->values[j]=edTalkValue(t,j);
            int id=u->values[j];
            if(!edLine(v,id,NULL,line,sizeof line)){EndDialog(w,-1);return;}
            char role[24]="Prompt";
            if(j)snprintf(role,sizeof role,"Reply %d",j);
            snprintf(row,sizeof row,"%s%s    #%d    %s",id!=edTalkValue(t,j)?"* ":"",role,id,line);
            if(edListRow(list,row,j)<0){EndDialog(w,-1);return;}
        }
        slot=reset?!!t->count:u->slot;
    }else SetDlgItemTextA(w,ET_SCOPE,"No matching conversations.");
    edTalkListEnd(list,slot);
    edTalkDetail(u);
}
static void edTalkFilter(EdConversation *u,int wanted){
    HWND list=GetDlgItem(u->win,ET_QUESTIONS);
    char filter[128],line[256],label[350];
    GetDlgItemTextA(u->win,ET_FIND,filter,sizeof filter);
    edTalkListBegin(list);
    int selected=0,count=0;
    for(int i=0;i<u->count;i++){
        EdTalk *t=u->talks+i;
        edLine(&u->doc->now,t->text,NULL,line,sizeof line);
        snprintf(label,sizeof label,"%d:%d   #%d   %s",t->script,t->step,t->text,line);
        int hit=edTalkMatch(label,filter);
        for(int j=0;j<t->count && !hit;j++){
            char reply[280];
            edLine(&u->doc->now,t->replies[j].text,NULL,line,sizeof line);
            snprintf(reply,sizeof reply,"#%d   %s",t->replies[j].text,line);
            hit=edTalkMatch(reply,filter);
        }
        if(!hit)continue;
        int row=edListRow(list,label,i);
        if(row<0){EndDialog(u->win,-1);return;}
        if(i==wanted)selected=row;
        count++;
    }
    edTalkListEnd(list,selected);
    snprintf(label,sizeof label,"%d of %d prompts   |   Script : step",count,u->count);
    SetDlgItemTextA(u->win,ET_COUNT,label);
    u->index=edTalkSelected(u->win,ET_QUESTIONS);
    edTalkShow(u,1);
}
static int edTalkControls(EdConversation *u){
    HWND w=u->win;
    HFONT font=(HFONT)SendMessageA(w,WM_GETFONT,0,0);
    DWORD list=WS_TABSTOP|WS_VSCROLL|WS_HSCROLL|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT;
    DWORD read=WS_TABSTOP|ES_MULTILINE|ES_READONLY|WS_VSCROLL;
    const struct {int id;const char *cls,*name;DWORD style;} fields[]={
        {ET_FIND_LABEL,"STATIC","&Find dialogue",0},
        {ET_FIND,"EDIT","",WS_TABSTOP|ES_AUTOHSCROLL},
        {ET_QUESTIONS,"LISTBOX","",list},{ET_COUNT,"STATIC","",SS_NOPREFIX},
        {ET_SCOPE,"STATIC","",SS_NOPREFIX|SS_ENDELLIPSIS},
        {ET_REPLIES,"LISTBOX","",list},{ET_DETAIL,"EDIT","",read},
        {ET_DRAFT_PLAY,"BUTTON","",WS_TABSTOP},
        {ET_FOLLOW,"BUTTON","&Follow reply",WS_TABSTOP},
        {ET_SEARCH_LABEL,"STATIC","&Find a line",0},
        {ET_SEARCH,"EDIT","",WS_TABSTOP|ES_AUTOHSCROLL},
        {ET_LINES,"LISTBOX","",list},{ET_PREVIEW,"EDIT","",read},
        {ET_LINE_PLAY,"BUTTON","",WS_TABSTOP},
        {ET_ASSIGN,"BUTTON","Use line",WS_TABSTOP},{ET_RESET,"BUTTON","&Reset",WS_TABSTOP},
        {ET_INFO,"STATIC","",SS_NOPREFIX},{IDOK,"BUTTON","&Apply dialogue",WS_TABSTOP|BS_DEFPUSHBUTTON},
        {IDCANCEL,"BUTTON","Close",WS_TABSTOP}
    };
    char title[96];snprintf(title,sizeof title,"%s - Dialogue",u->doc->name);
    SetWindowTextA(w,title);
    for(unsigned i=0;i<sizeof fields/sizeof *fields;i++){
        DWORD edge=*fields[i].cls=='E' || *fields[i].cls=='L'?WS_EX_CLIENTEDGE:0;
        HWND h=edPropsChild(w,font,fields[i].id,fields[i].cls,WS_VISIBLE|fields[i].style,edge);
        if(!h)return 0;
        if(*fields[i].name)SetWindowTextA(h,fields[i].name);
    }
    SendDlgItemMessageA(w,ET_FIND,EM_SETLIMITTEXT,127,0);
    SendDlgItemMessageA(w,ET_SEARCH,EM_SETLIMITTEXT,127,0);
    SendMessageA(w,DM_SETDEFID,IDOK,0);
    edTalkFilter(u,u->home);
    edTalkLibrary(u);
    return 1;
}
static INT_PTR CALLBACK edConversationProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    EdConversation *u=(EdConversation *)GetWindowLongPtrA(w,DWLP_USER);
    if(msg==WM_INITDIALOG){
        u=(EdConversation *)lp;
        u->win=w;
        SetWindowLongPtrA(w,DWLP_USER,lp);
        u->filling=1;
        if(!edTalkControls(u)){EndDialog(w,-1);return TRUE;}
        MONITORINFO m={.cbSize=sizeof m};
        GetMonitorInfoA(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&m);
        RECT r=m.rcWork;
        int width=r.right-r.left,height=r.bottom-r.top;
        int cx=min(width,edTalkPx(u,1060)),cy=min(height,edTalkPx(u,730));
        MoveWindow(w,r.left+(width-cx)/2,r.top+(height-cy)/2,cx,cy,TRUE);
        edTalkLayout(u);
        u->filling=0;
        SetFocus(GetDlgItem(w,ET_REPLIES));
        if(u->ready)PostMessageA(w,ET_READY,0,0);
        return FALSE;
    }
    if(!u)return FALSE;
    if(msg==WM_GETMINMAXINFO){
        ((MINMAXINFO*)lp)->ptMinTrackSize=(POINT){edTalkPx(u,800),edTalkPx(u,555)};
        return TRUE;
    }
    if(msg==WM_SIZE && wp!=SIZE_MINIMIZED){edTalkLayout(u);return TRUE;}
    if(msg==ET_READY && u->ready){u->ready(w);return TRUE;}
    if(msg==WM_TIMER && wp==ET_DRAFT_PLAY){
        if(u->playing && editorRecordingDone())edTalkStop(u);
        return TRUE;
    }
    if(msg==WM_DESTROY){KillTimer(w,ET_DRAFT_PLAY);editorRecordingStop();return FALSE;}
    if(msg==WM_CLOSE){EndDialog(w,0);return TRUE;}
    if(msg!=WM_COMMAND || u->filling)return FALSE;
    int id=LOWORD(wp),code=HIWORD(wp);
    if(id==IDCANCEL){EndDialog(w,0);return TRUE;}
    if(!IsWindowEnabled(GetDlgItem(w,id)))return FALSE;
    if((id==ET_DRAFT_PLAY || id==ET_LINE_PLAY) && code==BN_CLICKED)edTalkPlay(u,id);
    else if(id==ET_FIND && code==EN_CHANGE)edTalkFilter(u,u->index);
    else if(id==ET_QUESTIONS && code==LBN_SELCHANGE){
        u->index=edTalkSelected(w,id);
        edTalkShow(u,1);
    }else if(id==ET_REPLIES && code==LBN_SELCHANGE)edTalkDetail(u);
    else if(id==ET_SEARCH && code==EN_CHANGE)edTalkLibrary(u);
    else if(id==ET_LINES && code==LBN_SELCHANGE)edTalkButtons(u);
    else if(id==ET_FOLLOW && u->follow>=0){
        int next=u->follow;
        u->filling=1;SetDlgItemTextA(w,ET_FIND,"");u->filling=0;
        edTalkFilter(u,next);SetFocus(GetDlgItem(w,ET_REPLIES));
    }else if(id==ET_RESET)edTalkShow(u,1);
    else if((id==ET_ASSIGN || (id==ET_LINES && code==LBN_DBLCLK)) && u->index>=0 && u->slot>=0){
        int line=edTalkSelected(w,ET_LINES);
        if(line<0 || !IsWindowEnabled(GetDlgItem(w,ET_ASSIGN)))return TRUE;
        EdTalk *t=u->talks+u->index;
        for(int j=1;j<=t->count;j++)if(u->values[j]==line)u->values[j]=u->values[u->slot];
        u->values[u->slot]=line;
        edTalkShow(u,0);SetFocus(GetDlgItem(w,ET_REPLIES));
    }else if(id==IDOK && edTalkDirty(u)){
        char error[160]={0};
        if(u->serial!=u->doc->now.serial)edFail(error,"This level has changed. Reopen Dialogue.");
        else if(edTalkSet(u->doc,u->talks+u->index,u->values[0],u->values+1,error)){
            EndDialog(w,1);return TRUE;
        }
        MessageBoxA(w,error,"Cannot apply dialogue",MB_ICONWARNING);
    }else return FALSE;
    return TRUE;
}
static int edConversations(HWND parent,EdDoc *doc,int actor,void (*ready)(HWND)){
    EdConversation u={.doc=doc,.index=-1,.script=-1,.slot=-1,.follow=-1,.home=-1,
                      .serial=doc->now.serial,.ready=ready};
    char error[160]={0};
    int result=0;
    const uint8_t *spawn=edSpawn(&doc->now,actor);
    for(int i=0;i<edCount(&doc->now,32);i++){
        EdTalk *list;
        int n=edTalks(&doc->now,i,&list,error);
        if(n<0)goto done;
        if(!n)continue;
        EdTalk *all=realloc(u.talks,(size_t)(u.count+n)*sizeof *all);
        if(!all){free(list);edFail(error,"Not enough memory for this level's dialogue.");goto done;}
        u.talks=all;
        if(spawn && i==spawn[64])u.home=u.count;
        memcpy(all+u.count,list,(size_t)n*sizeof *all);
        u.count+=n;free(list);
    }
    if(!u.count){edFail(error,"This level has no scripted conversations with player replies.");goto done;}
    HDC dc=GetDC(parent);
    u.dpi=GetDeviceCaps(dc,LOGPIXELSY);ReleaseDC(parent,dc);
    if(!u.dpi)u.dpi=96;
    static const struct {
        DLGTEMPLATE dlg;
        WORD menu,cls,title,points;
        WCHAR face[9];
    } box __attribute__((aligned(4)))={
        {WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_MAXIMIZEBOX|
         DS_MODALFRAME|DS_CENTER|DS_SETFONT,0,0,0,0,510,335},
        0,0,0,10,L"Segoe UI"
    };
    result=(int)DialogBoxIndirectParamA(GetModuleHandleA(NULL),&box.dlg,parent,edConversationProc,(LPARAM)&u);
    if(result<0)edFail(error,"Windows could not open the level's dialogue.");
done:
    editorRecordingStop();
    free(u.steps);free(u.talks);
    if(*error)MessageBoxA(parent,error,"Dialogue",MB_ICONINFORMATION);
    return result==1;
}
#endif
