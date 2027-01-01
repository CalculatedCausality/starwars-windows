#ifndef NATIVE_SPACE_CREW_H
#define NATIVE_SPACE_CREW_H

/* Both EU walk tracks span 46 key units. Sample every other unit at 30 Hz.
   Each row starts with a stationary pose, then one complete stride. */
enum { SPACE_CREW_STEPS=23 };
static EdPreview spaceCrew[2][2][1+SPACE_CREW_STEPS];
static TdDroid spacePieces[2];
static Matrix spaceBones[2][32];
/* Sample the disc's held death tracks at the same two keys per tick as
   the stride. The animation data is released with the level scratch bank. */
typedef struct { int count; EdPreview frame[128]; } DeathClip;
static DeathClip crewDeath[2];
static void freeDeath(DeathClip *d){
    for(int i=0;i<d->count;i++)if(d->frame[i].list)glDeleteLists(d->frame[i].list,1);
    d->count=0;
}
static int bakeDeath(DeathClip *d,BodyKind *kind,int clip,int keys){
    ModelBone pose[32];
    if(d->count || keys<1 || keys>255)return 0;
    for(int i=0;i<keys;i+=2){
        if(!edSamplePose(kind,clip,i,pose) ||
           !edBakePreview(&d->frame[d->count++],kind,pose))return 0;
    }
    return 1;
}
static const EdPreview *deathFrame(const DeathClip *d,int age){
    return d->frame+min(age,d->count-1);
}

static void spaceCrewClear(int team){
    tdFreePieces(spacePieces+team);
    freeDeath(crewDeath+team);
    for(int aim=0;aim<2;aim++)for(int i=0;i<=SPACE_CREW_STEPS;i++){
        EdPreview *p=&spaceCrew[team][aim][i];
        if(p->list)glDeleteLists(p->list,1);
        *p=(EdPreview){0};
    }
}
static void spaceCrewFree(void){
    for(int team=0;team<2;team++)spaceCrewClear(team);
}

static int spaceCrewBake(int team){
    unsigned index=team?11:8,legs=team?15:12;
    const char *name=team?"baronsec.baf":"nrguard.baf";
    unsigned table=word(file+28),points=word(file),faces=word(file+4);
    if(index>=edPreviewCount || !edPreviews[index].list ||
       word(file+24)!=edPreviewCount || !edModelSpan(table,4*edPreviewCount) ||
       !edModelSpan(points,0) || !edModelSpan(faces,0))return 0;
    unsigned at=word(file+table+4*index);
    if(!edModelSpan(at,sizeof(BodyKind)))return 0;
    BodyKind kind;
    memcpy(&kind,file+at,sizeof kind);
    if(strncmp(kind.name,name,sizeof kind.name) || kind.model.boneCount!=(int)legs+6)return 0;
    D_8009A9A0->modelPoints=(u32*)(file+points);
    D_8009A9A0->modelFaces=(u32*)(file+faces);
    unsigned remaining=512; /* 215 guard faces, 126 droid faces */
    if(!edPreparePreview(&kind,&remaining) || remaining==512)return 0;

    /* The guard fires at key 8. Use the droid's extended rifle before
       recoil. Keep the walking root, pelvis and both three-bone legs. */
    ModelBone aim[32],poseBones[32];
    if(!edSamplePose(&kind,team?4:2,team?0:8,aim))return 0;
    for(int i=0;i<=SPACE_CREW_STEPS;i++){
        if(!edSamplePose(&kind,i?1:0,i?2*(i-1):0,poseBones))return 0;
        if(!edBakePreview(&spaceCrew[team][0][i],&kind,poseBones))return 0;
        if(i)memcpy(poseBones+2,aim+2,(legs-2)*sizeof *aim);
        if(!edBakePreview(&spaceCrew[team][1][i],&kind,i?poseBones:aim))return 0;
    }
    if(!bakeDeath(crewDeath+team,&kind,team?5:10,team?66:144))return 0;
    index=spaceFighters[team];
    if(index>=edPreviewCount)return 0;
    at=word(file+table+4*index);
    if(!edModelSpan(at,sizeof kind))return 0;
    memcpy(&kind,file+at,sizeof kind);
    remaining=2048;
    if(!edPreparePreview(&kind,&remaining) || !tdBakePieces(spacePieces+team,&kind,0))return 0;
    edPoseBones(&kind,edSamplePose(&kind,0,0,poseBones)?poseBones:NULL,spaceBones[team]);
    return 1;
}

/* Called with this team's editor previews active. Borrow texture names only:
   editorModelsLoad has already released its vertex buffers. */
static int spaceCrewLoad(int team,const unsigned char *data,unsigned bytes,char error[160]){
    if((unsigned)team>=2 || !data || bytes<sizeof(Level) || bytes>16*1024*1024 ||
       !edPreviews || edPreviewCount>1024 || !edTextures || !edTextureCount ||
       edTextureCount>1024)goto fail;
    spaceCrewClear(team);
    u8 *copy=malloc(bytes);
    Material *scratch=calloc(edTextureCount,sizeof *scratch);
    if(!copy || !scratch){free(copy);free(scratch);goto fail;}
    memcpy(copy,data,bytes);
    for(unsigned i=0;i<edTextureCount;i++){
        scratch[i].id=edTextures[i].id;
        scratch[i].width=edTextures[i].width;
        scratch[i].height=edTextures[i].height;
    }
    u8 *savedFile=file;
    unsigned savedLength=length,savedCount=materialCount;
    Level *savedLevel=D_8009A9A0;
    Material *savedMaterials=materials;
    Vec savedEye=eye;
    SinCos savedAngles[1024];
    memcpy(savedAngles,modelAngles,sizeof savedAngles);
    file=copy;length=bytes;D_8009A9A0=(Level*)copy;
    materials=scratch;materialCount=edTextureCount;
    eye=(Vec){0,-1024,512};
    initModelAngles();
    int ok=spaceCrewBake(team);
    memcpy(modelAngles,savedAngles,sizeof savedAngles);
    eye=savedEye;
    file=savedFile;length=savedLength;D_8009A9A0=savedLevel;
    materials=savedMaterials;materialCount=savedCount;
    for(unsigned i=0;i<edTextureCount;i++)free(scratch[i].triangles);
    free(scratch);free(copy);
    if(ok){error[0]=0;return 1;}
fail:
    spaceCrewFree();
    snprintf(error,160,"Could not compile boarding poses for team %d.",team);
    return 0;
}

static void spaceCrewDraw(int team,int phase,int walking,int firing,int deathAge){
    if((unsigned)team>=2)return;
    int step=phase%SPACE_CREW_STEPS;
    if(step<0)step+=SPACE_CREW_STEPS;
    const EdPreview *idle=&spaceCrew[team][0][0];
    const EdPreview *p=&spaceCrew[team][!!firing][walking?1+step:0];
    if(deathAge>=0)p=deathFrame(crewDeath+team,deathAge);
    float height=idle->high[2]-idle->low[2];
    if(!p->list || !(height>0))return;
    float scale=1.85f/height;
    glPushAttrib(GL_ENABLE_BIT|GL_TRANSFORM_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|
                 GL_CURRENT_BIT|GL_TEXTURE_BIT|GL_LIGHTING_BIT);
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);glDisable(GL_BLEND);
    glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,.45f);
    glEnable(GL_TEXTURE_2D);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glColor4f(1,1,1,1);
    glPushMatrix();
    glScalef(scale,scale,scale);
    glTranslatef(p->dx,p->dy,p->dz-p->low[2]);
    glCallList(p->list);
    glPopMatrix();
    glPopAttrib();
}
#endif
