// hand1.c prepareDistantTerrainTextures / drawDistantTerrain. The ship,
// city and landscapes all use world coordinates, before any mirror shift.
typedef struct { Vec p; float u,v,light[3]; int haze,bias; } CityVertex;
typedef struct { unsigned next; int depth; } CityPacket;
static CityVertex *cityMesh;
static unsigned cityCount,cityRoom;

static u32 cityWord(unsigned *pos){
    u32 w=word(span(*pos,4));
    *pos+=4;
    return w;
}

// Far packets use opaque textured quads even when the same descriptor
// blends up close. Give those pictures and half-size pictures their own
// atlas slots. Only the half-size pictures use the second VRJ palette.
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
        CHECK(n<128 && number>=2 && (number-2)/2<count && number-2<(D_8009A994-D_8009A990)/12);
        unsigned desc=number-2;
        slots[n]=desc/2;
        if((desc&1) || (word(D_8009A990+12*desc)&0x30)){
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
            c->haze=!!(w&0x40000000u);
            c->bias=(int)(head>>23 ^ 256u)-256;
        }while(!(w>>31));
        do{
            w=cityWord(&pos);
            unsigned t=w&127;
            CHECK(t<n);
            if(cityCount+6>cityRoom){
                cityRoom=cityRoom?cityRoom*2:1024;
                // Keep the ordering scratch space in the mesh's allocation.
                cityMesh=realloc(cityMesh,cityRoom*(sizeof *cityMesh+sizeof(unsigned))
                                 +cityRoom/6*sizeof(CityPacket));
                CHECK(cityMesh);
            }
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

// hand1.c drawDistantTerrain: the offset is in ordering-table buckets,
// never a translation of the vertices. Near buckets prepend; the overflow
// list keeps equal depths in submission order. Zero is the end of a list.
static inline unsigned *cityOrder(Vec origin,Vec forward){
    enum { overflow=1024 };
    unsigned heads[overflow+1]={0};
    unsigned *indices=(unsigned *)(cityMesh+cityRoom);
    CityPacket *packets=(CityPacket *)(indices+cityRoom);
    for(unsigned i=0;i<cityCount/6;i++){
        const CityVertex *v=cityMesh+6*i;
        unsigned sum=0;
        for(int k=0;k<4;k++){
            Vec p=v[k==3?5:k].p; // 0,1,2,2,1,3
            float z=(p.x-origin.x)*forward.x+(p.y-origin.y)*forward.y+
                    (p.z-origin.z)*forward.z;
            sum+=z<=0?0:z>=65535?65535:(unsigned)z; // GTE SZ, unsigned
        }
        int depth=(int)(sum>>5)+v->bias;
        unsigned *link;
        if((unsigned)depth<overflow)link=&heads[depth];
        else{
            // SORTED_BY stores the byte offset in a u16. A negative
            // biased depth also takes this path via the unsigned test.
            link=&heads[overflow];
            while(*link && packets[*link-1].depth>=depth*4)
                link=&packets[*link-1].next;
        }
        packets[i]=(CityPacket){*link,(depth*4)&65535};
        *link=i+1;
    }
    unsigned n=0;
    for(int b=overflow;b>=0;b--)
        for(unsigned id=heads[b];id;id=packets[id-1].next)
            for(unsigned j=0;j<6;j++)indices[n++]=6*(id-1)+j;
    return indices;
}

static void drawCity(WorldHaze haze,const GLfloat rgb[4]){
    if(!cityCount)return;
    float cp=cosf(pitch);
    unsigned *indices=cityOrder(eye,(Vec){sinf(yaw)*cp,cosf(yaw)*cp,sinf(pitch)});
    glPushAttrib(GL_ENABLE_BIT|GL_FOG_BIT|GL_CURRENT_BIT|GL_TEXTURE_BIT|GL_POLYGON_BIT);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glDisable(GL_DEPTH_TEST); // painter order only for this backdrop
    glFogfv(GL_FOG_COLOR,rgb);
    glFogi(GL_FOG_MODE,GL_LINEAR);
    glFogf(GL_FOG_START,-8388608.f/haze.slope);
    glFogf(GL_FOG_END,-16777216.f/haze.slope);
    // The distant pass accepts the opposite signed screen area to blocks.
    glEnable(GL_CULL_FACE);glFrontFace(GL_CW);glCullFace(GL_BACK);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glEnableClientState(GL_COLOR_ARRAY);
    glColorPointer(3,GL_FLOAT,sizeof(CityVertex),cityMesh[0].light);
    glVertexPointer(3,GL_FLOAT,sizeof(CityVertex),cityMesh);
    glTexCoordPointer(2,GL_FLOAT,sizeof(CityVertex),&cityMesh[0].u);
    for(unsigned first=0;first<cityCount;){
        unsigned end=first+6;
        int fog=cityMesh[indices[first]].haze;
        while(end<cityCount && cityMesh[indices[end]].haze==fog)end+=6;
        if(fog)glEnable(GL_FOG);else glDisable(GL_FOG);
        glDrawElements(GL_TRIANGLES,end-first,GL_UNSIGNED_INT,indices+first);
        first=end;
    }
    glPopClientAttrib();
    glPopAttrib();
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

static void cityDrawRuns(unsigned fixed,int bottom){
    int x=(int)floorf(eye.x/256),y=(int)floorf(eye.y/256);
    unsigned first=0;
    for(unsigned i=0;i<cityRuns;i++){
        const CityRun *r=cityRun+i;
        if(r->z>=bottom && abs(r->x-x)<=31 && abs(r->y-y)<=31)continue;
        if(first<r->first)worldOpaque(&terrainDraw,mesh,first,r->first-first);
        first=i+1<cityRuns?cityRun[i+1].first:fixed;
    }
    if(first<fixed)worldOpaque(&terrainDraw,mesh,first,fixed-first);
}
