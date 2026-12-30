#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <limits.h>
#include <string.h>
#undef near
#undef far
#include "api.h"
#include "storage.h"
#include "actor_info.h"
#include "browser.h"
#include "mesh.h"
#include "pick.h"
#include "guides.h"
#include "viewport.h"
#include "properties.h"
#include "links.h"
#include "conversations.h"
#include "scripts.h"
#include "rules.h"
#include "mechanism_dialog.h"
#include "motion_dialog.h"
#include "item_dialog.h"

/* The normal loader takes ownership of the validated, unrelocated LVL.
   Keep exactly the MIS handle checked against the receipt until missionLoad. */
int editorPlayData(const char *base,int original,unsigned char **data,unsigned *size,
                   FILE **script,EdTextures *extra,char error[160]){
    EdFiles files;
    EdDoc d={0};
    if(!edOpen(&files,&d,base,original,script,error))return 0;
    if(!edGunTextures(&files,&d.now,extra,error)){
        if(*script){fclose(*script);*script=NULL;}
        edDocumentFree(&d);
        return 0;
    }
    *data=d.now.lvl;*size=(unsigned)d.now.size;
    d.now.lvl=NULL;
    edDocumentFree(&d);
    return 1;
}

enum {
    EC_LEVEL=101,EC_SAVE,EC_PLAY,EC_UNDO,EC_REDO,EC_RULES,EC_HELP,
    EC_TYPE,EC_FIND_LABEL,EC_FIND,EC_LIST,EC_COUNT,
    EC_FOCUS,EC_TOP,EC_GRID_LABEL,EC_GRID,EC_THROUGH,EC_CLIP,EC_Z,EC_CANVAS,
    EC_APPLY,EC_RESET,EC_WHOLE,EC_LINKS,EC_SCRIPT,EC_CLONE,EC_ADD,
    EC_COPY,EC_PASTE,EC_CLEAR,EC_DETAILS,EC_HINT,EC_STATUS,EC_DIALOGUE,
    EC_SWITCHES,EC_MOTION,EC_GUN,EC_ITEMS
};
enum { ED_ORBIT=1,ED_PAN,ED_TRANSLATE };
static const int edGrids[]={1,8,16,32,64,128,256};
typedef struct {
    HWND win,canvas;
    HDC dc;
    HGLRC gl;
    HFONT font;
    HANDLE play;
    EdDoc doc;
    EdFiles files;
    EdMesh mesh;
    EdProperties props;
    EdBrowser browser;
    EdViewport view;
    int dpi,ready,testing,failed,closing,mouse,x,y,changing,donor;
    int placingGun,previewKinds;
    EdItemChoice pendingItem;
    unsigned donorWord;
    DWORD moved;
} EdWindow;

static int edPx(const EdWindow *u,int units){return MulDiv(units,u->dpi,96);}
static HWND edControl(EdWindow *u,int id){return GetDlgItem(u->win,id);}
static int edMarked(EdWindow *u,int id){return IsDlgButtonChecked(u->win,id)==BST_CHECKED;}
static void edText(EdWindow *u,int id,const char *s){SetDlgItemTextA(u->win,id,s);}
static void edEnable(EdWindow *u,int id,int on){EnableWindow(edControl(u,id),on);}
static void edShow(EdWindow *u,int id,int on){ShowWindow(edControl(u,id),on?SW_SHOWNA:SW_HIDE);}
static void edRedraw(EdWindow *u){InvalidateRect(u->canvas,NULL,FALSE);}
static void edStatus(EdWindow *u,const char *s){edText(u,EC_STATUS,s);}
static int edProblem(EdWindow *u,const char *s){
    if(!s || !*s)s="Windows could not complete that change.";
    edStatus(u,s);
    fprintf(stderr,"Map editor: %s\n",s);
    if(u->testing)u->failed=1;
    else MessageBoxA(u->win,s,"Map editor",MB_ICONWARNING);
    return 0;
}
static int edAddControl(EdWindow *u,int id,const char *cls,const char *text,DWORD style,DWORD ex){
    HWND h=edPropsChild(u->win,u->font,id,cls,WS_VISIBLE|style,ex);
    return h && (!*text || SetWindowTextA(h,text));
}
static int edControls(EdWindow *u){
    static const struct {int id;const char *text;} buttons[]={
        {EC_SAVE,"Save copy"},{EC_PLAY,"Playtest (F5)"},{EC_UNDO,"Undo"},{EC_REDO,"Redo"},
        {EC_DIALOGUE,"Dialogue..."},{EC_RULES,"Mission rules..."},{EC_HELP,"Controls"},
        {EC_SWITCHES,"Switches..."},{EC_MOTION,"Platforms..."},{EC_ITEMS,"Items..."},{EC_GUN,"Place mounted gun"},
        {EC_FOCUS,"Focus"},{EC_TOP,"Overhead"},
        {EC_APPLY,"Apply"},{EC_RESET,"Reset"},{EC_LINKS,"Links..."},{EC_SCRIPT,"Script..."},
        {EC_CLONE,"Duplicate actor"},{EC_ADD,"Add point"},
        {EC_COPY,"Copy block"},{EC_PASTE,"Paste block"},{EC_CLEAR,"Clear block"}
    };
    static const struct {int id;const char *text;} checks[]={
        {EC_WHOLE,"Move the whole route"},{EC_THROUGH,"Through walls"},{EC_CLIP,"Cut at Z"}
    };
    static const struct {int id;const char *text;} labels[]={
        {EC_FIND_LABEL,"Find"},{EC_GRID_LABEL,"Grid"},{EC_COUNT,""},{EC_DETAILS,""},
        {EC_HINT,"Right drag: orbit     Middle: pan     Wheel: zoom     WASD: fly     Q/E: down/up"},
        {EC_STATUS,""}
    };
    const int combos[]={EC_LEVEL,EC_TYPE,EC_GRID};
    for(unsigned i=0;i<sizeof combos/sizeof *combos;i++)
        if(!edAddControl(u,combos[i],"COMBOBOX","",WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,0))return 0;
    for(unsigned i=0;i<sizeof buttons/sizeof *buttons;i++)
        if(!edAddControl(u,buttons[i].id,"BUTTON",buttons[i].text,WS_TABSTOP|BS_PUSHBUTTON,0))return 0;
    for(unsigned i=0;i<sizeof checks/sizeof *checks;i++)
        if(!edAddControl(u,checks[i].id,"BUTTON",checks[i].text,WS_TABSTOP|BS_AUTOCHECKBOX,0))return 0;
    for(unsigned i=0;i<sizeof labels/sizeof *labels;i++){
        DWORD style=SS_NOPREFIX|(labels[i].id==EC_DETAILS?SS_LEFT:SS_CENTERIMAGE|SS_ENDELLIPSIS);
        if(!edAddControl(u,labels[i].id,"STATIC",labels[i].text,style,0))return 0;
    }
    if(!edAddControl(u,EC_FIND,"EDIT","",WS_TABSTOP|ES_AUTOHSCROLL,WS_EX_CLIENTEDGE) ||
       !edAddControl(u,EC_Z,"EDIT","",WS_TABSTOP|ES_AUTOHSCROLL,WS_EX_CLIENTEDGE) ||
       !edAddControl(u,EC_LIST,"LISTBOX","",WS_TABSTOP|WS_VSCROLL|WS_HSCROLL|
                     LBS_NOTIFY|LBS_NOINTEGRALHEIGHT|LBS_USETABSTOPS,WS_EX_CLIENTEDGE) ||
       !edPropsInit(&u->props,u->win,u->font))return 0;
    u->browser=(EdBrowser){edControl(u,EC_LIST),edControl(u,EC_FIND),edControl(u,EC_TYPE)};
    if(!edBrowserInit(&u->browser))return 0;
    SendMessageA(u->browser.list,LB_SETHORIZONTALEXTENT,edPx(u,430),0);
    SendDlgItemMessageA(u->win,EC_Z,EM_SETLIMITTEXT,10,0);
    CheckDlgButton(u->win,EC_WHOLE,BST_CHECKED);
    for(unsigned i=0;i<sizeof edGrids/sizeof *edGrids;i++){
        char text[16];snprintf(text,sizeof text,"%d",edGrids[i]);
        if(SendDlgItemMessageA(u->win,EC_GRID,CB_ADDSTRING,0,(LPARAM)text)!=(int)i)return 0;
    }
    SendDlgItemMessageA(u->win,EC_GRID,CB_SETCURSEL,0,0);
    u->canvas=CreateWindowExA(0,"LevelCanvas","",WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_CLIPSIBLINGS,
                              0,0,1,1,u->win,(HMENU)EC_CANVAS,GetModuleHandleA(NULL),u);
    return u->canvas!=NULL;
}

