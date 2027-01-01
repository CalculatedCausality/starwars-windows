// Only live bodies own a skeleton. Poses are also used for collision.
typedef struct {s16 sin,cos;} SinCos;
static SinCos modelAngles[1024];
#include "clones/animation_matrices.h"
#include "clones/animation_tracks.h"
#include "clones/animation_pose.h"

typedef struct {
    Vertex vertex;
#ifdef __EMSCRIPTEN__
    float q;
#endif
    u32 tint;
} ModelVertex;
static inline ModelVertex modelVertex(Vec p,float u,float v,u32 tint){
    return (ModelVertex){{p,u,v},
#ifdef __EMSCRIPTEN__
        1.f,
#endif
        tint};
}
typedef struct {
    GLuint id;
    unsigned width,height,count,capacity;
    ModelVertex *triangles,*cpu;
    unsigned previous,first,prefix,cpuCapacity,mapped;
} Material;
static Material *materials;
static unsigned materialCount;
// Keep independent point, face and texture indices. Cached ModelRuns hold
// direct material pointers, so a live table must never be grown or moved.
typedef struct {
    void *data;
    unsigned bytes;
    Material *table;
    unsigned count;
    const u32 *points,*faces;
} ModelBank;
enum { DR_ASSAULT_BANK,DR_FEDSHIP_BANK,DR_BANKS };
static ModelBank drillBanks[DR_BANKS];
static Material hull;

// Fine armour detail in model space. Keep the original paint, markings
// and cutouts underneath; the carrier's tiny UV islands stretch over metres.
static void hullTexture(void){
    u8 *rgb=malloc(512*512*3);
    CHECK(rgb);
    for(unsigned y=0;y<512;y++)for(unsigned x=0;x<512;x++){
        unsigned row=y/128,u=(x+row*96)%256,v=y%128;
        unsigned seed=(y*512+x)*2654435761u;
        int shade=128+(int)((seed^(seed>>13))&15)-7;
        if(u<2 || v<2)shade=52;
        else if(u==2 || v==2)shade=190;
        else if(u==255 || v==127)shade=89;
        int dx=min(u,256-u)-9,dy=min(v,128-v)-9;
        if(dx*dx+dy*dy<=6)shade=dy<0?65:176;
        if(row==2 && u>168 && u<230 && v>30 && v<91)
            shade=v%8<4?68:v%8==4?176:118;
        memset(rgb+3*(y*512+x),shade,3);
    }
    glGenTextures(1,&hull.id);
    glBindTexture(GL_TEXTURE_2D,hull.id);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    for(int size=512,level=0;;size/=2,level++){
        glTexImage2D(GL_TEXTURE_2D,level,GL_RGB,size,size,0,GL_RGB,GL_UNSIGNED_BYTE,rgb);
        if(size==1)break;
        for(int y=0;y<size;y+=2)for(int x=0;x<size;x+=2){
            u8 *p=rgb+3*(y*size+x);
            memset(rgb+3*(y/2*(size/2)+x/2),(p[0]+p[3]+p[3*size]+p[3*size+3])/4,3);
        }
    }
    free(rgb);
}

static void freeMaterialData(Material *table,unsigned count){
    for(unsigned i=0;i<count;i++){
        if(table[i].id)glDeleteTextures(1,&table[i].id);
        free(table[i].triangles);
    }
    free(table);
}

