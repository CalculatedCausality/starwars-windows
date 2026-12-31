#ifndef NATIVE_LOST_CAST_H
#define NATIVE_LOST_CAST_H

enum { LOST_OBI, LOST_LAUNCHER, LOST_DROID, LOST_GUARD, LOST_CAPTAIN, LOST_QUI,
       LOST_JAR, LOST_PICKUP, LOST_CAST_COUNT };
enum { LOST_STRIDE=36, LOST_ATTACK=LOST_STRIDE+33, LOST_PARRY=LOST_ATTACK+12,
       LOST_MOVING_FIRE, LOST_FRAMES=LOST_MOVING_FIRE+23 };
typedef struct {
    const char *name;
    int index,bones,idle,idles,run,strides;
    float height;
} LostModel;
/* Four key units per idle sample, two per stride sample. */
static const LostModel lostModels[LOST_CAST_COUNT]={
    {"obiwan.baf",  21,26,2,30,13,33,1.85f},
    {"obiwan.baf",  21,26,7,12,11,23,1.85f},
    {"baron.baf",   11,21,0,36, 1,23,1.96f},
    {"nguard.baf",  16,20,0,36, 1,23,1.82f},
    {"nrguard.baf", 14,18,0,36, 1,23,1.89f},
    {"quiweap.baf",  8,26,0,30, 1,23,1.98f},
    {"jarjar.baf",   9,19,0,24, 1,23,1.96f},
    {"pwrrckt1.baf",26, 2,0, 1, 0, 0, .34f}
};
static TdPose lostPoses[LOST_CAST_COUNT][LOST_FRAMES];
static float lostScales[LOST_CAST_COUNT];
static EdPreview lostBike,lostRider,lostPilot;
static Material *lostTextures;
static unsigned lostTextureCount;

static void lostCastFree(void){
    for(int i=0;i<LOST_CAST_COUNT;i++)for(int j=0;j<LOST_FRAMES;j++){
        GLuint list=lostPoses[i][j].mesh.list;
        if(list)glDeleteLists(list,1);
    }
    if(lostBike.list)glDeleteLists(lostBike.list,1);
    if(lostRider.list)glDeleteLists(lostRider.list,1);
    if(lostPilot.list)glDeleteLists(lostPilot.list,1);
    lostBike=lostRider=lostPilot=(EdPreview){0};
    memset(lostPoses,0,sizeof lostPoses);
    freeMaterialData(lostTextures,lostTextureCount);
    lostTextures=NULL;lostTextureCount=0;
}

/* The STAP's two branches share bone 1. Bones 2..20 are the entire
   pilot; 21..23 are the footboard, column and twin blasters. */
static int lostBakeBike(void){
    BodyKind kind;
    ModelBone pose[32];
    if(!riverKind(&kind,22,"stap.baf",24) || !edSamplePose(&kind,0,0,pose))return 0;
    ModelBone *original=kind.model.bones;
    kind.model.bones=pose;
    for(int i=2;i<=20;i++)pose[i].part=-1;
    if(!edBakePreview(&lostBike,&kind,pose) || lostBike.high[1]<210)return 0;
    for(int i=2;i<=23;i++)pose[i].part=i<=20?original[i].part:-1;
    if(!edBakePreview(&lostPilot,&kind,pose) || lostPilot.high[2]<220)return 0;

    /* Bend Obi-Wan's own rest rig in 4096ths of a turn. Match the grips
       at (+/-55,-68,171) and the sloping steps at (+/-38,-47,17).
       The left and right limbs have slightly different lengths. */
    if(!riverKind(&kind,21,"obiwan.baf",26))return 0;
    memcpy(pose,kind.model.bones,26*sizeof *pose);
    kind.model.bones=pose;
    for(int j=11;j<=16;j++)pose[j].part=-1;
    pose[0].place.y-=108;
    pose[0].place.z-=2;
    pose[7].angles=(SVec){272,0,-424,0};
    pose[8].angles.x=1040;
    pose[9].angles.x=-600;
    pose[17].angles=(SVec){268,0,392,0};
    pose[18].angles.x=1028;
    pose[19].angles.x=-600;
    pose[20].angles=(SVec){456,0,-120,0};
    pose[21].angles.x=-152;
    pose[22].angles=(SVec){-304,0,120,0};
    pose[23].angles=(SVec){524,0,120,0};
    pose[24].angles.x=-280;
    pose[25].angles=(SVec){-244,0,-120,0};
    return edBakePreview(&lostRider,&kind,pose) && lostRider.high[2]>210;
}

