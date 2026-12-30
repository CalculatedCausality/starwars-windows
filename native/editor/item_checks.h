#ifndef ED_ITEM_CHECKS_H
#define ED_ITEM_CHECKS_H

/* Run after the gun checks have returned CANYON to its saved revision. */
static int edItemTestAction,edItemTestReady;
static void edItemReady(HWND h){
    EdItemUI *ui=(EdItemUI *)GetWindowLongPtrA(h,DWLP_USER);
    int row=(int)SendDlgItemMessageA(h,EDI_BUTTON,CB_FINDSTRINGEXACT,-1,(LPARAM)"south");
    if(SendDlgItemMessageA(h,EDI_ITEM,CB_GETCOUNT,0,0)!=ITEM_COUNT ||
       !edMotionPickRow(h,EDI_ITEM,79-ITEM_FIRST_FLAG) || IsWindowEnabled(GetDlgItem(h,EDI_LOCK)))goto fail;
    if(edItemTestAction==IDCANCEL){
        if(row!=CB_ERR || IsWindowEnabled(GetDlgItem(h,IDOK)))goto fail;
    }else if(edItemTestAction){
        if(!edMotionPickRow(h,EDI_BUTTON,row) || !IsWindowEnabled(GetDlgItem(h,EDI_LOCK)) ||
           !IsWindowEnabled(GetDlgItem(h,IDOK)))goto fail;
        if(edItemTestAction==IDOK)editorDialogPicture(h,"items");
    }
    edItemTestReady=1;
    SendDlgItemMessageA(h,edItemTestAction?edItemTestAction:IDOK,BM_CLICK,0,0);
    if(edItemTestAction!=EDI_LOCK || ui->doc->now.serial!=ui->choice.serial)return;
fail:
    EndDialog(h,0);
}
static int edItemClick(EdWindow *u,int action){
    edItemTestAction=action;edItemTestReady=0;
    edItemTestHook=edItemReady;
    SendDlgItemMessageA(u->win,EC_ITEMS,BM_CLICK,0,0);
    edItemTestHook=NULL;
    return edItemTestReady && !u->failed;
}
static int edItemChecks(EdWindow *u,char error[160]){
    EdDoc *d=&u->doc;
    EdViewport *v=&u->view;
    if(!u->testing || u->files.original || strcmp(d->name,"CANYON") || d->cursor ||
       !edMotionShown(u->win,EC_ITEMS) || !IsWindowEnabled(edControl(u,EC_ITEMS)))
        return edFail(error,"Item checks need an unedited Expanded CANYON.");
    EdVersion before;
    if(!edDraft(d,&before,error))return 0;
    int ok=0;
#define ED_ITEM_CHECK(test,msg) do{if(!(test)){edFail(error,"Items: %s",msg);goto done;}}while(0)
    SendDlgItemMessageA(u->win,EC_TOP,BM_CLICK,0,0);
    MSG escape={.hwnd=u->canvas,.message=WM_KEYDOWN,.wParam=VK_ESCAPE};
    ED_ITEM_CHECK(edItemClick(u,0) && u->pendingItem.flag==79 && u->pendingItem.button==-1 && edHotkey(u,&escape) &&
                  !u->pendingItem.flag && !d->cursor && edInputBytes(d,&before),"Esc left a pending edit");
    int x=0,y=0,found=0;
    EdVec p;
    for(int i=0;i<5 && !found;i++){
        x=v->camera.w/2+(i==0?1:i==1?-1:0)*v->camera.w/4;
        y=v->camera.h/2+(i==2?1:i==3?-1:0)*v->camera.h/4;
        found=edViewFloor(v,d,&u->mesh,x,y,&p)==ED_SNAPPED;
    }
    ED_ITEM_CHECK(found && edItemClick(u,IDOK) && u->pendingItem.flag==79,"could not start placement");
    SendMessageA(u->canvas,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
    SendMessageA(u->canvas,WM_LBUTTONUP,0,MAKELPARAM(x,y));
    int id=d->now.selected.id;
    ED_ITEM_CHECK(!u->failed && !u->pendingItem.flag && d->cursor==1 && d->total==1 &&
                  d->now.selected.type==ED_EVENT && id>=0 && id+1<d->eventCount,"expected one edit");
    const EdEvent *e=d->events+id;
    ED_ITEM_CHECK(e->shape==1 && strstr(e->title,itemName(79)) && e->x==round(p.x) &&
                  e->y==round(p.y) && e->z==round(p.z) && !strncmp(e[1].title,"lock south:",11) &&
                  !strcmp(e[1].values[1],"79"),"incorrect item, floor position or lock");
    ED_ITEM_CHECK(edItemClick(u,IDCANCEL) && !u->pendingItem.flag && d->cursor==1,
                  "duplicate item or lock still available");
    SendDlgItemMessageA(u->win,EC_UNDO,BM_CLICK,0,0);
    ED_ITEM_CHECK(!d->cursor && edInputBytes(d,&before),"Undo left the item or lock behind");
    ED_ITEM_CHECK(edItemClick(u,EDI_LOCK) && !u->pendingItem.flag && d->cursor==1 &&
                  strstr(d->now.mis,"lock south 79") && !edItemPlaced(d,79),"Lock only failed");
    SendDlgItemMessageA(u->win,EC_UNDO,BM_CLICK,0,0);
    ED_ITEM_CHECK(!u->failed && !d->cursor && edInputBytes(d,&before),"Undo left the lock behind");
    ok=1;
done:
    edVersionFree(&before);
    return ok;
#undef ED_ITEM_CHECK
}
#endif
