// A native instance for each placement. Only the animation data and mesh
// descriptions are shared. The transform palette belongs to the instance.
#define func_8008470C memset
#include "build/animation.inc"
#undef func_8008470C
SinCos D_800828E4[1024];

typedef struct {
    BodyKind *kind;
    Vec position;
    int heading, clip;
    Skeleton skeleton;
    AnimState state;
    int changed;
} Instance;
static Instance *instances;
typedef struct {
    GLuint id;
    unsigned width,height,count,capacity;
    Vertex *triangles;
} Material;
static Material *materials;
static unsigned materialCount;

static void readMaterials(const char *name){
    unsigned size;
    u8 *data=readFile(name,"VRM",&size);
    CHECK(size>=8 && word(data)<=size-8 && !(word(data)%8));
    materialCount=word(data)/8;
    materials=calloc(materialCount,sizeof *materials);
    CHECK(materials);
    const u8 *pages[16]={0};
    unsigned pos=4+word(data);
    CHECK((size-pos-4)%32776==0 && word(data+pos)==(size-pos-4)/32776);
    for(pos+=4;pos<size;pos+=32776){
        unsigned x=word(data+pos);
        CHECK(x<1024 && !(x%64) && word(data+pos+4)==256);
        pages[x/64]=data+pos+8;
    }
    for(unsigned i=0;i<materialCount;i++){
        const u8 *desc=data+4+8*i;
        u32 t=word(desc),window=word(desc+4);
        unsigned palette=t&65535,mx=window&31,my=(window>>5)&31;
        unsigned sx=((window>>10)&mx)*8,sy=((window>>15)&my)*8;
        const u8 *page=pages[(t>>16)&15],*colors=pages[(palette>>2)&15];
        CHECK(page && colors && (palette>>6)>=256 && (palette>>6)<512);
        colors+=((palette>>6)-256)*128+(palette&3)*32;
        Material *m=materials+i;
        m->width=(32-mx)*8;m->height=(32-my)*8;
        u8 *rgba=malloc(m->width*m->height*4);
        CHECK(rgba);
        for(unsigned y=0;y<m->height;y++) for(unsigned x=0;x<m->width;x++){
            unsigned index=(page[(sy+y)*128+(sx+x)/2]>>(4*(x&1)))&15;
            u16 c=((const u16*)colors)[index];
            u8 *out=rgba+4*(y*m->width+x);
            for(int channel=0;channel<3;channel++)
                out[channel]=((c>>(5*channel))&31)*255/31;
            out[3]=c?255:0;
        }
        glGenTextures(1,&m->id);
        glBindTexture(GL_TEXTURE_2D,m->id);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,m->width,m->height,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
        free(rgba);
    }
    free(data);
}

