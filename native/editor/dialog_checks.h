#ifndef ED_DIALOG_CHECKS_H
#define ED_DIALOG_CHECKS_H

extern void editorDialogPicture(HWND dialog,const char *name);

/* These callbacks run synchronously on the --test-editor UI thread. */
enum { ED_CHECK_SCRIPT,ED_CHECK_LINK,ED_CHECK_RULE,ED_CHECK_TALK };
typedef struct {
    EdDoc *doc;
    HWND parent,dialog;
    int which,apply,ready,confirmed,warning;
    int actor,script,step,arg,value,item;
    int kind,slot,target;
    int line,column;
    size_t digit;
    char replacement;
} EdDialogCheck;
static EdDialogCheck *edChecking;

/* The script editor uses a real Yes/No message box. Answer only that
   owned prompt. Dismiss and flag any OK-only errors, including startup
   failures before a ready callback can run. */
static LRESULT CALLBACK edCheckPopup(int code,WPARAM wp,LPARAM lp){
    EdDialogCheck *c=edChecking;
    if(code==HCBT_ACTIVATE && c){
        HWND h=(HWND)wp,owner=GetWindow(h,GW_OWNER);
        char cls[32];
        if(GetClassNameA(h,cls,sizeof cls) && !strcmp(cls,"#32770")){
            int button=0;
            if(c->dialog && owner==c->dialog && c->which==ED_CHECK_SCRIPT && c->apply &&
               GetDlgItem(h,IDYES) && GetDlgItem(h,IDNO)){
                c->confirmed++;
                button=IDYES;
            }else if((owner==c->parent || (c->dialog && owner==c->dialog)) &&
                     GetDlgItem(h,IDOK) && !GetDlgItem(h,IDCANCEL)){
                c->warning=1;
                button=IDOK;
            }
            if(button)PostMessageA(h,WM_COMMAND,MAKEWPARAM(button,BN_CLICKED),(LPARAM)GetDlgItem(h,button));
        }
    }
    return CallNextHookEx(NULL,code,wp,lp);
}

static int edCheckFindScript(EdDialogCheck *c){
    EdVersion *v=&c->doc->now;
    for(int a=0;a<edCount(v,0x14c);a++){
        int script=edSpawn(v,a)[64];
        EdStep *rows;
        int n=edStepsRead(v->lvl,v->size,script,&rows);
        for(int i=0;i<n;i++)for(int j=rows[i].count-1;j>=0;j--){
            if(!(rows[i].editable&(1u<<j)))continue;
            int arg=edScriptItemArg(rows+i);
            if(c->item ? (arg!=0 || j!=0) : arg>=0)continue;
            int old=rows[i].args[j];
            c->actor=a;c->script=script;c->step=i;c->arg=j;
            c->value=old+(old<rows[i].high[j]?1:-1);
            free(rows);
            return 1;
        }
        free(rows);
    }
    return 0;
}

static int edCheckFindLink(EdDialogCheck *c){
    EdVersion *v=&c->doc->now;
    /* Only occupied slots. Prefer a trigger or emitter with a different
       live target, then an on-death actor or a route with several points. */
    const int kinds[]={ED_TRIGGER_LINK,ED_SOUND_LINK,ED_DEATH,ED_POINT_LINK,ED_OTHER};
    for(size_t k=0;k<sizeof kinds/sizeof *kinds;k++){
        int kind=kinds[k];
        for(int a=0;a<edCount(v,0x14c);a++){
            edLinkDialog link={.doc=c->doc,.actor=a,.kind=kind};
            int limit=edLinkLimit(&link);
            for(int i=0;i<edLinkCount(kind);i++){
                int old=edGetLink(edSpawn(v,a),kind,i);
                if(old<0 || old>=limit || (!old && kind!=ED_DEATH))continue;
                int id=(kind==ED_TRIGGER_LINK || kind==ED_SOUND_LINK);
                for(;id<limit;id++){
                    if(id==old || (kind==ED_DEATH && id==a))continue;
                    if(kind==ED_OTHER){
                        const uint8_t *from=edSpawn(v,old),*to=edSpawn(v,id);
                        if(id==a || from[65]!=to[65] || from[4]!=to[4] ||
                           ((edWord(from)^edWord(to))&0x2000))continue;
                    }
                    break;
                }
                if(id==limit)continue;
                c->actor=a;c->kind=kind;c->slot=i;c->target=id;
                return 1;
            }
        }
    }
    return 0;
}

