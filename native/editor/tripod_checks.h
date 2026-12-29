#ifndef ED_TRIPOD_CHECKS_H
#define ED_TRIPOD_CHECKS_H

/* Save through a separate wrapper so Undo still returns the window to
   its clean revision. Only own a directory we created under edRunChecks. */
static int edGunCopy(EdWindow *u,char error[160]){
    EdFiles f=u->files;
    EdDoc copy={.now=u->doc.now,.name=u->doc.name};
    char root[80],dir[112];
    snprintf(root,sizeof root,"%s/expanded",edTestRoot);
    snprintf(dir,sizeof dir,"%s/CANYON",root);
    if(!u->testing || !*edTestRoot || f.original || f.exists || strcmp(f.name,"CANYON") ||
       strcmp(f.root,root) || strcmp(f.dir,dir) || !CreateDirectoryA(root,NULL))
        return edFail(error,"Cannot isolate the mounted gun copy.");
    const char *parts[]={"CANYON.LVL","source.txt","CANYON.MIS"};
    unsigned char *lvl=NULL;
    unsigned size=0;
    EdTextures extra={0};
    FILE *script=NULL;
    int saved=edSave(&f,&copy,error);
    int ok=saved && !*error && editorPlayData(f.name,0,&lvl,&size,&script,&extra,error);
    if(ok){
        EdGunFiles gun;
        ok=edReadGunFiles(&f,&gun,error);
        if(ok){
            if(!script || size!=copy.now.size || memcmp(lvl,copy.now.lvl,size) ||
               !extra.data || extra.size!=gun.size || memcmp(extra.data,gun.textures,gun.size))
                ok=edFail(error,"Reopened CANYON lost the mounted gun or its textures.");
            free(gun.patch);free(gun.textures);
        }
    }
    if(script)fclose(script);
    free(lvl);free(extra.data);
    if((saved && !edRemoveParts(dir,parts,3)) || !RemoveDirectoryA(root))
        return edFail(error,"Could not clean up the mounted gun copy in %s.",root);
    return ok;
}

static int edGunChecks(EdWindow *u,char error[160]){
    EdDoc *d=&u->doc;
    EdViewport *v=&u->view;
    HWND button=edControl(u,EC_GUN);
    EdVersion before,placed={0};
    int ok=0,actor=edCount(&d->now,332),kind=edCount(&d->now,24);
    float lo[3],hi[3];
    if(!u->testing || u->files.original || strcmp(d->name,"CANYON") || d->total ||
       !IsWindowEnabled(button) || !(GetWindowLongA(button,GWL_STYLE)&WS_VISIBLE) ||
       u->previewKinds!=kind || editorModelBounds(kind,lo,hi))
        return edFail(error,"Mounted gun checks need an unedited Expanded CANYON.");
    if(!edDraft(d,&before,error))return 0;
#define ED_GUN_CHECK(test,msg) do{if(!(test)){edFail(error,"Mounted gun: %s",msg);goto done;}}while(0)
    SendDlgItemMessageA(u->win,EC_TOP,BM_CLICK,0,0);
    SendMessageA(button,BM_CLICK,0,0);
    MSG escape={.hwnd=u->canvas,.message=WM_KEYDOWN,.wParam=VK_ESCAPE};
    ED_GUN_CHECK(u->placingGun && edHotkey(u,&escape) && !u->placingGun &&
                 !d->total && edInputBytes(d,&before),"Esc did not cancel placement");

    /* Start to one side of the player so the focused preview is unobstructed. */
    int x=0,y=0,found=0;
    EdVec p;
    for(int i=0;i<5 && !found;i++){
        x=v->camera.w/2+(i==0?1:i==1?-1:0)*v->camera.w/4;
        y=v->camera.h/2+(i==2?1:i==3?-1:0)*v->camera.h/4;
        found=edViewFloor(v,d,&u->mesh,x,y,&p)==ED_SNAPPED;
    }
    ED_GUN_CHECK(found,"no floor near the player");
    SendMessageA(button,BM_CLICK,0,0);
    ED_GUN_CHECK(u->placingGun,"button did not restart placement");
    SendMessageA(u->canvas,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
    SendMessageA(u->canvas,WM_LBUTTONUP,0,MAKELPARAM(x,y));
    ED_GUN_CHECK(!u->placingGun && !u->mouse && !u->failed && d->total==1 &&
                 d->cursor==1 && edCount(&d->now,332)==actor+1,"expected one new actor");
    const uint8_t *s=edSpawn(&d->now,actor);
    ED_GUN_CHECK(s[65]==kind && s[64]==edCount(&before,32) &&
                 !strcmp(edModel(&d->now,actor),"tripod.baf") &&
                 edShort(s+68)==round(p.x) && edShort(s+70)==round(p.y) &&
                 edShort(s+72)==round(p.z),"wrong model, script or floor position");
    if(!edDraft(d,&placed,error))goto done;
    for(int pass=0;pass<2;pass++){
        if(pass)SendDlgItemMessageA(u->win,EC_REDO,BM_CLICK,0,0);
        ED_GUN_CHECK(!u->failed && d->cursor==1 && d->total==1 && edInputBytes(d,&placed) &&
                     d->now.selected.type==ED_ACTOR && d->now.selected.id==actor &&
                     edCount(&d->now,24)==kind+1 && u->previewKinds==kind+1 &&
                     editorModelBounds(kind,lo,hi),pass?"Redo lost the gun preview":"missing gun preview");
        if(!pass){
            SendDlgItemMessageA(u->win,EC_FOCUS,BM_CLICK,0,0);
            edViewDraw(v,d,&u->mesh,edMarked(u,EC_WHOLE));
            ED_GUN_CHECK(glGetError()==GL_NO_ERROR && edPicture(u->win,u->canvas,"gun"),
                         "could not capture editor-gun.bmp");
            if(!edGunCopy(u,error))goto done;
        }
        SendDlgItemMessageA(u->win,EC_UNDO,BM_CLICK,0,0);
        ED_GUN_CHECK(!u->failed && !d->cursor && d->total==1 && d->now.serial==d->saved &&
                     edInputBytes(d,&before) && u->previewKinds==kind && !editorModelBounds(kind,lo,hi),
                     "Undo did not restore original bytes and previews");
    }
    ok=1;
done:
    edVersionFree(&placed);edVersionFree(&before);
    return ok;
#undef ED_GUN_CHECK
}
#endif