static void edLayout(EdWindow *u){
    if(!u->ready || IsIconic(u->win))return;
    RECT r;GetClientRect(u->win,&r);
    int w=MulDiv(r.right,96,u->dpi),h=MulDiv(r.bottom,96,u->dpi);
    int side=min(290,max(214,w/5)),right=min(285,max(230,w/5));
    int a=side+16,b=w-8-right,canvas=b-8-a;
    int top=45,bottom=h-54,propHeight=min(438,h-221);
#define PLACE(id,x,y,width,height) MoveWindow(edControl(u,id),edPx(u,x),edPx(u,y),edPx(u,width),edPx(u,height),TRUE)
    PLACE(EC_LEVEL,8,10,w-674,460);
    PLACE(EC_SAVE,w-658,7,93,29);
    PLACE(EC_PLAY,w-560,7,103,29);
    PLACE(EC_UNDO,w-445,7,66,29);
    PLACE(EC_REDO,w-375,7,66,29);
    PLACE(EC_DIALOGUE,w-300,7,94,29);
    PLACE(EC_RULES,w-202,7,112,29);
    PLACE(EC_HELP,w-86,7,78,29);
    PLACE(EC_TYPE,8,top,side,320);
    PLACE(EC_FIND_LABEL,8,top+29,32,24);
    PLACE(EC_FIND,42,top+29,side-34,24);
    int tools=bottom-34*(1+!!u->mesh.custom+!u->files.original),left=(side-6)/2;
    PLACE(EC_LIST,8,top+60,side,tools-top-60);
    PLACE(EC_SWITCHES,8,tools+5,left,28);
    PLACE(EC_MOTION,14+left,tools+5,side-left-6,28);
    PLACE(EC_ITEMS,8,tools+39,side,28);
    PLACE(EC_GUN,8,bottom-29,side,28);
    PLACE(EC_COUNT,8,bottom,side,26);
    PLACE(EC_FOCUS,a,top,60,26);
    PLACE(EC_TOP,a+64,top,82,26);
    PLACE(EC_GRID_LABEL,a+155,top,33,26);
    PLACE(EC_GRID,a+188,top+2,57,240);
    PLACE(EC_THROUGH,a+256,top,111,26);
    PLACE(EC_CLIP,a+canvas-147,top,73,26);
    PLACE(EC_Z,a+canvas-75,top+1,75,24);
    PLACE(EC_CANVAS,a,top+33,canvas,bottom-top-33);
    PLACE(EC_HINT,a,bottom,canvas,26);
    edPropsLayout(&u->props,edPx(u,b),edPx(u,top-5),edPx(u,right),edPx(u,propHeight),u->dpi);
    int y=top+30+MulDiv(propHeight-30,u->props.count,ED_MAX_FIELDS);
    int half=(right-6)/2;
    PLACE(EC_APPLY,b,y,half,28);PLACE(EC_RESET,b+half+6,y,half,28);
    PLACE(EC_WHOLE,b,y+34,right,24);
    PLACE(EC_LINKS,b,y+64,half,28);PLACE(EC_SCRIPT,b+half+6,y+64,half,28);
    PLACE(EC_CLONE,b,y+98,half,28);PLACE(EC_ADD,b+half+6,y+98,half,28);
    PLACE(EC_COPY,b,y,half,28);PLACE(EC_PASTE,b+half+6,y,half,28);
    PLACE(EC_CLEAR,b,y+34,right,28);
    int type=u->doc.now.selected.type;
    int text=y+(type==ED_BLOCK?74:type==ED_ACTOR || type==ED_WAY?136:u->props.count?40:4);
    PLACE(EC_DETAILS,b,text,right,max(0,h-28-text));
    PLACE(EC_STATUS,8,h-27,w-16,24);
#undef PLACE
}

