// Each model stores packed coordinates, RGB colours and indexed triangles.
typedef struct {
    signed char xyz[32][4];
    u32 colors[32],faces[64];
    unsigned count;
} FxMesh;
static FxMesh fxStake,fxMissile;
enum {FX_SMOKE=7,SMOKE_FRAMES=16};
static GLuint fxPictures[FX_SMOKE+SMOKE_FRAMES];
static u32 smokeColors[2];
static u16 smokeSize;
static void prepareForceWave(const s32 offsets[9]);

static void fxReadMesh(const char *tag,FxMesh *mesh,unsigned n,unsigned count){
    u32 words[2*32+64];
    CHECK(n && n<=32 && count && count<=64);
    CHECK(assetRead(tag,words,(2*n+count)*sizeof *words));
    memcpy(mesh->xyz,words,4*n);
    memcpy(mesh->colors,words+n,4*n);
    memcpy(mesh->faces,words+2*n,4*count);
    for(unsigned i=0;i<count;i++)
        for(int j=0;j<3;j++)CHECK(((mesh->faces[i]>>(8*j))&255)<n);
    mesh->count=count;
}

// 80022BA0 splits the 4-bit page into frames. The CLUT coordinates
// are relative to that same page. Decode once, including transparent zero.
static void fxLoadArt(void){
    fxReadMesh("FSTK",&fxStake,7,10);
    fxReadMesh("FMSL",&fxMissile,15,20);
    // EU missile particles: three samples per tick, life 255, aging 16.
    // Each sample turns both sway angles by 32 (one eighth of a turn).
    CHECK(assetRead("FSIZ",&smokeSize,sizeof smokeSize));
    CHECK(assetRead("FCOL",smokeColors,sizeof smokeColors));
    s32 offsets[9];
    CHECK(assetRead("FCRV",offsets,sizeof offsets));
    prepareForceWave(offsets);
    u16 pictures[5][10];
    CHECK(assetRead("FPIC",pictures,sizeof pictures));
    unsigned size;
    u8 *page=readFile(useBuilt?"TPAGE1":"modding/extracted/TPAGE1","BTP",&size);
    CHECK(size==32768);
    glGenTextures(FX_SMOKE+SMOKE_FRAMES,fxPictures);
    int index=0;
    const int ids[]={13,14,15,6,7};
    for(unsigned j=0;j<sizeof ids/sizeof *ids;j++){
        int id=ids[j],side=id==6?16:32;
        const u16 *pic=pictures[j];
        int rows=id==13 || id==7?4:1,cols=id==7?4:1;
        CHECK(pic[8]==rows && pic[9]==cols && !pic[6] && pic[7]==(id==6 || id==7?2:0));
        CHECK(pic[2]==side*cols && pic[3]==side*rows && pic[0]+pic[2]<=256 && pic[1]+pic[3]<=256);
        CHECK(pic[4]<=192 && !(pic[4]&63) && pic[5]<256);
        const u16 *palette=(const u16*)(page+128*pic[5]+pic[4]/2);
        for(int row=0;row<rows;row++)for(int col=0;col<cols;col++){
            u8 pixels[32*32][4];
            for(int y=0;y<side;y++)for(int x=0;x<side;x++){
                int u=pic[0]+col*side+x,v=pic[1]+row*side+y;
                u16 color=palette[(page[128*v+u/2]>>(4*(u&1)))&15];
                u8 *pixel=pixels[y*side+x];
                for(int k=0;k<3;k++)pixel[k]=((color>>(5*k))&31)*255/31;
                pixel[3]=!color?0:pic[7]==2?255:(color&0x8000)?128:255;
            }
            glBindTexture(GL_TEXTURE_2D,fxPictures[index++]);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,side,side,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        }
    }
    free(page);
}

static void fxModel(const FxMesh *mesh,const Matrix *m){
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glPushAttrib(GL_POLYGON_BIT);
    glFrontFace(GL_CCW);
    glCullFace(GL_BACK);
    for(unsigned i=0;i<mesh->count;i++){
        u32 face=mesh->faces[i];
        if(face>>31)glDisable(GL_CULL_FACE);else glEnable(GL_CULL_FACE);
        glBegin(GL_TRIANGLES);
        for(int j=0;j<3;j++){
            unsigned v=(face>>(8*j))&255;
            const signed char *q=mesh->xyz[v];
            fxVertex(transform(m,q[0],q[1],q[2]),mesh->colors[v],1);
        }
        glEnd();
    }
    glPopAttrib();
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
}

// DRAW_PICTURE and 80084B80. At 240 lines the viewer's focal length
// is 192 pixels; the packet's diagonal radius is size/(2*camera Z).
static void fxPicture(const Shot *s,Vec p){
    if(fxDepth(p)<=32)return;
    int ball=s->kind==SHOT_BALL,thermal=s->kind==SHOT_THERMAL;
    int frame=ball?((s->age>>3)&3):thermal?4:5;
    float radius=(ball?0x3a98:thermal?0x3e80:0x4000)/384.f;
    int angle=((s->age>>1)+512)&4095;
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,fxPictures[frame]);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_TRIANGLE_STRIP);
    for(int i=0;i<4;i++){
        int a=(angle+((i^(i>>1))*1024))&4095;
        float x=lookupFixedCosine(a)*radius/4096.f,y=lookupFixedSine(a)*radius/4096.f;
        glTexCoord2f(i&1,i>>1);
        fxVertex(fxOffset(fxOffset(p,fxRight,x),fxUp,-y),0xffffff,1);
    }
    glEnd();
    glDisable(GL_TEXTURE_2D);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
}
