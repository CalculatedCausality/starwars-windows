/* Fixed-function calls used by the viewer. Geometry and state live in the
   worker's Wasm heap; only completed packets and images cross into JS. */
#include "draw.h"
#include <emscripten.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

EM_JS(void, upload, (unsigned id,int level,int w,int h,const void *pixels), {
    self.tpmGPU.upload(HEAPU8,id,level,w,h,pixels);
});
EM_JS(void, removeImage, (unsigned id), { self.tpmGPU.remove(id); });
EM_JS(void, submit, (const void *v,int n,const void *d,int count), {
    self.tpmGPU.submit(HEAPU8,v,n,d,count);
});
EM_JS(void, present, (void), { self.tpmGPU.present(); });
EM_ASYNC_JS(void, presentOnPage, (void), { await self.tpmGPU.present(); });

#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
static GLenum error;
static void fail(GLenum reason){if(!error)error=reason;}
GLenum glGetError(void){GLenum e=error;error=0;return e;}
const GLubyte *glGetString(GLenum key){
    return (const GLubyte *)(key==GL_VERSION?"1.1 TPM":"TPM Browser");
}

static void *resize(void *data,size_t n,size_t size){
    void *p=n<=SIZE_MAX/size?realloc(data,n*size):NULL;
    if(!p)abort();
    return p;
}

/* Lists contain immediate geometry, texture changes and relative transforms.
   Replay against the caller's current state: fighter meshes in particular
   omit glColor and use the caller's tint, including during shadow passes. */
enum Opcode {BEGIN,END,VERTEX,UV,COLOR,BIND,ENABLE,DISABLE,OFFSET,POINT,
             BLEND,PUSH,POP,TRANSLATE,ROTATE,SCALE};
typedef struct {
    enum Opcode op;
    union {
        unsigned u[2];float f[4];uint8_t rgba[4];
        struct {unsigned primitive,serial,first,count,end;} cache;
    };
} Command;
typedef struct {Command *data;unsigned count,cap;int valid,reserved;} List;
static List *lists,*recording;
static unsigned listCount,firstFree;
static void record(Command c){
    if(recording->count==recording->cap){
        recording->cap=recording->cap?2*recording->cap:32;
        recording->data=resize(recording->data,recording->cap,sizeof c);
    }
    recording->data[recording->count++]=c;
}
#define SAVE(...) do {if(recording){record((Command){.op=__VA_ARGS__});return;}}while(0)

typedef struct {
    float ambient[4],material[4],direction[2][3],diffuse[2][4];
} Lighting;
typedef struct {
    GLbitfield saved;
    unsigned enabled,mode;
    WebVertex current;
    float raster[2],zoom[2],line,point;
    int viewport[4],scissor[4];
    struct {unsigned id,replace;} texture;
    struct {unsigned src,dst,eq,mask,test;float ref,clear[4];} color;
    struct {unsigned func,write;} depth;
    struct {unsigned func,ref,mask,pass;} stencil;
    struct {unsigned cull,front;float factor,units;} polygon;
    struct {float color[4],start,end;} fog;
    Lighting light;
} State;
static State state={
    .mode=GL_MODELVIEW,.current={.uvq={0,0,1},.color={255,255,255,255}},
    .zoom={1,1},.point=1,.line=1,
    .color={GL_ONE,GL_ZERO,0x8006,15,GL_ALWAYS,0,{0}},
    .depth={GL_LESS,1},.stencil={GL_ALWAYS,0,255,GL_KEEP},
    .polygon={GL_BACK,GL_CCW,0,0},.fog={.end=1}
},saved[32];
static unsigned top;
enum {TEX=1,ALPHA=2,BLENDING=4,DEPTH=8,STENCIL=16,CULL=32,OFFSET_FILL=64,
      FOG=128,SCISSOR=256,LIT=512,SUN=1024,RIM=2048,NORMALIZE=4096};