static const char *edLevelAt(int index){
    if(index<0)return NULL;
    return index<campaignCount?campaignLevels[index]:customLevelName(customIdAt(index-campaignCount));
}
static void edMenuLevels(EdWindow *u){
    const EdFiles *f=&u->files;
    HWND list=edControl(u,EC_LEVEL);
    SendMessageA(list,CB_RESETCONTENT,0,0);
    for(int i=0;i<campaignCount+customCount;i++){
        int id=customIdAt(i-campaignCount);
        char name[112];
        if(id>0 && customMapId(id)==1){
            int j=0;
            while(j<armyCount && battleIds[j]!=id)j++;
            snprintf(name,sizeof name,"Bonus: %s: %s",levelNames[campaignCount],armyOptions[j]);
        }else snprintf(name,sizeof name,"%s: %s",id?"Bonus":"Base",levelNames[i]);
        SendMessageA(list,CB_ADDSTRING,0,(LPARAM)name);
        if(!_stricmp(edLevelAt(i),f->name))SendMessageA(list,CB_SETCURSEL,i,0);
    }
}
static void edButtons(EdWindow *u){
    EdDoc *d=&u->doc;
    int dirty=edPropsDirty(&u->props);
    char title[128];
    snprintf(title,sizeof title,"%s%s %s - Map editor",dirty || d->saved!=d->now.serial?"*":"",
             u->files.original?"Base":"Bonus",d->name);
    SetWindowTextA(u->win,title);
    edEnable(u,EC_APPLY,dirty);edEnable(u,EC_RESET,dirty);
    edEnable(u,EC_UNDO,d->cursor>0);edEnable(u,EC_REDO,d->cursor<d->total);
    edEnable(u,EC_RULES,!u->files.original);
    edEnable(u,EC_DIALOGUE,edCount(&d->now,8)>0);
    edEnable(u,EC_SWITCHES,d->terrain.movers>0);
    edEnable(u,EC_MOTION,!u->files.original && u->mesh.pieces.triangles>0);
    edShow(u,EC_GUN,u->mesh.custom!=0);
    edShow(u,EC_ITEMS,!u->files.original);
    edEnable(u,EC_ITEMS,!u->files.original && d->now.mis && *d->now.mis);
    edEnable(u,EC_PLAY,!u->play);
}
static void edList(EdWindow *u,int reveal){
    if(u->browser.filling)return;
    if(!edBrowserFill(&u->browser,&u->doc,u->view.type,reveal))
        edProblem(u,"Windows could not list the objects in this level.");
    char text[80];
    int n=u->browser.count;
    if(!n && u->view.type==ED_WAY && !edBrowserCount(&u->doc,ED_WAY))
        strcpy(text,"Select an actor to see its route.");
    else if(!n)strcpy(text,"No matching objects");
    else snprintf(text,sizeof text,"%d %s",n,n==1?"record":"records");
    edText(u,EC_COUNT,text);
}
static void edSelection(EdWindow *u,int reveal){
    EdDoc *d=&u->doc;
    EdRef r=d->now.selected;
    int actor=r.type==ED_ACTOR || r.type==ED_WAY,block=r.type==ED_BLOCK;
    EdItem item;
    if(!edItem(d,r,&item)){
        r=d->now.selected=(EdRef){ED_PLAYER};
        edItem(d,r,&item);actor=block=0;
    }
    if(reveal && (r.type==ED_WAY || r.type==ED_BLOCK || (u->view.type>=0 && u->view.type!=r.type)))
        u->view.type=r.type;
    u->changing=1;
    edList(u,reveal);
    edPropsShow(&u->props,d,r);
    edShow(u,EC_APPLY,u->props.count>0);edShow(u,EC_RESET,u->props.count>0);
    for(int id=EC_WHOLE;id<=EC_ADD;id++)edShow(u,id,actor);
    edEnable(u,EC_WHOLE,r.type==ED_ACTOR);
    for(int id=EC_COPY;id<=EC_CLEAR;id++)edShow(u,id,block);
    edEnable(u,EC_FOCUS,item.location);edEnable(u,EC_TOP,item.location);
    char detail[256]="";
    if(block){
        const EdSlot *s=d->terrain.slot+r.id;
        int copied=u->donor>=0 && u->donor<d->terrain.slots && d->terrain.slot[u->donor].word==u->donorWord;
        edEnable(u,EC_COPY,!!s->word);edEnable(u,EC_PASTE,copied && !s->shared);
        edEnable(u,EC_CLEAR,s->word && !s->shared);
        snprintf(detail,sizeof detail,"X %d    Y %d    Z %d\r\n\r\n%s",s->x,s->y,s->z,
                 s->shared?"Shared geometry. Choose an unshared block to replace it.":
                 copied?"Select the destination block and choose Paste block.":"Copy an existing block to place it in another cell.");
    }else if(actor){
        int points=edShort(edSpawn(&d->now,r.id)+98);
        if(!_stricmp(edModel(&d->now,r.id),"tripod.baf"))
            strcpy(detail,"Mounted gun. Set Facing to aim it. In the game, press E nearby to mount or dismount. Aim with WASD and left-click to fire.");
        else snprintf(detail,sizeof detail,"%d route point%s. %s",points,points==1?"":"s",
                 r.type==ED_WAY?"Point 0 moves the actor's start too.":"Choose the route in the object list to edit its points.");
    }else if(r.type==ED_PLAYER)strcpy(detail,"Moving the start also moves the opening camera by the same distance.");
    else if(r.type==ED_CAMERA && !item.location)strcpy(detail,"This camera follows its target. Its X, Y and Z values are offsets.");
    else if(r.type==ED_EVENT)strcpy(detail,d->events[r.id].shape==4?
        "Open Platforms to add a button or a fall trigger. Open Mission rules to edit existing actions.":
        "Open Mission rules to see this event in context.");
    else if(r.type==ED_MOVER)strcpy(detail,item.count?
        "Return at is the frame when the mover starts its return. Open Switches to find the controls.":
        "Open Switches to find any buttons or floor switches linked to this mover.");
    edText(u,EC_DETAILS,detail);
    edButtons(u);edLayout(u);edRedraw(u);
    u->changing=0;
}
static int edLoadModels(const EdDoc *doc,const EdFiles *f,char error[160]){
    EdTextures extra;
    if(!edGunTextures(f,&doc->now,&extra,error))return 0;
    int ok=editorModelsLoad(doc->now.lvl,doc->now.size,f->art,!f->original,&extra,error);
    free(extra.data);
    return ok;
}
static void edRefresh(EdWindow *u){
    char error[160]={0};
    int kinds=edCount(&u->doc.now,24);
    int ok=edMeshRefresh(&u->mesh,&u->doc,error);
    if(ok && u->previewKinds!=kinds){
        ok=edLoadModels(&u->doc,&u->files,error);
        u->previewKinds=ok?kinds:0;
        if(!ok)editorModelsFree();
    }
    edSelection(u,1);
    if(!ok){edProblem(u,error);return;}
    edStatus(u,u->doc.now.serial==u->doc.saved?"No unsaved changes":"Unsaved changes. Save copy writes only to modding/edited.");
}
static int edApplyFields(EdWindow *u){
    if(!edPropsDirty(&u->props))return 1;
    char error[160];
    if(!edPropsApply(&u->props,&u->doc,edMarked(u,EC_WHOLE),error))return edProblem(u,error);
    edRefresh(u);
    return 1;
}
static int edResolve(EdWindow *u){
    if(!edPropsDirty(&u->props))return 1;
    if(u->testing)return edProblem(u,"Test left an unfinished property edit.");
    int answer=MessageBoxA(u->win,"Apply the changes in Properties?\r\n\r\nNo discards the values you just typed.",
                            "Map editor",MB_YESNOCANCEL|MB_ICONQUESTION);
    if(answer==IDYES)return edApplyFields(u);
    if(answer!=IDNO)return 0;
    edSelection(u,1);
    return 1;
}
static int edPublish(EdWindow *u){
    if(!edApplyFields(u))return 0;
    char error[160],text[160];
    if(!edSave(&u->files,&u->doc,error))return edProblem(u,error);
    edButtons(u);
    snprintf(text,sizeof text,"Saved %s",u->files.dir);
    edStatus(u,text);
    if(*error)edProblem(u,error);
    return 1;
}
static int edLeave(EdWindow *u){
    if(!u->doc.now.lvl || (!edPropsDirty(&u->props) && u->doc.now.serial==u->doc.saved))return 1;
    if(u->testing)return edProblem(u,"Unsaved editor test page.");
    char text[160];
    snprintf(text,sizeof text,"Save your changes to %s %s?\r\n\r\nNo discards all changes since the last save.",
             u->files.original?"Base":"Bonus",u->doc.name);
    int answer=MessageBoxA(u->win,text,"Map editor",MB_YESNOCANCEL|MB_ICONQUESTION);
    return answer==IDNO || (answer==IDYES && edPublish(u));
}
static int edOpenLevel(EdWindow *u,const char *name,int original){
    if(!name || !edLeave(u))return 0;
    EdFiles f;
    EdDoc next={0};
    EdMesh mesh={0};
    char error[160]={0},warning[160]={0};
    HCURSOR cursor=SetCursor(LoadCursor(NULL,IDC_WAIT));
    if(!edOpen(&f,&next,name,original,NULL,error))goto fail;
    strcpy(warning,error);
    if(!edMeshLoad(&mesh,&f,&next,error))goto fail;
    if(!edLoadModels(&next,&f,error)){
        char restore[160];
        if(u->doc.now.lvl && !edLoadModels(&u->doc,&u->files,restore))
            edStatus(u,"Could not reload actor previews. Save any changes and reopen this map.");
        goto fail;
    }
    edMeshFree(&u->mesh);edDocumentFree(&u->doc);
    u->doc=next;u->mesh=mesh;u->files=f;u->donor=-1;
    u->previewKinds=edCount(&next.now,24);
    u->view.ceiling=INT_MAX;u->view.type=-1;u->view.dragging=0;
    CheckDlgButton(u->win,EC_CLIP,BST_UNCHECKED);
    u->changing=1;
    edText(u,EC_FIND,"");edText(u,EC_Z,"");
    edMenuLevels(u);
    edViewFocus(&u->view,&u->doc,0);
    edSelection(u,1);
    SetCursor(cursor);
    char text[240];
    snprintf(text,sizeof text,"%s %s   |   %d terrain triangles   |   %d actors   |   %s",
             original?"Base":"Bonus",name,next.terrain.triangles,edCount(&next.now,0x14c),
             f.exists?f.dir:"Save copy creates a separate level in modding/edited.");
    edStatus(u,text);
    if(*warning)edProblem(u,warning);
    return 1;
fail:
    edMeshFree(&mesh);edDocumentFree(&next);
    SetCursor(cursor);
    return edProblem(u,error);
}