// Publish only a complete set. Reflective parts address materials with
// a 16-bit byte offset; a tiny descriptor can expand to a 256x256 texture.
static int decodeMaterials(const u8 *data,unsigned size,Material **out,unsigned *outCount,const u8 *used){
    if(*out || !data || size<8)return 0;
    unsigned bytes=word(data);
    if(!bytes || bytes>65536 || bytes>size-8 || bytes%8)return 0;
    unsigned count=bytes/8,pos=4+bytes;
    const u8 *pages[16]={0};
    if((size-pos-4)%32776 || word(data+pos)!=(size-pos-4)/32776 ||
       word(data+pos)>16)return 0;
    for(pos+=4;pos<size;pos+=32776){
        unsigned x=word(data+pos);
        if(x>=1024 || x%64 || word(data+pos+4)!=256 || pages[x/64])return 0;
        pages[x/64]=data+pos+8;
    }
    Material *table=calloc(count,sizeof *table);
    if(!table)return 0;
    unsigned remaining=32*1024*1024,largest=0;
    u8 *rgba=NULL;
    for(unsigned i=0;i<count;i++){
        const u8 *desc=data+4+8*i;
        u32 t=word(desc),window=word(desc+4);
        unsigned row=(t&65535)>>6;
        if(!pages[(t>>16)&15] || !pages[(t>>2)&15] || row<256 || row>=512)goto fail;
        Material *m=table+i;
        m->width=(32-(window&31))*8;
        m->height=(32-((window>>5)&31))*8;
        unsigned n=m->width*m->height*4;
        if(n>remaining)goto fail;
        remaining-=n;
        // Keep original indices and validate every descriptor, including
        // unused scenery in the two reinforcement banks.
        if(used && !used[i])continue;
        if(n>largest)largest=n;
    }
    if(largest && !(rgba=malloc(largest)))goto fail;
    for(unsigned i=0;i<count;i++){
        if(used && !used[i])continue;
        const u8 *desc=data+4+8*i;
        u32 t=word(desc),window=word(desc+4);
        unsigned palette=t&65535,mx=window&31,my=(window>>5)&31;
        unsigned sx=((window>>10)&mx)*8,sy=((window>>15)&my)*8;
        const u8 *page=pages[(t>>16)&15],*colors=pages[(palette>>2)&15];
        colors+=((palette>>6)-256)*128+(palette&3)*32;
        Material *m=table+i;
        for(unsigned y=0;y<m->height;y++) for(unsigned x=0;x<m->width;x++){
            unsigned index=(page[(sy+y)*128+(sx+x)/2]>>(4*(x&1)))&15;
            u16 c;
            memcpy(&c,colors+2*index,sizeof c);
            u8 *out=rgba+4*(y*m->width+x);
            for(int channel=0;channel<3;channel++)
                out[channel]=((c>>(5*channel))&31)*255/31;
            out[3]=c?255:0;
        }
        glGenTextures(1,&m->id);
        if(glGetError()!=GL_NO_ERROR || !m->id)goto fail;
        glBindTexture(GL_TEXTURE_2D,m->id);
        if(glGetError()!=GL_NO_ERROR)goto fail;
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,m->width,m->height,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
        if(glGetError()!=GL_NO_ERROR)goto fail;
    }
    free(rgba);
    *out=table;
    *outCount=count;
    return 1;
fail:
    free(rgba);
    freeMaterialData(table,count);
    return 0;
}
static int readMaterialData(const u8 *data,unsigned size){
    return decodeMaterials(data,size,&materials,&materialCount,NULL);
}
#include "drill_models.h"

static void initModelAngles(void){
    for(int i=0;i<1024;i++){
        double rad=i*(6.283185307179586/1024);
        modelAngles[i]=(SinCos){lround(sin(rad)*4096),lround(cos(rad)*4096)};
    }
}

