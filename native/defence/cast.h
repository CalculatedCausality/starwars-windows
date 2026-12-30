#ifndef NATIVE_DEFENCE_CAST_H
#define NATIVE_DEFENCE_CAST_H

/* ASSAULT uses the armed NPC variants of Qui-Gon and Panaka. The destroyer
   has an empty default track; track 1 holds it open and 2 rolls it up. */
enum { TD_STRIDE=23, TD_SWING=12, TD_POSES=1+TD_STRIDE+TD_SWING };
typedef struct {
    const char *name;
    int index,bones,idle,walk,fire,duration;
    float height;
} TdActor;
static const TdActor tdActors[TD_CAST]={
    [TD_RIFLE] ={"baron.baf",    0,21,4,1,4,30,1.96f},
    [TD_ROLLER]={"destroyr.baf",24,22,1,2,1,48,1.92f},
    [TD_MAUL]  ={"sithjedi.baf",29,24,0,1,4,72,1.90f},
    [TD_OBI]   ={"obiwan.baf",  36,26,2,11,77,30,1.84f},
    [TD_QUI]   ={"quiweap.baf",  5,26,0,1,42,42,1.98f},
    [TD_QUEEN] ={"queen.baf",   27,26,29,17,29,24,1.72f},
    [TD_PANAKA]={"panaknpc.baf", 9,18,2,1,2,24,1.89f},
    [TD_TRIPOD]={"tripod.baf",  11,8,0,0,0,96,1.38f}
};
typedef struct {EdPreview mesh; Matrix grip;} TdPose;
static TdPose tdPoses[TD_CAST][TD_POSES];
static SpaceBank tdCastBank;
enum { TD_BONES=22 };
typedef struct {
    Matrix pose[TD_POSES][TD_BONES];
    GLuint list[TD_BONES];
    ModelPart shape[TD_BONES];
    s16 scale[3];
} TdDroid;
static TdDroid tdDroid[2]; /* baron and destroyr */
static const SpaceVec tdGunOffset={0,.52f,-1.67f};

static void tdCastFree(void){
    for(int i=0;i<TD_CAST;i++)for(int j=0;j<TD_POSES;j++){
        GLuint list=tdPoses[i][j].mesh.list;
        if(list)glDeleteLists(list,1);
    }
    memset(tdPoses,0,sizeof tdPoses);
    for(int i=0;i<2;i++)for(int j=0;j<TD_BONES;j++)
        if(tdDroid[i].list[j])glDeleteLists(tdDroid[i].list[j],1);
    memset(tdDroid,0,sizeof tdDroid);
    spaceSwapBank(&tdCastBank);
    editorModelsFree();
    spaceSwapBank(&tdCastBank);
}

/* Keep one textured mesh per visible bone in local coordinates. The
   ASSAULT file is released after loading, so copy its bounds too. */
static int tdBakePieces(TdDroid *d,BodyKind *kind){
    Model *model=&kind->model;
    if(!(model->flags&1) || model->boneCount>TD_BONES)return 0;
    for(int k=0;k<3;k++)d->scale[k]=kind->scale;
    Matrix identity={.m={{4096,0,0},{0,4096,0},{0,0,4096}}};
    for(int j=1;j<model->boneCount;j++){
        int part=model->bones[j].part;
        if(part<0)continue;
        d->shape[j]=model->parts[part];
        for(unsigned k=0;k<materialCount;k++)materials[k].count=0;
        addPart(model,part,&identity,0xffffffff,0,NULL);
        EdPreview mesh={0};
        int ok=edBakeMesh(&mesh);
        d->list[j]=mesh.list;
        if(!ok)return 0;
    }
    return 1;
}

