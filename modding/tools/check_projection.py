"""Run the game projection in a private Mesa surface, including a scene cut."""
import os
from pathlib import Path
import subprocess
import tempfile

NATIVE = Path(__file__).resolve().parents[2] / 'native'
TEST = r'''
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <EGL/egl.h>
#include <GL/gl.h>
#include "projection.h"

static void pixel(int x,int y,int r,int g){
    GLubyte c[4];
    glReadPixels(x,y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,c);
    assert(c[0]==r && c[1]==g && !c[2]);
}
static void check(int w,int h,int scene,int width,int height){
    WorldFrame f=worldProjection(w,h,scene,0);
    int x=(w-width)/2,y=(h-height)/2;
    assert(f.x==x && f.y==y && f.w==width && f.h==height);
    int view[4];glGetIntegerv(GL_VIEWPORT,view);
    assert(view[0]==x && view[1]==y && view[2]==width && view[3]==height);
    double p[16];glGetDoublev(GL_PROJECTION_MATRIX,p);
    assert(fabs(p[0]-(scene?256./160:1.6*h/w))<1e-5);
    assert(fabs(p[5]-(scene?256./90:1.6))<1e-5);
    pixel(x,y,255,0);pixel(x+width-1,y+height-1,255,0);
    if(x)pixel(x-1,h/2,0,0);
    if(y)pixel(w/2,y-1,0,0);
    if(x+width<w)pixel(x+width,h/2,0,0);
    if(y+height<h)pixel(w/2,y+height,0,0);
    worldOverlayProjection(f.w,f.h,scene);
    glScalef(f.w/320.f,f.h/240.f,1);
    glColor3f(0,1,0);
    glRecti(8,197,312,209);
    int row=y+(int)(height*(scene?7./180:37./240));
    pixel(w/2,row,0,255);
    pixel(w/2,y,255,0);
    worldProjectionEnd(scene);
    assert(!glIsEnabled(GL_SCISSOR_TEST) && glGetError()==GL_NO_ERROR);
}
int main(void){
    EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    assert(eglInitialize(d,NULL,NULL) && eglBindAPI(EGL_OPENGL_API));
    EGLint req[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_BIT,
                  EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE},n;
    EGLConfig cfg;
    assert(eglChooseConfig(d,req,&cfg,1,&n) && n==1);
    EGLint dim[]={EGL_WIDTH,1920,EGL_HEIGHT,1080,EGL_NONE};
    EGLSurface s=eglCreatePbufferSurface(d,cfg,dim);
    EGLContext c=eglCreateContext(d,cfg,EGL_NO_CONTEXT,NULL);
    assert(eglMakeCurrent(d,s,s,c));
    glClearColor(1,0,0,1);
    check(1264,761,0,1264,761);
    check(1264,761,1,1264,711);
    check(320,240,1,320,180);
    check(1280,720,1,1280,720);
    check(1920,801,1,1424,801);
    check(601,1080,1,601,338);
    check(1264,761,0,1264,761);
    eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(d,c);eglDestroySurface(d,s);eglTerminate(d);
    puts("Original focal length, scene crop, subtitle position and gameplay return passed");
}
'''

if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'projection'
        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-I', NATIVE,
                        '-x', 'c', '-', '-o', exe, '-lEGL', '-lGL', '-lm'],
                       input=TEST, text=True, check=True)
        subprocess.run([exe], cwd=tmp, check=True, env=dict(
            os.environ, EGL_PLATFORM='surfaceless', LIBGL_ALWAYS_SOFTWARE='1', LP_NUM_THREADS='1'))
