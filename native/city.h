// BIGCITY: hand1.c prepareDistantTerrainTextures / drawDistantTerrain.
// These are world coordinates, before body.c shifts the mirrored cells.
typedef struct { Vec p; float u,v,light[3]; } CityVertex;
static CityVertex cityMesh[6*1024];
static unsigned cityCount;

static u32 cityWord(unsigned *pos){
    u32 w=word(span(*pos,4));
    *pos+=4;
    return w;
}

// Keep the odd (half-size) pictures in spare atlas slots. They use the
// second 16-colour palette in the same VRJ row.
static unsigned cityPictures(unsigned count,unsigned *extra){
    unsigned pos=D_8009A9A4-file;
    while(cityWord(&pos)){}
    unsigned start=pos,offset=cityWord(&pos);
    CHECK(offset>=4 && offset<=length-start);
    unsigned end=start+offset,slots[128],n=0,total=count;
    u8 *uv[128],*adjust[128];
    while(pos+12<=end){
        unsigned number=cityWord(&pos);
        if(!number)break;
        CHECK(n<128 && number>=2 && (number-2)/2<count);
        unsigned desc=number-2;
        slots[n]=desc/2;
        if(desc&1){
            extra[total-count]=desc;
            slots[n]=total++;
        }
        uv[n]=D_8009A990+12*desc+4;
        adjust[n++]=span(pos,8);
        pos+=8;
    }
    pos=end;
    cityCount=0;
    for(u32 head;(head=cityWord(&pos));){
        u32 base=cityWord(&pos);
        pos+=4*(head&7);
        CityVertex corners[64]={0};
        unsigned used=0;
        u32 w;
        do{
            CHECK(used<64);
            w=cityWord(&pos);
            CityVertex *c=corners+used++;
            c->p=(Vec){(s16)(base<<8)+32*(int)(w&255),
                       (s16)(base>>8&0xff00)+32*(int)(w>>16&255),
                       (int)(base>>16&0x7f00)+32*(int)(w>>8&255)-32768};
            for(int k=0;k<3;k++)c->light[k]=(w>>24&31)/16.f;
        }while(!(w>>31));
        do{
            w=cityWord(&pos);
            unsigned t=w&127;
            CHECK(t<n && cityCount+6<=sizeof cityMesh/sizeof *cityMesh);
            static const int order[]={0,1,2,2,1,3};
            for(int j=0;j<6;j++){
                int k=order[j],i=w>>(7+6*k)&63;
                CHECK(i<used);
                CityVertex *c=cityMesh+cityCount++;
                *c=corners[i];
                unsigned u=(u8)(uv[t][2*k]+adjust[t][2*k]);
                unsigned v=(u8)(uv[t][2*k+1]+adjust[t][2*k+1]);
                CHECK(u<64 && v<64);
                c->u=(slots[t]*64%atlasSize+u+.5f)/atlasSize;
                c->v=(slots[t]*64/atlasSize*64+v+.5f)/atlasSize;
            }
        }while(!(w>>31));
    }
    return total;
}

static const GLfloat *cityHaze(void){
    // EU SLES_020.34 0x478d0, updateCameraHaze: RGB | 0x040404,
    // slope -1310, first room below 0x3500 uses 0x282828.
    static const GLfloat high[]={164/255.f,140/255.f,108/255.f,1};
    static const GLfloat low[]={40/255.f,40/255.f,40/255.f,1};
    return eye.z<0x3500-32768?low:high;
}

static void drawCity(void){
    glPushAttrib(GL_ENABLE_BIT|GL_FOG_BIT|GL_CURRENT_BIT|GL_TEXTURE_BIT);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glFogfv(GL_FOG_COLOR,cityHaze());
    glFogi(GL_FOG_MODE,GL_LINEAR);
    glFogf(GL_FOG_START,8388608.f/1310);
    glFogf(GL_FOG_END,16777216.f/1310);
    glEnable(GL_FOG);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glEnableClientState(GL_COLOR_ARRAY);
    glColorPointer(3,GL_FLOAT,sizeof(CityVertex),cityMesh[0].light);
    glVertexPointer(3,GL_FLOAT,sizeof(CityVertex),cityMesh);
    glTexCoordPointer(2,GL_FLOAT,sizeof(CityVertex),&cityMesh[0].u);
    glDrawArrays(GL_TRIANGLES,0,cityCount);
    glPopClientAttrib();
    glPopAttrib();
    // Resolve towers against one another, then leave every gameplay
    // surface, actor and mission overlay in front of the backdrop.
    glClear(GL_DEPTH_BUFFER_BIT);
}

// hand1.c find_blocks: the static world extends 31 cells each way.
// Track each block's range of vertices. Only the draw calls are clipped;
// the collision grid and the individually animated pieces stay intact.
typedef struct {unsigned first;int x,y,z;} CityRun;
static CityRun *cityRun;
static unsigned cityRuns,cityCapacity;
static void cityRecord(unsigned first,int x,int y,int z){
    if(cityRuns==cityCapacity){
        cityCapacity=cityCapacity?2*cityCapacity:1024;
        cityRun=realloc(cityRun,cityCapacity*sizeof *cityRun);
        CHECK(cityRun);
    }
    cityRun[cityRuns++]=(CityRun){first,x,y,z};
}

// body.c renderWorldAndReflections: the upper pass normally stops at
// FLOOR. Keep the deeper view in the lower city and the two shafts
// (updateCameraHaze, EU room records at 0x47900 and 0x47928).
static int cityExterior(void){
    if(eye.z < -0x4000)return 0;
    int x=(int)eye.x+32768+256*(s8)D_8009A998[-28];
    int y=(int)eye.y+32768+256*(s8)D_8009A998[-27];
    if(x>=114*256 && x<118*256 && y>=73*256 && y<77*256 && eye.z < -48*256)return 0;
    if(x>=130*256 && x<134*256 && y>=83*256 && y<87*256 && eye.z < -56*256)return 0;
    return 1;
}

static void cityDrawRuns(unsigned fixed,unsigned total){
    int x=(int)floorf(eye.x/256),y=(int)floorf(eye.y/256);
    unsigned first=0;
    for(unsigned i=0;i<cityRuns;i++){
        const CityRun *r=cityRun+i;
        if(r->z>=-64 && abs(r->x-x)<=31 && abs(r->y-y)<=31)continue;
        if(first<r->first)glDrawArrays(GL_TRIANGLES,first,r->first-first);
        first=i+1<cityRuns?cityRun[i+1].first:fixed;
    }
    if(first<total)glDrawArrays(GL_TRIANGLES,first,total-first);
}