static int tdModelId(int kind){
    return kind==TD_RUNNER || kind==TD_HEAVY?TD_RIFLE:kind;
}
static float tdModelScale(int kind){
    int id=tdModelId(kind);
    const EdPreview *idle=&tdPoses[id][0].mesh;
    float height=kind==TD_HEAVY?2.22f:kind==TD_RUNNER?1.74f:tdActors[id].height;
    return height/(idle->high[2]-idle->low[2]);
}
static int tdBarrels(const Model *model,const Matrix *bones,const EdPreview *p){
    int found=0;
    for(int j=0;j<model->boneCount;j++){
        int side=model->bones[j].kind-26,part=model->bones[j].part;
        if((unsigned)side>=2 || part<0)continue;
        SVec c=model->parts[part].center;
        Vec v=transform(bones+j,c.x,c.y,c.z);
        SpaceVec at={v.x+p->dx,v.y+p->dy,v.z+p->dz-p->low[2]};
        tdTripod.barrel[side]=spaceAdd(tdGunOffset,spaceScale(at,tdModelScale(TD_TRIPOD)));
        found|=1<<side;
    }
    return found==3;
}

static int tdBakeActor(int id){
    const TdActor *a=tdActors+id;
    /* The same buffer has passed editorModelsLoad's table and span checks. */
    if((unsigned)a->index>=edPreviewCount || !edPreviews[a->index].list)return 0;
    unsigned at=word(file+word(file+28)+4*a->index);
    BodyKind kind;
    memcpy(&kind,file+at,sizeof kind);
    unsigned remaining=1024;
    if(strncmp(kind.name,a->name,sizeof kind.name) || kind.model.boneCount!=a->bones ||
       !edPreparePreview(&kind,&remaining) || remaining==1024)return 0;
    ModelBone base[32],pose[32];
    memcpy(base,kind.model.bones,a->bones*sizeof *base);
    kind.model.bones=base;
    TdDroid *droid=id==TD_RIFLE || id==TD_ROLLER?tdDroid+(id==TD_ROLLER):NULL;
    if(droid && !tdBakePieces(droid,&kind))return 0;
    /* edBakePreview draws every part. Remove the other selectable weapons
       and the flat blade cards, preserving the original pistols and hilts. */
    int grip=-1;
    if(id==TD_OBI || id==TD_QUI){
        grip=15;
        for(int j=11;j<=14;j++)base[j].part=-1;
        base[16].part=-1;
    }else if(id==TD_MAUL){
        grip=8;
        for(int j=9;j<=14;j++)base[j].part=-1;
    }else if(id==TD_QUEEN){
        for(int j=13;j<=16;j++)base[j].part=-1;
    }
    for(int i=0;i<TD_POSES;i++){
        int firing=i>TD_STRIDE,step=i-1-TD_STRIDE;
        if(id==TD_TRIPOD && i && !firing)continue;
        int clip=firing?a->fire:i?a->walk:a->idle;
        int time=firing?step*a->duration/TD_SWING:i?2*(i-1):0;
        if(!edSamplePose(&kind,clip,time,pose))return 0;
        if(id==TD_TRIPOD){
            /* The only tripod track scans sideways; keep the barrels on
               target and slide the gun assembly back on discharge. */
            pose[5]=base[5];
            if(firing)pose[5].place.y-=TD_SWING-step;
        }
        TdPose *p=&tdPoses[id][i];
        Matrix bones[32];
        if(!edBakePose(&p->mesh,&kind,pose,bones) || !(p->mesh.high[2]>p->mesh.low[2]))return 0;
        if(grip>=0)p->grip=bones[grip];
        if(droid)memcpy(droid->pose[i],bones,a->bones*sizeof *bones);
        if(id==TD_TRIPOD && !i && !tdBarrels(&kind.model,bones,&p->mesh))return 0;
    }
    return 1;
}

