#ifndef NATIVE_LOST_CAST_H
#define NATIVE_LOST_CAST_H

enum { LOST_OBI, LOST_DROID, LOST_CAST_COUNT };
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
    {"baron.baf",   11,21,0,36, 1,23,1.96f},
};
static TdPose lostPoses[LOST_CAST_COUNT][LOST_FRAMES];
static float lostScales[LOST_CAST_COUNT];
static TdDroid lostRifle,lostVehicle;
static Matrix lostRifleBones[LOST_FRAMES][TD_BONES],lostVehicleBones[32];
static DeathClip lostFall;

static void lostCastFree(void){
    tdFreePieces(&lostRifle);
    tdFreePieces(&lostVehicle);
    freeDeath(&lostFall);
    for(int i=0;i<LOST_CAST_COUNT;i++)for(int j=0;j<LOST_FRAMES;j++){
        GLuint list=lostPoses[i][j].mesh.list;
        if(list)glDeleteLists(list,1);
    }
    memset(lostPoses,0,sizeof lostPoses);
    riverCastFree();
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
    if(id==LOST_OBI){
        /* Leave the Jedi hilt but omit the flat
           blade card, since tdBlade follows the same grip matrix. */
        grip=15;
        if(rig[grip].kind!=8)return 0;
        for(int j=11;j<=16;j++)if(j!=grip)rig[j].part=-1;
    }
    if(id==LOST_DROID && !tdBakePieces(&lostRifle,&kind,0))return 0;
    if(id==LOST_OBI && !bakeDeath(&lostFall,&kind,25,196))return 0;
    for(int i=0;i<LOST_FRAMES;i++){
        int clip,time;
        if(i<a->idles){
            clip=a->idle;time=4*i;
        }else if(i>=LOST_STRIDE && i<LOST_STRIDE+a->strides){
            clip=a->run;time=2*(i-LOST_STRIDE);
        }else if(i>=LOST_ATTACK && i<LOST_PARRY &&
                 (id==LOST_OBI || id==LOST_DROID)){
            clip=id==LOST_OBI?77:4;
            time=(i-LOST_ATTACK)*30/12;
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
        if(id==LOST_DROID)memcpy(lostRifleBones[i],bones,a->bones*sizeof *bones);
        if(!i)lostScales[id]=a->height/(p->mesh.high[2]-p->mesh.low[2]);
    }
    return 1;
}

static int lostBakeAvenue(void){
    return riverBakeTank(&lostVehicle,lostVehicleBones) && lostBakeActor(LOST_OBI) && lostBakeActor(LOST_DROID);
}
static const TdPose *lostFrame(int id,int running,int action,unsigned tick){
    const LostModel *a=lostModels+id;
    int frame=(tick/2)%a->idles;
    if(running && a->strides)frame=LOST_STRIDE+tick%a->strides;
    if(action==13 && id==LOST_OBI)frame=LOST_PARRY;
    if(action>=1 && action<=12 && (id==LOST_OBI || id==LOST_DROID))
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
    if(id==LOST_OBI)
        tdBlade(&pose->grip,TD_OBI,1);
    glPopMatrix();
    glPopAttrib();
}

#endif
