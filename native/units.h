// Rigid meshes and parent-relative poses from modding/tools/units.
// Playback uses metres, +Z up, +Y ahead, both in the gallery and in play.
enum { RIFLEMAN, GUNNER, LEADER, TRANSPORT, SCOUT, ASSAULT_DROID, UNIT_COUNT };
enum { U_IDLE, U_WALK, U_FIRE, U_SPECIAL, U_DOWN, U_CLIPS };
static const char *const unitNames[UNIT_COUNT]={"rifleman","gunner","leader","atat","atst","assault"};
typedef struct {float x,y,z,nx,ny,nz,u,v;} UnitVertex;
typedef struct {float p[3],q[4];} UnitKey;
typedef struct {int parent;unsigned count;char name[24];} PartInfo;
typedef struct {char name[16];unsigned count;float stride;unsigned loop;} ClipInfo;
typedef struct {PartInfo info;UnitVertex *vertices;} UnitPart;
typedef struct {ClipInfo info;UnitKey *keys;} UnitClip;
typedef struct {float m[16];} UnitMatrix;
typedef struct {
    char name[32];
    UnitPart *parts;
    UnitMatrix *pose;
    UnitClip clips[U_CLIPS];
    unsigned count,triangles;
    GLuint texture;
} Unit;
static Unit units[UNIT_COUNT];
static const float unitScale=111.f;
_Static_assert(sizeof(PartInfo)==32 && sizeof(ClipInfo)==28 && sizeof(UnitVertex)==32 &&
               sizeof(UnitKey)==28,"U3D1/U3D2 file layout");

