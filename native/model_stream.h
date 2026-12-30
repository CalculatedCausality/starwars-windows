// A full field can exceed a million vertices. Emit directly into one of
// three regions in a 90 MiB coherent OpenGL buffer. Never wait for the GPU
// or reuse a region before the last draw has completed.
#include <stddef.h>
enum {
    MODEL_BUFFER=0x8892, MODEL_VERTICES=1310720, MODEL_REGIONS=3,
    MODEL_WRITE=2, MODEL_PERSISTENT=64, MODEL_COHERENT=128,
    MODEL_COMMANDS_COMPLETE=0x9117, MODEL_SIGNALED=0x911A,
    MODEL_TIMEOUT=0x911B, MODEL_SATISFIED=0x911C
};
static struct {
    void (APIENTRY *gen)(GLsizei,GLuint *);
    void (APIENTRY *bind)(GLenum,GLuint);
    void (APIENTRY *storage)(GLenum,ptrdiff_t,const void *,GLbitfield);
    void *(APIENTRY *map)(GLenum,ptrdiff_t,ptrdiff_t,GLbitfield);
    void (APIENTRY *remove)(GLsizei,const GLuint *);
    void *(APIENTRY *fence)(GLenum,GLbitfield);
    GLenum (APIENTRY *wait)(void *,GLbitfield,uint64_t);
    void (APIENTRY *release)(void *);
    GLuint id;
    void *busy[MODEL_REGIONS];
    ModelVertex *mapped;
    unsigned region,frames;
    int attempted;
} modelStream;

static void closeModelStream(void){
    for(unsigned i=0;i<MODEL_REGIONS;i++){
        if(modelStream.busy[i])modelStream.release(modelStream.busy[i]);
        modelStream.busy[i]=NULL;
    }
    // Deleting a mapped buffer unmaps it. Outstanding draws keep their data.
    if(modelStream.id)modelStream.remove(1,&modelStream.id);
    modelStream.id=0;
    modelStream.mapped=NULL;
}
static void openModelStream(void){
    modelStream.attempted=1;
    if(getenv("TPM_CLIENT_ARRAYS"))return;
    const char *v=(const char *)glGetString(GL_VERSION);
    int major,minor;
    if(!v || sscanf(v,"%d.%d",&major,&minor)!=2 || major<4 || (major==4 && minor<4))return;
#define MODEL_PROC(f,n) do { PROC p=wglGetProcAddress("gl" #n); \
    if((uintptr_t)p<=3 || (uintptr_t)p==UINTPTR_MAX)return; \
    modelStream.f=(__typeof__(modelStream.f))p; } while(0)
    MODEL_PROC(gen,GenBuffers);
    MODEL_PROC(bind,BindBuffer);
    MODEL_PROC(storage,BufferStorage);
    MODEL_PROC(map,MapBufferRange);
    MODEL_PROC(remove,DeleteBuffers);
    MODEL_PROC(fence,FenceSync);
    MODEL_PROC(wait,ClientWaitSync);
    MODEL_PROC(release,DeleteSync);
