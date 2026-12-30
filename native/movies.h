// Optional local movies.py --native files. Call between frames, with the
// viewer's GL context current. Missing clips leave the viewer untouched.
#ifndef NATIVE_MOVIES_H
#define NATIVE_MOVIES_H

enum { MOVIE_COUNT=12 };
static int moviePlaying,movieSkipped;
static const char *cinemaCapture;
// Space and Enter are also polled during play. A skip must never jump or
// choose a reply on the first tick after the movie.
static unsigned char movieHeld[256];
static int movieInput(UINT msg,WPARAM key,LPARAM l){
    int press=msg==WM_KEYDOWN && !(l&(1L<<30));
    if((msg==WM_KEYUP || press) && key<256)movieHeld[key]=0;
    if(!moviePlaying)return 0;
    if(press && (key==VK_ESCAPE || key==VK_SPACE || key==VK_RETURN)){
        movieHeld[key]=1;
        movieSkipped=1;
    }
    if(msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN)movieSkipped=1;
    return msg==WM_KEYDOWN || msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN;
}

// menu1.c: playLevelIntroMovie uses one signed byte per level (-1 = none).
static int levelMovie(unsigned level){
    if(level>=11)return -1;
    FILE *exe=fopen("disc/SLES_020.34","rb");
    if(!exe)return -1;
    int id=fseek(exe,0x684a8+level,SEEK_SET)?-1:fgetc(exe);
    fclose(exe);
    return id<MOVIE_COUNT?id:-1;
}

static void movieDraw(HWND hwnd,HDC dc,const unsigned char *pixels,int w,int h){
    RECT r;
    if(!GetClientRect(hwnd,&r) || r.right<=0 || r.bottom<=0)return;
    // Centre the encoded picture on a 4:3 screen (double scan for tall STRs).
    float scale=fminf(r.right/320.f,r.bottom/240.f);
    float sy=h>240 ? scale*.5f : scale;
    glViewport(0,0,r.right,r.bottom);
    glClear(GL_COLOR_BUFFER_BIT);
    glRasterPos2f(-fminf(1,w*scale/r.right),-fminf(1,h*sy/r.bottom));
    glPixelZoom(scale,sy);
    glDrawPixels(w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels);
    if(cinemaCapture){captureTo(cinemaCapture,r.right,r.bottom);cinemaCapture=NULL;}
    CHECK(glGetError()==GL_NO_ERROR && SwapBuffers(dc));
}

#ifdef __EMSCRIPTEN__
// Pages streams the original reels through the browser's video decoder.
// Keep the normal input loop, including skip-key suppression, in C.
void webControls(void);
static int streamMovie(HWND hwnd,int id){
    resetMouse();
    if(GetCapture()==hwnd)ReleaseCapture();
    moviePlaying=1;
    movieSkipped=0;
    webControls();
    EM_ASM({
        self.movieResult=-1;
        self.movieSerial=(self.movieSerial||0)+1;
        self.postMessage({type:"movie",url:self.movies[$0],serial:self.movieSerial});
    },id);
    int result=-1;
    while((result=EM_ASM_INT({return self.movieResult;}))<0){
        MSG msg;
        while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT){PostQuitMessage((int)msg.wParam);goto done;}
            DispatchMessageA(&msg);
        }
        if(movieSkipped){result=2;break;}
        MsgWaitForMultipleObjects(0,NULL,FALSE,16,QS_ALLINPUT);
    }
done:
    EM_ASM({self.postMessage({type:"movieStop"});});
    moviePlaying=0;
    return result;
}
#endif

