// Optional local movies.py --native files. Call between frames, with the
// viewer's GL context current. Missing clips leave the viewer untouched.
#ifndef NATIVE_MOVIES_H
#define NATIVE_MOVIES_H

// menu1.c: playLevelIntroMovie uses one signed byte per level (-1 = none).
static int levelMovie(unsigned level){
    if(level>=11)return -1;
    FILE *exe=fopen("disc/SLES_020.34","rb");
    if(!exe)return -1;
    int id=fseek(exe,0x684a8+level,SEEK_SET)?-1:fgetc(exe);
    fclose(exe);
    return id<12?id:-1;
}

static void movieDraw(HWND hwnd,HDC dc,const unsigned char *pixels,int w,int h){
    RECT r;
    if(!GetClientRect(hwnd,&r) || r.right<=0 || r.bottom<=0)return;
    // Centre the encoded picture on a 4:3 screen (double scan for tall STRs).
    float scale=fminf(r.right/320.f,r.bottom/240.f);
    float sy=h>240 ? scale*.5f : scale;
    glViewport(0,0,r.right,r.bottom);
    glClear(GL_COLOR_BUFFER_BIT);
    glRasterPos2f(-w*scale/r.right,-h*sy/r.bottom);
    glPixelZoom(scale,sy);
    glDrawPixels(w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels);
    SwapBuffers(dc);
}

// -1: closing (WM_QUIT reposted), 0: unavailable, 1: finished, 2: skipped.
static int playMovie(HWND hwnd,HDC dc,int id){
    if(id<0 || id>=12)return 0;
    char path[64];
    snprintf(path,sizeof path,"modding/movies/movie%02d.fmv",id);
    FILE *fp=fopen(path,"rb");
    if(!fp)return 0;
    int result=0;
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
    unsigned stride=w*h*3,offset=sizeof header+frames*stride;
    if(fseek(fp,0,SEEK_END) || ftell(fp)!=(long)(offset+bytes) || fseek(fp,offset,SEEK_SET))goto done;
    pixels=malloc(stride);
    audio.lpData=malloc(bytes);
    audio.dwBufferLength=bytes;
    if(!pixels || !audio.lpData || fread(audio.lpData,1,bytes,fp)!=bytes ||
       fseek(fp,sizeof header,SEEK_SET) || fread(pixels,1,stride,fp)!=stride)goto done;

    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    glDisable(GL_DEPTH_TEST);glDisable(GL_ALPHA_TEST);glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);glDisable(GL_SCISSOR_TEST);glDisable(GL_FOG);
    glClearColor(0,0,0,1);
    movieDraw(hwnd,dc,pixels,w,h);
    if(!waveOutOpen(&device,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)){
        if(waveOutPrepareHeader(device,&audio,sizeof audio) ||
           waveOutWrite(device,&audio,sizeof audio))
            fprintf(stderr,"Movie %d: playback is silent\n",id);
    }else device=NULL;
    DWORD start=GetTickCount();
    unsigned shown=0;
    result=1;
    for(;;){
        MSG msg;
        while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT){
                PostQuitMessage((int)msg.wParam);
                result=-1;
                goto finish;
            }
            if(msg.hwnd==hwnd){
                if(msg.message==WM_LBUTTONDOWN || msg.message==WM_RBUTTONDOWN ||
                   (msg.message==WM_KEYDOWN && !(msg.lParam&(1L<<30)) &&
                    (msg.wParam==VK_ESCAPE || msg.wParam==VK_SPACE || msg.wParam==VK_RETURN))){
                    result=2;
                    goto finish;
                }
                if(msg.message==WM_KEYDOWN || msg.message==WM_MOUSEMOVE)continue;
            }
            DispatchMessageA(&msg);
        }
        DWORD elapsed=GetTickCount()-start;
        if(elapsed>=(frames*1000+14)/15)break;
        unsigned frame=elapsed*15/1000;
        if(frame!=shown){
            if((frame!=shown+1 && fseek(fp,sizeof header+frame*stride,SEEK_SET)) ||
               fread(pixels,1,stride,fp)!=stride){
                result=0;
                break;
            }
            movieDraw(hwnd,dc,pixels,w,h);
            shown=frame;
        }
        MsgWaitForMultipleObjects(0,NULL,FALSE,5,QS_ALLINPUT);
    }
finish:
    if(device){
        waveOutReset(device);
        if(audio.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(device,&audio,sizeof audio);
        waveOutClose(device);
    }
    glMatrixMode(GL_MODELVIEW);glPopMatrix();
    glMatrixMode(GL_PROJECTION);glPopMatrix();
    glPopAttrib();
done:
    if(!result)fprintf(stderr,"Cannot read %s\n",path);
    free(audio.lpData);
    free(pixels);
    fclose(fp);
    return result;
}
#endif