/* Use a token's column, not its file offset, in the CRLF edit control.
   Try another delay if this change would violate an ending constraint. */
static int edCheckFindRule(EdDialogCheck *c,EdVersion *copy){
    EdDoc *d=c->doc;
    const char *p=copy->mis,*last;
    size_t left=strlen(p),len=left;
    for(int line=0;left;line++){
        EdEventSpan s=edEventLine(&p,&left),t[13];
        int n=edEventTokens(s,t,&last);
        if(n<3 || !edEventIs(t[0],"do") || edEventLocked(t,n))continue;
        const char *digit=t[1].p+t[1].n-1;
        if(*digit<'0' || *digit>'9')continue;
        c->digit=digit-copy->mis;
        c->replacement=*digit=='0'?'1':'0';
        copy->mis[c->digit]=c->replacement;
        char reason[160];
        int ok=edValidateMis(copy->mis,len,copy->lvl,copy->size,d->terrain.materials,
                             d->terrain.movers,d->name,reason);
        copy->mis[c->digit]=d->now.mis[c->digit];
        if(ok){c->line=line;c->column=(int)(digit-s.p);return 1;}
    }
    return 0;
}

static int edCheckChoose(HWND h,int id,int value){
    HWND list=GetDlgItem(h,id);
    int count=(int)SendMessageA(list,LB_GETCOUNT,0,0);
    for(int i=0;i<count;i++){
        if(SendMessageA(list,LB_GETITEMDATA,i,0)!=value)continue;
        if(SendMessageA(list,LB_SETCURSEL,i,0)!=i)return 0;
        SendMessageA(h,WM_COMMAND,MAKEWPARAM(id,LBN_SELCHANGE),(LPARAM)list);
        return 1;
    }
    return 0;
}

/* The ready hook keeps decoded samples in memory, never on the speakers. */
static int edCheckPreview(EdConversation *u,int button,int line){
    int speech;
    char text[256];
    if(!edLine(&u->doc->now,line,&speech,text,sizeof text))return 0;
    SendDlgItemMessageA(u->win,button,BM_CLICK,0,0);
    return u->playing==button && u->recording==speech && !editorRecordingDone();
}

/* TC-14's first question: inspect the branch that asks about the viceroy,
   then swap its line with the gas question. Use the real list notifications
   so filtering cannot accidentally turn a row number into a script ID. */
