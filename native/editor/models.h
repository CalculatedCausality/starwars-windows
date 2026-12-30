/* Included in viewer.c. The standalone editor borrows the native mesh
   builder during loading only. The document stays in file-offset form. */
#include "../levels.h"

typedef struct {
    GLuint list;
    float low[3],high[3];
    int dx,dy,dz;
} EdPreview;
static EdPreview *edPreviews;
static unsigned edPreviewCount;
static Material *edTextures;
static unsigned edTextureCount;
static int edPlayers[4];

void editorModelsFree(void){
    for(unsigned i=0;i<edPreviewCount;i++)
        if(edPreviews[i].list)glDeleteLists(edPreviews[i].list,1);
    free(edPreviews);
    edPreviews=NULL;
    edPreviewCount=0;
    freeMaterialData(edTextures,edTextureCount);
    edTextures=NULL;
    edTextureCount=0;
    for(int i=0;i<4;i++)edPlayers[i]=-1;
}

int editorPlayerKind(int who){
    return edPreviewCount && (unsigned)who<4?edPlayers[who]:-1;
}
int editorModelOffset(int kind,int xyz[3]){
    if((unsigned)kind>=edPreviewCount || !edPreviews[kind].list)return 0;
    const EdPreview *p=edPreviews+kind;
    xyz[0]=p->dx;xyz[1]=p->dy;xyz[2]=p->dz;
    return 1;
}

/* Bounds relative to the body at facing zero, including its world offset.
   The offset stays fixed when the mesh turns. */
int editorModelBounds(int kind,float low[3],float high[3]){
    if((unsigned)kind>=edPreviewCount || !edPreviews[kind].list)return 0;
    memcpy(low,edPreviews[kind].low,3*sizeof(float));
    memcpy(high,edPreviews[kind].high,3*sizeof(float));
    return 1;
}

int editorModelDraw(int kind,int x,int y,int z,int facing){
    if((unsigned)kind>=edPreviewCount || !edPreviews[kind].list)return 0;
    EdPreview *p=edPreviews+kind;
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_CURRENT_BIT|GL_TEXTURE_BIT|GL_TRANSFORM_BIT);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER,.45f);
    glDisable(GL_BLEND);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glColor4f(1,1,1,1);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    /* assignBodyKind offsets are world-space; Euler Y turns around +Z.
       SINCOS indexes the upper ten bits of a twelve-bit turn. */
    glTranslatef((float)x+p->dx,(float)y+p->dy,(float)z+p->dz);
    glRotatef((facing&4092)*(360.f/4096),0,0,1);
    glCallList(p->list);
    glPopMatrix();
    glPopAttrib();
    return 1;
}

static int edModelMaterials(const char *art,int built){
    if(!art)return 0;
    int custom=customLevelId(art),campaign=0;
    for(int i=0;i<campaignCount;i++)if(!_stricmp(art,campaignLevels[i]))campaign=1;
    if(!campaign && !(built && custom))return 0;
    if(custom)art=customLevelName(customMapId(custom));
    char path[64];
    snprintf(path,sizeof path,"modding/%s/%s.VRM",built?"built":"extracted",art);
    if(built && campaign && GetFileAttributesA(path)==INVALID_FILE_ATTRIBUTES &&
       GetLastError()==ERROR_FILE_NOT_FOUND)
        snprintf(path,sizeof path,"modding/extracted/%s.VRM",art);
    FILE *f=_fsopen(path,"rb",_SH_DENYWR);
    if(!f)return 0;
    long n=fseek(f,0,SEEK_END)?-1:ftell(f);
    /* 1024 descriptors and at most one page per VRAM column. */
    u8 *data=n>=8 && n<=8+8192+16*32776?malloc(n):NULL;
    int ok=data && !fseek(f,0,SEEK_SET) && fread(data,1,n,f)==(size_t)n && !ferror(f);
    fclose(f);
    ok=ok && word(data)<=8192 && readMaterialData(data,(unsigned)n);
    free(data);
    return ok;
}

static int edModelSpan(unsigned at,unsigned size){
    return at>=sizeof(Level) && !(at&3) && at<=length && size<=length-at;
}

/* Sample a single full-blend track without the live cursor's 28-bone limit.
   The caller uses the scratch copy only after every channel validates. */
