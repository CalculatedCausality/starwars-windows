#ifndef NATIVE_CROSSING_CAST_H
#define NATIVE_CROSSING_CAST_H

/* EU GARDEN: unarmed stance, then actor6's jump and fall. Each simulation
   step samples two key units. Keep the original lift of the feet in flight. */
enum { RIVER_IDLE=29, RIVER_RUN=33, RIVER_RISE=11, RIVER_FALL=2,
       RIVER_HULL=RIVER_IDLE+RIVER_RUN+RIVER_RISE+RIVER_FALL, RIVER_GUN };
enum { AAT_TURRET=RIVER_GUN+1 };
static EdPreview riverMesh[AAT_TURRET+1];
static Material *riverTextures;
static unsigned riverTextureCount;
static SpaceVec riverPivot,aatRing,aatSide[2];
static float riverReach,riverScale;

static void riverCastFree(void){
    for(int i=0;i<=AAT_TURRET;i++)
        if(riverMesh[i].list)glDeleteLists(riverMesh[i].list,1);
    memset(riverMesh,0,sizeof riverMesh);
    freeMaterialData(riverTextures,riverTextureCount);
    riverTextures=NULL;riverTextureCount=0;
}

static int riverKind(BodyKind *kind,int index,const char *name,int bones){
    unsigned at=word(file+word(file+28)+4*index),remaining=1024;
    if(!edModelSpan(at,sizeof *kind))return 0;
    memcpy(kind,file+at,sizeof *kind);
    return !strncmp(kind->name,name,sizeof kind->name) && kind->model.boneCount==bones &&
           edPreparePreview(kind,&remaining) && remaining<1024;
}

static int riverBakeRunner(void){
    BodyKind kind;
    ModelBone pose[32];
    if(!riverKind(&kind,21,"obiwan.baf",26))return 0;
    /* All attachments under hand bone 10 are hidden with weapon zero. */
    for(int j=11;j<=16;j++)kind.model.bones[j].part=-1;
    const unsigned clips[]={D_8007A1C8.stands[0],D_8007A1C8.runs,20,22};
    const int frames[]={RIVER_IDLE,RIVER_RUN,RIVER_RISE,RIVER_FALL};
    EdPreview *p=riverMesh;
    for(int i=0;i<4;i++)for(int j=0;j<frames[i];j++,p++){
        if(!edSamplePose(&kind,clips[i],2*j,pose) || !edBakePreview(p,&kind,pose) ||
           !(p->high[2]>p->low[2]))return 0;
    }
    return 1;
}

static int riverBakeTank(TdDroid *pieces,Matrix *rest){
    int separateTurret=pieces!=NULL;
    /* Bake the barrel separately. Bone 9 is its socket on the turret,
       10 the tube and 11 the zero-area muzzle marker. */
    BodyKind kind;
    ModelBone pose[32];
    Matrix bones[32];
    EdPreview *h=riverMesh+RIVER_HULL;
    if(!riverKind(&kind,1,"tank.baf",12) || kind.model.bones[11].kind!=28 ||
       !edSamplePose(&kind,0,0,pose))return 0;
    ModelBone *rig=kind.model.bones;
    if(pieces && !tdBakePieces(pieces,&kind,1))return 0;
    for(int j=separateTurret?7:9;j<12;j++)rig[j].part=-1;
    if(!edBakePose(h,&kind,pose,bones) || !(h->high[0]>h->low[0]))return 0;
    if(separateTurret){
        memcpy(rest,bones,12*sizeof *bones);
        /* The captured tank can traverse the main gun while its skirt
           keeps moving. The crossing batteries still turn as one piece. */
        aatRing=scV(bones[7].t[0],bones[7].t[1],bones[7].t[2]);
        for(int i=0;i<2;i++){
            int j=4+i*2;
            if(rig[j].kind!=26+i || rig[j].part<0)return 0;
            ModelPart *part=kind.model.parts+rig[j].part;
            SVec c=part->center;
            Vec v=transform(bones+j,c.x,c.y,c.z);
            aatSide[i]=scV(v.x,v.y+part->radius,v.z);
        }
        for(int j=0;j<9;j++)rig[j].part=j<7?-1:pose[j].part;
        if(!edBakePose(riverMesh+AAT_TURRET,&kind,pose,bones))return 0;
    }
    for(int j=0;j<12;j++)rig[j].part=j<9?-1:pose[j].part;
    if(!edBakePose(h+1,&kind,pose,bones) || !(h[1].high[1]>h[1].low[1]))return 0;
    riverScale=5.6f/(h->high[0]-h->low[0]);
    riverPivot=(SpaceVec){bones[9].t[0],bones[9].t[1],bones[9].t[2]};
    riverReach=bones[11].t[1]-riverPivot.y;
    return riverReach>0 && bones[11].t[0]==riverPivot.x && bones[11].t[2]==riverPivot.z;
}