static void playClip(Instance *obj,int clip){
    CHECK(clip>=0 && clip<obj->kind->animCount);
    obj->clip=clip;
    AnimSounds *desc=&obj->kind->anims[clip];
    AnimSeq *seq=desc->anim;
    span((u8*)seq-file,12);
    CHECK(seq->length>0 && seq->bones==obj->kind->model.boneCount);
    memset(&obj->state,0,sizeof obj->state);
    obj->state.skeleton=&obj->skeleton;
    CHECK(func_8002FD44(&obj->state,seq,1,1)==0);
    func_8002FFC8(&obj->state,0);
    AnimTrack *track=obj->state.tracks;
    track->from=desc->from;
    track->marks=desc->marks&MARK_FROM;
}
static void loadModels(const char *name){
    readMaterials(name);
    for(int i=0;i<1024;i++){
        double rad=i*(6.283185307179586/1024);
        D_800828E4[i]=(SinCos){lround(sin(rad)*4096),lround(cos(rad)*4096)};
    }
    Level *level=D_8009A9A0;
    instances=calloc(level->spawnCount,sizeof *instances);
    CHECK(instances);
    for(int i=0;i<level->spawnCount;i++){
        Spawn *spawn=level->spawns[i];
        CHECK(spawn->kind<level->unk18);
        Instance *obj=instances+i;
        obj->kind=level->unk1C[spawn->kind];
        obj->position=(Vec){spawn->x,spawn->y,spawn->z};
        obj->heading=spawn->around;
        Model *model=&obj->kind->model;
        int count=model->boneCount;
        CHECK(count>0 && count<256 && model->unk0>=0 && model->unk0<256);
        span((u8*)model->parts-file,sizeof(ModelPart)*model->unk0);
        span((u8*)model->bones-file,sizeof(ModelBone)*count);
        obj->skeleton=(Skeleton){.model=(u32)model,.anim=&obj->state,
            .bones=calloc(count,sizeof(Matrix)),.unkC=calloc(count,sizeof(SVec))};
        CHECK(obj->skeleton.bones && obj->skeleton.unkC);
        if(obj->kind->animCount) playClip(obj,0);
    }
    printf("%d model instances, %u VRM materials\n",level->spawnCount,materialCount);
}
static Vec transform(const Matrix *m,int x,int y,int z){
    Vec p;
    p.x=m->t[0]+(x*m->m[0][0]+y*m->m[1][0]+z*m->m[2][0])/4096.f;
    p.y=m->t[1]+(x*m->m[0][1]+y*m->m[1][1]+z*m->m[2][1])/4096.f;
    p.z=m->t[2]+(x*m->m[0][2]+y*m->m[1][2]+z*m->m[2][2])/4096.f;
    return p;
}
static void addPart(Model *model,int index,Matrix *matrix){
    // A continuation may refer to points from the preceding part.
    Vec point[256]={0};
    for(;;index++){
        CHECK(index<model->unk0);
        ModelPart *part=model->parts+index;
        int base=part->at&127,n=part->pointCount;
        CHECK(base+n<=256 && !part->center.pad);
        const s16 *xy=(s16*)(D_8009A9A0->modelPoints+part->points);
        span((u8*)xy-file,n*6);
        for(int i=0;i<n;i++)
            point[base+i]=transform(matrix,xy[2*i],xy[2*i+1],xy[2*n+i]);
        const u32 *face=D_8009A9A0->modelFaces+part->firstFace;
        for(int j=0;j<part->faces;j++){
            span((u8*)face-file,12);
            unsigned what=face[0],tex=(what>>16)&1023,quad=what>>31;
            CHECK(tex<materialCount);
            if(quad) span((u8*)face-file,16);
            Material *m=materials+tex;
            if(m->count+6>m->capacity){
                m->capacity=m->capacity?2*m->capacity:256;
                m->triangles=realloc(m->triangles,sizeof(Vertex)*m->capacity);
                CHECK(m->triangles);
            }
            const u8 *ids=(const u8*)(face+1);
            static const int order[]={0,1,2,2,1,3};
            for(int k=0;k<(quad?6:3);k++){
                int v=order[k];
                const u8 *uv=(const u8*)face+(!quad && v==2?0:8+2*v);
                m->triangles[m->count++]=(Vertex){point[ids[v]],
                    (uv[0]+.5f)/m->width,(uv[1]+.5f)/m->height};
            }
            face+=quad?4+((what>>29)&1):3;
        }
        if(part->at>=0) break;
    }
}
static void drawModels(int elapsed,int frame){
    int moving=0;
    for(int i=0;i<D_8009A9A0->spawnCount;i++){
        Instance *obj=instances+i;
        BodyKind *kind=obj->kind;
        Model *model=&kind->model;
        Skeleton *s=&obj->skeleton;
        Matrix root;
        SVec angles={0,obj->heading,0};
        s16 scale[]={kind->scale,kind->scale,kind->scale};
        func_80059AC8(&root,&angles);
        func_80059D6C(&root,scale);
        root.t[0]=lroundf(obj->position.x)+kind->x;
        root.t[1]=lroundf(obj->position.y)+kind->y;
        root.t[2]=lroundf(obj->position.z)+kind->z;
        func_80030228(&obj->state,elapsed,0,0);
        size_t bytes=model->boneCount*sizeof(Matrix);
        Matrix before[model->boneCount];
        memcpy(before,s->bones,bytes);
        func_80059084(s,&root);
        if(frame && memcmp(before,s->bones,bytes)) obj->changed=1;
        moving+=obj->changed;
        for(int j=0;j<model->boneCount;j++){
            ModelBone *bone=model->bones+j;
            // The weapon socket also holds four alternate guns. The default
            // stance uses the blade (8/9), never all five weapons together.
            if(bone->unk4>=0 && model->bones[bone->unk4].kind==7 &&
               bone->kind>=15 && bone->kind<=18) continue;
            if(bone->part>=0) addPart(model,bone->part,s->bones+j);
        }
    }
    unsigned total=0;
    for(unsigned i=0;i<materialCount;i++){
        Material *m=materials+i;
        if(!m->count)continue;
        glBindTexture(GL_TEXTURE_2D,m->id);
        glVertexPointer(3,GL_FLOAT,sizeof(Vertex),m->triangles);
        glTexCoordPointer(2,GL_FLOAT,sizeof(Vertex),&m->triangles[0].u);
        glDrawArrays(GL_TRIANGLES,0,m->count);
        total+=m->count;
        m->count=0;
    }
    if(frame==30)printf("%u model triangles, %d instances changed pose since first frame\n",total/3,moving);
}
static void freeModels(void){
    for(int i=0;i<D_8009A9A0->spawnCount;i++){
        free(instances[i].skeleton.bones);
        free(instances[i].skeleton.unkC);
    }
    for(unsigned i=0;i<materialCount;i++) free(materials[i].triangles);
    free(instances);free(materials);
}