static int edSamplePose(const BodyKind *kind,unsigned clip,unsigned time,ModelBone posed[32]){
    const Model *m=&kind->model;
    unsigned table=(uintptr_t)kind->anims;
    if(kind->animCount<=0 || clip>=(unsigned)kind->animCount ||
       !edModelSpan(table,kind->animCount*sizeof(AnimSounds)))return 0;
    unsigned at=word(file+table+clip*sizeof(AnimSounds)+0x20);
    if(!edModelSpan(at,12))return 0;
    const u8 *seq=file+at;
    unsigned count=seq[0],mask=word(seq+4),duration=seq[10]|seq[11]<<8;
    if(count>32 || count!=(unsigned)m->boneCount || !mask || (count<32 && mask>>count) ||
       time>=duration || duration>255)return 0;
    unsigned header=12;
    for(unsigned bits=mask;bits;bits&=bits-1)header+=2;
    if(!edModelSpan(at,header))return 0;
    memcpy(posed,m->bones,count*sizeof *posed);
    unsigned next=12;
    for(unsigned i=0;i<count;i++){
        if(!(mask&(1u<<i)))continue;
        unsigned offset=4u*(seq[next]|seq[next+1]<<8);
        next+=2;
        /* The editor caps LVLs at 16 MiB; offsets are 16-bit word indices. */
        if(offset<header || !edModelSpan(at+offset,8))return 0;
        const AnimKey *p=(const AnimKey*)(seq+offset),*a=p+1;
        unsigned keys=p->time&127,channels=a->time&(ANIM_PLACES|ANIM_ANGLES);
        unsigned stride=channels==(ANIM_PLACES|ANIM_ANGLES)?2:1;
        if(!keys || !edModelSpan(at+offset,(2+(keys-1)*stride)*sizeof *p))return 0;
        const AnimKey *p2=p,*a2=a;
        unsigned from=0,to=duration;
        if(channels){
            const AnimKey *key=p+2,*after=NULL;
            unsigned last=0;
            for(unsigned j=1;j<keys;j++,key+=stride){
                if(key->time>duration || (j>1 && key->time<=last))return 0;
                last=key->time;
                if(last<=time){
                    from=last;
                    if(channels&ANIM_PLACES)p=key;
                    if(channels&ANIM_ANGLES)a=key+(stride-1);
                }else if(!after)after=key;
            }
            if(after){
                to=after->time;
                if(channels&ANIM_PLACES)p2=after;
                if(channels&ANIM_ANGLES)a2=after+(stride-1);
            }else if(p2->time&ANIM_HOLDS){
                p2=p;a2=a;
            }
        }
        /* Positions are deltas, rotations are absolute (including zero).
           Leave both pad fields and all hierarchy/part metadata intact. */
        ModelBone *b=posed+i;
        int part=(int)(((time-from)<<12)/(to-from));
        b->place.x+=BETWEEN(4*p->x,4*p2->x,part);
        b->place.y+=BETWEEN(4*p->y,4*p2->y,part);
        b->place.z+=BETWEEN(4*p->z,4*p2->z,part);
        b->angles.x=between(a->x,a2->x,part);
        b->angles.y=between(a->y,a2->y,part);
        b->angles.z=between(a->z,a2->z,part);
    }
    return 1;
}

/* hang() follows a counted sibling chain recursively and shifts a 32-bit
   mask by each child index. Require one connected tree rooted at bone 0. */
static int edBoneTree(const Model *m,unsigned at,unsigned *seen){
    if(at>=(unsigned)m->boneCount || (*seen&(1u<<at)))return 0;
    *seen|=1u<<at;
    ModelBone *b=m->bones+at;
    int child=b->child;
    if(b->children<0)return 0;
    for(int i=0;i<b->children;i++){
        if(!edBoneTree(m,child,seen))return 0;
        child=m->bones[child].next;
    }
    return 1;
}

/* Walk exactly the parts addPart will consume, including continuations,
   reflective faces and the extra word after some quads. Reserve six slots
   even for triangles so reserveVertices never needs a fatal realloc. */