static int edCheckConversation(HWND h,EdDialogCheck *c){
    EdConversation *u=(EdConversation *)GetWindowLongPtrA(h,DWLP_USER);
    if(!u || u->index<0 || u->script!=12 || u->talks[u->index].step!=53 ||
       u->values[0]!=72 || u->values[1]!=0 || u->values[2]!=1 || u->values[3]!=2 ||
       u->slot!=1 || u->follow<0 || u->talks[u->follow].text!=68)return 0;
    SendDlgItemMessageA(h,ET_FOLLOW,BM_CLICK,0,0);
    if(u->index<0 || u->talks[u->index].step!=67 || u->values[0]!=68)return 0;
    SetDlgItemTextA(h,ET_FIND,"12:53 ");
    if(u->index<0 || u->talks[u->index].step!=53 || u->slot!=1 ||
       SendDlgItemMessageA(h,ET_QUESTIONS,LB_GETCOUNT,0,0)!=1)return 0;
    SetDlgItemTextA(h,ET_FIND,"");
    if(!editorRecordingDone() || !editorRecordingPlay(-1,1) || !editorRecordingPlay(2624,1))return 0;
    int hasAudio=GetFileAttributesA(audioSourcePath())!=INVALID_FILE_ATTRIBUTES;
    if(hasAudio){
        if(!edCheckChoose(h,ET_REPLIES,0) || !edCheckPreview(u,ET_DRAFT_PLAY,72) ||
           !edCheckChoose(h,ET_REPLIES,1) || !editorRecordingDone() ||
           !edCheckPreview(u,ET_DRAFT_PLAY,0) || !edCheckChoose(h,ET_LINES,1) ||
           !edCheckPreview(u,ET_LINE_PLAY,1))return 0;
        SendDlgItemMessageA(h,ET_LINE_PLAY,BM_CLICK,0,0);
        if(u->playing || !editorRecordingDone() || !edCheckPreview(u,ET_LINE_PLAY,1))return 0;
    }else{
        SendDlgItemMessageA(h,ET_DRAFT_PLAY,BM_CLICK,0,0);
        char info[160];
        GetDlgItemTextA(h,ET_INFO,info,sizeof info);
        if(u->playing || !editorRecordingDone() || !strstr(info,"audio files"))return 0;
    }
    if(edTalkDirty(u) || IsWindowEnabled(GetDlgItem(h,IDOK)))return 0;
    SetDlgItemTextA(h,ET_SEARCH,"#99999999");
    if(u->playing || !editorRecordingDone() || IsWindowEnabled(GetDlgItem(h,ET_LINE_PLAY)))return 0;
    SetDlgItemTextA(h,ET_SEARCH,"");
    for(int pass=0;pass<2;pass++){
        if(!edCheckChoose(h,ET_LINES,1) || !IsWindowEnabled(GetDlgItem(h,ET_ASSIGN)))return 0;
        SendDlgItemMessageA(h,ET_ASSIGN,BM_CLICK,0,0);
        if(!edTalkDirty(u) || u->values[1]!=1 || u->values[2]!=0 ||
           u->values[3]!=2 || IsWindowEnabled(GetDlgItem(h,ET_QUESTIONS)) ||
           edTalkSelected(h,ET_QUESTIONS)!=-1)return 0;
        if(hasAudio && (!edCheckPreview(u,ET_DRAFT_PLAY,1) || u->follow<0 ||
                        u->talks[u->follow].text!=68))return 0;
        if(hasAudio && pass && c->apply)SendDlgItemMessageA(h,ET_DRAFT_PLAY,BM_CLICK,0,0);
        if(!pass){
            SendDlgItemMessageA(h,ET_RESET,BM_CLICK,0,0);
            if(edTalkDirty(u) || u->values[1]!=0 || u->values[2]!=1 ||
               edTalkSelected(h,ET_QUESTIONS)!=u->index)return 0;
        }
    }
    return c->doc->now.serial==u->serial;
}
static int edCheckEdit(HWND h,EdDialogCheck *c){
    if(c->which==ED_CHECK_SCRIPT && c->item){
        EdStep s;
        const EdVersion *v=&c->doc->now;
        if(!edStepRead(v->lvl,v->size,c->script,c->step,&s) || !itemName(s.args[0]))return 0;
        HWND box=GetDlgItem(h,ES_ITEM);
        SetDlgItemTextA(h,ES_FILTER,itemName(s.args[0]));
        // The ready message can run before DialogBox shows its window.
        // Check the child styles in this hidden fixture, as for Platforms.
        if(!edCheckChoose(h,ES_STEPS,c->step) || !(GetWindowLongA(box,GWL_STYLE)&WS_VISIBLE) ||
           (GetWindowLongA(GetDlgItem(h,ES_ARG),GWL_STYLE)&WS_VISIBLE) || !IsWindowEnabled(box) ||
           SendMessageA(box,CB_GETCOUNT,0,0)!=ITEM_COUNT){
            fprintf(stderr,"Missing inventory selector for script %d step %d flag %d\n",
                    c->script,c->step,s.args[0]);
            return 0;
        }
        for(int pass=0;pass<2;pass++){
            int at=c->value-ITEM_FIRST_FLAG;
            if(SendMessageA(box,CB_GETCURSEL,0,0)!=s.args[0]-ITEM_FIRST_FLAG ||
               SendMessageA(box,CB_SETCURSEL,at,0)!=at)return 0;
            SendMessageA(h,WM_COMMAND,MAKEWPARAM(ES_ITEM,CBN_SELCHANGE),(LPARAM)box);
            if(!IsWindowEnabled(GetDlgItem(h,IDOK)) || IsWindowEnabled(GetDlgItem(h,ES_FILTER)) ||
               SendDlgItemMessageA(h,ES_STEPS,LB_GETCURSEL,0,0)!=LB_ERR)return 0;
            if(!pass){
                SendDlgItemMessageA(h,ES_RESET,BM_CLICK,0,0);
                if(SendDlgItemMessageA(h,ES_STEPS,LB_GETCURSEL,0,0)==LB_ERR)return 0;
            }
        }
    }else if(c->which==ED_CHECK_SCRIPT){
        if(!edCheckChoose(h,ES_STEPS,c->step))return 0;
        HWND field=GetDlgItem(h,ES_ARG+c->arg);
        if(!field || (GetWindowLongA(field,GWL_STYLE)&ES_READONLY))return 0;
        if(!SetDlgItemInt(h,ES_ARG+c->arg,c->value,TRUE))return 0;
    }else if(c->which==ED_CHECK_LINK){
        HWND kind=GetDlgItem(h,ED_LINK_KIND);
        if(SendMessageA(kind,CB_SETCURSEL,c->kind,0)!=c->kind)return 0;
        SendMessageA(h,WM_COMMAND,MAKEWPARAM(ED_LINK_KIND,CBN_SELCHANGE),(LPARAM)kind);
        if(!edCheckChoose(h,ED_LINK_SLOTS,c->slot) ||
           edLinkSelection(h)!=edGetLink(edSpawn(&c->doc->now,c->actor),c->kind,c->slot) ||
           !edCheckChoose(h,ED_LINK_TARGETS,c->target))return 0;
    }else if(c->which==ED_CHECK_TALK){
        if(!edCheckConversation(h,c))return 0;
    }else{
        HWND source=GetDlgItem(h,ER_SOURCE);
        LRESULT start=SendMessageW(source,EM_LINEINDEX,c->line,0);
        if(!source || start<0)return 0;
        WCHAR text[]={c->replacement,0};
        SendMessageW(source,EM_SETSEL,start+c->column,start+c->column+1);
        SendMessageW(source,EM_REPLACESEL,TRUE,(LPARAM)text);
        SendMessageW(source,EM_SCROLLCARET,0,0);
        if(!SendMessageW(source,EM_CANUNDO,0,0))return 0;
    }
    return IsWindowEnabled(GetDlgItem(h,IDOK));
}