static void edCutAt(EdWindow *u,int z){
    char text[24];
    u->view.ceiling=z;
    CheckDlgButton(u->win,EC_CLIP,z==INT_MAX?BST_UNCHECKED:BST_CHECKED);
    if(z!=INT_MAX){
        snprintf(text,sizeof text,"%d",z);
        edText(u,EC_Z,text);
    }
    edRedraw(u);
}
static void edSetClip(EdWindow *u){
    if(!edMarked(u,EC_CLIP)){edCutAt(u,INT_MAX);return;}
    char text[16];int z;
    GetDlgItemTextA(u->win,EC_Z,text,sizeof text);
    if(!*text)z=(int)fmin(32767,fmax(-32768,u->view.pivot.z+256));
    else if(!edMisNumber(text,-32768,32767,&z)){
        edProblem(u,"Enter a cut height from -32768 to 32767.");
        CheckDlgButton(u->win,EC_CLIP,u->view.ceiling!=INT_MAX?BST_CHECKED:BST_UNCHECKED);
        SetFocus(edControl(u,EC_Z));return;
    }
    edCutAt(u,z);
}
static void edFocus(EdWindow *u,int top){
    EdItem item;
    if(!edItem(&u->doc,u->doc.now.selected,&item) || !item.location){
        edStatus(u,"This record has no fixed position in the level.");return;
    }
    if(item.z>u->view.ceiling)edCutAt(u,INT_MAX);
    edViewFocus(&u->view,&u->doc,top);
    SetFocus(u->canvas);edRedraw(u);
}
static void edStartTest(EdWindow *u){
    if(u->play || u->testing || !edPublish(u))return;
    if(editorPlayStart(u->files.name,u->files.original,&u->play)){
        edProblem(u,"Windows could not start the playtest. Your copy is saved.");return;
    }
    edButtons(u);
    edStatus(u,"Playtest opened in a separate window. Press Esc there to end it.");
}
static void edSelect(EdWindow *u,EdRef ref,int focus){
    u->doc.now.selected=ref;
    edSelection(u,1);
    if(focus)edFocus(u,0);
}
static void edGunMode(EdWindow *u,int placing){
    u->placingGun=placing;
    edText(u,EC_GUN,placing?"Cancel placement":"Place mounted gun");
    edStatus(u,placing?"Click the floor to place a mounted gun. Esc cancels.":"Placement cancelled.");
    SetFocus(u->canvas);
}
static void edItemMode(EdWindow *u,int placing){
    char text[160]="Placement cancelled.";
    if(placing)snprintf(text,sizeof text,"Click the floor to place %s. Esc cancels.",itemName(u->pendingItem.flag));
    else u->pendingItem=(EdItemChoice){0};
    edText(u,EC_ITEMS,placing?"Cancel placement":"Items...");
    edStatus(u,text);
    SetFocus(u->canvas);
}
static void edCommand(EdWindow *u,int id,int code){
    if(!u->ready || u->changing || u->browser.filling || !u->doc.now.lvl)return;
    EdDoc *d=&u->doc;
    EdRef ref=d->now.selected;
    char error[160]={0};
    if(id>=ED_PROP_EDIT && id<ED_PROP_CHECK+ED_MAX_FIELDS){
        if(code==EN_CHANGE || code==BN_CLICKED)edButtons(u);
        return;
    }
    if(u->placingGun && (code==BN_CLICKED || code==CBN_SELCHANGE || code==LBN_SELCHANGE)){
        edGunMode(u,0);
        if(id==EC_GUN)return;
    }
    if(u->pendingItem.flag && (code==BN_CLICKED || code==CBN_SELCHANGE || code==LBN_SELCHANGE)){
        edItemMode(u,0);
        if(id==EC_ITEMS)return;
    }
    if(id==EC_FIND){
        if(code==EN_CHANGE)edList(u,0);
        return;
    }
    if(id==EC_LIST){
        EdRef picked;
        if(code==LBN_DBLCLK)edFocus(u,0);
        else if(code==LBN_SELCHANGE && edBrowserCurrent(&u->browser,&picked)){
            if(edResolve(u))edSelect(u,picked,0);
            else edList(u,1);
        }
        return;
    }
    if(id==EC_LEVEL || id==EC_TYPE || id==EC_GRID){
        if(code!=CBN_SELCHANGE)return;
        int row=(int)SendDlgItemMessageA(u->win,id,CB_GETCURSEL,0,0);
        if(row<0)return;
        if(id==EC_GRID){
            if((unsigned)row<sizeof edGrids/sizeof *edGrids)u->view.grid=edGrids[row];
        }else if(id==EC_TYPE){
            int type=edBrowserType(&u->browser);
            if(!edResolve(u)){edList(u,1);return;}
            u->view.type=type;
            u->changing=1;edText(u,EC_FIND,"");u->changing=0;
            edList(u,0);edRedraw(u);
        }else{
            if(!edOpenLevel(u,edLevelAt(row),row<campaignCount))edMenuLevels(u);
        }
        return;
    }
    if(code!=BN_CLICKED)return;
    switch(id){
    case EC_SAVE:edPublish(u);return;
    case EC_PLAY:edStartTest(u);return;
    case EC_APPLY:edApplyFields(u);return;
    case EC_RESET:edSelection(u,1);return;
    case EC_FOCUS:case EC_TOP:edFocus(u,id==EC_TOP);return;
    case EC_THROUGH:u->view.through=edMarked(u,id);edRedraw(u);return;
    case EC_CLIP:edSetClip(u);return;
    case EC_HELP:
        MessageBoxA(u->win,
            "Click an object to select it. Double-click a row or press F to focus. T looks down from above.\r\n\r\n"
            "Drag with the right mouse button to orbit or the middle button to pan. Scroll to zoom. "
            "Click the view, then fly with WASD. Q lowers the camera and E raises it. Hold Shift to go faster.\r\n\r\n"
            "Drag an arrow to move along X (red), Y (green) or Z (blue). Drag the centre to move across the floor. "
            "Shift-click a surface to place the selection there. Esc cancels a drag.\r\n\r\n"
            "To see another floor, enter a height in Cut at Z and press Enter. Use [ or ] in the view to step by one block. "
            "Through walls lets you select obscured objects.\r\n\r\n"
            "Dialogue lists the level's conversations. Select an actor first to start with their script. "
            "Choose a reply to see what happens next. Press Alt+P to hear the selected prompt or reply, "
            "or Alt+L to hear a library line before assigning it. Press the same keys to stop.\r\n\r\n"
            "Switches links the original buttons and floor plates to moving objects. "
            "On Bonus maps, use Platforms to add button controls and breakaway floors.\r\n\r\n"
            "Choose Items on a Bonus map to place a keycard or quest item and lock a mission button. "
            "Use Mission rules to edit or remove the item or lock.\r\n\r\n"
            "On a Bonus map, choose Place mounted gun and click the floor. Set Facing in Properties.\r\n\r\n"
            "Ctrl+Z undoes an edit and Ctrl+Y redoes it. Ctrl+S saves the copy. "
            "F5 saves and plays it in a separate window. Original levels and game saves stay unchanged.",
            "Map editor controls",MB_OK);
        return;
    }
    if(!edResolve(u))return;
    int ok=0;
    switch(id){
    case EC_UNDO:case EC_REDO:
        ok=edHistory(d,id==EC_UNDO,error);break;
    case EC_SCRIPT:ok=edScripts(u->win,d,ref.id);break;
    case EC_DIALOGUE:
        ok=edConversations(u->win,d,ref.type==ED_ACTOR || ref.type==ED_WAY?ref.id:-1,NULL);
        break;
    case EC_LINKS:{
        EdRef target;
        ok=edLinks(u->win,d,ref.id,&target);
        if(ok==2){edSelect(u,target,1);return;}
        break;
    }
    case EC_RULES:
        ok=edRules(u->win,d,ref.type==ED_EVENT?ref.id:-1);break;
    case EC_SWITCHES:{
        EdRef target;
        ok=edMechanismDialog(u->win,d,&target);
        if(ok==2){edSelect(u,target,1);return;}
        break;
    }
    case EC_MOTION:
        ok=edMotionDialog(u->win,d,ref.type==ED_EVENT && d->events[ref.id].shape==4?ref.id:-1);
        break;
    case EC_GUN:
        if(u->mesh.custom)edGunMode(u,1);
        return;
    case EC_ITEMS:
        if(u->files.original || !d->now.mis || !*d->now.mis)return;
        ok=edItemDialog(u->win,d,&u->pendingItem,error);
        if(ok==1){edItemMode(u,1);return;}
        break;
    case EC_CLONE:case EC_ADD:
        ok=edAppend(d,ref.id,id==EC_ADD,error);break;
    case EC_COPY:
        if(ref.type!=ED_BLOCK)return;
        u->donor=ref.id;u->donorWord=d->terrain.slot[ref.id].word;
        edSelection(u,1);
        edStatus(u,"Block copied. Select a destination in this map and choose Paste block.");
        return;
    case EC_PASTE:case EC_CLEAR:
        if(ref.type!=ED_BLOCK || !IsWindowEnabled(edControl(u,id)))return;
        ok=edBlockChange(d,ref.id,id==EC_PASTE?u->donor:-1,error);
        break;
    default:return;
    }
    if(ok)edRefresh(u);
    else if(*error)edProblem(u,error);
}