static int edCheckParts(const Model *m,int index,unsigned *remaining){
    unsigned points=(u8*)D_8009A9A0->modelPoints-file;
    unsigned faces=(u8*)D_8009A9A0->modelFaces-file;
    for(;index<m->unk0;index++){
        ModelPart *part=m->parts+index;
        int shiny=part->center.pad!=0;
        unsigned face=faces+4*part->firstFace,tex=(u16)part->center.pad/8;
        if((part->at&127)+part->pointCount>256 ||
           !edModelSpan(points+4*part->points,part->pointCount*(shiny?8:6)) ||
           (shiny && tex>=materialCount) || !edModelSpan(face,0) ||
           part->faces>*remaining)return 0;
        *remaining-=part->faces;
        for(int j=0;j<part->faces;j++){
            if(!edModelSpan(face,4))return 0;
            unsigned what=word(file+face);
            if(!shiny)tex=(what>>16)&1023;
            unsigned stride=shiny?4:what>>31?16+4*((what>>29)&1):12;
            if(tex>=materialCount || !edModelSpan(face,stride))return 0;
            materials[tex].previous+=6;
            face+=stride;
        }
        if(part->at>=0)return 1;
    }
    return 0;
}

static int edPreparePreview(BodyKind *kind,unsigned *remaining){
    Model *m=&kind->model;
    if(m->boneCount<1 || m->boneCount>32 || (unsigned)m->unk0>255 ||
       !edModelSpan((uintptr_t)m->bones,m->boneCount*sizeof(ModelBone)) ||
       !edModelSpan((uintptr_t)m->parts,m->unk0*sizeof(ModelPart)))return 0;
    m->bones=(ModelBone*)(file+(uintptr_t)m->bones);
    m->parts=(ModelPart*)(file+(uintptr_t)m->parts);
    unsigned seen=0,before=*remaining;
    if(!edBoneTree(m,0,&seen) || seen!=(UINT32_MAX>>(32-m->boneCount)))return 0;
    for(int j=0;j<m->boneCount;j++){
        int part=m->bones[j].part;
        if(part>=0 && !edCheckParts(m,part,remaining))return 0;
    }
    if(before==*remaining)return 1;
    for(unsigned i=0;i<materialCount;i++){
        Material *mat=materials+i;
        if(mat->previous>mat->capacity){
            ModelVertex *v=realloc(mat->triangles,mat->previous*sizeof *v);
            if(!v)return 0;
            mat->triangles=v;
            mat->capacity=mat->previous;
        }
        mat->previous=mat->count=0;
    }
    return 1;
}

static int edBakeMesh(EdPreview *p){
    p->list=glGenLists(1);
    if(glGetError()!=GL_NO_ERROR || !p->list)return 0;
    for(int a=0;a<3;a++){p->low[a]=INFINITY;p->high[a]=-INFINITY;}
    glNewList(p->list,GL_COMPILE);
    if(glGetError()!=GL_NO_ERROR)return 0;
    for(unsigned i=0;i<materialCount;i++){
        Material *mat=materials+i;
        if(!mat->count)continue;
        glBindTexture(GL_TEXTURE_2D,mat->id);
        glBegin(GL_TRIANGLES);
        for(unsigned j=0;j<mat->count;j++){
            Vertex v=mat->triangles[j].vertex;
            float xyz[]={v.p.x+p->dx,v.p.y+p->dy,v.p.z+p->dz};
            for(int a=0;a<3;a++){
                if(xyz[a]<p->low[a])p->low[a]=xyz[a];
                if(xyz[a]>p->high[a])p->high[a]=xyz[a];
            }
            glTexCoord2f(v.u,v.v);
            glVertex3f(v.p.x,v.p.y,v.p.z);
        }
        glEnd();
    }
    glEndList();
    return glGetError()==GL_NO_ERROR;
}

/* Return the exact transforms used to draw the mesh for callers that
   attach a blade, launch a shot or detach individual parts. */
static int edBakePose(EdPreview *p,BodyKind *kind,ModelBone *posed,Matrix bones[32]){
    Model *m=&kind->model;
    Matrix root;
    SVec turns[32]={0};
    AnimState idle={0};
    Model preview=*m;
    if(posed)preview.bones=posed;
    for(unsigned i=0;i<materialCount;i++)materials[i].count=0;
    Skeleton s={.model=(uintptr_t)&preview,.anim=&idle,.bones=bones,.unkC=turns};
    s16 scale[]={kind->scale,kind->scale,kind->scale};
    buildEulerRotationMatrix(&root,turns);
    scaleMatrixAxes(&root,scale);
    updateSkeletonPose(&s,&root);
    for(int j=0;j<m->boneCount;j++){
        int part=m->bones[j].part;
        if(part>=0)addPart(m,part,bones+j,0xffffffff,0,NULL);
    }
    p->dx=kind->x;p->dy=kind->y;p->dz=kind->z;
    return edBakeMesh(p);
}

