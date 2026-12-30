// The model viewer never advances a paused mission. Standalone mode also
// works without loading a level, the disc tables, or an audio device.
typedef struct {
    int active,leave,subject,clip,paused,dragging,mx,my,clean,detail;
    float turn,elevation,zoom,frame;
} Gallery;
static Gallery gallery;
static GLuint galleryFonts[2];
// Slot 6 remains the scale comparison, so slot 7 skips over it.
static int galleryUnitIndex(int id){
    return id==7?ASSAULT_DROID:id==6?TRANSPORT:id?id-1:LEADER;
}
static void gallerySelect(int id){
    gallery.subject=id;
    gallery.frame=0;
    gallery.detail=0;
    gallery.zoom=1;
    gallery.turn=id==6?84:id==4?61:id==5?33:id==0?6:24;
    gallery.elevation=id==6?6:id==4?11:9;
}
static void galleryZoom(float factor){
    gallery.zoom=fminf(4.5f,fmaxf(.48f,gallery.zoom*factor));
}
static int galleryInput(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    if(!gallery.active)return 0;
    int x=(short)LOWORD(l),y=(short)HIWORD(l);
    switch(msg){
    case WM_CLOSE:PostQuitMessage(0);return 1;
    case WM_KEYDOWN:
        if(l&(1L<<30))return 1;
        if(w==VK_ESCAPE)gallery.leave=1;
        else if(w>='0' && w<='7')gallerySelect(w-'0');
        else if(w==VK_LEFT || w==VK_RIGHT)
            gallerySelect((gallery.subject+(w==VK_LEFT?7:1))%8);
        else if(w==VK_RETURN || w==VK_UP || w==VK_DOWN){
            gallery.clip=(gallery.clip+(w==VK_UP?4:1))%U_CLIPS;
            gallery.frame=0;
        }else if(w==VK_SPACE)gallery.paused^=1;
        else if(w==VK_HOME)gallerySelect(gallery.subject);
        else if(w=='C' && gallery.subject>=1 && gallery.subject<=3){
            gallery.detail^=1;
            gallery.zoom=1;
        }
        else if(w=='S')gallery.turn=90;
        else if(w=='H')gallery.clean^=1;
        else if(w==VK_OEM_PLUS || w==VK_ADD)galleryZoom(1.15f);
        else if(w==VK_OEM_MINUS || w==VK_SUBTRACT)galleryZoom(1/1.15f);
        return 1;
    case WM_MOUSEWHEEL:galleryZoom(powf(1.13f,(short)HIWORD(w)/120.f));return 1;
    case WM_LBUTTONDOWN:
        gallery.dragging=1;gallery.mx=x;gallery.my=y;SetCapture(hwnd);return 1;
    case WM_MOUSEMOVE:
        if(gallery.dragging){
            gallery.turn-=.47f*(x-gallery.mx);
            gallery.elevation=fmaxf(-4,fminf(79,gallery.elevation+.31f*(y-gallery.my)));
            gallery.mx=x;gallery.my=y;
        }
        return 1;
    case WM_LBUTTONUP:
        if(GetCapture()==hwnd)ReleaseCapture();
        gallery.dragging=0;return 1;
    case WM_RBUTTONDOWN:
        gallery.clip=(gallery.clip+1)%U_CLIPS;gallery.frame=0;return 1;
    case WM_KILLFOCUS:case WM_CANCELMODE:case WM_CAPTURECHANGED:
        gallery.dragging=0;return 1;
    }
    return 0;
}
static void galleryFont(HDC dc,int index,int height,const char *type){
    if(galleryFonts[index])return;
#ifdef __EMSCRIPTEN__
    galleryFonts[index]=webFont(height,!index,NULL);
#else
    HFONT face=CreateFontA(-height,0,0,0,index?FW_NORMAL:FW_BOLD,0,0,0,ANSI_CHARSET,0,0,0,0,type);
    HGDIOBJ old=SelectObject(dc,face);
    galleryFonts[index]=glGenLists(128);
    CHECK(galleryFonts[index] && wglUseFontBitmapsA(dc,0,128,galleryFonts[index]));
    SelectObject(dc,old);DeleteObject(face);
#endif
}
static void galleryText(int x,int y,int small,const char *s){
#ifdef __EMSCRIPTEN__
    webText(galleryFonts[small],x,y,s);
#else
    glRasterPos2i(x,y);glListBase(galleryFonts[small]);glCallLists(strlen(s),GL_UNSIGNED_BYTE,s);
#endif
}
static void galleryLabels(int w,int h,int presentation){
    if(gallery.clean)return;
    int id=gallery.subject;
    const Unit *u=units+galleryUnitIndex(id);
    const char *title=id==0?"Infantry squad":id==6?"Walkers and infantry":u->name;
    char caption[100];
    const char *action=u->clips[gallery.clip].info.name;
    if(id==6)snprintf(caption,sizeof caption,"AT-AT, AT-ST and rifleman at the same scale");
    else if(id==0)snprintf(caption,sizeof caption,"Rifleman, squad leader and heavy gunner");
    else snprintf(caption,sizeof caption,"%s    /    %u triangles",action,u->triangles);
    glDisable(GL_LIGHTING);glDisable(GL_TEXTURE_2D);glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,w,h,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glColor3ub(239,235,210);
    galleryText(30,46,0,title);
    if(w>505 || (id>0 && id!=6)){
        glColor3ub(178,211,226);galleryText(31,73,1,caption);
    }
    if(!presentation){
        char state[80];
        snprintf(state,sizeof state,"%s%s",action,gallery.paused?"   (paused)":"");
        glColor3ub(255,220,108);galleryText(31,h-51,1,state);
        glColor3ub(195,218,230);
        galleryText(31,h-25,1,w>=1024?
            "0-7  Models     Enter  Motion     Drag  Rotate     Wheel  Zoom     Space  Pause     S  Side     C  Helmet (1-3)     H  Hide     Esc  Back":
            w>=480?"Arrows  Models and motions       Drag  Rotate       Esc  Back":"Arrows  Browse    Esc  Back");
    }
}

