// Optional presentation only. Never use rand(): actor scripts and saves share it.
static unsigned char *pictureData(unsigned level){
    if(level>=campaignCount)return NULL;
    // menu3.c folds the spare results into picture one or five.
    unsigned count=pictureCounts[level],choice=(GetTickCount()*2654435761u)>>29;
    choice&=count==5?7:count>2?3:count-1;
    if(choice>=count)choice=count==5?4:0;
    char path[48];
    snprintf(path,sizeof path,"modding/extracted/%s%u.RGB",campaignLevels[level],choice+1);
    size_t size;
    unsigned char *pixels=gameResource(path,320*256*3,&size);
    if(!pixels || size!=320*256*3){free(pixels);return NULL;}
    return pixels;
}

static void pictureBar(unsigned char *pixels,int length){
    // menu3.c: two RGB pixels per three VRAM words, origin (321,448-256).
    static const unsigned char blue[]={106,127,191,255,191,127,106};
    for(int y=0;y<7;y++)for(int x=0;x<length;x++){
        unsigned char *p=pixels+3*((192+y)*320+214+x);
        p[0]=p[1]=0;p[2]=blue[y];
    }
}

static void drawPicture(HWND hwnd,HDC dc,unsigned char *pixels,int length){
    RECT r;
    if(!pixels || !GetClientRect(hwnd,&r) || r.right<=0 || r.bottom<=0)return;
    pictureBar(pixels,length);
    float scale=fminf(r.right/320.f,r.bottom/256.f);
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    glDisable(GL_DEPTH_TEST);glDisable(GL_ALPHA_TEST);glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);glDisable(GL_SCISSOR_TEST);glDisable(GL_FOG);
    glViewport(0,0,r.right,r.bottom);
    glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    glRasterPos2f(-fminf(1,320*scale/r.right),fminf(1,256*scale/r.bottom));
    glPixelZoom(scale,-scale);
    glDrawPixels(320,256,GL_RGB,GL_UNSIGNED_BYTE,pixels);
    glMatrixMode(GL_MODELVIEW);glPopMatrix();
    glMatrixMode(GL_PROJECTION);glPopMatrix();
    glPopAttrib();
    SwapBuffers(dc);
}

static struct { unsigned char *pixels; DWORD start; } loading;

static DWORD pictureClock(void){
#ifdef __EMSCRIPTEN__
    return EM_ASM_INT({return (self.active?performance.now():self.inactiveSince)-self.hiddenMs;});
#else
    return GetTickCount();
#endif
}

// Yield between synchronous reads, then play the remaining frames using
// movie controls. Reserve the last two pixels until setup/replay succeeds.
static int pictureStep(HWND hwnd,HDC dc,int ready){
    if(!loading.pixels)return 1;
    for(;;){
        int action=moviePoll(hwnd);
        if(action<0)return 0;
        DWORD elapsed=pictureClock()-loading.start;
        int complete=ready && elapsed>=2000;
#ifdef __EMSCRIPTEN__
        if(!GetForegroundWindow())complete=0;
#endif
        int length=complete?72:elapsed>=2000?70:(int)(elapsed*36/2000)*2;
        if(!action)drawPicture(hwnd,dc,loading.pixels,length);
        if(ready && (complete || action))break;
        if(!ready){
#ifdef __EMSCRIPTEN__
            emscripten_sleep(0);
#endif
            return 1;
        }
        MsgWaitForMultipleObjects(0,NULL,FALSE,16,QS_ALLINPUT);
    }
    movieEnd();
    free(loading.pixels);
    loading.pixels=NULL;
    return 1;
}

static int beginPicture(HWND hwnd,HDC dc,const char *base,int intro){
    int level=0;
    while(level<campaignCount && strcmp(base,campaignLevels[level]))level++;
    loading.pixels=pictureData(level);
    if(!loading.pixels)return 1;
    ShowWindow(hwnd,SW_SHOW);
    if(intro && playMovie(hwnd,dc,levelMovie(level))<0)return 0;
    movieBegin(hwnd,MOVIE_PICTURE);
    loading.start=pictureClock();
    return pictureStep(hwnd,dc,0);
}