static const char *const edCheckNames[]={"scripts","links","rules","dialogue"};
static void edCheckReady(HWND h){
    EdDialogCheck *c=edChecking;
    c->dialog=h;
    if(!edCheckEdit(h,c)){EndDialog(h,0);return;}
    c->ready=1;
    if(c->apply)editorDialogPicture(h,c->item?"inventory":edCheckNames[c->which]);
    unsigned serial=c->doc->now.serial;
    int id=c->apply?IDOK:IDCANCEL;
    SendMessageA(h,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),(LPARAM)GetDlgItem(h,id));
    c->dialog=NULL;
    if(!c->apply)PostMessageA(h,WM_CLOSE,0,0);
    /* A rejected Apply leaves the modal loop running. */
    if(c->apply && serial==c->doc->now.serial)EndDialog(h,0);
}

static int edCheckOriginal(const EdVersion *v,const EdVersion *copy){
    return v->serial==copy->serial && v->size==copy->size &&
           !memcmp(v->lvl,copy->lvl,v->size) && !strcmp(v->mis,copy->mis);
}

static int edCheckChanged(EdDialogCheck *c,EdVersion *copy){
    EdVersion *v=&c->doc->now;
    if(v->size!=copy->size)return 0;
    if(c->which==ED_CHECK_RULE){
        char old=copy->mis[c->digit];
        copy->mis[c->digit]=c->replacement;
        int ok=!strcmp(v->mis,copy->mis) && !memcmp(v->lvl,copy->lvl,v->size);
        copy->mis[c->digit]=old;
        return ok;
    }
    if(strcmp(v->mis,copy->mis))return 0;
    if(c->which==ED_CHECK_TALK){
        uint8_t *p=copy->lvl+edOffset(copy,32,12)+12;
        edPutShort(p+4*54+2,1);edPutShort(p+4*57+2,0);
        int exact=!memcmp(v->lvl,copy->lvl,v->size);
        edPutShort(p+4*54+2,0);edPutShort(p+4*57+2,1);
        return exact;
    }
    if(c->which==ED_CHECK_LINK)
        return edGetLink(edSpawn(v,c->actor),c->kind,c->slot)==c->target;
    EdStep s;
    return c->confirmed==1 && edStepRead(v->lvl,v->size,c->script,c->step,&s) &&
           s.args[c->arg]==c->value;
}