static void loadModels(const char *name,EdTextures extra){
    loadLights();
    if(extra.data)printf("Loading modding/built/%s.TRIPOD.VRM\n",name);
    else extra.data=readFile(name,"VRM",&extra.size);
    int ok=readMaterialData(extra.data,extra.size);
    free(extra.data);
    CHECK(ok);
    initModelAngles();
    Level *level=D_8009A9A0;
    for(int i=0;i<level->kindCount;i++){
        BodyKind *kind=level->kinds[i];
        Model *model=&kind->model;
        int count=model->boneCount;
        CHECK(count>0 && count<256 && model->unk0>=0 && model->unk0<256);
        span((u8*)model->parts-file,sizeof(ModelPart)*model->unk0);
        span((u8*)model->bones-file,sizeof(ModelBone)*count);
    }
    printf("%d kinds, %u VRM materials\n",level->kindCount,materialCount);
}
static Vec transform(const Matrix *m,int x,int y,int z){
    Vec p;
    p.x=m->t[0]+(x*m->m[0][0]+y*m->m[1][0]+z*m->m[2][0])/4096.f;
    p.y=m->t[1]+(x*m->m[0][1]+y*m->m[1][1]+z*m->m[2][1])/4096.f;
    p.z=m->t[2]+(x*m->m[0][2]+y*m->m[1][2]+z*m->m[2][2])/4096.f;
    return p;
}
static ModelBank *drillBankFor(const Model *model){
    for(unsigned i=0;i<DR_BANKS;i++){
        ModelBank *b=drillBanks+i;
        if((uintptr_t)model-(uintptr_t)b->data<b->bytes)return b;
    }
    return NULL;
}
static ModelBank modelBank(const Model *model){
    ModelBank *b=drillBankFor(model);
    return b?*b:(ModelBank){file,length,materials,materialCount,
                             D_8009A9A0->modelPoints,D_8009A9A0->modelFaces};
}
static void modelSpan(ModelBank bank,const void *p,unsigned size){
    uintptr_t offset=(uintptr_t)p-(uintptr_t)bank.data;
    CHECK(offset<=bank.bytes && size<=bank.bytes-offset);
}
static const s16 *modelCoordinates(ModelBank bank,const ModelPart *part){
    const s16 *xy=(const s16*)(bank.points+part->points);
    modelSpan(bank,xy,part->pointCount*6);
    return xy;
}
// Reservations always cover whole faces or runs. On overflow keep the
// completed triangles in place and append the rest in ordinary memory.
static void finishMapped(Material *m){
    m->prefix=m->count;
    m->count=0;
    m->triangles=m->cpu;
    m->capacity=m->cpuCapacity;
    m->mapped=0;
}
static void reserveVertices(Material *m,unsigned count){
    if(m->count+count<=m->capacity)return;
    if(m->mapped){
        finishMapped(m);
        if(count<=m->capacity)return;
    }
    do m->capacity=m->capacity?2*m->capacity:256;
    while(m->count+count>m->capacity);
    m->triangles=realloc(m->triangles,sizeof *m->triangles*m->capacity);
    CHECK(m->triangles);
}
// draw.c draw_shiny: interleaved coordinates and signed 5-bit normals.
// Compute the reflection in local space, retaining UVs across continuations.
static void shinyPart(ModelBank bank,ModelPart *part,Matrix *matrix,Vec *point,u8 uv[][2],u32 tint){
    unsigned tex=(u16)part->center.pad/8;
    CHECK(tex<bank.count);
    Material *m=bank.table+tex;
    const u32 *at=bank.points+part->points;
    modelSpan(bank,at,part->pointCount*8);
    for(int i=0;i<part->pointCount;i++,at+=2){
        int j=(part->at&127)+i;
        Vec p=transform(matrix,(s16)at[0],(s16)(at[0]>>16),(s16)at[1]);
        point[j]=p;
        float v[3],n[3],dot=0,len=0;
        for(int k=0;k<3;k++){
            const s16 *axis=matrix->m[k];
            v[k]=axis[0]*(eye.x-p.x)+axis[1]*(eye.y-p.y)+axis[2]*(eye.z-p.z);
            int bits=(at[1]>>(17+5*k))&31;
            n[k]=((bits^16)-16)/16.f;
            dot+=v[k]*n[k];len+=v[k]*v[k];
        }
        float scale=128.f/sqrtf(max(1.f,len));
        for(int k=0;k<2;k++){
            float value=128+(2*dot*n[k]-v[k])*scale;
            uv[j][1-k]=(u8)min(255.f,max(0.f,value));
        }
    }
    const u32 *faces=bank.faces+part->firstFace;
    modelSpan(bank,faces,part->faces*4);
    for(int i=0;i<part->faces;i++){
        reserveVertices(m,6);
        static const int order[]={0,1,2,2,1,3};
        for(int k=0;k<(faces[i]>>31?6:3);k++){
            int a=order[k],j=(faces[i]>>(8*a))&(a==3?127:255);
            m->triangles[m->count++]=modelVertex(point[j],(uv[j][0]+.5f)/m->width,(uv[j][1]+.5f)/m->height,tint);
        }
    }
}
// Level geometry and material sizes are immutable. Record ordinary parts on
// first use, retaining the original order even when a material recurs.
typedef struct {unsigned point;float u,v;} ModelCorner;
typedef struct {Material *material;unsigned count;} ModelRun;
typedef struct {
    const s16 *xy;
    ModelCorner *corners;
    ModelRun *runs;
    unsigned runCount;
    float extent;
} PartBatch;