static void edCancelDrag(EdWindow *u){
    u->view.dragging=u->mouse=0;
    if(GetCapture()==u->canvas)ReleaseCapture();
    edRedraw(u);
}
static void edPlace(EdWindow *u,EdVec position){
    char error[160];
    if(!edMove(&u->doc,u->doc.now.selected,(int)round(position.x),(int)round(position.y),
               (int)round(position.z),edMarked(u,EC_WHOLE),error))edProblem(u,error);
    else edRefresh(u);
}
static void edDragStart(EdWindow *u,UINT msg,WPARAM key,int x,int y){
    EdViewport *v=&u->view;
    if(u->mouse)return;
    SetFocus(u->canvas);
    if(msg==WM_LBUTTONDOWN){
        if(!edResolve(u))return;
        if(u->placingGun || u->pendingItem.flag){
            EdVec p;
            if(edViewFloor(v,&u->doc,&u->mesh,x,y,&p)!=ED_SNAPPED){
                edStatus(u,"No floor here. Click another surface or press Esc to cancel.");
                return;
            }
            char error[160];
            int px=(int)round(p.x),py=(int)round(p.y),pz=(int)round(p.z);
            if(u->pendingItem.flag){
                if(!edItemApply(&u->doc,u->pendingItem,1,px,py,pz,error)){
                    edProblem(u,error);return;
                }
                edItemMode(u,0);
            }else if(!edInsertGun(&u->files,&u->doc,px,py,pz,error)){
                edProblem(u,error);return;
            }else edGunMode(u,0);
            edRefresh(u);
            return;
        }
        if(key&MK_SHIFT){
            EdVec point;
            int result=edViewSnap(v,&u->doc,&u->mesh,x,y,&point);
            if(result==ED_SNAPPED)edPlace(u,point);
            else if(result==ED_CANNOT_MOVE)edStatus(u,"Select an object with move arrows before you Shift-click.");
            else edStatus(u,"No floor here. Try another surface or change the cut height.");
            return;
        }
        if(!edViewBegin(v,&u->doc,x,y)){
            EdRef ref;
            if(edViewHit(v,&u->doc,&u->mesh,x,y,&ref))edSelect(u,ref,0);
            return;
        }
        u->mouse=ED_TRANSLATE;
    }else u->mouse=msg==WM_RBUTTONDOWN?ED_ORBIT:ED_PAN;
    u->x=x;u->y=y;
    SetCapture(u->canvas);
}
static LRESULT CALLBACK edCanvasProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    EdWindow *u=(EdWindow*)GetWindowLongPtrA(h,GWLP_USERDATA);
    if(msg==WM_NCCREATE){
        u=((CREATESTRUCTA*)l)->lpCreateParams;
        SetWindowLongPtrA(h,GWLP_USERDATA,(LONG_PTR)u);
    }
    if(!u)return DefWindowProcA(h,msg,w,l);
    EdViewport *v=&u->view;
    int x=(short)LOWORD(l),y=(short)HIWORD(l);
    switch(msg){
    case WM_SIZE:
        v->camera.w=LOWORD(l);v->camera.h=HIWORD(l);
        InvalidateRect(h,NULL,FALSE);return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps;BeginPaint(h,&ps);
        if(u->ready && u->gl && v->camera.w && v->camera.h){
            edViewDraw(v,&u->doc,&u->mesh,edMarked(u,EC_WHOLE));
            SwapBuffers(u->dc);
        }
        EndPaint(h,&ps);return 0;
    }
    case WM_GETDLGCODE:return DLGC_WANTARROWS|DLGC_WANTCHARS;
    case WM_CANCELMODE:case WM_CAPTURECHANGED:
        if(u->mouse)edCancelDrag(u);
        return 0;
    case WM_MOUSEWHEEL:
        if(!u->mouse)edViewZoom(v,(short)HIWORD(w)/(double)WHEEL_DELTA);
        edRedraw(u);return 0;
    case WM_RBUTTONDOWN:case WM_LBUTTONDOWN:case WM_MBUTTONDOWN:
        edDragStart(u,msg,w,x,y);return 0;
    case WM_LBUTTONDBLCLK:
        edFocus(u,0);return 0;
    case WM_MOUSEMOVE:
        if(!u->mouse)return 0;
        if(u->mouse==ED_ORBIT)edViewOrbit(v,x-u->x,y-u->y);
        else if(u->mouse==ED_PAN)edViewPan(v,x-u->x,y-u->y);
        else{
            edViewDrag(v,x,y);
            EdVec p=edAdd(v->origin,v->delta);
            char text[128];snprintf(text,sizeof text,"X %.0f     Y %.0f     Z %.0f          Esc cancels this move.",p.x,p.y,p.z);
            edStatus(u,text);
        }
        u->x=x;u->y=y;edRedraw(u);return 0;
    case WM_LBUTTONUP:case WM_RBUTTONUP:case WM_MBUTTONUP:
        if(msg==WM_LBUTTONUP && u->mouse==ED_TRANSLATE){
            edViewDrag(v,x,y);
            EdVec target=edAdd(v->origin,v->delta);
            edCancelDrag(u);
            if(edDot(v->delta,v->delta)>0)edPlace(u,target);
        }else if((msg==WM_RBUTTONUP && u->mouse==ED_ORBIT) ||
                 (msg==WM_MBUTTONUP && u->mouse==ED_PAN))edCancelDrag(u);
        return 0;
    }
    return DefWindowProcA(h,msg,w,l);
}