// -1: closing (WM_QUIT reposted), 0: unavailable, 1: finished, 2: skipped.
static int playMovie(HWND hwnd,HDC dc,int id){
    if(id<0 || id>=MOVIE_COUNT)return 0;
#ifdef __EMSCRIPTEN__
    if(EM_ASM_INT({return !!self.movies[$0];},id))return streamMovie(hwnd,id);
#endif
    char path[64];
    snprintf(path,sizeof path,"modding/movies/movie%02d.fmv",id);
    FILE *fp=fopen(path,"rb");
    if(!fp)return 0;
    int result=0,playingAudio=0;
    unsigned char *pixels=NULL;
    WAVEHDR audio={0};
    HWAVEOUT device=NULL;
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,2,44100,176400,4,16,0};
    // FMV1: little-endian header, bottom-up RGB24 frames, stereo PCM16.
    uint32_t header[5];
    if(fread(header,1,sizeof header,fp)!=sizeof header || memcmp(header,"FMV1",4))goto done;
    unsigned w=header[1],h=header[2],frames=header[3],bytes=header[4];
    if(!w || w>320 || w%4 || !h || h>400 || !frames || frames>4000 ||
       !bytes || bytes%4 || bytes>48*1024*1024)goto done;
    unsigned duration=(frames*1000+14)/15;
    unsigned audioMs=(unsigned)(((uint64_t)bytes*1000+176399)/176400);
    // The EU reel ends 2.61 seconds after its last audio sector. Reject an
    // inconsistent length instead of waiting minutes on a corrupt header.
    if(duration>audioMs+3000 || audioMs>duration+3000)goto done;
    unsigned stride=w*h*3,offset=sizeof header+frames*stride;
    if(fseek(fp,0,SEEK_END) || ftell(fp)!=(long)(offset+bytes) || fseek(fp,offset,SEEK_SET))goto done;
    pixels=malloc(stride);
    audio.lpData=malloc(bytes);
    audio.dwBufferLength=bytes;
    if(!pixels || !audio.lpData || fread(audio.lpData,1,bytes,fp)!=bytes ||
       fseek(fp,sizeof header,SEEK_SET) || fread(pixels,1,stride,fp)!=stride)goto done;

    resetMouse();
    if(GetCapture()==hwnd)ReleaseCapture();
    moviePlaying=1;
    movieSkipped=0;
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    glDisable(GL_DEPTH_TEST);glDisable(GL_ALPHA_TEST);glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);glDisable(GL_SCISSOR_TEST);glDisable(GL_FOG);
    glClearColor(0,0,0,1);
    movieDraw(hwnd,dc,pixels,w,h);
    if(!waveOutOpen(&device,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)){
        playingAudio=!waveOutPrepareHeader(device,&audio,sizeof audio) &&
                     !waveOutWrite(device,&audio,sizeof audio);
    }else device=NULL;
    if(!playingAudio)fprintf(stderr,"Movie %d: playback is silent\n",id);
    DWORD start=GetTickCount();
    unsigned shown=0,draws=1;
    // Some STRs end with a short tail of stereo audio after the last frame.
    result=1;
    for(;;){
        MSG msg;
        while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT){
                PostQuitMessage((int)msg.wParam);
                result=-1;
                goto finish;
            }
            DispatchMessageA(&msg);
        }
        if(movieSkipped){result=2;break;}
        DWORD elapsed=GetTickCount()-start;
        if(elapsed>=duration && (!playingAudio || (audio.dwFlags&WHDR_DONE) ||
                                elapsed>=audioMs+250))break;
        unsigned frame=min(frames-1,elapsed*15/1000);
        if(frame!=shown){
            if((frame!=shown+1 && fseek(fp,sizeof header+frame*stride,SEEK_SET)) ||
               fread(pixels,1,stride,fp)!=stride){
                result=0;
                break;
            }
            movieDraw(hwnd,dc,pixels,w,h);
            shown=frame;
            draws++;
        }
        MsgWaitForMultipleObjects(0,NULL,FALSE,5,QS_ALLINPUT);
    }
finish:
    printf("Movie %d: %u/%u frames, last %u, visible %d, audio %s, result %d\n",
           id,draws,frames,shown+1,!!IsWindowVisible(hwnd),
           !playingAudio?"silent":(audio.dwFlags&WHDR_DONE)?"finished":"playing",result);
    if(device){
        waveOutReset(device);
        if(audio.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(device,&audio,sizeof audio);
        waveOutClose(device);
    }
    glMatrixMode(GL_MODELVIEW);glPopMatrix();
    glMatrixMode(GL_PROJECTION);glPopMatrix();
    glPopAttrib();
    moviePlaying=0;
done:
    if(!result)fprintf(stderr,"Cannot read %s\n",path);
    free(audio.lpData);
    free(pixels);
    fclose(fp);
    return result;
}
#endif