#undef MODEL_PROC
    CHECK(glGetError()==GL_NO_ERROR);
    const GLbitfield flags=MODEL_WRITE|MODEL_PERSISTENT|MODEL_COHERENT;
    const ptrdiff_t bytes=MODEL_REGIONS*MODEL_VERTICES*sizeof(ModelVertex);
    modelStream.gen(1,&modelStream.id);
    if(glGetError()==GL_NO_ERROR && modelStream.id){
        modelStream.bind(MODEL_BUFFER,modelStream.id);
        if(glGetError()==GL_NO_ERROR){
            modelStream.storage(MODEL_BUFFER,bytes,NULL,flags);
            if(glGetError()==GL_NO_ERROR){
                modelStream.mapped=modelStream.map(MODEL_BUFFER,0,bytes,flags);
                if(glGetError()!=GL_NO_ERROR)modelStream.mapped=NULL;
            }
        }
        modelStream.bind(MODEL_BUFFER,0);
    }
    if(!modelStream.mapped)closeModelStream();
    CHECK(glGetError()==GL_NO_ERROR);
}
static int acquireRegion(void){
    if(!modelStream.attempted)openModelStream();
    if(!modelStream.mapped)return 0;
    unsigned s=modelStream.region;
    if(modelStream.busy[s]){
        GLenum status=modelStream.wait(modelStream.busy[s],0,0);
        if(status==MODEL_TIMEOUT)return 0;
        if(status!=MODEL_SIGNALED && status!=MODEL_SATISFIED){
            glGetError(); // Failed wait: retire the buffer and use client arrays.
            closeModelStream();
            return 0;
        }
        modelStream.release(modelStream.busy[s]);
        modelStream.busy[s]=NULL;
    }
    return 1;
}
// Treat all loaded tables as one sequence for reservation, fallback and
// fencing. Campaign materials retain their original order and addresses.
static Material *streamMaterial(unsigned i){
    if(i<materialCount)return materials+i;
    i-=materialCount;
    for(unsigned j=0;j<DR_BANKS;j++){
        if(i<drillBanks[j].count)return drillBanks[j].table+i;
        i-=drillBanks[j].count;
    }
    return NULL;
}
// Last frame's counts only predict space. Leave up to 32 extra triangles
// per active material, sharing the remaining room in proportion to size.
// New materials and any excess stay on the CPU, in original draw order.
static void beginModelStream(void){
    unsigned total=0,used=0;
    Material *m;
    for(unsigned i=0;(m=streamMaterial(i));i++){
        unsigned n=m->previous;
        if(!n)continue;
        if(n>MODEL_VERTICES-total)return;
        total+=n;used++;
    }
    if(total<65536 || !acquireRegion())return;
    unsigned extra=MODEL_VERTICES-total,small=min(96u,extra/used);
    extra-=small*used;
    unsigned first=modelStream.region*MODEL_VERTICES;
    for(unsigned i=0;(m=streamMaterial(i));i++){
        if(!m->previous)continue;
        m->cpu=m->triangles;m->cpuCapacity=m->capacity;
        m->first=first;m->mapped=1;
        m->capacity=m->previous+small+(unsigned)((uint64_t)extra*m->previous/total);
        m->triangles=modelStream.mapped+first;
        first+=m->capacity;
    }
    CHECK(first<=(modelStream.region+1)*MODEL_VERTICES);
}
static void streamModels(void){
    unsigned s=modelStream.region;
    int streamed=0;
    Material *m;
    for(unsigned i=0;(m=streamMaterial(i));i++){
        if(m->mapped)finishMapped(m);
        m->previous=m->prefix+m->count;
        if(!m->previous)continue;
        glBindTexture(GL_TEXTURE_2D,m->id);
        if(m->prefix && !streamed){
            glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
            modelStream.bind(MODEL_BUFFER,modelStream.id);
            glVertexPointer(3,GL_FLOAT,sizeof(ModelVertex),NULL);
            glTexCoordPointer(2,GL_FLOAT,sizeof(ModelVertex),(void *)offsetof(ModelVertex,vertex.u));
            glColorPointer(4,GL_UNSIGNED_BYTE,sizeof(ModelVertex),(void *)offsetof(ModelVertex,tint));
            streamed=1;
        }
        if(m->prefix)glDrawArrays(GL_TRIANGLES,m->first,m->prefix);
        if(m->count){
            if(streamed){
                glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
                modelStream.bind(MODEL_BUFFER,0);
            }
            glVertexPointer(3,GL_FLOAT,sizeof(ModelVertex),m->triangles);
            glTexCoordPointer(2,GL_FLOAT,sizeof(ModelVertex),&m->triangles[0].vertex.u);
            glColorPointer(4,GL_UNSIGNED_BYTE,sizeof(ModelVertex),&m->triangles[0].tint);
            glDrawArrays(GL_TRIANGLES,0,m->count);
            if(streamed)glPopClientAttrib();
        }
        m->prefix=m->count=0;
    }
    if(!streamed)return;
    modelStream.bind(MODEL_BUFFER,0);
    glPopClientAttrib();
    CHECK(glGetError()==GL_NO_ERROR);
    modelStream.busy[s]=modelStream.fence(MODEL_COMMANDS_COMPLETE,0);
    // The draws already happened. Fall back from the next frame onward.
    if(glGetError()!=GL_NO_ERROR || !modelStream.busy[s])closeModelStream();
    modelStream.region=(s+1)%MODEL_REGIONS;
    modelStream.frames++;
}