static unsigned flag(GLenum cap){
    switch(cap){
    case GL_TEXTURE_2D:return TEX;
    case GL_ALPHA_TEST:return ALPHA;
    case GL_BLEND:return BLENDING;
    case GL_DEPTH_TEST:return DEPTH;
    case GL_STENCIL_TEST:return STENCIL;
    case GL_CULL_FACE:return CULL;
    case GL_CLIP_PLANE0:return 8192;
    case GL_POLYGON_OFFSET_FILL:return OFFSET_FILL;
    case GL_FOG:return FOG;
    case GL_SCISSOR_TEST:return SCISSOR;
    case GL_LIGHTING:return LIT;
    case GL_LIGHT0:return SUN;
    case GL_LIGHT1:return RIM;
    case GL_NORMALIZE:return NORMALIZE;
    default:return 0;
    }
}
void glEnable(GLenum cap){SAVE(ENABLE,.u={cap});state.enabled|=flag(cap);}
void glDisable(GLenum cap){SAVE(DISABLE,.u={cap});state.enabled&=~flag(cap);}
GLboolean glIsEnabled(GLenum cap){return !!(state.enabled&flag(cap));}
void glPushAttrib(GLbitfield mask){
    if(top==COUNT(saved))return fail(GL_STACK_OVERFLOW);
    saved[top]=state;
    saved[top++].saved=mask;
}
void glPopAttrib(void){
    if(!top)return fail(GL_STACK_UNDERFLOW);
    State *s=&saved[--top];
    unsigned m=s->saved,bits=(m&GL_ENABLE_BIT)?~0u:0;
    if(m&GL_CURRENT_BIT){state.current=s->current;memcpy(state.raster,s->raster,sizeof s->raster);}
    if(m&GL_PIXEL_MODE_BIT)memcpy(state.zoom,s->zoom,sizeof s->zoom);
    if(m&GL_VIEWPORT_BIT)memcpy(state.viewport,s->viewport,sizeof s->viewport);
    if(m&GL_SCISSOR_BIT){memcpy(state.scissor,s->scissor,sizeof s->scissor);bits|=SCISSOR;}
    if(m&GL_LINE_BIT)state.line=s->line;
    if(m&GL_POINT_BIT)state.point=s->point;
    if(m&GL_TRANSFORM_BIT){state.mode=s->mode;bits|=NORMALIZE;}
    if(m&GL_TEXTURE_BIT){state.texture=s->texture;bits|=TEX;}
    if(m&GL_COLOR_BUFFER_BIT){state.color=s->color;bits|=ALPHA|BLENDING;}
    if(m&GL_DEPTH_BUFFER_BIT){state.depth=s->depth;bits|=DEPTH;}
    if(m&GL_STENCIL_BUFFER_BIT){state.stencil=s->stencil;bits|=STENCIL;}
    if(m&GL_POLYGON_BIT){state.polygon=s->polygon;bits|=CULL|OFFSET_FILL;}
    if(m&GL_FOG_BIT){state.fog=s->fog;bits|=FOG;}
    if(m&GL_LIGHTING_BIT){state.light=s->light;bits|=LIT|SUN|RIM;}
    state.enabled=(state.enabled&~bits)|(s->enabled&bits);
}
void glAlphaFunc(GLenum test,float ref){state.color.test=test;state.color.ref=ref;}
void glBlendEquation(GLenum eq){state.color.eq=eq;}
void glBlendFunc(GLenum src,GLenum dst){
    SAVE(BLEND,.u={src,dst});
    state.color.src=src;state.color.dst=dst;
}
void glColorMask(GLboolean r,GLboolean g,GLboolean b,GLboolean a){
    state.color.mask=r+2*g+4*b+8*a;
}
void glDepthFunc(GLenum func){state.depth.func=func;}
void glDepthMask(GLboolean write){state.depth.write=write;}
void glStencilFunc(GLenum func,int ref,GLuint mask){
    state.stencil.func=func;state.stencil.ref=ref;state.stencil.mask=mask;
}
void glStencilOp(GLenum failOp,GLenum zfail,GLenum pass){
    if(failOp!=GL_KEEP || zfail!=GL_KEEP)return fail(GL_INVALID_ENUM);
    state.stencil.pass=pass;
}
void glCullFace(GLenum face){state.polygon.cull=face;}
void glFrontFace(GLenum face){state.polygon.front=face;}
void glPolygonOffset(float factor,float units){
    SAVE(OFFSET,.f={factor,units});
    state.polygon.factor=factor;state.polygon.units=units;
}
void glShadeModel(GLenum model){if(model!=GL_SMOOTH)fail(GL_INVALID_ENUM);}
void glFogfv(GLenum name,const float *v){
    if(name==GL_FOG_COLOR)memcpy(state.fog.color,v,sizeof state.fog.color);
}
void glFogi(GLenum name,int mode){if(name!=GL_FOG_MODE || mode!=GL_LINEAR)fail(GL_INVALID_ENUM);}
void glFogf(GLenum name,float f){
    if(name==GL_FOG_START)state.fog.start=f;
    if(name==GL_FOG_END)state.fog.end=f;
}
void glPointSize(float size){SAVE(POINT,.f={size});state.point=size;}
void glLineWidth(float width){state.line=width;}
static void rect(int *dst,int x,int y,int w,int h){dst[0]=x;dst[1]=y;dst[2]=w;dst[3]=h;}
void glViewport(int x,int y,int w,int h){rect(state.viewport,x,y,w,h);}
void glScissor(int x,int y,int w,int h){rect(state.scissor,x,y,w,h);}
void glGetIntegerv(GLenum key,int *v){
    switch(key){
    case GL_MAX_TEXTURE_SIZE:*v=8192;break;
    case GL_STENCIL_BITS:*v=8;break;
    case GL_TEXTURE_BINDING_2D:*v=state.texture.id;break;
    default:fail(GL_INVALID_ENUM);
    }
}

#define IDENTITY {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}
typedef float Matrix[16];
static const Matrix identity=IDENTITY;
typedef struct {Matrix m,stack[32];unsigned depth;} Transform;
static Transform view={.m=IDENTITY},projection={.m=IDENTITY},texture={.m=IDENTITY};
static Transform *active(void){
    return state.mode==GL_PROJECTION?&projection:state.mode==GL_TEXTURE?&texture:&view;
}
void glMatrixMode(GLenum mode){state.mode=mode;}
void glPushMatrix(void){
    SAVE(PUSH);
    Transform *t=active();
    if(t->depth==COUNT(t->stack))return fail(GL_STACK_OVERFLOW);
    memcpy(t->stack[t->depth++],t->m,sizeof(Matrix));
}
void glPopMatrix(void){
    SAVE(POP);
    Transform *t=active();
    if(!t->depth)return fail(GL_STACK_UNDERFLOW);
    memcpy(t->m,t->stack[--t->depth],sizeof(Matrix));
}
void glGetFloatv(GLenum key,float *v){
    const float *m=key==GL_PROJECTION_MATRIX?projection.m:key==GL_TEXTURE_MATRIX?texture.m:view.m;
    memcpy(v,m,sizeof(Matrix));
}
void glLoadMatrixf(const float *m){memcpy(active()->m,m,sizeof(Matrix));}
void glLoadIdentity(void){glLoadMatrixf(identity);}
static void transform(float *out,const float *a,const float *b){
    for(int i=0;i<4;i++)out[i]=a[i]*b[0]+a[4+i]*b[1]+a[8+i]*b[2]+a[12+i]*b[3];
}
void glMultMatrixf(const float *b){
    float *m=active()->m;
    Matrix temp;
    for(int i=0;i<16;i+=4)transform(temp+i,m,b+i);
    memcpy(m,temp,sizeof temp);
}
void glTranslatef(float x,float y,float z){
    SAVE(TRANSLATE,.f={x,y,z});
    float *m=active()->m;
    for(int i=0;i<4;i++)m[12+i]+=x*m[i]+y*m[i+4]+z*m[i+8];
}
void glScalef(float x,float y,float z){
    SAVE(SCALE,.f={x,y,z});
    float *m=active()->m;
    for(int i=0;i<4;i++){m[i]*=x;m[4+i]*=y;m[8+i]*=z;}
}
void glRotatef(float angle,float x,float y,float z){
    SAVE(ROTATE,.f={angle,x,y,z});
    float length=sqrtf(x*x+y*y+z*z);
    if(!length)return;
    x/=length;y/=length;z/=length;
    angle*=.01745329252f;
    float c=cosf(angle),s=sinf(angle),t=1-c;
    glMultMatrixf((Matrix){
        x*x*t+c,y*x*t+z*s,z*x*t-y*s,0,
        x*y*t-z*s,y*y*t+c,z*y*t+x*s,0,
        x*z*t+y*s,y*z*t-x*s,z*z*t+c,0, 0,0,0,1});
}
void glOrtho(double l,double r,double b,double t,double n,double f){
    glMultMatrixf((Matrix){2/(r-l),0,0,0, 0,2/(t-b),0,0, 0,0,-2/(f-n),0,
                           -(r+l)/(r-l),-(t+b)/(t-b),-(f+n)/(f-n),1});
}
void glFrustum(double l,double r,double b,double t,double n,double f){
    glMultMatrixf((Matrix){2*n/(r-l),0,0,0, 0,2*n/(t-b),0,0,
                           (r+l)/(r-l),(t+b)/(t-b),-(f+n)/(f-n),-1, 0,0,-2*f*n/(f-n),0});
}