static int lostBakeActor(int id){
    const LostModel *a=lostModels+id;
    BodyKind kind;
    ModelBone rig[32],pose[32],fire[32];
    Matrix bones[32];
    if(!riverKind(&kind,a->index,a->name,a->bones))return 0;
    memcpy(rig,kind.model.bones,a->bones*sizeof *rig);
    kind.model.bones=rig;
    int grip=-1;
    if(id==LOST_OBI || id==LOST_QUI || id==LOST_LAUNCHER){
        /* Weapon 4 uses kind 17. Leave the Jedi hilt but omit the flat
           blade card, since tdBlade follows the same grip matrix. */
        grip=id==LOST_LAUNCHER?12:15;
        if(rig[grip].kind!=(grip==12?17:8))return 0;
        for(int j=11;j<=16;j++)if(j!=grip)rig[j].part=-1;
    }
    for(int i=0;i<LOST_FRAMES;i++){
        int clip,time;
        if(i<a->idles){
            clip=a->idle;time=4*i;
        }else if(i>=LOST_STRIDE && i<LOST_STRIDE+a->strides){
            clip=a->run;time=2*(i-LOST_STRIDE);
        }else if(i>=LOST_ATTACK && i<LOST_PARRY &&
                 (id==LOST_OBI || id==LOST_QUI || id==LOST_DROID)){
            clip=id==LOST_OBI?77:id==LOST_QUI?42:4;
            time=(i-LOST_ATTACK)*(id==LOST_QUI?42:30)/12;
        }else if(i==LOST_PARRY && id==LOST_OBI){
            clip=98;time=66;
        }else if(i>=LOST_MOVING_FIRE && id==LOST_DROID){
            clip=a->run;time=2*(i-LOST_MOVING_FIRE);
        }else continue;
        if(!edSamplePose(&kind,clip,time,pose))return 0;
        if(i>=LOST_MOVING_FIRE){
            /* Retain the running pelvis and legs, overlay the rifle
               track from the spine through the head. */
            if(!edSamplePose(&kind,4,time%30,fire))return 0;
            memcpy(pose+2,fire+2,13*sizeof *pose);
        }
        TdPose *p=&lostPoses[id][i];
        if(!edBakePose(&p->mesh,&kind,pose,bones) || !(p->mesh.high[2]>p->mesh.low[2]))return 0;
        if(grip>=0)p->grip=bones[grip];
        if(!i)lostScales[id]=a->height/(p->mesh.high[2]-p->mesh.low[2]);
    }
    return 1;
}

static int lostBakeCast(void){
    unsigned points=word(file),faces=word(file+4);
    if(!edModelSpan(points,0) || !edModelSpan(faces,0) || word(file+24)<=26 ||
       !edModelSpan(word(file+28),27*4))return 0;
    D_8009A9A0->modelPoints=(u32*)(file+points);
    D_8009A9A0->modelFaces=(u32*)(file+faces);
    if(!lostBakeBike())return 0;
    for(int id=0;id<LOST_CAST_COUNT;id++)if(!lostBakeActor(id))return 0;
    return 1;
}

static int lostCastLoad(char error[160]){
    lostCastFree();
    FILE *f=fopen("modding/extracted/GARDEN.LVL","rb");
    long n=f && !fseek(f,0,SEEK_END)?ftell(f):-1;
    u8 *data=n==672612?malloc(n):NULL;
    int ok=data && !fseek(f,0,SEEK_SET) && fread(data,1,n,f)==(size_t)n;
    if(f)fclose(f);
    if(!ok){
        free(data);
        snprintf(error,160,"Could not read the EU GARDEN.LVL cast.");
        return 0;
    }
    u8 *oldFile=file;
    unsigned oldLength=length,oldCount=materialCount;
    Material *oldMaterials=materials;
    Level *oldLevel=D_8009A9A0;
    Vec oldEye=eye;
    SinCos oldAngles[1024];
    memcpy(oldAngles,D_800828E4,sizeof oldAngles);
    file=data;length=(unsigned)n;D_8009A9A0=(Level*)file;
    materials=NULL;materialCount=0;
    eye=(Vec){0,-1024,512};
    initModelAngles();
    glPushAttrib(GL_TEXTURE_BIT);
    ok=edModelMaterials("GARDEN",0) && lostBakeCast();
    glPopAttrib();
    lostTextures=materials;lostTextureCount=materialCount;
    memcpy(D_800828E4,oldAngles,sizeof oldAngles);
    eye=oldEye;
    materials=oldMaterials;materialCount=oldCount;
    file=oldFile;length=oldLength;D_8009A9A0=oldLevel;
    free(data);
    if(!ok){
        lostCastFree();
        snprintf(error,160,"Could not compile GARDEN cast and STAP.");
    }else error[0]=0;
    return ok;
}

