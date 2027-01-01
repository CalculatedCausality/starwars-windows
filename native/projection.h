#ifndef NATIVE_PROJECTION_H
#define NATIVE_PROJECTION_H

typedef struct {int x,y,w,h;} WorldFrame;

/* video.c: scenes display rows 30..209 of a 320x240 projection at focal
   length 256. Fit that one crop inside the client, including on ultrawide
   monitors. Ordinary play keeps the existing vertical field of view. */
static WorldFrame worldFrame(int w,int h,int scene){
    WorldFrame f={0,0,w,h};
    if(scene){
        if(9LL*w>16LL*h)f.w=(int)((16LL*h+4)/9);
        else f.h=(int)((9LL*w+8)/16);
        f.x=(w-f.w)/2;f.y=(h-f.h)/2;
    }
    return f;
}

static WorldFrame worldProjection(int w,int h,int scene,int river){
    WorldFrame f=worldFrame(w,h,scene);
    double right=2.5*w/h,top=2.5;
    if(scene){
        right=4.*160/256;
        top=4.*90/256;
        glPushAttrib(GL_COLOR_BUFFER_BIT);
        glClearColor(0,0,0,1);
        glClear(GL_COLOR_BUFFER_BIT);
        glPopAttrib();
        glPushAttrib(GL_SCISSOR_BIT);
        glEnable(GL_SCISSOR_TEST);
        glScissor(f.x,f.y,f.w,f.h);
    }
    glViewport(f.x,f.y,f.w,f.h);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    if(river && !scene){
        // The square was authored for a 213 pixel lens and .2 m near
        // plane. Keep its depth precision on the layered arcade trim.
        double nearZ=.2*128;
        top=nearZ*120/213;right=top*w/h;
        glFrustum(-right,right,-top,top,nearZ,97*128);
    }else glFrustum(-right,right,-top,top,4,60000);
    glMatrixMode(GL_MODELVIEW);glLoadIdentity();
    return f;
}

static void worldOverlayProjection(int w,int h,int scene){
    /* Keep the same rows for the authored subtitle boxes and glyphs.
       Row 209 sits just inside the picture, even when it fills the client. */
    double crop=scene?h/8.:0;
    glMatrixMode(GL_PROJECTION);glLoadIdentity();
    glOrtho(0,w,h-crop,crop,-1,1);
    glMatrixMode(GL_MODELVIEW);
}

static void worldProjectionEnd(int scene){
    if(scene)glPopAttrib();
}

#endif