/* The only client formats in the game are float XYZ, normal and ST, with
   either byte RGBA or float RGB. Pixel store is a separate attribute group. */
typedef struct {const uint8_t *base;unsigned stride,size,type,enabled;} Array;
typedef struct {int align,length,rows,pixels;} Store;
typedef struct {
    Array position,uv,color,normal;
    Store unpack,pack;
    GLbitfield saved;
} Client;
static Client client={.unpack={.align=4},.pack={.align=4}},clients[32];
static unsigned clientTop;
void glPushClientAttrib(GLbitfield mask){
    if(clientTop==COUNT(clients))return fail(GL_STACK_OVERFLOW);
    clients[clientTop]=client;
    clients[clientTop++].saved=mask;
}
void glPopClientAttrib(void){
    if(!clientTop)return fail(GL_STACK_UNDERFLOW);
    Client *c=&clients[--clientTop];
    if(c->saved&GL_CLIENT_VERTEX_ARRAY_BIT){
        client.position=c->position;client.uv=c->uv;client.color=c->color;client.normal=c->normal;
    }
    if(c->saved&GL_CLIENT_PIXEL_STORE_BIT){client.unpack=c->unpack;client.pack=c->pack;}
}
void glPixelStorei(GLenum key,int value){
    switch(key){
    case GL_UNPACK_ALIGNMENT:client.unpack.align=value;break;
    case GL_UNPACK_ROW_LENGTH:client.unpack.length=value;break;
    case GL_UNPACK_SKIP_ROWS:client.unpack.rows=value;break;
    case GL_UNPACK_SKIP_PIXELS:client.unpack.pixels=value;break;
    case GL_PACK_ALIGNMENT:client.pack.align=value;break;
    case GL_PACK_ROW_LENGTH:client.pack.length=value;break;
    case GL_PACK_SKIP_ROWS:client.pack.rows=value;break;
    case GL_PACK_SKIP_PIXELS:client.pack.pixels=value;break;
    default:fail(GL_INVALID_ENUM);
    }
}
static int stride(Store s,int width,int bpp){
    return ((s.length?s.length:width)*bpp+s.align-1)&-s.align;
}
static Array *arrayFor(GLenum key){
    switch(key){
    case GL_VERTEX_ARRAY:return &client.position;
    case GL_TEXTURE_COORD_ARRAY:return &client.uv;
    case GL_COLOR_ARRAY:return &client.color;
    default:return &client.normal;
    }
}
void glEnableClientState(GLenum key){arrayFor(key)->enabled=1;}
void glDisableClientState(GLenum key){arrayFor(key)->enabled=0;}
static void pointer(Array *a,int n,GLenum type,int step,const void *p){
    if(!step)step=n*(type==GL_FLOAT?4:1);
    *a=(Array){p,step,n,type,a->enabled};
}
void glVertexPointer(int n,GLenum type,int step,const void *p){pointer(&client.position,n,type,step,p);}
void glTexCoordPointer(int n,GLenum type,int step,const void *p){pointer(&client.uv,n,type,step,p);}
void glColorPointer(int n,GLenum type,int step,const void *p){pointer(&client.color,n,type,step,p);}
void glNormalPointer(GLenum type,int step,const void *p){pointer(&client.normal,3,type,step,p);}
void glInterleavedArrays(GLenum format,int step,const void *p){
    if(format!=GL_T2F_C4UB_V3F)return fail(GL_INVALID_ENUM);
    if(!step)step=24;
    client.normal.enabled=0;
    client.uv.enabled=client.position.enabled=client.color.enabled=1;
    glTexCoordPointer(2,GL_FLOAT,step,p);
    glColorPointer(4,GL_UNSIGNED_BYTE,step,(const uint8_t*)p+8);
    glVertexPointer(3,GL_FLOAT,step,(const uint8_t*)p+12);
}

/* Bounded packets can split even a large terrain pass. The renderer's color
   and depth attachments persist between submissions. */
static WebDraw packets[4096];
static WebVertex vertices[196608];
static unsigned nd,nv;
void glFinish(void){
    if(nd)submit(vertices,nv,packets,nd);
    nd=nv=0;
}
void webPresent(void){
    glFinish();
    if(EM_ASM_INT({return +!!self.tpmGPU.remote;}))presentOnPage();
    else present();
}
static void enqueue(WebDraw d){
    if(nd==COUNT(packets))glFinish();
    packets[nd++]=d;
}
static void windowState(WebDraw *d){
    memcpy(d->viewport,state.viewport,sizeof d->viewport);
    if(state.enabled&SCISSOR)memcpy(d->scissor,state.scissor,sizeof d->scissor);
    else d->scissor[2]=-1;
}
void glClearColor(float r,float g,float b,float a){
    memcpy(state.color.clear,(float[]){r,g,b,a},sizeof state.color.clear);
}
void glClear(GLbitfield mask){
    WebDraw d={.op=WEB_CLEAR};
    windowState(&d);
    if(mask&GL_COLOR_BUFFER_BIT)d.count|=WEB_COLOR;
    if((mask&GL_DEPTH_BUFFER_BIT)&&state.depth.write)d.count|=WEB_DEPTH;
    if(mask&GL_STENCIL_BUFFER_BIT)d.count|=WEB_STENCIL;
    memcpy(d.fog,state.color.clear,sizeof d.fog);
    enqueue(d);
}