static int edDown(int key){return (GetKeyState(key)&0x8000)!=0;}
static void edTimer(EdWindow *u){
    DWORD now=GetTickCount(),elapsed=now-u->moved;
    u->moved=now;
    if(u->play && WaitForSingleObject(u->play,0)==WAIT_OBJECT_0){
        DWORD code=1;GetExitCodeProcess(u->play,&code);
        CloseHandle(u->play);u->play=NULL;
        edButtons(u);
        edStatus(u,code?"Playtest stopped with an error. Your copy is saved.":"Playtest closed.");
    }
    if(GetFocus()!=u->canvas || GetForegroundWindow()!=u->win || edDown(VK_CONTROL) || u->view.dragging)return;
    int right=edDown('D')-edDown('A'),forward=edDown('W')-edDown('S'),vertical=edDown('E')-edDown('Q');
    int turn=edDown(VK_RIGHT)-edDown(VK_LEFT),tilt=edDown(VK_UP)-edDown(VK_DOWN);
    if(right || forward || vertical || turn || tilt){
        double dt=.001*min(elapsed,80),speed=dt*(edDown(VK_SHIFT)?4200:950);
        if(turn || tilt)edViewOrbit(&u->view,turn*dt*260,tilt*dt*260);
        edViewFly(&u->view,right*speed,forward*speed,vertical*speed);
        edRedraw(u);
    }
}
static int edHotkey(EdWindow *u,MSG *msg){
    if(msg->message!=WM_KEYDOWN)return 0;
    int key=(int)msg->wParam,id=0;
    if(u->mouse){
        if(key==VK_ESCAPE)edCancelDrag(u);
        return 1;
    }
    if(u->placingGun && key==VK_ESCAPE){edGunMode(u,0);return 1;}
    if(u->pendingItem.flag && key==VK_ESCAPE){edItemMode(u,0);return 1;}
    int field=GetDlgCtrlID(msg->hwnd);
    int edit=field>=ED_PROP_EDIT && field<ED_PROP_EDIT+ED_MAX_FIELDS;
    if(edDown(VK_CONTROL)){
        if(key=='S')id=EC_SAVE;
        if(!edit && field!=EC_FIND && field!=EC_Z){
            if(key=='Z')id=EC_UNDO;
            if(key=='Y')id=EC_REDO;
        }
    }else if(key==VK_F5)id=EC_PLAY;
    else if(key==VK_F1)id=EC_HELP;
    else if(key==VK_RETURN && edit)id=EC_APPLY;
    else if(key==VK_RETURN && field==EC_Z){
        CheckDlgButton(u->win,EC_CLIP,BST_CHECKED);edSetClip(u);return 1;
    }else if(key==VK_RETURN && field==EC_LIST)id=EC_FOCUS;
    else if(msg->hwnd==u->canvas){
        if(key=='F')id=EC_FOCUS;
        if(key=='T')id=EC_TOP;
        if(key==VK_OEM_4 || key==VK_OEM_6){
            int z=u->view.ceiling==INT_MAX?(int)fmin(32767,fmax(-32768,u->view.pivot.z+256)):u->view.ceiling;
            edCutAt(u,min(32767,max(-32768,z+(key==VK_OEM_4?-256:256))));
            return 1;
        }
    }
    if(!id)return 0;
    if(!(msg->lParam&(1L<<30)) && IsWindowEnabled(edControl(u,id)))edCommand(u,id,BN_CLICKED);
    return 1;
}
static LRESULT CALLBACK edWindowProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    EdWindow *u=(EdWindow*)GetWindowLongPtrA(h,GWLP_USERDATA);
    if(msg==WM_NCCREATE){
        u=((CREATESTRUCTA*)l)->lpCreateParams;
        u->win=h;SetWindowLongPtrA(h,GWLP_USERDATA,(LONG_PTR)u);
    }
    if(!u)return DefWindowProcA(h,msg,w,l);
    switch(msg){
    case WM_GETMINMAXINFO:{
        MINMAXINFO *m=(MINMAXINFO*)l;
        m->ptMinTrackSize=(POINT){edPx(u,1040),edPx(u,650)};return 0;
    }
    case WM_SIZE:edLayout(u);return 0;
    case WM_COMMAND:
        if(LOWORD(w)==IDCANCEL){if(u->mouse)edCancelDrag(u);else SetFocus(u->canvas);return 0;}
        edCommand(u,LOWORD(w),HIWORD(w));return 0;
    case WM_TIMER:if(u->ready)edTimer(u);return 0;
    case WM_CLOSE:
        if(u->mouse)edCancelDrag(u);
        if(edLeave(u))u->closing=1;
        return 0;
    }
    return DefWindowProcA(h,msg,w,l);
}

