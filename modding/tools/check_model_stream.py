"""Linux host: nice -n 10 python3 -IB modding/tools/check_model_stream.py"""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / 'native'
models = (native / 'models.h').read_text()
source = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define APIENTRY
#define CHECK assert
typedef unsigned GLenum,GLuint,GLbitfield,u32;
typedef int GLsizei;
typedef void (*PROC)(void);
typedef struct {float x,y,z,u,v;} Vertex;
'''
source += models[models.index('typedef struct {Vertex vertex;'):models.index('static Material hull;')]
source += r'''
enum {GL_NO_ERROR,GL_VERSION,GL_CLIENT_VERTEX_ARRAY_BIT,GL_FLOAT,GL_UNSIGNED_BYTE,
      GL_TEXTURE_2D,GL_TRIANGLES};
static const char *version="4.4";
static unsigned error,bound,pushed,texture,draws,slot,live,waits,status,failFence,failStorage,failMap;
static int syncs[3];
static const char *glGetString(unsigned key){assert(key==GL_VERSION);return version;}
static unsigned glGetError(void){unsigned e=error;error=0;return e;}
static PROC wglGetProcAddress(const char *);
static void glDrawArrays(unsigned,int,int);
static void glBindTexture(unsigned t,unsigned id){assert(t==GL_TEXTURE_2D);texture=id;}
static void glPushClientAttrib(unsigned bit){assert(bit==GL_CLIENT_VERTEX_ARRAY_BIT&&!pushed);pushed=1;}
static void glPopClientAttrib(void){assert(pushed&&!bound);pushed=0;}
#define POINTER(name,n,type,offset) \
static void name(int size,unsigned t,int stride,const void *p){ \
    assert(bound&&pushed&&size==n&&t==type&&stride==24&&(uintptr_t)p==offset); }
POINTER(glVertexPointer,3,GL_FLOAT,0)
POINTER(glTexCoordPointer,2,GL_FLOAT,12)
POINTER(glColorPointer,4,GL_UNSIGNED_BYTE,20)
#include "model_stream.h"

enum {A=9,B=65529};
static ModelVertex gpu[3*MODEL_VERTICES],expected[3*MODEL_VERTICES],a[A],b[MODEL_VERTICES];
static void gen(int n,unsigned *id){assert(n==1&&!live);*id=live=42;}
static void bind(unsigned t,unsigned id){assert(t==MODEL_BUFFER&&live&&(!id||id==live));bound=id;}
static void storage(unsigned t,ptrdiff_t bytes,const void *p,unsigned flags){
    assert(bound&&t==MODEL_BUFFER&&bytes==sizeof gpu&&!p&&flags==194);
    if(failStorage)error=1;
}
static void *map(unsigned t,ptrdiff_t start,ptrdiff_t bytes,unsigned flags){
    assert(!start&&!failStorage);storage(t,bytes,NULL,flags);
    if(failMap){error=1;return NULL;}
    return gpu;
}
static void dispose(int n,const unsigned *id){
    assert(n==1&&live&&*id==live&&!bound);
    assert(!syncs[0]&&!syncs[1]&&!syncs[2]);live=0;
}
static void *fence(unsigned condition,unsigned flags){
    assert(condition==MODEL_COMMANDS_COMPLETE&&!flags&&draws==2&&!syncs[slot]);
    if(failFence){error=1;return NULL;}
    syncs[slot]=1;return syncs+slot;
}
static unsigned waitSync(void *p,unsigned flags,uint64_t timeout){
    assert(p==syncs+slot&&syncs[slot]&&!flags&&!timeout);
    waits++;
    if(status==0x911D)error=1;
    return status;
}
static void release(void *p){
    int *s=p;assert(*s==1);*s=0;
}
static PROC wglGetProcAddress(const char *name){
#define PROC_FOR(n,f) if(!strcmp(name,"gl" #n))return (PROC)f
    PROC_FOR(GenBuffers,gen);PROC_FOR(BindBuffer,bind);
    PROC_FOR(BufferStorage,storage);PROC_FOR(MapBufferRange,map);
    PROC_FOR(DeleteBuffers,dispose);PROC_FOR(FenceSync,fence);
    PROC_FOR(ClientWaitSync,waitSync);PROC_FOR(DeleteSync,release);
    abort();
}
static void glDrawArrays(unsigned mode,int first,int count){
    assert(bound&&pushed&&mode==GL_TRIANGLES&&draws<2&&!syncs[slot]);
    assert(texture==(draws?17:8)&&count==(draws?B:A));
    assert(first==slot*MODEL_VERTICES+(draws?A:0));
    assert(!memcmp(gpu+first,expected+first,count*sizeof *gpu));
    draws++;
}
static void frame(unsigned region,unsigned count,int success){
    static unsigned seed;
    slot=region;draws=0;
    seed+=1000000;
    for(unsigned i=0;i<A;i++)a[i].tint=seed+i;
    for(unsigned i=0;i<count;i++)b[i].tint=seed+A+i;
    Material batch[]={{.id=8,.count=A,.triangles=a},{.id=99},{.id=17,.count=count,.triangles=b}};
    materials=batch;materialCount=3;
    Material after[3];memcpy(after,batch,sizeof batch);
    if(success){
        ModelVertex *dest=expected+slot*MODEL_VERTICES;
        memcpy(dest,a,sizeof a);memcpy(dest+A,b,B*sizeof *b);
        after[0].count=after[2].count=0;
    }
    unsigned frames=modelStream.frames;
    assert(streamModels()==success&&draws==2*success&&modelStream.frames==frames+success);
    assert(!bound&&!pushed&&!error&&!memcmp(batch,after,sizeof batch));
    for(unsigned i=0;i<A;i++)assert(a[i].tint==seed+i);
    for(unsigned i=0;i<count;i++)assert(b[i].tint==seed+A+i);
    assert(!memcmp(gpu,expected,sizeof gpu));
    materials=NULL;
}
int main(void){
    frame(0,65535-A,0);frame(0,MODEL_VERTICES-A+2,0);
    assert(!modelStream.attempted);
    version="4.3";frame(0,B,0);assert(!live);
    memset(&modelStream,0,sizeof modelStream);version="4.4";
    failStorage=1;frame(0,B,0);assert(!live);failStorage=0;frame(0,B,0);
    memset(&modelStream,0,sizeof modelStream);
    failMap=1;frame(0,B,0);assert(!live);failMap=0;frame(0,B,0);
    memset(&modelStream,0,sizeof modelStream);
    for(unsigned i=0;i<3;i++)frame(i,B,1);
    status=MODEL_TIMEOUT;frame(0,B,0);assert(waits==1&&syncs[0]);
    status=MODEL_SIGNALED;frame(0,B,1);assert(waits==2);
    status=MODEL_SATISFIED;frame(1,B,1);assert(waits==3);
    status=0x911D;frame(2,B,0);assert(waits==4&&!live);
    frame(2,B,0);assert(!live);
    memset(&modelStream,0,sizeof modelStream);
    frame(0,B,1);failFence=1;frame(1,B,1);assert(!live);
    frame(2,B,0);assert(!live);
    closeModelStream();
}
'''

with TemporaryDirectory(dir='/tmp/opencode') as directory:
    binary = Path(directory) / 'stream'
    subprocess.run(['cc', '-std=c11', '-O2', '-Werror', '-I', native, '-x', 'c', '-', '-o', binary],
                   input=source, text=True, check=True)
    subprocess.run([binary], cwd=directory, env={}, check=True)