typedef struct {
    unsigned min,mag,s,t,width,height,half;
    uint8_t *small;
} Image;
static Image *images;
static unsigned imageCap,nextImage=1;
void glGenTextures(int n,GLuint *out){
    for(int i=0;i<n;i++){
        while(nextImage<imageCap && images[nextImage].min)nextImage++;
        if(nextImage>=imageCap){
            unsigned cap=imageCap?2*imageCap:128;
            images=resize(images,cap,sizeof *images);
            memset(images+imageCap,0,(cap-imageCap)*sizeof *images);
            imageCap=cap;
        }
        images[nextImage]=(Image){.min=GL_NEAREST_MIPMAP_LINEAR,.mag=GL_LINEAR,
                                 .s=GL_REPEAT,.t=GL_REPEAT};
        out[i]=nextImage++;
    }
}
void glDeleteTextures(int n,const GLuint *ids){
    for(int i=0;i<n;i++){
        unsigned id=ids[i];
        if(!id || id>=imageCap || !images[id].min)continue;
        Image *im=images+id;
        glFinish();
        removeImage(id);
        if(im->half)removeImage(im->half);
        free(im->small);
        *im=(Image){0};
        if(state.texture.id==id)state.texture.id=0;
        if(id<nextImage)nextImage=id;
    }
}
void glBindTexture(GLenum target,GLuint id){
    SAVE(BIND,.u={id});
    if(target!=GL_TEXTURE_2D || (id && (id>=imageCap || !images[id].min)))return fail(GL_INVALID_VALUE);
    state.texture.id=id;
}
void glTexParameteri(GLenum target,GLenum key,int value){
    if(target!=GL_TEXTURE_2D || !state.texture.id)return fail(GL_INVALID_OPERATION);
    Image *im=images+state.texture.id;
    switch(key){
    case GL_TEXTURE_MIN_FILTER:im->min=value;break;
    case GL_TEXTURE_MAG_FILTER:im->mag=value;break;
    case GL_TEXTURE_WRAP_S:im->s=value;break;
    case GL_TEXTURE_WRAP_T:im->t=value;break;
    default:fail(GL_INVALID_ENUM);
    }
}
void glTexEnvi(GLenum target,GLenum key,int value){
    if(target==GL_TEXTURE_ENV && key==GL_TEXTURE_ENV_MODE)state.texture.replace=value==GL_REPLACE;
}
void glTexImage2D(GLenum target,int level,int internal,int w,int h,int border,
                  GLenum format,GLenum type,const void *data){
    unsigned id=state.texture.id;
    if(target!=GL_TEXTURE_2D || !id || type!=GL_UNSIGNED_BYTE || border ||
       w<=0 || h<=0 || w>8192 || h>8192)return fail(GL_INVALID_VALUE);
    Image *im=images+id;
    if(im->width)glFinish();
    if(!level){
        free(im->small);im->small=NULL;
        if(im->half){removeImage(im->half);im->half=0;}
        im->width=w;im->height=h;
    }
    if(!data){upload(id,level,w,h,NULL);return;}
    int bpp=(format==GL_RGB || format==GL_BGR_EXT)?3:format==GL_ALPHA?1:4;
    int swap=format==GL_BGRA_EXT || format==GL_BGR_EXT;
    Store s=client.unpack;
    int pitch=stride(s,w,bpp);
    const uint8_t *src=(const uint8_t*)data+s.rows*pitch+s.pixels*bpp;
    uint8_t *converted=NULL;
    if(format!=GL_RGBA || internal==GL_RGB || internal==GL_ALPHA || pitch!=4*w){
        converted=resize(NULL,w*h,4);
        for(int y=0;y<h;y++){
            const uint8_t *p=src+y*pitch;
            for(int x=0;x<w;x++,p+=bpp){
                uint8_t *q=converted+4*(y*w+x);
                if(internal==GL_ALPHA || bpp==1)q[0]=q[1]=q[2]=255;
                else{q[0]=p[swap?2:0];q[1]=p[1];q[2]=p[swap?0:2];}
                q[3]=internal==GL_RGB || bpp==3?255:p[bpp-1];
            }
        }
        src=converted;
    }
    upload(id,level,w,h,src);
    /* Fleet hulls read RGB from small bank materials. RGBA8 status
       sprites also need the individual palette alpha flags below. */
    if(!level && ((w<=64 && h<=64 && internal==GL_RGBA) || internal==GL_RGBA8)){
        im->small=resize(NULL,w*h,4);
        memcpy(im->small,src,4*w*h);
    }
    free(converted);
}
void glGetTexImage(GLenum target,int level,GLenum format,GLenum type,void *pixels){
    if(target!=GL_TEXTURE_2D || !state.texture.id || level || format!=GL_RGB ||
       type!=GL_UNSIGNED_BYTE)return fail(GL_INVALID_VALUE);
    Image *im=images+state.texture.id;
    if(!im->small)return fail(GL_INVALID_OPERATION);
    Store s=client.pack;
    int pitch=stride(s,im->width,3);
    for(unsigned y=0;y<im->height;y++){
        uint8_t *dst=(uint8_t*)pixels+(s.rows+y)*pitch+s.pixels*3;
        for(unsigned x=0;x<im->width;x++)memcpy(dst+3*x,im->small+4*(y*im->width+x),3);
    }
}
/* GL_EQUAL is used only for the nearest-filtered status sprite pass.
   Keep exact half-alpha pixels in a companion texture with zero elsewhere. */
