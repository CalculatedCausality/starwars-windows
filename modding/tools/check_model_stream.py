"""Linux host: nice -n 10 python3 -IB modding/tools/check_model_stream.py"""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / 'native'
models = (native / 'models.h').read_text()
source = r'''
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define APIENTRY
#define CHECK assert
#define min(a,b) ((a)<(b)?(a):(b))
typedef unsigned GLenum,GLuint,GLbitfield,u32;
typedef int GLsizei;
typedef void (*PROC)(void);
typedef struct {float x,y,z,u,v;} Vertex;
'''
source += models[models.index('typedef struct {Vertex vertex;'):models.index('static Material hull;')]
source += models[models.index('static void finishMapped('):models.index('// draw.c draw_shiny')]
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
static unsigned bindings[2];
static uintptr_t base,saved[2];
static void glPushClientAttrib(unsigned bit){
    assert(bit==GL_CLIENT_VERTEX_ARRAY_BIT&&pushed<2);
    bindings[pushed]=bound;saved[pushed++]=base;
}
static void glPopClientAttrib(void){
    assert(pushed&&!bound);
    bound=bindings[--pushed];base=saved[pushed];
}
#define POINTER(name,n,type,offset) \
static void name(int size,unsigned t,int stride,const void *p){ \
    if(!offset)base=(uintptr_t)p; \
    assert((bound?(pushed==1&&!base):!!base)&&size==n&&t==type&&stride==24&&(uintptr_t)p==base+offset); }
POINTER(glVertexPointer,3,GL_FLOAT,0)
POINTER(glTexCoordPointer,2,GL_FLOAT,12)
POINTER(glColorPointer,4,GL_UNSIGNED_BYTE,20)
#include "model_stream.h"

enum {A=9,B=65529,OVER=3*(MODEL_VERTICES/3+1)};
static ModelVertex gpu[3*MODEL_VERTICES],expected[3*MODEL_VERTICES];
static Material batch[3]={{.id=8},{.id=99},{.id=17}};
static unsigned sizes[3],seen[3],seed,gpuDraws;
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
    assert(condition==MODEL_COMMANDS_COMPLETE&&!flags&&gpuDraws&&!syncs[slot]);
    assert(!memcmp(sizes,seen,sizeof sizes));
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
static ModelVertex vertex(unsigned i,unsigned k){
    return (ModelVertex){{i,k,-(float)k,.25f,.75f},seed+k};
}
static void glDrawArrays(unsigned mode,int first,int count){
    unsigned i=0;
    while(i<3&&seen[i]==sizes[i])i++;
    assert(i<3&&texture==batch[i].id&&mode==GL_TRIANGLES);
    assert(count>0&&count%3==0&&seen[i]+count<=sizes[i]);
    const ModelVertex *v=(const ModelVertex *)base;
    if(bound){
        assert(!syncs[slot]&&!seen[i]&&bound==live&&pushed==1&&!base);
        assert(first>=slot*MODEL_VERTICES&&first+count<=(slot+1)*MODEL_VERTICES);
        v=gpu+first;gpuDraws++;
    }else assert(!first&&v==batch[i].triangles);
    for(int k=0;k<count;k++){
        ModelVertex want=vertex(i,seen[i]++);
        assert(!memcmp(v+k,&want,sizeof want));
        if(bound)expected[first+k]=want;
    }
    draws++;
}
static void render(unsigned region,unsigned a,unsigned b,unsigned c,unsigned gpuCount,unsigned cpuCount){
    slot=region;draws=gpuDraws=0;seed+=1000000;
    sizes[0]=a;sizes[1]=b;sizes[2]=c;
    memset(seen,0,sizeof seen);
    unsigned frames=modelStream.frames;
    beginModelStream();
    for(unsigned i=0;i<3;i++){
        Material *m=batch+i;
        reserveVertices(m,0);
        for(unsigned j=0;j<sizes[i];){
            unsigned n=min(9u,sizes[i]-j);
            reserveVertices(m,n);
            for(unsigned k=0;k<n;k++)m->triangles[m->count++]=vertex(i,j++);
        }
    }
    streamModels();
    assert(draws==gpuCount+cpuCount&&gpuDraws==gpuCount);
    assert(modelStream.frames==frames+!!gpuCount&&!bound&&!pushed&&!error);
    assert(!memcmp(sizes,seen,sizeof sizes)&&!memcmp(gpu,expected,sizeof gpu));
    for(unsigned i=0;i<3;i++){
        Material *m=batch+i;
        assert(!m->mapped&&!m->prefix&&!m->count&&m->previous==sizes[i]);
    }
}
static void frame(unsigned region,unsigned count,int success){
    batch[0].previous=A;batch[1].previous=0;batch[2].previous=count;
    render(region,A,0,count,success?2:0,success?0:2);
}
int main(void){
    materials=batch;materialCount=3;
    render(0,A,0,B,0,2);
    frame(0,65535-A,0);frame(0,OVER-A,0);
    assert(!modelStream.attempted);
    assert(!setenv("TPM_CLIENT_ARRAYS","1",1));
    frame(0,B,0);assert(!live);assert(!unsetenv("TPM_CLIENT_ARRAYS"));
    memset(&modelStream,0,sizeof modelStream);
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
    failFence=0;
    memset(&modelStream,0,sizeof modelStream);
    // A grows through its allocation; a new texture appears before the
    // final mapped draw. All three fit on the following frame.
    render(0,3000,42,B,2,2);
    render(1,3000,42,B,3,0);
    render(2,0,0,0,0,0);
    render(2,A,0,B,0,2);
    render(2,A,0,B,2,0);
    status=MODEL_SIGNALED;
    render(0,A,0,OVER,2,1);
    render(1,A,0,B,0,2);
    render(1,A,0,B,2,0);
    frame(2,1003707-A,1); // observed peak on the 2,048 field
    closeModelStream();
    for(unsigned i=0;i<3;i++)free(batch[i].triangles);
}
'''

with TemporaryDirectory(dir='/tmp/opencode') as directory:
    binary = Path(directory) / 'stream'
    subprocess.run(['cc', '-std=c11', '-O2', '-Werror', '-I', native, '-x', 'c', '-', '-o', binary],
                   input=source, text=True, check=True)
    subprocess.run([binary], cwd=directory, env={}, check=True)