static void unitPath(char *path,int i){
    snprintf(path,MAX_PATH,"modding/built/%s.unit",unitNames[i]);
}
static int unitsReady(int count){
    for(int i=0;i<count;i++){
        char path[MAX_PATH];unitPath(path,i);
        DWORD attr=GetFileAttributesA(path);
        if(attr==INVALID_FILE_ATTRIBUTES || attr&FILE_ATTRIBUTE_DIRECTORY)return 0;
    }
    return 1;
}
static void unitMipmaps(unsigned char *rgb,int size){
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    for(int level=1;size>1;level++,size/=2){
        // Average 2x2 blocks in place, writing behind the unread pixels.
        unsigned char *dst=rgb;
        int row=size*3;
        for(int y=0;y<size;y+=2)for(int x=0;x<size;x+=2){
            const unsigned char *p=rgb+y*row+x*3;
            for(int c=0;c<3;c++)
                *dst++=(p[c]+p[c+3]+p[row+c]+p[row+c+3]+2)/4;
        }
        glTexImage2D(GL_TEXTURE_2D,level,GL_RGB,size/2,size/2,0,GL_RGB,GL_UNSIGNED_BYTE,rgb);
    }
    glPopClientAttrib();
}
static void loadUnits(int count){
    for(int i=0;i<count;i++){
        Unit *u=units+i;
        if(u->texture)continue;
        char path[MAX_PATH];unitPath(path,i);
        FILE *f=fopen(path,"rb");
        unsigned header[3];
        CHECK(f && fread(header,sizeof header,1,f)==1);
        int mipmapped=!memcmp(header,"U3D2",4);
        CHECK(mipmapped || !memcmp(header,"U3D1",4));
        CHECK(header[1] && header[1]<=256 && header[2]==U_CLIPS);
        u->count=header[1];
        CHECK(fread(u->name,sizeof u->name,1,f)==1 && !u->name[31]);
        int size=mipmapped?1024:256;
        size_t bytes=size*size*3;
        unsigned char *rgb=malloc(bytes);
        CHECK(rgb && fread(rgb,bytes,1,f)==1);
        GLint previous=0;
        if(mipmapped)glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
        glGenTextures(1,&u->texture);
        glBindTexture(GL_TEXTURE_2D,u->texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,mipmapped?GL_LINEAR_MIPMAP_LINEAR:GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,size,size,0,GL_RGB,GL_UNSIGNED_BYTE,rgb);
        if(mipmapped){
            unitMipmaps(rgb,size);
            glBindTexture(GL_TEXTURE_2D,previous);
        }
        free(rgb);
        u->parts=calloc(u->count,sizeof *u->parts);
        u->pose=calloc(u->count,sizeof *u->pose);
        CHECK(u->parts && u->pose);
        unsigned total=0;
        for(int j=0;j<(int)u->count;j++){
            UnitPart *p=u->parts+j;
            CHECK(fread(&p->info,sizeof p->info,1,f)==1);
            unsigned n=p->info.count;
            CHECK(p->info.parent<j && p->info.parent>=(j?0:-1) && !p->info.name[23]);
            CHECK(n && n%3==0 && n<=3000000-total);
            total+=n;
            p->vertices=malloc(n*sizeof *p->vertices);
            CHECK(p->vertices && fread(p->vertices,sizeof *p->vertices,n,f)==n);
        }
        u->triangles=total/3;
        for(int k=0;k<U_CLIPS;k++){
            UnitClip *c=u->clips+k;
            CHECK(fread(&c->info,sizeof c->info,1,f)==1 && !c->info.name[15]);
            CHECK(c->info.count>=2 && c->info.count<=18000 && c->info.loop<=1 &&
                  isfinite(c->info.stride) && c->info.stride>=0);
            unsigned n=c->info.count*u->count;
            c->keys=malloc(n*sizeof *c->keys);
            CHECK(c->keys && fread(c->keys,sizeof *c->keys,n,f)==n);
        }
        CHECK(fgetc(f)==EOF && !ferror(f));
        fclose(f);
        fprintf(stderr,"%s: %u triangles, %u parts, %u clips\n",u->name,u->triangles,u->count,U_CLIPS);
    }
}
static void freeUnits(void){
    for(int i=0;i<UNIT_COUNT;i++){
        Unit *u=units+i;
        if(!u->texture)continue;
        for(unsigned j=0;j<u->count;j++)free(u->parts[j].vertices);
        for(int k=0;k<U_CLIPS;k++)free(u->clips[k].keys);
        free(u->parts);free(u->pose);
        glDeleteTextures(1,&u->texture);
        *u=(Unit){0};
    }
}
static UnitMatrix unitLocal(const UnitKey *a,const UnitKey *b,float t){
    // The exporter keeps neighbouring keys on the same quaternion hemisphere.
    float x=a->q[0]+t*(b->q[0]-a->q[0]),y=a->q[1]+t*(b->q[1]-a->q[1]);
    float z=a->q[2]+t*(b->q[2]-a->q[2]),w=a->q[3]+t*(b->q[3]-a->q[3]);
    float s=2.f/(x*x+y*y+z*z+w*w);
    UnitMatrix m={{1-s*(y*y+z*z),s*(x*y+w*z),s*(x*z-w*y),0,
                   s*(x*y-w*z),1-s*(x*x+z*z),s*(y*z+w*x),0,
                   s*(x*z+w*y),s*(y*z-w*x),1-s*(x*x+y*y),0,0,0,0,1}};
    for(int i=0;i<3;i++)m.m[12+i]=a->p[i]+t*(b->p[i]-a->p[i]);
    return m;
}
static UnitMatrix unitCompose(const float *a,const float *b){
    UnitMatrix m={{0}};
    for(int j=0;j<16;j+=4)for(int i=0;i<3;i++)
        m.m[j+i]=a[i]*b[j]+a[4+i]*b[j+1]+a[8+i]*b[j+2]+(j==12?a[12+i]:0);
    m.m[15]=1;
    return m;
}
// Extra turn of a walker's head, radians.
static float unitAimYaw,unitAimPitch;
static void unitPose(Unit *u,int clip,float frame){
    UnitClip *c=u->clips+clip;
    unsigned last=c->info.count-1;
    frame=c->info.loop?fmodf(frame,last):fminf(frame,last);
    unsigned i=min((unsigned)frame,last-1);
    const UnitKey *a=c->keys+u->count*i;
    for(unsigned j=0;j<u->count;j++){
        UnitMatrix local=unitLocal(a+j,a+j+u->count,frame-i);
        int parent=u->parts[j].info.parent;
        const char *part=u->parts[j].info.name;
        if((unitAimYaw || unitAimPitch) && (!strcmp(part,"Head") || !strcmp(part,"Cab"))){
            float c=cosf(unitAimYaw),s=sinf(unitAimYaw),d=cosf(unitAimPitch),e=sinf(unitAimPitch);
            UnitMatrix aim={{c,s,0,0, -s*d,c*d,e,0, s*e,-c*e,d,0, 0,0,0,1}};
            float at[3]={local.m[12],local.m[13],local.m[14]};
            local=unitCompose(aim.m,local.m);
            memcpy(local.m+12,at,sizeof at);
        }
        u->pose[j]=parent<0?local:unitCompose(u->pose[parent].m,local.m);
    }
}
static void unitLights(void){
    // The disc's models have their shading painted on; only hint at a sun.
    const GLfloat ambient[]={.82f,.81f,.8f,1},sun[]={.27f,.25f,.22f,1},rim[]={.04f,.05f,.06f,1};
    const GLfloat key[]={-.53f,.58f,.84f,0},back[]={.38f,-.83f,.42f,0},white[]={1,1,1,1};
    glEnable(GL_LIGHTING);glEnable(GL_LIGHT0);glEnable(GL_LIGHT1);
    glEnable(GL_NORMALIZE);glDisable(GL_COLOR_MATERIAL);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT,ambient);
    glMaterialfv(GL_FRONT_AND_BACK,GL_AMBIENT_AND_DIFFUSE,white);
    glLightfv(GL_LIGHT0,GL_POSITION,key);glLightfv(GL_LIGHT0,GL_DIFFUSE,sun);
    glLightfv(GL_LIGHT1,GL_POSITION,back);glLightfv(GL_LIGHT1,GL_DIFFUSE,rim);
}
static void unitDraw(const Unit *u,int shadow){
    if(!shadow)glBindTexture(GL_TEXTURE_2D,u->texture);
    for(unsigned j=0;j<u->count;j++){
        UnitPart *p=u->parts+j;
        glPushMatrix();
        glMultMatrixf(u->pose[j].m);
        glVertexPointer(3,GL_FLOAT,sizeof(UnitVertex),p->vertices);
        if(!shadow){
            glNormalPointer(GL_FLOAT,sizeof(UnitVertex),&p->vertices->nx);
            glTexCoordPointer(2,GL_FLOAT,sizeof(UnitVertex),&p->vertices->u);
        }
        glDrawArrays(GL_TRIANGLES,0,p->info.count);
        glPopMatrix();
    }
}

