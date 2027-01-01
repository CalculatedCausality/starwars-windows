"""Compare visible shield strips and final GL state with the uncropped renderer.

Run from the repository root on Linux with clang and Git history through 459c7a5.
"""
from pathlib import Path
import subprocess
import tempfile


def section(text, first, end):
    start = text.index(first)
    return text[start:text.index(end, start)]


HOST = r'''
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned u32;
typedef struct {float x,y,z;} Vec;
typedef struct {short x,y,z,height;} Body;
typedef struct {int health;} Actor;
enum {GL_TEXTURE_2D=1,GL_TRIANGLE_STRIP,GL_PROJECTION_MATRIX,GL_MODELVIEW_MATRIX};
static Vec eye;
static unsigned fxPictures[7]={0,0,0,0,0,0,17};
static float view[16],projection[16];
static void glGetFloatv(int which,float *m){
    memcpy(m,which==GL_MODELVIEW_MATRIX?view:projection,sizeof view);
}
typedef struct {float r,g,b,a,u,v;int texture,enabled;} State;
static State state;
static int strips,count,inside;
static struct {State attributes;Vec point;} vertices[2][8*130];
static int stream;
static void glBindTexture(int t,int id){assert(t==GL_TEXTURE_2D);state.texture=id;}
static void glEnable(int t){assert(t==GL_TEXTURE_2D);state.enabled=1;}
static void glDisable(int t){assert(t==GL_TEXTURE_2D);state.enabled=0;}
static void glBegin(int mode){assert(mode==GL_TRIANGLE_STRIP && !inside);inside=1;}
static void glEnd(void){strips++;assert(inside && count==130*strips);inside=0;}
static void glColor4f(float r,float g,float b,float a){
    state.r=r;state.g=g;state.b=b;state.a=a;
}
static void glTexCoord2f(float u,float v){state.u=u;state.v=v;}
static void glVertex3f(float x,float y,float z){
    assert(inside && state.enabled && count<8*130);
    vertices[stream][count].point=(Vec){x,y,z};
    vertices[stream][count++].attributes=state;
}
'''

TEST = r'''
// A strip can cross the screen with all its vertices outside. Dropping it
// requires one common plane for every vertex of the original hemisphere.
static unsigned outcode(Vec p){
    double u=p.x-eye.x,v=p.y-eye.y,w=p.z-eye.z;
    double x=(u*fxRight.x+v*fxRight.y+w*fxRight.z)*projection[0];
    double y=(u*fxUp.x+v*fxUp.y+w*fxUp.z)*projection[5];
    double z=u*fxForward.x+v*fxForward.y+w*fxForward.z;
    return (z<4) | (x>z)<<1 | (-x>z)<<2 | (y>z)<<3 | (-y>z)<<4;
}
int main(void){
    int kept=0,culled=0;
    srand(37);
    for(int frame=0;frame<160;frame++){
        float yaw=frame*.159f,pitch=(frame%15-7)*.21f;
        float c=cosf(yaw),s=sinf(yaw),h=cosf(pitch),v=sinf(pitch);
        fxRight=(Vec){c,-s,0};fxUp=(Vec){-s*v,-c*v,h};fxForward=(Vec){s*h,c*h,v};
        eye=(Vec){rand()%48000-24000,rand()%48000-24000,rand()%48000-24000};
        float a[]={c,-s*v,-s*h,0,-s,-c*v,-c*h,0,0,h,-v,0,0,0,0,1};
        for(int i=0;i<3;i++)a[12+i]=-a[i]*eye.x-a[i+4]*eye.y-a[i+8]*eye.z;
        memcpy(view,a,sizeof a);
        projection[11]=frame%10 ? -1 : 0; // Unknown projections keep all strips.
        projection[0]=frame%2 ? 1.6f : .9f;
        projection[5]=frame%3 ? 1.6f : 4.f*256/360;
        projection[8]=frame%10==1 ? .5f : 0;
        ModelView world=modelView();
        HaloPass pass={.view=&world};
        for(int n=0;n<40;n++){
            Body b={eye.x+rand()%9001-4500,eye.y+rand()%9001-4500,eye.z+rand()%9001-4500,101+n};
            Actor owner={50+n};
            NativeHalo halo={&b,n%2?&owner:NULL,100,n%6*256,n%7?37:192,1,(u32)rand()};
            State start={.a=1,.texture=29,.enabled=n%2};
            state=start;stream=strips=count=0;
            reference(&halo);
            State expected=state;
            int total=count;
            assert(!inside && (!total || total==8*130));
            state=start;stream=1;strips=count=0;
            fxHalo(&halo,&pass);
            assert(!inside && !memcmp(&state,&expected,sizeof state) && originalCount==drawnHalos);
            if(count==total){
                assert(!memcmp(vertices[0],vertices[1],count*sizeof vertices[0][0]));
                kept+=count!=0;
            }else{
                assert(!count && projection[11]==-1 && projection[8]==0);
                unsigned common=31;
                for(int k=0;k<total;k++)common&=outcode(vertices[0][k].point);
                assert(common);
                culled++;
            }
        }
    }
    assert(kept && culled);
    printf("%d identical shields, %d fully outside, all final states matched\n",kept,culled);
}
'''


def check(native):
    effects = (native / 'effects.h').read_text()
    models = (native / 'models.h').read_text()
    old = subprocess.check_output(['git', 'show', '459c7a5:native/effects.h'], text=True)
    start, end = 'static unsigned drawnHalos;', '// level.c, trigger 20'
    code = (HOST + section((native / 'halos.h').read_text(), 'typedef struct {', 'static NativeHalo *halos;')
            + section(effects, 'static Vec fxOffset', 'static Vec fxPoint')
            + section(effects, 'static Vec fxRight', 'static float fxPixel')
            + section(models, 'typedef struct {float view[16]', 'static int outsideView(')
            + section(old, start, end).replace('fxHalo(', 'reference(').replace('drawnHalos', 'originalCount')
            + section(effects, start, end) + TEST)
    with tempfile.TemporaryDirectory() as work:
        exe = Path(work) / 'halos'
        subprocess.run(['clang', '-std=c11', '-O2', '-x', 'c', '-', '-o', exe, '-lm'],
                       input=code, text=True, check=True)
        subprocess.run([exe], check=True)


if __name__ == '__main__':
    check(Path('native'))