static int tdCastLoad(char error[160]){
    tdCastFree();
    FILE *f=fopen("modding/extracted/ASSAULT.LVL","rb");
    long n=f && !fseek(f,0,SEEK_END)?ftell(f):-1;
    u8 *data=n==884116?malloc(n):NULL;
    int ok=data && !fseek(f,0,SEEK_SET) && fread(data,1,n,f)==(size_t)n;
    if(f)fclose(f);
    if(!ok){
        free(data);
        snprintf(error,160,"Could not read the EU ASSAULT.LVL cast.");
        return 0;
    }
    spaceSwapBank(&tdCastBank);
    ok=editorModelsLoad(data,(unsigned)n,"ASSAULT",0,NULL,error);
    if(ok){
        u8 *oldFile=file;
        unsigned oldLength=length,oldCount=materialCount;
        Material *oldMaterials=materials;
        Level *oldLevel=D_8009A9A0;
        Vec oldEye=eye;
        file=data;length=(unsigned)n;D_8009A9A0=(Level*)file;
        D_8009A9A0->modelPoints=(u32*)(file+word(file));
        D_8009A9A0->modelFaces=(u32*)(file+word(file+4));
        materials=edTextures;materialCount=edTextureCount;
        /* editorModelsLoad released every triangle buffer. Reset capacity
           before edPreparePreview allocates the new scratch buffers. */
        for(unsigned i=0;i<materialCount;i++)materials[i].capacity=0;
        eye=(Vec){0,-1024,512};
        initModelAngles();
        for(int i=0;i<TD_CAST;i++)if(tdActors[i].name && !tdBakeActor(i)){
            snprintf(error,160,"Could not compile ASSAULT poses for %s.",tdActors[i].name);
            ok=0;
            break;
        }
        for(unsigned i=0;i<materialCount;i++){
            free(materials[i].triangles);
            materials[i].triangles=NULL;
        }
        eye=oldEye;
        materials=oldMaterials;materialCount=oldCount;
        file=oldFile;length=oldLength;D_8009A9A0=oldLevel;
    }
    spaceSwapBank(&tdCastBank);
    free(data);
    if(!ok)tdCastFree();
    return ok;
}

/* EU blade spans: +Z 15..135 from a Jedi grip, +/-Y 41..148 from
   Maul's. Wrap the bright core with an additive coloured sleeve. */
static void tdBlade(const Matrix *m,int id,int sign){
    static const float rgb[][3]={{1,.025f,.035f},{.04f,.38f,1},{.04f,1,.18f}};
    static const int ring[]={10,7,0,-7,-10,-7,0,7};
    const float *c=rgb[id-TD_MAUL];
    int staff=id==TD_MAUL;
    glDisable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);
    glDepthMask(GL_TRUE);glDisable(GL_BLEND);
    for(int pass=0;pass<2;pass++){
        if(pass){
            glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);
            glDepthMask(GL_FALSE);
            glColor4f(c[0],c[1],c[2],.44f);
        }else glColor3f(.48f+.52f*c[0],.48f+.52f*c[1],.48f+.52f*c[2]);
        int r=pass?10:4;
        glBegin(GL_QUAD_STRIP);
        for(int j=0;j<=8;j++){
            int x=ring[j&7]*r/10,y=ring[(j+6)&7]*r/10;
            for(int end=0;end<2;end++){
                Vec v=staff?transform(m,x,sign*(end?148:41),y):transform(m,x,y,end?135:15);
                glVertex3f(v.x,v.y,v.z);
            }
        }
        glEnd();
    }
}

static int tdFrame(int walk,int attack,unsigned tick){
    if(attack>0 && attack<=TD_SWING)return TD_POSES-attack;
    return walk?1+tick%TD_STRIDE:0;
}
static void tdCastState(int kind){
    spaceHullState();
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
    if(kind==TD_RUNNER)glColor3f(1,.48f,.24f);
    if(kind==TD_HEAVY)glColor3f(.42f,.72f,1);
}
static void tdCastDraw(int kind,int walk,int attack,unsigned tick){
    if((unsigned)kind>=TD_CAST)return;
    int id=tdModelId(kind);
    const TdPose *pose=&tdPoses[id][tdFrame(walk && id!=TD_TRIPOD,attack,tick)];
    const EdPreview *p=&pose->mesh;
    if(!p->list)return;
    float scale=tdModelScale(kind);
    tdCastState(kind);
    glPushMatrix();
    glScalef(scale,scale,scale);
    glTranslatef(p->dx,p->dy,p->dz-p->low[2]);
    glCallList(p->list);
    if(id>=TD_MAUL && id<=TD_QUI){
        tdBlade(&pose->grip,id,1);
        if(id==TD_MAUL)tdBlade(&pose->grip,id,-1);
    }
    glPopMatrix();
    glPopAttrib();
}
#endif