// viewer.c has already installed the eye, pitch, yaw and aspect. Use its
// actual GL rotations (including degree rounding), once per frame.
typedef struct {float view[16],sx,sy;} ModelView;
static ModelView modelView(void){
    ModelView v={0};
    float projection[16]={0};
    glGetFloatv(GL_PROJECTION_MATRIX,projection);
    glGetFloatv(GL_MODELVIEW_MATRIX,v.view);
    if(projection[11]!=-1 || projection[8]!=0 || projection[9]!=0 ||
       !isfinite(projection[0]) || !isfinite(projection[5]))return v;
    for(int i=0;i<16;i++)if(!isfinite(v.view[i]))return v;
    v.sx=projection[0];
    v.sy=projection[5];
    return v;
}
// The view rotates and translates world coordinates. Allow extra error
// for the float vertex, camera translation and GL dot products.
static int outsideBounds(const ModelView *v,float x,float y,float z,float radius){
    if(!(v->sx>0 && v->sy>0))return 0;
    const float *a=v->view;
    float pad=radius+1+0.00001f*(fabsf(x)+fabsf(y)+fabsf(z)
                                +fabsf(a[12])+fabsf(a[13])+fabsf(a[14]));
    float depth=-(a[2]*x+a[6]*y+a[10]*z+a[14])+pad;
    if(depth<4)return 1;
    float right=a[0]*x+a[4]*y+a[8]*z+a[12];
    float up=a[1]*x+a[5]*y+a[9]*z+a[13];
    // Only reject across a common plane. Leave the far plane to GL:
    // clip-space depth loses precision there.
    return (fabsf(right)-pad)*v->sx>depth || (fabsf(up)-pad)*v->sy>depth;
}
static int outsideView(const ModelView *v,const PartBatch *batch,const Matrix *m){
    if(!(batch->extent>0))return 0;
    // Each world component moves at most max(|matrix entry|) times
    // max(|px|+|py|+|pz|)/4096. Signed wrap can only reduce its magnitude.
    int scale=0;
    for(int i=0;i<3;i++)for(int j=0;j<3;j++){
        int s=abs((int)m->m[i][j]);
        if(s>scale)scale=s;
    }
    // A rotation row has L1 norm <= sqrt(3); round up to 2.
    return outsideBounds(v,m->t[0],m->t[1],m->t[2],2*batch->extent*scale);
}
typedef struct ModelBatch {
    struct ModelBatch *next;
    Model *model;
    PartBatch parts[];
} ModelBatch;
static ModelBatch *modelBatches;