static int riverBakeCast(void){return riverBakeRunner() && riverBakeTank(NULL,NULL);}

/* Use one copy of the Garden texture atlas for the whole cast, including
   any additional actors baked by the lost missions. */
static int riverCastLoad(char error[160],int (*bake)(void)){
    riverCastFree();
    size_t n;
    u8 *data=gameResource("modding/extracted/GARDEN.LVL",672612,&n);
    int ok=data && n==672612;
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
    file=data;length=(unsigned)n;D_8009A9A0=(Level*)file;
    materials=NULL;materialCount=0;
    eye=(Vec){0,-1024,512};
    initModelAngles();
    glPushAttrib(GL_TEXTURE_BIT);
    unsigned points=word(file),faces=word(file+4);
    ok=edModelSpan(points,0) && edModelSpan(faces,0) && word(file+24)>26 &&
       edModelSpan(word(file+28),27*4) && edModelMaterials("GARDEN",0);
    if(ok){
        D_8009A9A0->modelPoints=(u32*)(file+points);
        D_8009A9A0->modelFaces=(u32*)(file+faces);
        ok=bake();
    }
    glPopAttrib();
    riverTextures=materials;riverTextureCount=materialCount;
    eye=oldEye;
    materials=oldMaterials;materialCount=oldCount;
    file=oldFile;length=oldLength;D_8009A9A0=oldLevel;
    free(data);
    if(!ok){
        riverCastFree();
        snprintf(error,160,"Could not load the GARDEN characters and vehicles.");
    }else error[0]=0;
    return ok;
}

static void riverCastBegin(SpaceVec at,float bearing,float scale){
    tdCastState(TD_OBI);
    glPushMatrix();
    glTranslatef(at.x,at.y,at.z);
    glRotatef(-57.29578f*bearing,0,0,1);
    glScalef(scale,scale,scale);
}

static unsigned riverRunFrame(unsigned tick){return tick%RIVER_RUN;}
static void riverHero(SpaceVec feet,float bearing,int running,int airborne,int airTick,unsigned tick){
    int frame=running?RIVER_IDLE+riverRunFrame(tick):tick%RIVER_IDLE;
    if(airborne>0)frame=RIVER_IDLE+RIVER_RUN+min(airTick,RIVER_RISE-1);
    if(airborne<0)frame=RIVER_HULL-RIVER_FALL+airTick%RIVER_FALL;
    const EdPreview *idle=riverMesh,*p=riverMesh+frame;
    riverCastBegin(feet,bearing,1.85f/(idle->high[2]-idle->low[2]));
    glTranslatef(p->dx,p->dy,p->dz-(airborne?idle:p)->low[2]);
    glCallList(p->list);
    glPopMatrix();
    glPopAttrib();
}

/* Centre the hull fore/aft and put the bore exactly on the bearing line. */
static SpaceVec riverSocket(SpaceVec base,float bearing){
    const EdPreview *h=riverMesh+RIVER_HULL;
    float y=(riverPivot.y+h->dy-.5f*(h->low[1]+h->high[1]))*riverScale;
    return spaceAdd(base,(SpaceVec){y*sinf(bearing),y*cosf(bearing),
                                    (riverPivot.z+h->dz-h->low[2])*riverScale});
}
static SpaceVec riverMuzzle(SpaceVec base,float bearing,float elevation){
    float y=riverReach*riverScale*cosf(elevation);
    return spaceAdd(riverSocket(base,bearing),(SpaceVec){y*sinf(bearing),y*cosf(bearing),
                                                        riverReach*riverScale*sinf(elevation)});
}
static void riverTank(SpaceVec base,float bearing,float elevation,float flash){
    riverCastBegin(riverSocket(base,bearing),bearing,riverScale);
    glPushMatrix();
    glTranslatef(-riverPivot.x,-riverPivot.y,-riverPivot.z);
    glCallList(riverMesh[RIVER_HULL].list);
    glPopMatrix();
    glRotatef(57.29578f*elevation,1,0,0);
    glTranslatef(-riverPivot.x,-riverPivot.y,-riverPivot.z);
    glColor3f(1,1-.24f*flash,1-.5f*flash);
    glCallList(riverMesh[RIVER_GUN].list);
    glPopMatrix();
    glPopAttrib();
}
#endif