static int edBakePreview(EdPreview *p,BodyKind *kind,ModelBone *posed){
    Matrix bones[32];
    return edBakePose(p,kind,posed,bones);
}

static int edCompilePreview(EdPreview *p,BodyKind *kind,unsigned *remaining){
    unsigned before=*remaining;
    if(!edPreparePreview(kind,remaining))return 0;
    if(before==*remaining)return 1;
    /* Spawns start animation zero at full blend; retain the rest-pose fallback. */
    ModelBone posed[32];
    return edBakePreview(p,kind,edSamplePose(kind,0,0,posed)?posed:NULL);
}

int editorModelsLoad(const unsigned char *lvl,unsigned bytes,const char *art,int built,
                     const EdTextures *extra,char error[160]){
    editorModelsFree();
    u8 *savedFile=file;
    unsigned savedLength=length,savedCount=materialCount;
    Level *savedLevel=D_8009A9A0;
    Material *savedMaterials=materials;
    Vec savedEye=eye;
    SinCos savedAngles[1024];
    memcpy(savedAngles,D_800828E4,sizeof savedAngles);
    file=NULL;
    materials=NULL;
    materialCount=0;
    const char *failure="Invalid level model table.";
    if(!lvl || bytes<sizeof(Level) || bytes>16*1024*1024)goto fail;
    file=malloc(bytes);
    if(!file){failure="Not enough memory for actor models.";goto fail;}
    memcpy(file,lvl,bytes);
    length=bytes;
    Level *l=D_8009A9A0=(Level*)file;
    unsigned table=word(file+28),points=word(file),faces=word(file+4);
    if(l->unk18<1 || l->unk18>1024 || !edModelSpan(table,4*l->unk18) ||
       !edModelSpan(points,0) || !edModelSpan(faces,0))goto fail;
    l->modelPoints=(u32*)(file+points);
    l->modelFaces=(u32*)(file+faces);
    edPreviews=calloc(l->unk18,sizeof *edPreviews);
    if(!edPreviews){failure="Not enough memory for actor models.";goto fail;}
    edPreviewCount=l->unk18;
    failure="Could not load the level's VRM model textures.";
    if(glGetError()!=GL_NO_ERROR)goto fail;
    glPushAttrib(GL_TEXTURE_BIT);
    if(glGetError()!=GL_NO_ERROR)goto fail;
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    if(glGetError()!=GL_NO_ERROR){glPopAttrib();goto fail;}
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
    glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
    glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
    int ok=extra && extra->data?readMaterialData(extra->data,extra->size):edModelMaterials(art,built);
    glPopClientAttrib();
    glPopAttrib();
    if(glGetError()!=GL_NO_ERROR || !ok)goto fail;
    failure="Invalid level model table.";
    initModelAngles();
    eye=(Vec){0,-1024,512};
    unsigned remaining=262144;
    for(unsigned i=0;i<edPreviewCount;i++){
        unsigned offset=word(file+table+4*i);
        if(!edModelSpan(offset,sizeof(BodyKind)))goto fail;
        /* Relocate only a local descriptor. Even overlapping input
           records cannot rewrite another model's validated offsets. */
        BodyKind kind;
        memcpy(&kind,file+offset,sizeof kind);
        if(!memchr(kind.name,0,sizeof kind.name))goto fail;
        if(!_stricmp(kind.name,"null") || !_stricmp(kind.name,"null.baf"))continue;
        if(!edCompilePreview(edPreviews+i,&kind,&remaining)){
            failure="Could not validate or compile the level's actor models.";
            goto fail;
        }
        for(int j=0;j<4;j++)
            if(edPlayers[j]<0 && edPreviews[i].list && !_stricmp(kind.name,D_8007A708[j]))edPlayers[j]=i;
    }
    failure=NULL;
fail:
    free(file);
    file=savedFile;length=savedLength;D_8009A9A0=savedLevel;
    eye=savedEye;
    memcpy(D_800828E4,savedAngles,sizeof savedAngles);
    edTextures=materials;
    edTextureCount=materials?materialCount:0;
    materials=savedMaterials;materialCount=savedCount;
    for(unsigned i=0;i<edTextureCount;i++){
        free(edTextures[i].triangles);
        edTextures[i].triangles=NULL;
    }
    if(failure){
        editorModelsFree();
        snprintf(error,160,"%s",failure);
        return 0;
    }
    error[0]=0;
    return 1;
}