#include "pictures.h"
#include "storage_checks.h"
#include "property_checks.h"
#include "dialog_checks.h"
#include "ui_checks.h"
#include "mechanism_checks.h"
#include "motion_checks.h"
#include "tripod_checks.h"
#include "item_checks.h"

static int edRunChecks(EdWindow *u){
    char error[160]={0};
    if(!edCheckStorage(error))return edProblem(u,error);
    int n=campaignCount+customCount;
    printf("Editor storage: %d levels passed\n",n);
    // Never open a user's edited copy for an automated interaction.
    snprintf(edTestRoot,sizeof edTestRoot,"native/build/ui-%lu-%lu",GetCurrentProcessId(),GetTickCount());
    if(!CreateDirectoryA(edTestRoot,NULL))return edProblem(u,"Cannot isolate the editor checks.");
    int ok=1;
    for(int i=0;i<n && ok;i++){
        const char *name=edLevelAt(i);
        HWND list=edControl(u,EC_LEVEL);
        if(!i){
            if(!edOpenLevel(u,name,1)){ok=0;break;}
        }else{
            SendMessageA(list,CB_SETCURSEL,i,0);
            edInputNotify(u,EC_LEVEL,CBN_SELCHANGE);
        }
        if(u->failed || SendMessageA(list,CB_GETCOUNT,0,0)!=n ||
           SendMessageA(list,CB_GETCURSEL,0,0)!=i || strcmp(u->files.name,name) ||
           u->files.original!=(i<campaignCount) || !!*u->doc.now.mis!=(i>=campaignCount) ||
           !!IsWindowEnabled(edControl(u,EC_RULES))!=(i>=campaignCount)){
            ok=edFail(error,"Wrong editor selection or mission mode for %s.",name);break;
        }
        edViewDraw(&u->view,&u->doc,&u->mesh,edMarked(u,EC_WHOLE));
        if(!u->mesh.total || glGetError()!=GL_NO_ERROR){
            ok=edFail(error,"3D preview failed for %s.",name);break;
        }
        if(i==0 || i==8 || i==campaignCount || !strcmp(name,"CANYON")){
            const char *label=i==0?"base":i==8?"city":i==campaignCount?"battle":"canyon";
            if(!edPicture(u->win,u->canvas,label)){ok=edFail(error,"Capture failed for %s.",name);break;}
        }
        printf("Editor %s %s: %u triangles, %d objects\n",u->files.original?"Base":"Bonus",
               name,u->mesh.total/3,u->browser.count);
        if(i==0){
            ok=edCheckInput(u,error) && edCheckProperties(&u->props,&u->doc,error) &&
               edCheckDialogs(u->win,&u->doc,error) && edMechanismChecks(u->win,&u->doc,error);
            if(ok)puts("Editor input, properties, scripts, links, dialogue and undo passed");
            if(ok)puts("Editor switches: follow, shared links, pressure plate and undo passed");
        }
        if(!strcmp(name,"CANYON")){
            ok=edMotionChecks(u->win,&u->doc,error) && edGunChecks(u,error);
            if(ok)puts("Editor platform motion, breakaway triggers and mounted guns passed");
            if(ok)ok=edItemChecks(u,error);
            if(ok)puts("Editor item placement, button locks and undo passed");
            if(ok)ok=edCheckProperties(&u->props,&u->doc,error) && edCheckDialogs(u->win,&u->doc,error);
            if(ok)puts("Editor Bonus mission properties, rules and undo passed");
        }
        if(u->failed || edPictureFailed)ok=0;
    }
    if(!RemoveDirectoryA(edTestRoot))ok=edFail(error,"Could not remove the isolated editor test folder.");
    *edTestRoot=0;
    if(!ok && *error)edProblem(u,error);
    return ok;
}
static int edCreateGL(EdWindow *u){
    PIXELFORMATDESCRIPTOR pf={0};
    pf.nSize=sizeof pf;pf.nVersion=1;
    pf.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
    pf.iPixelType=PFD_TYPE_RGBA;pf.cColorBits=32;pf.cDepthBits=24;pf.cStencilBits=8;
    u->dc=GetDC(u->canvas);
    if(!u->dc)return 0;
    int index=ChoosePixelFormat(u->dc,&pf);
    if(!index || !SetPixelFormat(u->dc,index,&pf))return 0;
    u->gl=wglCreateContext(u->dc);
    return u->gl && wglMakeCurrent(u->dc,u->gl);
}

