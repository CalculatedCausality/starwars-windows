#ifndef ED_UI_CHECKS_H
#define ED_UI_CHECKS_H

static void edInputNotify(EdWindow *u,int id,int code){
    SendMessageA(u->win,WM_COMMAND,MAKEWPARAM(id,code),(LPARAM)GetDlgItem(u->win,id));
}

static int edInputSelected(EdWindow *u,int row,int type,int id){
    EdBrowser *b=&u->browser;
    EdRef r,s=u->doc.now.selected,p=u->props.ref;
    return SendMessageA(b->list,LB_GETCOUNT,0,0)==b->count &&
           SendMessageA(b->list,LB_GETCURSEL,0,0)==row && edBrowserCurrent(b,&r) &&
           r.type==type && r.id==id && s.type==type && s.id==id &&
           p.type==type && p.id==id && u->props.serial==u->doc.now.serial;
}

static int edInputBytes(const EdDoc *d,const EdVersion *v){
    return d->now.size==v->size && !memcmp(d->now.lvl,v->lvl,v->size) &&
           !strcmp(d->now.mis,v->mis);
}

static int edCheckInput(EdWindow *u,char error[160]){
    EdBrowser *b=&u->browser;
    EdDoc *d=&u->doc;
    EdViewport *v=&u->view;
    HWND canvas=u->canvas;
    EdVersion before;
    EdItem actor,player;
    int grid=v->grid,ok=0;
    if(!edDraft(d,&before,error))return 0;
#define ED_INPUT_CHECK(test,msg) do{if(!(test)){edFail(error,"Input: %s",msg);goto done;}}while(0)
    ED_INPUT_CHECK(!d->total && !d->cursor && edBrowserType(b)==-1 && v->type==-1 &&
                   edInputSelected(u,0,ED_PLAYER,0),"expected unedited player in All objects");
    ED_INPUT_CHECK(GetDlgItem(u->win,EC_FIND)==b->filter && GetDlgItem(u->win,EC_LIST)==b->list &&
                   GetDlgItem(u->win,EC_TYPE)==b->type,"browser control IDs do not match");
    int actors=edCount(&d->now,0x14c);
    ED_INPUT_CHECK(actors>=2,"FEDSHIP has no actor 1");
    SendMessageA(b->type,CB_SETCURSEL,ED_ACTOR+1,0);
    edInputNotify(u,EC_TYPE,CBN_SELCHANGE);
    ED_INPUT_CHECK(v->type==ED_ACTOR && b->count==actors,"Actors filter did not update list and map");
    ED_INPUT_CHECK(SetWindowTextA(b->filter,"1") && b->count==1 && b->rows[0].type==ED_ACTOR &&
                   b->rows[0].id==1,"numeric filter did not put actor 1 at row 0");
    SendMessageA(b->list,LB_SETCURSEL,0,0);
    edInputNotify(u,EC_LIST,LBN_SELCHANGE);
    ED_INPUT_CHECK(edInputSelected(u,0,ED_ACTOR,1),"filtered selection disagrees with actor 1");
    ED_INPUT_CHECK(SetWindowTextA(b->filter,"") && b->count==actors &&
                   edInputSelected(u,1,ED_ACTOR,1),"clearing search lost actor 1 at row 1");
    edInputNotify(u,EC_FOCUS,BN_CLICKED);
    ED_INPUT_CHECK(edItem(d,d->now.selected,&actor) && v->pivot.x==actor.x &&
                   v->pivot.y==actor.y,"Focus missed actor 1");
    edViewDraw(v,d,&u->mesh,edMarked(u,EC_WHOLE));
    ED_INPUT_CHECK(edPicture(u->win,canvas,"actor"),"could not capture editor-actor.bmp");

    SendMessageA(b->type,CB_SETCURSEL,0,0);
    edInputNotify(u,EC_TYPE,CBN_SELCHANGE);
    ED_INPUT_CHECK(v->type==-1 && edInputSelected(u,2,ED_ACTOR,1),"All objects lost actor 1 at row 2");
    SendMessageA(b->list,LB_SETCURSEL,0,0);
    edInputNotify(u,EC_LIST,LBN_SELCHANGE);
    ED_INPUT_CHECK(edInputSelected(u,0,ED_PLAYER,0) && edItem(d,d->now.selected,&player),
                   "row 0 did not reselect the player");
    edInputNotify(u,EC_TOP,BN_CLICKED);
    EdCamera c=v->camera;
    ED_INPUT_CHECK(c.pitch< -1.57 && c.yaw==0 && v->pivot.x==player.x && v->pivot.y==player.y,
                   "Top did not centre overhead on the player");
    /* In the overhead view X is horizontal and depth is constant along X. */
    EdVec pos={player.x,player.y,player.z};
    double length=edViewLength(c,pos),x,y,depth;
    ED_INPUT_CHECK(edProject(c,edAdd(pos,edScale(edPickUnit(0),.75*length)),&x,&y,&depth) &&
                   depth>=4 && x>=0 && x<c.w-1 && y>=0 && y<c.h-1,"player X handle is off canvas");
    int sx=(int)round(x),sy=(int)round(y),pixels=(int)round(.4*length*.8*c.h/depth);
    int dx=(int)round(-pixels*depth/(.8*c.h));
    ED_INPUT_CHECK(dx && sx>=pixels,"player X drag is too short for one grid unit");
    LPARAM start=MAKELPARAM(sx,sy),end=MAKELPARAM(sx-pixels,sy);
    v->grid=1;
    for(int pass=0;pass<2;pass++){
        SendMessageA(canvas,WM_LBUTTONDOWN,MK_LBUTTON,start);
        ED_INPUT_CHECK(v->dragging && v->axis==0,"mouse down missed player X handle");
        SendMessageA(canvas,WM_MOUSEMOVE,MK_LBUTTON,end);
        ED_INPUT_CHECK(v->delta.x==dx && !v->delta.y && !v->delta.z,"wrong player X preview");
        ED_INPUT_CHECK(!d->total && edInputBytes(d,&before),"preview changed document bytes or history");
        if(!pass){
            SendMessageA(canvas,WM_CANCELMODE,0,0);
            ED_INPUT_CHECK(!v->dragging && GetCapture()!=canvas && !d->total && edInputBytes(d,&before),
                           "Cancel left a drag, capture or edit active");
        }else SendMessageA(canvas,WM_LBUTTONUP,0,end);
    }
    ED_INPUT_CHECK(!v->dragging && d->cursor==1 && d->total==1,"mouse up did not commit exactly one edit");
    /* The opening camera must move with the player. Check every other byte too. */
    int cameraX=edShort(before.lvl+0x3c);
    for(int pass=0;pass<2;pass++){
        if(pass)edInputNotify(u,EC_REDO,BN_CLICKED);
        edPutShort(before.lvl+0x2c,player.x+dx);
        edPutShort(before.lvl+0x3c,cameraX+dx);
        ED_INPUT_CHECK(d->cursor==1 && d->total==1 && edInputBytes(d,&before) &&
                       edInputSelected(u,0,ED_PLAYER,0),pass?"Redo failed to restore player drag":
                       "drag changed unexpected bytes or lost player selection");
        edPutShort(before.lvl+0x2c,player.x);
        edPutShort(before.lvl+0x3c,cameraX);
        edInputNotify(u,EC_UNDO,BN_CLICKED);
        ED_INPUT_CHECK(!d->cursor && d->total==1 && edInputBytes(d,&before) &&
                       edInputSelected(u,0,ED_PLAYER,0),pass?"Undo after Redo failed":"one Undo did not restore original bytes");
    }
    double distance=v->distance,yaw=v->camera.yaw;
    POINT centre={c.w/2,c.h/2};
    ED_INPUT_CHECK(ClientToScreen(canvas,&centre),"could not locate wheel input");
    SendMessageA(canvas,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA),MAKELPARAM(centre.x,centre.y));
    ED_INPUT_CHECK(v->distance>distance,"wheel down did not zoom out");
    SendMessageA(canvas,WM_RBUTTONDOWN,MK_RBUTTON,start);
    SendMessageA(canvas,WM_MOUSEMOVE,MK_RBUTTON,end);
    SendMessageA(canvas,WM_RBUTTONUP,0,end);
    ED_INPUT_CHECK(v->camera.yaw!=yaw && GetCapture()!=canvas,"right drag did not orbit and release");
    ok=1;
done:
    if(!ok && (v->dragging || GetCapture()==canvas))SendMessageA(canvas,WM_CANCELMODE,0,0);
    v->grid=grid;
    edVersionFree(&before);
    return ok;
#undef ED_INPUT_CHECK
}

#endif