static int edCheckOneDialog(EdDialogCheck *c,EdVersion *copy,char error[160]){
    EdDoc *d=c->doc;
    int cursor=d->cursor,total=d->total;
    unsigned last=d->last;
    const char *name=edCheckNames[c->which];
    for(c->apply=0;c->apply<=1;c->apply++){
        int result;
        c->ready=0;
        if(c->which==ED_CHECK_SCRIPT)result=edScriptsRun(c->parent,d,c->actor,edCheckReady);
        else if(c->which==ED_CHECK_LINK){
            EdRef follow;
            edLinkTestHook=edCheckReady;
            result=edLinks(c->parent,d,c->actor,&follow);
            edLinkTestHook=NULL;
        }else if(c->which==ED_CHECK_TALK){
            result=edConversations(c->parent,d,12,edCheckReady);
            if(!editorRecordingDone())return edFail(error,"Dialogue left a recording open.");
        }
        else result=edRulesRun(c->parent,d,-1,edCheckReady);
        if(!c->ready || c->warning)return edFail(error,"%s: control edit failed or unexpected warning.",name);
        if(!c->apply && (result || d->cursor!=cursor || d->total!=total || d->last!=last ||
                         !edCheckOriginal(&d->now,copy)))
            return edFail(error,"%s: Cancel changed the document or history.",name);
        if(c->apply && (result!=1 || d->cursor!=cursor+1 || d->total!=d->cursor ||
                        d->last!=last+1 || d->now.serial!=d->last || !edCheckChanged(c,copy)))
            return edFail(error,"%s: expected one revision with the requested change.",name);
    }
    if(!edHistory(d,1,error))return 0;
    return (d->cursor==cursor && edCheckOriginal(&d->now,copy)) ||
           edFail(error,"%s: Undo did not restore the original level and mission.",name);
}

static int edCheckDialogs(HWND parent,EdDoc *doc,char error[160]){
    if(!doc || !doc->now.mis || doc->cursor>=ED_HISTORY ||
       edChecking || edLinkTestHook)return edFail(error,"Dialog checks require an idle test document.");
    EdVersion copy;
    if(!edRecordsValid(&doc->now,error) || !edDraft(doc,&copy,error))return 0;
    EdDialogCheck check={.doc=doc,.parent=parent};
    HHOOK hook=SetWindowsHookExA(WH_CBT,edCheckPopup,NULL,GetCurrentThreadId());
    if(!hook){edVersionFree(&copy);return edFail(error,"Cannot install the test dialog hook.");}
    edChecking=&check;
    int ok=1;
    for(int i=ED_CHECK_SCRIPT;i<=ED_CHECK_TALK && ok;i++){
        if((i==ED_CHECK_RULE)!=!!*copy.mis)continue;
        check.which=i;
        int found=i==ED_CHECK_SCRIPT?edCheckFindScript(&check):
                  i==ED_CHECK_LINK?edCheckFindLink(&check):i==ED_CHECK_RULE?edCheckFindRule(&check,&copy):1;
        ok=found?edCheckOneDialog(&check,&copy,error):
                 edFail(error,"%s: no editable test case found.",edCheckNames[i]);
    }
    if(ok && !*copy.mis){
        check=(EdDialogCheck){.doc=doc,.parent=parent,.which=ED_CHECK_SCRIPT,.item=1};
        ok=edCheckFindScript(&check)?edCheckOneDialog(&check,&copy,error):
           edFail(error,"No inventory step found for the item picker.");
    }
    edChecking=NULL;
    UnhookWindowsHookEx(hook);
    edVersionFree(&copy);
    return ok;
}
#endif
