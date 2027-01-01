"""nice -n 10 python3 -IB modding/tools/check_world_fade.py (Mesa EGL, no window)."""
import os
from pathlib import Path
import subprocess
import tempfile

native = Path(__file__).resolve().parents[2] / "native"
terrain = (native / "terrain_draw.h").read_text()
source = r'''
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <EGL/egl.h>
#include <GL/gl.h>
typedef void (*PROC)(void);
#define wglGetProcAddress eglGetProcAddress
#define CHECK assert
typedef unsigned char u8;
typedef struct {float x,y,z;} Vec;
typedef struct {Vec p;float u,v;} Vertex;
static unsigned word(const u8 *p){unsigned w;memcpy(&w,p,4);return w;}
static unsigned kinds[]={0,0xff000001,0,0x01000002,0,0x01000003};
static u8 *D_8009A994=(u8*)kinds,*D_80099128=(u8*)(kinds+6);
static struct {unsigned time;} clockData,*D_8009A9A0=&clockData;
static Vertex mesh[12];
static unsigned atlasSize;
#include "world_draw.h"
#include "texture_anim.h"
''' + terrain[terrain.index("static WorldDraw terrainDraw;"):terrain.index('#include "city.h"')] + '''
#include "world_fade.h"
static void fadeWeaponLights(void){} // This terrain fixture has no weapon lights.
''' + terrain[terrain.index("static const int triangleOrder"): ] + r'''
static WorldGroups groups;
static void clear(float blue){
    glClearColor(0,0,blue,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
}
static void pixel(int x,int r,int g,int b){
    u8 c[4];
    glReadPixels(x,8,1,1,GL_RGBA,GL_UNSIGNED_BYTE,c);
    assert(glGetError()==GL_NO_ERROR);
    if(abs(c[0]-r)>2 || abs(c[1]-g)>2 || abs(c[2]-b)>2){
        fprintf(stderr,"%d: %u %u %u expected %d %d %d\n",x,c[0],c[1],c[2],r,g,b);
        abort();
    }
}
static void build(unsigned what){
    WorldDraw *g=&terrainDraw;
    terrainFadeClear();
    g->count=animCount=0;
    int ids[]={0,1,2,3};
    Vec corners[]={{-1,-1,0},{1,-1,0},{-1,1,0},{1,1,0}};
    for(int i=0;i<6;i++)mesh[i].p=corners[triangleOrder[i]];
    paintFace(0,6,what&4095,0,NULL,ids);
    terrainFadeRegister(0,6,what,2u<<24);
    g->fixed=g->count;animFixed=animCount;
    terrainFadeRefresh();
}
static void draw(int light){
    groups.brightness[1]=groups.brightness[0]=light;
    terrainFadeRefresh();
    WorldDraw *g=&terrainDraw;
    Vertex saved[6];memcpy(saved,mesh,sizeof saved);
    clear(0);
    worldBegin(g,mesh,(Vec){0},0,0,1);
    worldOpaque(g,mesh,0,6);
    worldEnd();
    worldTransparent(g,mesh,1);
    assert(!memcmp(saved,mesh,sizeof saved));
}
int main(void){
    EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);
    assert(eglInitialize(d,NULL,NULL) && eglBindAPI(EGL_OPENGL_API));
    EGLint cfg[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_BIT,
                  EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_DEPTH_SIZE,16,EGL_NONE};
    EGLConfig config;EGLint n;
    assert(eglChooseConfig(d,cfg,&config,1,&n) && n==1);
    EGLint size[]={EGL_WIDTH,30,EGL_HEIGHT,18,EGL_NONE};
    EGLSurface surface=eglCreatePbufferSurface(d,config,size);
    EGLContext context=eglCreateContext(d,config,EGL_NO_CONTEXT,NULL);
    assert(eglMakeCurrent(d,surface,surface,context));
    glEnable(GL_DEPTH_TEST);
    WorldDraw *g=&terrainDraw;
    u8 table[24*6]={0},data[4+512*16]={16,0,0,1};
    data[6]=31;data[8]=0xe0;data[9]=0x83;
    memset(data+36,0x11,16);memset(data+52,0x22,16);
    for(unsigned i=0;i<6;i++){
        unsigned page=5|(1<<23)|(i==2?0x4000:i==3?0x30:0);
        memcpy(table+24*i,&page,4);
        table[24*i+6]=table[24*i+10]=63;
    }
    assert(worldTilesInit(&g->tiles,table,6,0) && worldReserve(g,12));
    assert(!worldAnimationsInit(&animations,NULL,0,worldAnimationTextureCount(sizeof table)));
    animations.count=1;
    animations.tiles[0]=(WorldAnimation){1,1,4,2,960,0};
    registerAnimation(0);
    terrainFadeInit(&groups);terrainFadeSlots();
    atlasSize=g->tiles.size;
    assert(worldUpload(g,data,sizeof data,NULL,6));
    assert(!worldWinding(0));
    build(0xff000001);
    groups.brightness[0]=255;
    terrainFadeRefresh();
    assert(g->index[1]==0); /* cell mask: group 1 remains dark */
    draw(255);pixel(4,255,0,0);pixel(24,0,255,0);
    clear(1);
    glEnable(GL_SCISSOR_TEST);glScissor(0,0,20,18);clear(.5f);glDisable(GL_SCISSOR_TEST);
    terrainFadeCapture(0,0,30,18);
    draw(127);pixel(4,127,0,0);pixel(17,0,127,77);pixel(24,0,127,153);
    animateTerrain();assert(g->layers[0].texture==4);
    draw(0);pixel(4,0,0,0);pixel(24,0,0,0);
    draw(255);pixel(4,255,0,0);pixel(24,0,255,0);
    build(0x01800001);
    draw(127);pixel(4,255,0,0);pixel(24,0,128,0);
    draw(95);pixel(4,0,0,0);pixel(24,0,0,0);
    build(0x01000002);
    draw(127);pixel(4,255,0,0);pixel(24,0,255,153);
    build(0x01000003);
    draw(127);pixel(4,63,0,0);pixel(24,0,16,217);
    draw(15);pixel(17,0,2,137);
    /* Cropped cinematics copy the picture without the side bars. */
    clear(0);
    glEnable(GL_SCISSOR_TEST);glScissor(9,3,12,12);clear(.5f);glDisable(GL_SCISSOR_TEST);
    terrainFadeCapture(9,3,12,12);
    draw(15);pixel(24,0,2,137);
    terrainFadeCapture(0,0,0,0);assert(!terrainFade.width);
    terrainFadeFinish();
    build(0xff000001);assert(!g->count);
    draw(0);pixel(4,255,0,0);
    worldFree(g);free(animFaces);
    eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
    eglDestroyContext(d,context);eglDestroySurface(d,surface);eglTerminate(d);
    puts("World group cutaways, STP splits, animation and GL history passed");
}
'''

if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "fade"
        subprocess.run(["cc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-I", native,
                        "-x", "c", "-", "-o", exe, "-lEGL", "-lGL", "-lm"],
                       input=source, text=True, check=True)
        subprocess.run([exe], check=True, cwd=tmp, env=dict(
            os.environ, EGL_PLATFORM="surfaceless", LIBGL_ALWAYS_SOFTWARE="1", LP_NUM_THREADS="1"))