static const TdPose *lostFrame(int id,int running,int action,unsigned tick){
    const LostModel *a=lostModels+id;
    int frame=(tick/2)%a->idles;
    if(running && a->strides)frame=LOST_STRIDE+tick%a->strides;
    if(action==13 && id==LOST_OBI)frame=LOST_PARRY;
    if(action>=1 && action<=12 && (id==LOST_OBI || id==LOST_QUI || id==LOST_DROID))
        frame=id==LOST_DROID && running?LOST_MOVING_FIRE+(int)(tick%23):LOST_PARRY-action;
    return &lostPoses[id][frame];
}
static void lostActor(int id,SpaceVec feet,float bearing,int running,int action,unsigned tick){
    if((unsigned)id>=LOST_CAST_COUNT)return;
    const TdPose *pose=lostFrame(id,running,action,tick);
    const EdPreview *p=&pose->mesh;
    if(!p->list)return;
    riverCastBegin(feet,bearing,lostScales[id]);
    glTranslatef(p->dx,p->dy,p->dz-p->low[2]);
    glCallList(p->list);
    if(id==LOST_OBI || id==LOST_QUI)tdBlade(&pose->grip,id==LOST_OBI?TD_OBI:TD_QUI,1);
    glPopMatrix();
    glPopAttrib();
}

static SpaceVec lostCastPoint(SpaceVec origin,float bearing,float x,float y,float z){
    float c=cosf(bearing),s=sinf(bearing);
    return spaceAdd(origin,(SpaceVec){c*x+s*y,c*y-s*x,z});
}
static SpaceVec lostRocketMuzzle(SpaceVec feet,float bearing,int running,unsigned tick){
    const TdPose *pose=lostFrame(LOST_LAUNCHER,running,0,tick);
    const EdPreview *p=&pose->mesh;
    /* Centre of the forward ring of the tube, in bone 12 coordinates. */
    Vec v=transform(&pose->grip,0,42,-25);
    float scale=lostScales[LOST_LAUNCHER];
    return lostCastPoint(feet,bearing,(v.x+p->dx)*scale,(v.y+p->dy)*scale,
                         (v.z+p->dz-p->low[2])*scale);
}

/* In the mounted rig the keel is at -120 and the rider's crown at 221. */
static const float lostBikeScale=.0083f,lostHover=1.26f;
static void lostDrawBike(SpaceVec base,float bearing,float lean,GLuint rider,unsigned tick){
    base.z+=lostHover+.032f*sinf(tick*.12f);
    riverCastBegin(base,bearing,lostBikeScale);
    glTranslatef(0,0,92);
    glRotatef(57.29578f*lean,0,1,0);
    glTranslatef(0,0,-92);
    glCallList(lostBike.list);
    if(rider)glCallList(rider);
    glPopMatrix();
    glPopAttrib();
}
static void lostSTAP(SpaceVec base,float bearing,float lean,int aboard,unsigned tick){
    lostDrawBike(base,bearing,lean,aboard?lostRider.list:0,tick);
}
static void lostScout(SpaceVec base,float bearing,unsigned tick){
    lostDrawBike(base,bearing,0,lostPilot.list,tick);
}
static SpaceVec lostSTAPMuzzle(SpaceVec base,float bearing,int side){
    /* Neutral bank, mean hover height. End vertices of the two barrels. */
    return lostCastPoint(base,bearing,(side<0?-38:36)*lostBikeScale,
                         211*lostBikeScale,lostHover+187*lostBikeScale);
}
#endif