// CANYON and RELAY use the same six slots for their escort. Keep collision,
// scripts, target selection and hit timing on the actual live actor.
typedef struct {
    SVec last;
    unsigned age;
    int clip;
    float phase;
} TroopMotion;
static TroopMotion troopers[6];
static const int kits[]={RIFLEMAN,RIFLEMAN,LEADER,RIFLEMAN,GUNNER,GUNNER};
static int troopSlot(Body *b){
    if(!units[0].texture || !b->actor || b->what!=BODY_PLAYER || b==D_8007A7A8->body)return -1;
    Actor *a=b->actor;
    return (unsigned)a->number<6 && a->body==b && a->spawn==D_8009A9A0->spawns[a->number]?a->number:-1;
}
static void troopTick(void){
    for(int i=0;i<6;i++){
        Actor *a=D_8009A9A0->spawns[i]->actor;
        TroopMotion *m=troopers+i;
        if(!a || !a->body){*m=(TroopMotion){0};continue;}
        float step=m->age?hypotf(a->at.x-m->last.x,a->at.y-m->last.y):0;
        int clip=a->health<=0?U_DOWN:a->anim==4?U_FIRE:step>10?U_SPECIAL:step>1?U_WALK:U_IDLE;
        const ClipInfo *info=&units[kits[i]].clips[clip].info;
        if(clip!=m->clip || !m->age){
            m->clip=clip;
            m->phase=clip==U_IDLE?i*13:clip==U_FIRE?9:0;
        }else if(info->stride>0)m->phase+=step*(info->count-1)/(unitScale*info->stride);
        else m->phase++;
        if(info->loop)m->phase=fmodf(m->phase,info->count-1);
        m->last=a->at;m->age++;
    }
}
static void drawTroopers(void){
    glPushAttrib(GL_ENABLE_BIT|GL_LIGHTING_BIT|GL_TEXTURE_BIT|GL_CURRENT_BIT);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glEnableClientState(GL_NORMAL_ARRAY);unitLights();
    for(int i=0;i<6;i++){
        Actor *a=D_8009A9A0->spawns[i]->actor;
        if(!a || !a->body || !(a->body->flags&BODY_THERE))continue;
        Unit *u=units+kits[i];
        unitPose(u,troopers[i].clip,troopers[i].phase);
        glPushMatrix();
        glTranslatef(a->at.x,a->at.y,a->at.z);
        glRotatef(a->angle*(360.f/4096),0,0,1);
        glScalef(unitScale,unitScale,unitScale);
        unitDraw(u,0);
        glPopMatrix();
    }
    glPopClientAttrib();
    glPopAttrib();
}