static unsigned halfSprite(unsigned id){
    Image *im=images+id;
    if(!im->half && im->small){
        unsigned n=im->width*im->height;
        uint8_t *p=resize(NULL,n,4);
        memcpy(p,im->small,n*4);
        for(unsigned i=3;i<n*4;i+=4)if(p[i]!=128)p[i]=0;
        im->half=id|0x40000000u;
        upload(im->half,0,im->width,im->height,p);
        free(p);
    }
    return im->half;
}
void glReadBuffer(GLenum buffer){if(buffer!=GL_BACK)fail(GL_INVALID_ENUM);}
void glCopyTexSubImage2D(GLenum target,int level,int dx,int dy,int x,int y,int w,int h){
    if(target!=GL_TEXTURE_2D || level || !state.texture.id)return fail(GL_INVALID_VALUE);
    WebDraw d={.op=WEB_COPY,.texture=state.texture.id,.scissor={dx,dy}};
    rect(d.viewport,x,y,w,h);
    enqueue(d);
}

static WebDraw drawState(unsigned primitive){
    unsigned on=state.enabled;
    WebDraw d={
        .primitive=primitive,.point=state.point,.mask=state.color.mask,.alpha=-1,
        .front=state.polygon.front,.stencilMask=255,.pass=GL_KEEP
    };
    windowState(&d);
    memcpy(d.view,view.m,sizeof d.view);
    memcpy(d.projection,projection.m,sizeof d.projection);
    if(on&DEPTH){d.depth=state.depth.func;d.depthWrite=state.depth.write;}
    if(on&CULL)d.cull=state.polygon.cull;
    if(on&OFFSET_FILL){d.factor=state.polygon.factor;d.units=state.polygon.units;}
    if(on&STENCIL){
        d.stencil=state.stencil.func;d.ref=state.stencil.ref;
        d.stencilMask=state.stencil.mask;d.pass=state.stencil.pass;
    }
    if(on&BLENDING){
        d.src=state.color.src;d.dst=state.color.dst;d.equation=state.color.eq;
    }
    if(on&FOG){
        memcpy(d.fog,state.fog.color,sizeof d.fog);
        d.start=state.fog.start;d.end=state.fog.end;
    }
    if((on&TEX) && state.texture.id){
        d.texture=state.texture.id;
        Image *im=images+d.texture;
        d.replace=state.texture.replace;
        d.filter=im->min|(im->mag<<16);
        d.wrap=im->s|(im->t<<16);
    }
    if(on&ALPHA){
        if(state.color.test==GL_GREATER)d.alpha=state.color.ref;
        if(state.color.test==GL_EQUAL && d.texture){
            d.texture=halfSprite(d.texture);
            d.alpha=d.texture?0:1;
        }
    }
    return d;
}

/* Merge adjacent batches only if their complete GPU state agrees. */
static WebVertex *reserve(const WebDraw *d,unsigned count){
    if(nv+count>COUNT(vertices) || nd==COUNT(packets))glFinish();
    WebDraw *last=nd?packets+nd-1:NULL;
    const size_t start=offsetof(WebDraw,primitive);
    if(!last || last->op!=WEB_DRAW || (last->first&0x80000000u) ||
       memcmp((const uint8_t*)last+start,(const uint8_t*)d+start,sizeof *d-start)){
        last=packets+nd++;
        *last=*d;
        last->first=nv;
    }
    last->count+=count;
    nv+=count;
    return vertices+nv-count;
}

static uint8_t channel(float f){return f<=0?0:f>=1?255:(uint8_t)(f*255+.5f);}
void glColor4ub(GLubyte r,GLubyte g,GLubyte b,GLubyte a){
    SAVE(COLOR,.rgba={r,g,b,a});
    memcpy(state.current.color,(uint8_t[]){r,g,b,a},4);
}
void glColor4ubv(const GLubyte *p){glColor4ub(p[0],p[1],p[2],p[3]);}
void glColor3ub(GLubyte r,GLubyte g,GLubyte b){glColor4ub(r,g,b,255);}
void glColor4f(float r,float g,float b,float a){glColor4ub(channel(r),channel(g),channel(b),channel(a));}
void glColor3f(float r,float g,float b){glColor4f(r,g,b,1);}
void glColor3fv(const float *p){glColor3f(p[0],p[1],p[2]);}
void glTexCoord4f(float s,float t,float r,float q){
    (void)r;
    SAVE(UV,.f={s,t,q});
    state.current.uvq[0]=s;state.current.uvq[1]=t;state.current.uvq[2]=q;
}
void glTexCoord2f(float s,float t){glTexCoord4f(s,t,0,1);}
void glTexCoord2i(int s,int t){glTexCoord2f(s,t);}