int nativeEditor(HWND game,const char *base,int original,int test){
    if(!test){
        EdFiles files;
        char error[160];
        if(!edLocate(&files,base,original,error)){
            fprintf(stderr,"Map editor: %s\n",error);
            return 1;
        }
    }
    EdWindow u={.testing=test,.view={.type=-1,.ceiling=INT_MAX,.grid=1}};
    int code=1;
    HINSTANCE instance=GetModuleHandleA(NULL);
    WNDCLASSA frame={.lpfnWndProc=edWindowProc,.hInstance=instance,.lpszClassName="LevelEditor",
                     .hbrBackground=(HBRUSH)(COLOR_BTNFACE+1),.hCursor=LoadCursor(NULL,IDC_ARROW)};
    WNDCLASSA canvas={.lpfnWndProc=edCanvasProc,.hInstance=instance,.lpszClassName="LevelCanvas",
                      .style=CS_OWNDC|CS_DBLCLKS,.hCursor=LoadCursor(NULL,IDC_CROSS)};
    if(!RegisterClassA(&frame) || !RegisterClassA(&canvas))return 1;
    HDC screen=GetDC(NULL);
    u.dpi=GetDeviceCaps(screen,LOGPIXELSY);ReleaseDC(NULL,screen);
    if(!u.dpi)u.dpi=96;
    u.font=CreateFontA(-MulDiv(10,u.dpi,72),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,"Segoe UI");
    RECT work={0};
    SystemParametersInfoA(SPI_GETWORKAREA,0,&work,0);
    int width=edPx(&u,1420),height=edPx(&u,850);
    if(!test){
        width=min(width,work.right-work.left);height=min(height,work.bottom-work.top);
    }
    if(!u.font || !CreateWindowExA(WS_EX_CONTROLPARENT,frame.lpszClassName,"Map editor",
        WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,width,height,
        game,NULL,instance,&u) || !edControls(&u) || !edCreateGL(&u)){
        edProblem(&u,"Windows could not open the 3D editor window.");goto done;
    }
    u.ready=1;
    edLayout(&u);
    if(test){
        code=edRunChecks(&u)?0:1;
        goto done;
    }
    if(!edOpenLevel(&u,base,original))goto done;
    ShowWindow(u.win,SW_SHOW);UpdateWindow(u.win);SetFocus(u.canvas);
    u.moved=GetTickCount();
    if(!SetTimer(u.win,1,16,NULL)){edProblem(&u,"Could not start the camera controls.");goto done;}
    MSG msg;
    code=0;
    while(!u.closing){
        int result=GetMessageA(&msg,NULL,0,0);
        if(result<=0){code=result<0;break;}
        if(edHotkey(&u,&msg) || IsDialogMessageA(u.win,&msg))continue;
        TranslateMessage(&msg);DispatchMessageA(&msg);
    }
    KillTimer(u.win,1);
done:
    u.ready=0;
    if(u.play)CloseHandle(u.play);
    edDocumentFree(&u.doc);edBrowserFree(&u.browser);
    if(u.gl){
        editorModelsFree();edMeshFree(&u.mesh);
        wglMakeCurrent(NULL,NULL);wglDeleteContext(u.gl);
    }
    if(u.dc)ReleaseDC(u.canvas,u.dc);
    if(u.win)DestroyWindow(u.win);
    if(u.font)DeleteObject(u.font);
    return code;
}