static ModelBatch *batchFor(Model *model){
    for(ModelBatch *b=modelBatches;b;b=b->next)
        if(b->model==model)return b;
    ModelBatch *b=calloc(1,sizeof *b+model->unk0*sizeof *b->parts);
    CHECK(b);
    b->model=model;
    b->next=modelBatches;
    return modelBatches=b;
}
static void freeBatches(void){
    while(modelBatches){
        ModelBatch *b=modelBatches;
        modelBatches=b->next;
        for(int i=0;i<b->model->unk0;i++){
            free(b->parts[i].corners);
            free(b->parts[i].runs);
        }
        free(b);
    }
}
static void emitBatch(const PartBatch *batch,const ModelPart *part,Matrix *matrix,u32 tint){
    Vec point[257];
    point[256]=(Vec){0}; // Unwritten slots in the original zeroed point array.
    const s16 *xy=batch->xy;
    int n=part->pointCount;
#ifdef __SSE2__
    // One lane per output axis. Pair x,y and z,0 so both multiply-adds
    // and the final sum wrap at 32 bits before the single float conversion.
    __m128i ab=pairAxes(matrix),mz=lastAxes(matrix);
    __m128 t=_mm_set_ps(0,matrix->t[2],matrix->t[1],matrix->t[0]);
    for(int i=0;i<n;i++){
        int pair;
        memcpy(&pair,xy+2*i,sizeof pair);
        __m128i sum=projectAxes(ab,mz,pair,xy[2*n+i]);
        __m128 p=_mm_add_ps(t,_mm_mul_ps(_mm_cvtepi32_ps(sum),_mm_set1_ps(1/4096.f)));
        memcpy(point+i,&p,sizeof(Vec));
    }
#else
    for(int i=0;i<n;i++)
        point[i]=transform(matrix,xy[2*i],xy[2*i+1],xy[2*n+i]);
#endif
    const ModelCorner *c=batch->corners;
    for(unsigned r=0;r<batch->runCount;r++){
        ModelRun run=batch->runs[r];
        Material *m=run.material;
        reserveVertices(m,run.count);
        ModelVertex *out=m->triangles+m->count;
        m->count+=run.count;
        for(unsigned k=0;k<run.count;k++,c++)
            out[k]=modelVertex(point[c->point],c->u,c->v,tint);
    }
}
static void addPart(Model *model,int index,Matrix *matrix,u32 tint,int armour,PartBatch *batch){
    ModelCorner *corner=NULL;
    if(batch && batch->xy){
        emitBatch(batch,model->parts+index,matrix,tint);
        return;
    }
    // A continuation may refer to points from the preceding part.
    ModelBank bank=modelBank(model);
    Vec point[256]={0};
    Vec local[256];
    u8 mirrorUV[256][2]={0};
    for(;;index++){
        CHECK(index<model->unk0);
        ModelPart *part=model->parts+index;
        int base=part->at&127,n=part->pointCount;
        CHECK(base+n<=256);
        if(part->center.pad){
            shinyPart(bank,part,matrix,point,mirrorUV,tint);
            if(part->at>=0)break;
            continue;
        }
        const s16 *xy=modelCoordinates(bank,part);
        if(batch){
            batch->xy=xy;
            batch->runs=malloc(part->faces*sizeof *batch->runs);
            corner=batch->corners=malloc(6*part->faces*sizeof *corner);
            CHECK(!part->faces || (batch->runs && corner));
        }
        for(int i=0;i<n;i++){
            if(batch){
                float extent=(abs(xy[2*i])+abs(xy[2*i+1])+abs(xy[2*n+i]))/4096.f;
                if(extent>batch->extent)batch->extent=extent;
            }
            if(armour)local[base+i]=(Vec){xy[2*i],xy[2*i+1],xy[2*n+i]};
            point[base+i]=transform(matrix,xy[2*i],xy[2*i+1],xy[2*n+i]);
        }
        const u32 *face=bank.faces+part->firstFace;
        for(int j=0;j<part->faces;j++){
            modelSpan(bank,face,12);
            unsigned what=face[0],tex=(what>>16)&1023,quad=what>>31;
            CHECK(tex<bank.count);
            if(quad)modelSpan(bank,face,16);
            Material *m=bank.table+tex;
            reserveVertices(m,6);
            const u8 *ids=(const u8*)(face+1);
            static const int order[]={0,1,2,2,1,3};
            if(batch){
                if(!batch->runCount || batch->runs[batch->runCount-1].material!=m)
                    batch->runs[batch->runCount++]=(ModelRun){m,0};
                batch->runs[batch->runCount-1].count+=quad?6:3;
            }
            int axis=0;
            if(armour){
                Vec a=local[ids[0]],b=local[ids[1]],c=local[ids[2]];
                float x=fabsf((b.y-a.y)*(c.z-a.z)-(b.z-a.z)*(c.y-a.y));
                float y=fabsf((b.z-a.z)*(c.x-a.x)-(b.x-a.x)*(c.z-a.z));
                float z=fabsf((b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x));
                axis=z>max(x,y)?2:y>x?1:0;
                reserveVertices(&hull,6);
            }
            for(int k=0;k<(quad?6:3);k++){
                int v=order[k];
                if(armour){
                    Vec p=local[ids[v]];
                    hull.triangles[hull.count++]=modelVertex(point[ids[v]],
                        (axis==0?p.y:p.x)/384.f,(axis==2?p.y:p.z)/384.f,0xffffffff);
                }
                const u8 *uv=(const u8*)face+(!quad && v==2?0:8+2*v);
                float u=(uv[0]+.5f)/m->width,t=(uv[1]+.5f)/m->height;
                if(batch){
                    unsigned id=ids[v]-base;
                    if(id>=(unsigned)n)batch->extent=0; // World origin, not bone-relative.
                    *corner++=(ModelCorner){id<(unsigned)n?id:256,u,t};
                }
                m->triangles[m->count++]=modelVertex(point[ids[v]],u,t,tint);
            }
            face+=quad?4+((what>>29)&1):3;
        }
        if(part->at>=0) break;
    }
}
static void advanceBreakup(Skeleton *s);
static void poses(int elapsed){
    static LocalPose samples[POSE_SLOTS];
    LocalPose *cache=bodies.count>=128?samples:NULL;
    if(cache)for(int i=0;i<POSE_SLOTS;i++)cache[i].model=NULL;
    if(elapsed>0)advanceWorldGlows(elapsed);
    for(ListNode *n=bodies.first;n;n=n->next){
        Body *b=(Body*)(n+1);
        Skeleton *s=b->skeleton;
        if(!s)continue;
        if(s->pieces && elapsed>0)advanceBreakup(s);
        Matrix root;
        s16 scale[]={b->scaleX,b->scaleY,b->scaleZ};
        buildEulerRotationMatrix(&root,&b->angles);
        scaleMatrixAxes(&root,scale);
        root.t[0]=b->x+b->offsetX;
        root.t[1]=b->y+b->offsetY;
        root.t[2]=b->z+b->offsetZ;
        for(int track=0;track<4;track++){
            int step=updateAnimationTrackAndBlend(s->anim,elapsed,track,0);
            if(step)playBodyAnimationKeySounds(b,track,step);
        }
        poseSkeleton(s,&root,cache);
        s->drawn=~(s->hidden|s->flags);
        Model *model=&b->kind->model;
        for(int j=0;j<model->boneCount && j<32;j++){
            int parent=model->bones[j].unk4;
            if(parent>=0 && parent<32 && !(s->drawn&(1u<<parent)))s->drawn&=~(1u<<j);
        }
    }
}
static u32 modelTint(Body *b,int swimming){
    if(b->skeleton->pieces && b->skeleton->pieces->wreck)return 0xff645f76;
    u32 color=0;
    // A script can bind an actor to the player's body (actor2.c).
    if(b->actor){
        if(b->what<BODY_SHOT || b->what>=BODY_SHOTS_END)color=b->actor->color;
    }else if(b==D_8007A7A8->body)color=D_8007A7A8->hero.color;
    if(!color && !swimming)return 0xffffffff;
    unsigned light=swimming?D_800792FC[D_800B6AD4][0]:0;
    // 128 is neutral. Fixed-function modulation saturates there.
    u32 tint=0xff000000;
    for(int shift=0;shift<24;shift+=8){
        unsigned c=(color>>shift)&255;
        // game_57738.c: modulateRgb555 truncates before GL saturation.
        if(swimming)c=c*((light>>(5*(shift/8)))&31)>>5;
        tint|=min(c*2,255u)<<shift;
    }
    return tint;
}
#include "model_stream.h"
static int channelAboard(void);
static int channelScout(const Actor *a);
static void drawModels(ModelView view){
    beginModelStream();
    for(ListNode *n=bodies.first;n;n=n->next){
        Body *b=(Body*)(n+1);
        Skeleton *s=b->skeleton;
        if(!s || !(b->flags&BODY_THERE))continue;
        Player *p=D_8007A7A8;
        if(b==p->body && channelAboard())continue;
        if(b->what==2 && channelScout(b->actor))continue;
        int swimming=b==p->body && !b->actor && p->hero.lit;
        u32 tint=modelTint(b,swimming);
        // body.c draws the head in the original light only for nonzero own color.
        int head=swimming && p->hero.color?p->headBone:-1;
        u32 headTint=head>=0?modelTint(b,0):tint;
        Model *model=&b->kind->model;
        int armour=!_stricmp(b->kind->name,"mtt.baf");
        ModelBatch *batch=armour?NULL:batchFor(model);
        Breakup *pieces=s->pieces;
        int count=pieces?pieces->count:model->boneCount;
        for(int i=0;i<count;i++){
            int j=pieces?pieces->part[i].bone:i;
            if(!pieces && j<32 && !(s->drawn&(1u<<j)))continue;
            ModelBone *bone=model->bones+j;
            if(bone->part<0)continue;
            CHECK(bone->part<model->unk0);
            ModelPart *part=model->parts+bone->part;
            PartBatch *cached=batch && part->at>=0 && !part->center.pad?batch->parts+bone->part:NULL;
            Matrix *pose=pieces?&pieces->part[i].pose:s->bones+j;
            if(b!=p->body && cached && outsideView(&view,cached,pose))continue;
            if(b==p->body && IS_JEDI(p) && j==p->bladeBone){
                Matrix blade=*pose;
                for(int k=0;k<3;k++)blade.m[2][k]=blade.m[2][k]*p->bladeOut/4096;
                if(p->bladeOut>0)addPart(model,bone->part,&blade,0xffffffff,0,cached);
            }else addPart(model,bone->part,pose,j==head?headTint:tint,armour,cached);
        }
    }
    glPushAttrib(GL_TEXTURE_BIT|GL_CURRENT_BIT);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glEnableClientState(GL_COLOR_ARRAY);
    streamModels();
    glDisableClientState(GL_COLOR_ARRAY);
    if(hull.count){
        glPushAttrib(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        if(!hull.id)hullTexture();
        glBindTexture(GL_TEXTURE_2D,hull.id);
        glColor4f(1,1,1,1);
        glDepthFunc(GL_EQUAL);
        glEnable(GL_BLEND);
        glBlendFunc(GL_DST_COLOR,GL_SRC_COLOR);
        glVertexPointer(3,GL_FLOAT,sizeof(ModelVertex),hull.triangles);
        glTexCoordPointer(2,GL_FLOAT,sizeof(ModelVertex),&hull.triangles[0].vertex.u);
        glDrawArrays(GL_TRIANGLES,0,hull.count);
        hull.count=0;
        glPopAttrib();
    }
    glPopAttrib();
}
static void freeModels(void){
    closeModelStream();
    if(modelStream.frames)fprintf(stderr,"Persistent model frames %u\n",modelStream.frames);
    freeBatches();
    while(actors.first)removeListItem(&actors,actors.first+1);
    while(bodies.first){
        Body *b=(Body*)(bodies.first+1);
        destroySkeleton(b->skeleton);
        removeListItem(&bodies,b);
    }
    while(activeShots){
        Shot *s=activeShots;
        activeShots=s->next;
        free(s);
    }
    freeMaterialData(materials,materialCount);
    materials=NULL;
    materialCount=0;
    if(hull.id)glDeleteTextures(1,&hull.id);
    free(hull.triangles);
    hull=(Material){0};
}