static float dot(const float *a,const float *b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
static void normalize(float *v){
    float n=sqrtf(dot(v,v));
    if(n>0)for(int i=0;i<3;i++)v[i]/=n;
}
static void cross(float *c,const float *a,const float *b){
    c[0]=a[1]*b[2]-a[2]*b[1];
    c[1]=a[2]*b[0]-a[0]*b[2];
    c[2]=a[0]*b[1]-a[1]*b[0];
}
void glLightModelfv(GLenum key,const float *value){
    if(key==GL_LIGHT_MODEL_AMBIENT)memcpy(state.light.ambient,value,sizeof state.light.ambient);
}
void glMaterialfv(GLenum face,GLenum key,const float *value){
    if(face==GL_FRONT_AND_BACK && key==GL_AMBIENT_AND_DIFFUSE)
        memcpy(state.light.material,value,sizeof state.light.material);
}
void glLightfv(GLenum light,GLenum key,const float *value){
    unsigned i=light-GL_LIGHT0;
    if(i>1)return fail(GL_INVALID_ENUM);
    if(key==GL_DIFFUSE)memcpy(state.light.diffuse[i],value,sizeof state.light.diffuse[i]);
    if(key==GL_POSITION){
        float eye[4];
        transform(eye,view.m,value);
        normalize(eye);
        memcpy(state.light.direction[i],eye,sizeof state.light.direction[i]);
    }
}
/* Normalized inverse transpose: cofactor columns, correcting for reflection.
   The game uses two directional lights and no specular or emissive term. */
static void normalMatrix(float m[9]){
    const float *v=view.m;
    cross(m,v+4,v+8);cross(m+3,v+8,v);cross(m+6,v,v+4);
    if(dot(m,v)<0)for(int i=0;i<9;i++)m[i]=-m[i];
}
static void shade(uint8_t *color,const float *m,const void *normal){
    const Lighting *l=&state.light;
    float n[3],eye[3];
    memcpy(n,normal,sizeof n);
    for(int i=0;i<3;i++)eye[i]=m[i]*n[0]+m[3+i]*n[1]+m[6+i]*n[2];
    normalize(eye);
    float a=state.enabled&SUN?fmaxf(0,dot(eye,l->direction[0])):0;
    float b=state.enabled&RIM?fmaxf(0,dot(eye,l->direction[1])):0;
    for(int i=0;i<3;i++)
        color[i]=channel(l->material[i]*(l->ambient[i]+a*l->diffuse[0][i]+b*l->diffuse[1][i]));
    color[3]=channel(l->material[3]);
}
static const uint8_t *element(const Array *a,unsigned i){return a->base+a->stride*i;}
static float terrainCut=INFINITY;
/* Only the editor's immutable indexed terrain and baked triangle lists
   qualify. Clipped batches, blended layers, guides and WebGL still stream. */
enum { GEOMETRY_LIMIT=1024*1024 };
static unsigned generation,stored;
static int preview,resident;
typedef struct {const GLuint *indices;unsigned first,count;} StaticRange;
static StaticRange ranges[2];
void webResetGeometry(void){
    stored=0;generation++;
    memset(ranges,0,sizeof ranges);
    resident=EM_ASM_INT({return +!!self.tpmGPU.storeGeometry;});
}
void webPreviewPass(int on){preview=on && resident;}
static unsigned storeGeometry(const WebVertex *src,unsigned n){
    unsigned first=stored;
    EM_ASM({self.tpmGPU.storeGeometry(HEAPU8,$0,$1,$2,$3);},src,first,n,GEOMETRY_LIMIT);
    stored+=n;
    return first|0x80000000u;
}
static void drawGeometry(WebDraw d,unsigned first,unsigned n){
    d.first=first;d.count=n;
    enqueue(d);
}
void webTerrainCut(float z){terrainCut=z;}
#include "editor_clip.h"
static void clippedTriangle(const WebDraw *d,const WebVertex tri[3]){
    WebVertex poly[4];
    int n=editorClip(tri,poly,terrainCut);
    if(n<3)return;
    WebVertex *v=reserve(d,n==4?6:3);
    memcpy(v,poly,3*sizeof *v);
    if(n==4){v[3]=poly[0];v[4]=poly[2];v[5]=poly[3];}
}
static void arrays(GLenum mode,unsigned first,int count,const GLuint *indices){
    if(mode!=GL_TRIANGLES)return fail(GL_INVALID_ENUM);
    if(count<3 || !client.position.enabled)return;
    WebDraw d=drawState(mode);
    int light=(state.enabled&LIT) && client.normal.enabled;
    int uv=d.texture && client.uv.enabled;
    float normal[9];
    if(light)normalMatrix(normal);
    count-=count%3;
    if(preview && indices && !isfinite(terrainCut)){
        for(int k=0;k<2;k++){
            StaticRange *r=ranges+k;
            if(!r->indices && count<=GEOMETRY_LIMIT-stored){
                WebVertex *batch=malloc(count*sizeof *batch);
                if(!batch)break;
                for(int j=0;j<count;j++){
                    unsigned i=indices[first+j];
                    memcpy(batch[j].position,element(&client.position,i),3*sizeof(float));
                    memcpy(batch[j].uvq,element(&client.uv,i),2*sizeof(float));
                    batch[j].uvq[2]=1;
                    memcpy(batch[j].color,element(&client.color,i),4);
                }
                *r=(StaticRange){indices,storeGeometry(batch,count),count};
                free(batch);
            }
            if(r->indices==indices && r->count==count){
                drawGeometry(d,r->first,count);
                return;
            }
        }
    }
    if((state.enabled&8192) && isfinite(terrainCut)){
        for(;count;count-=3){
            WebVertex tri[3];
            for(int j=0;j<3;j++,first++){
                unsigned i=indices?indices[first]:first;
                memcpy(tri[j].position,element(&client.position,i),3*sizeof(float));
                memcpy(tri[j].uvq,element(&client.uv,i),2*sizeof(float));
                tri[j].uvq[2]=1;
                memcpy(tri[j].color,element(&client.color,i),4);
            }
            clippedTriangle(&d,tri);
        }
        return;
    }
    // Large model batches already have the GPU layout. Drain earlier draws
    // before passing the material storage directly to the synchronous submit.
    if(count>=4096 && !indices && uv && !light && client.color.enabled &&
       client.color.type==GL_UNSIGNED_BYTE && client.position.stride==28 &&
       client.uv.stride==28 && client.color.stride==28 &&
       client.uv.base==client.position.base+12 && client.color.base==client.position.base+24){
        glFinish();
        while(count){
            d.count=(unsigned)count>COUNT(vertices)?COUNT(vertices):(unsigned)count;
            submit((WebVertex *)element(&client.position,first),d.count,&d,1);
            first+=d.count;
            count-=d.count;
        }
        return;
    }
    while(count){
        int n=(unsigned)count>COUNT(vertices)?(int)COUNT(vertices):count;
        WebVertex *out=reserve(&d,n);
        // The model stream supplies every attribute. Avoid copying current
        // state and resolving the same array modes for every corner.
        if(!indices && uv && !light && client.color.enabled && client.color.type==GL_UNSIGNED_BYTE){
            for(int j=0;j<n;j++,first++,out++){
                memcpy(out->position,element(&client.position,first),3*sizeof(float));
                memcpy(out->uvq,element(&client.uv,first),2*sizeof(float));
                out->uvq[2]=1;
                memcpy(out->color,element(&client.color,first),4);
            }
            count-=n;
            continue;
        }
        for(int j=0;j<n;j++,first++,out++){
            unsigned i=indices?indices[first]:first;
            *out=state.current;
            memcpy(out->position,element(&client.position,i),3*sizeof(float));
            if(uv){
                memcpy(out->uvq,element(&client.uv,i),2*sizeof(float));
                out->uvq[2]=1;
            }
            if(light)shade(out->color,normal,element(&client.normal,i));
            else if(client.color.enabled){
                const uint8_t *c=element(&client.color,i);
                if(client.color.type==GL_UNSIGNED_BYTE)memcpy(out->color,c,4);
                else{
                    float rgb[3];
                    memcpy(rgb,c,sizeof rgb);
                    for(int k=0;k<3;k++)out->color[k]=channel(rgb[k]);
                    out->color[3]=255;
                }
            }
        }
        count-=n;
    }
}
void glDrawArrays(GLenum mode,int first,int count){arrays(mode,first,count,NULL);}
void glDrawElements(GLenum mode,int count,GLenum type,const void *indices){
    if(type!=GL_UNSIGNED_INT)return fail(GL_INVALID_ENUM);
    arrays(mode,0,count,indices);
}

static WebVertex *input;
static unsigned mode,used,capacity;
void glBegin(GLenum primitive){
    SAVE(BEGIN,.cache={.primitive=primitive});
    mode=primitive;used=0;
}
void glVertex3f(float x,float y,float z){
    SAVE(VERTEX,.f={x,y,z});
    if(used==capacity){
        capacity=capacity?2*capacity:128;
        input=resize(input,capacity,sizeof *input);
    }
    WebVertex *v=input+used++;
    *v=state.current;
    v->position[0]=x;v->position[1]=y;v->position[2]=z;
}
void glVertex2f(float x,float y){glVertex3f(x,y,0);}
void glVertex2i(int x,int y){glVertex2f(x,y);}
static void triangle(WebVertex *v,unsigned i,unsigned j,unsigned k){
    v[0]=input[i];v[1]=input[j];v[2]=input[k];
}
static void quad(WebVertex *v,unsigned a,unsigned b,unsigned c,unsigned d){
    triangle(v,a,b,c);triangle(v+3,a,c,d);
}
static void expand(const WebDraw *d,unsigned count,unsigned size){
    /* Reserve a run at a time so large sky strips compare state once. */
    for(unsigned first=0;first<count;){
        unsigned n=count-first;
        if(n>COUNT(vertices)/size)n=COUNT(vertices)/size;
        WebVertex *v=reserve(d,n*size);
        for(unsigned j=first;j<first+n;j++,v+=size){
            if(mode==GL_TRIANGLE_STRIP)triangle(v,j+(j&1),j+1-(j&1),j+2);
            else if(mode==GL_TRIANGLE_FAN)triangle(v,0,j+1,j+2);
            else if(mode==GL_QUADS)quad(v,4*j,4*j+1,4*j+2,4*j+3);
            else quad(v,2*j,2*j+1,2*j+3,2*j+2);
        }
        first+=n;
    }
}
/* HUD lines wider than one device pixel need triangles on WebGPU. The
   instrument overlays use an orthographic camera with depth disabled. */
static void lines(void){
    WebDraw d=drawState(GL_LINES);
    int wide=state.line>1 && !d.depth && d.viewport[2]>0 && d.viewport[3]>0;
    if(wide){
        d.primitive=GL_TRIANGLES;d.cull=0;
        memcpy(d.view,identity,sizeof identity);
        memcpy(d.projection,identity,sizeof identity);
    }
    unsigned limit=mode==GL_LINE_LOOP?used+1:used;
    for(unsigned i=1;i<limit;i+=mode==GL_LINES?2:1){
        WebVertex a=input[i-1],b=input[i%used];
        if(!wide){
            WebVertex *v=reserve(&d,2);
            v[0]=a;v[1]=b;
            continue;
        }
        float eye[4],p[2][4];
        for(int j=0;j<2;j++){
            float *pos=j?b.position:a.position;
            transform(eye,view.m,(float[]){pos[0],pos[1],pos[2],1});
            transform(p[j],projection.m,eye);
            for(int k=0;k<3;k++)pos[k]=p[j][k]/p[j][3];
        }
        float dx=(b.position[0]-a.position[0])*d.viewport[2];
        float dy=(b.position[1]-a.position[1])*d.viewport[3];
        float len=hypotf(dx,dy);
        if(!len)continue;
        float x=-dy*state.line/(len*d.viewport[2]),y=dx*state.line/(len*d.viewport[3]);
        WebVertex *v=reserve(&d,6);
        v[0]=v[1]=a;v[2]=v[5]=b;
        v[0].position[0]+=x;v[0].position[1]+=y;
        v[1].position[0]-=x;v[1].position[1]-=y;
        v[2].position[0]-=x;v[2].position[1]-=y;
        v[5].position[0]+=x;v[5].position[1]+=y;
        v[3]=v[0];v[4]=v[2];
    }
}
void glEnd(void){
    SAVE(END);
    if(!used)return;
    if(mode==GL_LINES || mode==GL_LINE_LOOP || mode==GL_LINE_STRIP)return lines();
    WebDraw d=drawState(mode==GL_POINTS?GL_POINTS:GL_TRIANGLES);
    switch(mode){
    case GL_POINTS:case GL_TRIANGLES:{
        unsigned count=mode==GL_POINTS?used:used-used%3;
        if(mode==GL_TRIANGLES && isfinite(terrainCut)){
            for(unsigned i=0;i<count;i+=3)clippedTriangle(&d,input+i);
            break;
        }
        for(unsigned i=0;i<count;){
            unsigned n=count-i;
            if(n>COUNT(vertices))n=COUNT(vertices);
            memcpy(reserve(&d,n),input+i,n*sizeof *input);
            i+=n;
        }
        break;
    }
    case GL_TRIANGLE_STRIP:case GL_TRIANGLE_FAN:
        if(used>=3)expand(&d,used-2,3);
        break;
    case GL_QUADS:expand(&d,used/4,6);break;
    case GL_QUAD_STRIP:if(used>=4)expand(&d,used/2-1,6);break;
    default:fail(GL_INVALID_ENUM);
    }
}
void glRectf(float x,float y,float r,float t){
    glBegin(GL_QUADS);
    glVertex2f(x,y);glVertex2f(r,y);glVertex2f(r,t);glVertex2f(x,t);
    glEnd();
}
void glRecti(int x,int y,int r,int t){glRectf(x,y,r,t);}

GLuint glGenLists(int range){
    if(range<=0 || recording)return 0;
    unsigned start=firstFree,n=(unsigned)range;
    for(unsigned i=start;i<listCount && i-start<n;i++)
        if(lists[i].reserved)start=i+1;
    if(start>=SIZE_MAX/sizeof *lists || n>SIZE_MAX/sizeof *lists-start)return 0;
    if(start+n>listCount){
        lists=resize(lists,start+n,sizeof *lists);
        memset(lists+listCount,0,(start+n-listCount)*sizeof *lists);
        listCount=start+n;
    }
    for(unsigned i=start;i<start+n;i++)lists[i].reserved=1;
    while(firstFree<listCount && lists[firstFree].reserved)firstFree++;
    return start+1;
}
void glDeleteLists(GLuint base,int range){
    for(int i=0;i<range && base && base<=listCount;i++,base++){
        List *l=lists+base-1;
        if(l==recording)continue;
        if(base-1<firstFree)firstFree=base-1;
        free(l->data);
        *l=(List){0};
    }
}
GLboolean glIsList(GLuint id){return id && id<=listCount && lists[id-1].valid;}
void glNewList(GLuint id,GLenum type){
    if(recording || !id || id>listCount || type!=GL_COMPILE)return fail(GL_INVALID_OPERATION);
    recording=lists+id-1;
    recording->reserved=1;
    recording->count=recording->valid=0;
}
void glEndList(void){
    if(!recording)return fail(GL_INVALID_OPERATION);
    if(recording->count){
        recording->cap=recording->count;
        recording->data=resize(recording->data,recording->count,sizeof(Command));
    }
    recording->valid=1;
    recording=NULL;
}
void glCallList(GLuint id){
    if(!glIsList(id))return;
    const List *l=lists+id-1;
    Command *begin=NULL;
    for(unsigned i=0;i<l->count;i++){
        const Command *c=l->data+i;
        const float *f=c->f;
        switch(c->op){
        case BEGIN:
            if(preview && !isfinite(terrainCut) && c->u[0]==GL_TRIANGLES){
                if(c->cache.serial==generation){
                    drawGeometry(drawState(GL_TRIANGLES),c->cache.first,c->cache.count);
                    i=c->cache.end;
                    break;
                }
                begin=l->data+i;
            }
            glBegin(c->u[0]);break;
        case END:
            if(begin && used && used<=GEOMETRY_LIMIT-stored){
                begin->cache.serial=generation;
                begin->cache.first=storeGeometry(input,used);
                begin->cache.count=used;
                begin->cache.end=i;
                drawGeometry(drawState(GL_TRIANGLES),begin->cache.first,used);
            }else glEnd();
            begin=NULL;break;
        case VERTEX:glVertex3f(f[0],f[1],f[2]);break;
        case UV:glTexCoord4f(f[0],f[1],0,f[2]);break;
        case COLOR:glColor4ubv(c->rgba);break;
        case BIND:glBindTexture(GL_TEXTURE_2D,c->u[0]);break;
        case ENABLE:glEnable(c->u[0]);break;
        case DISABLE:glDisable(c->u[0]);break;
        case OFFSET:glPolygonOffset(f[0],f[1]);break;
        case POINT:glPointSize(f[0]);break;
        case BLEND:glBlendFunc(c->u[0],c->u[1]);break;
        case PUSH:glPushMatrix();break;
        case POP:glPopMatrix();break;
        case TRANSLATE:glTranslatef(f[0],f[1],f[2]);break;
        case ROTATE:glRotatef(f[0],f[1],f[2],f[3]);break;
        case SCALE:glScalef(f[0],f[1],f[2]);break;
        }
    }
}

/* Native movie frames are bottom-up RGB24 with an identity projection.
   Preserve GL's bottom-left raster origin and independent vertical zoom. */
void glRasterPos2f(float x,float y){state.raster[0]=x;state.raster[1]=y;}
void glRasterPos2i(int x,int y){glRasterPos2f(x,y);}
void glPixelZoom(float x,float y){state.zoom[0]=x;state.zoom[1]=y;}
void glDrawPixels(int w,int h,GLenum format,GLenum type,const void *data){
    static GLuint movie;
    if(!movie)glGenTextures(1,&movie);
    if(!state.viewport[2] || !state.viewport[3])return;
    float x=state.raster[0],y=state.raster[1];
    float r=x+2*w*state.zoom[0]/state.viewport[2],t=y+2*h*state.zoom[1]/state.viewport[3];
    glPushAttrib(GL_ENABLE_BIT|GL_TEXTURE_BIT|GL_CURRENT_BIT);
    glDisable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,movie);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_REPLACE);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,w,h,0,format,type,data);
    glBegin(GL_QUADS);
    glTexCoord2f(0,0);glVertex2f(x,y);
    glTexCoord2f(1,0);glVertex2f(r,y);
    glTexCoord2f(1,1);glVertex2f(r,t);
    glTexCoord2f(0,1);glVertex2f(x,t);
    glEnd();
    glPopAttrib();
}

/* Win32 bitmap fonts are replaced by the viewer. Diagnostic framebuffer
   readback has no synchronous equivalent on the worker's WebGPU device. */
void glListBase(GLuint base){(void)base;}
void glCallLists(int n,GLenum type,const void *ids){(void)n;(void)type;(void)ids;}
void glReadPixels(int x,int y,int w,int h,GLenum format,GLenum type,void *pixels){
    (void)x;(void)y;(void)w;(void)h;(void)format;(void)type;(void)pixels;
    fail(GL_INVALID_OPERATION);
}