// A shallow, marked inspection floor. Soft contact at each boot is separate
// from the silhouette projected from the posed triangles onto the floor.
static void galleryFloor(float size,float advance){
    glPushMatrix();
    glScalef(size,size,size);
    glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);
    glBegin(GL_TRIANGLE_FAN);
    glColor3ub(77,94,105);glVertex3f(0,0,0);
    glColor3ub(22,35,46);
    for(int i=0;i<=128;i++)glVertex3f(3*cosf(i*.049087385f),3*sinf(i*.049087385f),0);
    glEnd();
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_LINES);
    for(int i=-9;i<=9;i++){
        float y=(i-fmodf(advance*6,1))/6;
        glColor4ub(164,192,202,0);glVertex3f(-1.85f,y,0);
        glColor4ub(164,192,202,38);glVertex3f(0,y,0);
        glVertex3f(0,y,0);glColor4ub(164,192,202,0);glVertex3f(1.85f,y,0);
        float x=i/6.f;
        glVertex3f(x,-1.85f,0);
        glColor4ub(164,192,202,38);glVertex3f(x,0,0);
        glVertex3f(x,0,0);glColor4ub(164,192,202,0);glVertex3f(x,1.85f,0);
    }
    glEnd();
    for(int j=0;j<2;j++){
        float r=.795f+j*.047f;
        glBegin(GL_LINE_LOOP);
        glColor4ub(165,202,213,j?50:98);
        for(int i=0;i<192;i++)glVertex3f(r*cosf(i*.03272492f),r*sinf(i*.03272492f),0);
        glEnd();
    }
    glBegin(GL_LINES);
    for(int i=0;i<144;i++){
        float c=cosf(i*.04363323f),s=sinf(i*.04363323f);
        float r=i%6?.81f:.833f;
        glColor4ub(190,214,216,i%6?85:180);
        glVertex3f(.795f*c,.795f*s,0);glVertex3f(r*c,r*s,0);
    }
    glEnd();
    glPopMatrix();
}
static void galleryShadow(Unit *u){
    for(unsigned j=0;j<u->count;j++){
        const char *name=u->parts[j].info.name;
        if(strncmp(name,"Boot.",5) && strncmp(name,"Foot.",5))continue;
        float *p=u->pose[j].m+12;
        float r=u==units+TRANSPORT?2.45f:u==units+SCOUT?1.04f:.19f;
        glBegin(GL_TRIANGLE_FAN);
        glColor4f(.003f,.012f,.022f,.86f*fminf(1,r/(p[2]*1.4f)));
        glVertex3f(p[0],p[1],0);
        glColor4f(.003f,.012f,.022f,0);
        for(int k=0;k<=24;k++)glVertex3f(p[0]+r*cosf(.2617994f*k),p[1]+r*1.34f*sinf(.2617994f*k),0);
        glEnd();
    }
    if(!glIsEnabled(GL_STENCIL_TEST))return;
    const float plane[]={1,0,0,0, 0,1,0,0, .58f,-.55f,0,0, 0,0,0,1};
    glStencilFunc(GL_EQUAL,0,1);
    glStencilOp(GL_KEEP,GL_KEEP,GL_INCR);
    glPushMatrix();
    glMultMatrixf(plane);
    glColor4ub(0,6,13,96);
    unitDraw(u,1);
    glPopMatrix();
    glStencilFunc(GL_ALWAYS,0,1);
    glStencilOp(GL_KEEP,GL_KEEP,GL_KEEP);
}
static void galleryUnit(int i,int clip,float frame,float x,float y,float angle,int shadow){
    Unit *u=units+i;
    unitPose(u,clip,frame);
    glPushMatrix();
    glTranslatef(x,y,0);glRotatef(angle,0,0,1);
    if(shadow)galleryShadow(u);else unitDraw(u,0);
    glPopMatrix();
}
static void galleryFrame(int w,int h,int presentation){
    int id=gallery.subject,k=gallery.clip;
    float t=gallery.frame;
    float size=id==7?2.16f:id==6?23:id==4?21.6f:id==5?9.1f:id==0?2.12f:1.95f;
    float centre=id==7?1.13f:id==6?9.55f:id==4?10.28f:id==5?4.38f:id==0?1.01f:.96f;
    float aspect=w/(float)h;
    float width=id==6?2.06f:id==4?1.42f:id==0?1.74f:id==5?.85f:.69f;
    float view=size*(presentation?1.22f:1.34f)*fmaxf(1,width/aspect)/gallery.zoom;
    int unit=galleryUnitIndex(id);
    const UnitClip *c=&units[unit].clips[k];
    float travel=t*c->info.stride/(c->info.count-1);
    float focusX=0,focusY=id==4?3.25f:id==5?.28f:0;
    if(gallery.detail){
        // Follow the actual joint so the helmet stays in frame on every clip.
        Unit *u=units+unit;
        unitPose(u,k,t);
        for(unsigned j=0;j<u->count;j++)if(!strcmp(u->parts[j].info.name,"Helmet")){
            const float *m=u->pose[j].m;
            focusX=m[12]+.11f*m[8];focusY=m[13]+.11f*m[9];centre=m[14]+.11f*m[10];
            view=.65f*fmaxf(1,.9f/aspect)/gallery.zoom;
            break;
        }
    }
    glViewport(0,0,w,h);
    glClearColor(.042f,.082f,.119f,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    glShadeModel(GL_SMOOTH);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glBegin(GL_QUADS);
    glColor3ub(29,48,62);glVertex2f(-1,-1);glVertex2f(1,-1);
    glColor3ub(9,20,32);glVertex2f(1,1);glVertex2f(-1,1);
    glEnd();
    glBegin(GL_TRIANGLE_FAN);
    glColor3ub(69,97,113);glVertex2f(0,0);
    for(int i=0;i<=96;i++){
        float a=i*.065449846f,y=sinf(a);
        glColor3ub(19-10*y,34-14*y,47-15*y);
        glVertex2f(1.37f*cosf(a),1.05f*y);
    }
    glEnd();
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    float f=.1675f,znear=gallery.detail?.1f:1.f;
    glFrustum(-aspect*f*znear,aspect*f*znear,-f*znear,f*znear,znear,600);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    glTranslatef(0,0,-.5f*view/f);
    glRotatef(-90+gallery.elevation,1,0,0);
    glRotatef(180+gallery.turn,0,0,1);
    glTranslatef(-focusX,-focusY,-centre);
    galleryFloor(size,travel/size);
    glEnableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    GLint stencil;glGetIntegerv(GL_STENCIL_BITS,&stencil);
    if(stencil)glEnable(GL_STENCIL_TEST);
    for(int shadow=1;shadow>=0;shadow--){
        if(!shadow){
            glDisable(GL_STENCIL_TEST);glDisable(GL_BLEND);
            glEnable(GL_TEXTURE_2D);glEnable(GL_DEPTH_TEST);
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glEnableClientState(GL_NORMAL_ARRAY);
            unitLights();
        }
        if(id==0){
            galleryUnit(RIFLEMAN,k,t+(k==U_WALK?11:0),1.11f,-.14f,9,shadow);
            galleryUnit(LEADER,k,t,0,.23f,-3,shadow);
            galleryUnit(GUNNER,k,t+(k==U_WALK?18:0),-1.11f,-.14f,-15,shadow);
        }else if(id==6){
            galleryUnit(TRANSPORT,k,t,0,-11,0,shadow);
            galleryUnit(SCOUT,k,t,3,10,-6,shadow);
            galleryUnit(RIFLEMAN,k==U_SPECIAL?U_IDLE:k,t,4,15.6f,-10,shadow);
        }else{
            galleryUnit(unit,k,t,0,0,0,shadow);
            if(id==4 || id==5)
                galleryUnit(RIFLEMAN,U_IDLE,t,id==4?4.5f:2.35f,id==4?15:2.3f,-17,shadow);
        }
    }
    galleryLabels(w,h,presentation);
    CHECK(glGetError()==GL_NO_ERROR);
}
static void galleryProof(int movie){
    static const struct {int subject,clip,turn,frame,detail;} shots[]={
        {0,U_IDLE,6,10},{1,U_FIRE,35,16},{2,U_IDLE,50,1},{3,U_SPECIAL,-38,5},
        {4,U_WALK,58,30},{5,U_WALK,35,12},{6,U_IDLE,88,8},
        {4,U_WALK,90,66},{5,U_WALK,90,30},{0,U_DOWN,6,35},
        {7,U_IDLE,0,0},{7,U_IDLE,-36,20},{7,U_FIRE,48,12},
        {7,U_IDLE,90,0},{7,U_WALK,-64,8},{7,U_DOWN,72,24},
        {1,U_IDLE,2,0,1},{1,U_IDLE,45,0,1},{1,U_IDLE,92,0,1},
        {1,U_IDLE,9,0},{0,U_IDLE,176,0}
    };
    if(!movie){
        for(unsigned i=0;i<sizeof shots/sizeof *shots;i++){
            gallerySelect(shots[i].subject);
            gallery.clip=shots[i].clip;gallery.turn=shots[i].turn;gallery.frame=shots[i].frame;
            gallery.detail=shots[i].detail;
            galleryFrame(1280,720,1);
            char path[64];snprintf(path,sizeof path,"native/build/model-%u.bmp",i);
            captureTo(path,1280,720);
        }
        return;
    }
    // Stream real frames directly to the capture tool. No intermediate movie.
    static const struct {int subject,clip,frames;float start,end;int detail;} passes[]={
        {0,U_WALK,73,-12,17},{0,U_FIRE,45,17,29},{3,U_SPECIAL,40,60,90},
        {4,U_WALK,174,45,96},{4,U_FIRE,64,33,27},{5,U_WALK,102,-95,-29},
        {5,U_SPECIAL,70,-29,-14},{5,U_FIRE,64,-14,-28},{6,U_IDLE,64,88,82},
        {7,U_IDLE,60,-36,0},{7,U_WALK,90,0,72},
        {7,U_FIRE,60,72,34},{7,U_DOWN,60,34,75},
        {1,U_IDLE,96,-26,72,1},{1,U_WALK,60,67,12},{1,U_FIRE,45,12,36}
    };
    const int w=960,h=540,bytes=w*h*3;
    unsigned char *rgb=malloc(bytes);
    CHECK(rgb && _setmode(_fileno(stdout),_O_BINARY)!=-1);
    for(unsigned j=0;j<sizeof passes/sizeof *passes;j++){
        gallerySelect(passes[j].subject);gallery.clip=passes[j].clip;
        gallery.detail=passes[j].detail;
        for(int i=0;i<passes[j].frames;i++){
            float p=i/(float)(passes[j].frames-1);
            gallery.turn=passes[j].start+(passes[j].end-passes[j].start)*p*p*(3-2*p);
            gallery.frame=i;
            galleryFrame(w,h,1);
            glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,rgb);
            CHECK(fwrite(rgb,1,bytes,stdout)==bytes);
        }
    }
    free(rgb);
}
static int modelRoom(HWND hwnd,HDC dc,int proof){
    glPushAttrib(GL_ALL_ATTRIB_BITS);glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glMatrixMode(GL_PROJECTION);glPushMatrix();
    glMatrixMode(GL_MODELVIEW);glPushMatrix();
    loadUnits(UNIT_COUNT);
    galleryFont(dc,0,32,"Georgia");galleryFont(dc,1,18,"Segoe UI");
    gallery=(Gallery){.active=1,.clip=U_WALK};
    gallerySelect(0);
    int quit=0;
    if(proof)galleryProof(proof==2);
    else{
        SetWindowTextA(hwnd,"Model viewer");
        DWORD before=GetTickCount();
        while(!gallery.leave){
            MSG msg;
            while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
                if(msg.message==WM_QUIT){quit=gallery.leave=1;break;}
                DispatchMessageA(&msg);
            }
            if(gallery.leave)break;
            DWORD now=GetTickCount();
            if(!gallery.paused)gallery.frame+=min(now-before,100u)*.03f;
            before=now;
            RECT r;GetClientRect(hwnd,&r);
            if(r.right && r.bottom){
                galleryFrame(r.right,r.bottom,0);
                CHECK(SwapBuffers(dc));
            }
            MsgWaitForMultipleObjects(0,NULL,FALSE,gallery.paused?80:16,QS_ALLINPUT);
        }
        SetWindowTextA(hwnd,"Star Wars Episode I: The Phantom Menace");
    }
    if(GetCapture()==hwnd)ReleaseCapture();
    gallery.active=0;
    glMatrixMode(GL_MODELVIEW);glPopMatrix();
    glMatrixMode(GL_PROJECTION);glPopMatrix();
    glPopClientAttrib();glPopAttrib();
    return quit;
}
