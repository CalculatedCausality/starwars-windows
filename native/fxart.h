// EU data records only. Keep the model addresses as offsets, never host
// pointers. The missile's final colour overlaps its descriptor (800253F8).
typedef struct {
    signed char xyz[32][4];
    u32 colors[32],faces[64];
    unsigned count;
} FxMesh;
static FxMesh fxStake,fxMissile;
static GLuint fxPictures[7];
static int fxCurve[9];

static void fxReadMesh(FILE *f,long address,FxMesh *mesh){
    u32 desc[5];
    table(f,address-0xf800,desc,sizeof desc);
    unsigned n=desc[1],count=desc[4];
    CHECK(n && n<=32 && count && count<=64);
    for(int i=0;i<4;i++)if(i!=1)
        CHECK(desc[i]>=0x80079000u && desc[i]<0x8007a100u);
    table(f,desc[0]-0x8000f800u,mesh->xyz,4*n);
    table(f,desc[2]-0x8000f800u,mesh->colors,4*n);
    table(f,desc[3]-0x8000f800u,mesh->faces,4*count);
    for(unsigned i=0;i<count;i++)
        for(int j=0;j<3;j++)CHECK(((mesh->faces[i]>>(8*j))&255)<n);
    mesh->count=count;
}

// 80022BA0 splits the 4-bit page into frames. The CLUT coordinates
// are relative to that same page. Decode once, including transparent zero.
static void fxLoadArt(void){
    FILE *f=fopen("disc/SLES_020.34","rb");
    CHECK(f);
    fxReadMesh(f,0x79f98,&fxStake);
    fxReadMesh(f,0x7a070,&fxMissile);
    table(f,0x7a084-0xf800,fxCurve,sizeof fxCurve);
    unsigned size;
    u8 *page=readFile(useBuilt?"TPAGE1":"modding/extracted/TPAGE1","BTP",&size);
    CHECK(size==32768);
    glGenTextures(7,fxPictures);
    int index=0;
    const int ids[]={13,14,15,6};
    for(int j=0;j<4;j++){
        int id=ids[j],side=id==6?16:32;
        u16 pic[10];
        table(f,0x79018-0xf800+24*id,pic,sizeof pic);
        int rows=id==13?4:1;
        CHECK(pic[8]==rows && pic[9]==1 && !pic[6] && pic[7]==(id==6?2:0));
        CHECK(pic[2]==side && pic[3]==side*rows && pic[0]+side<=256 && pic[1]+pic[3]<=256);
        CHECK(pic[4]<=192 && !(pic[4]&63) && pic[5]<256);
        const u16 *palette=(const u16*)(page+128*pic[5]+pic[4]/2);
        for(int row=0;row<rows;row++){
            u8 pixels[32*32][4];
            for(int y=0;y<side;y++)for(int x=0;x<side;x++){
                int u=pic[0]+x,v=pic[1]+row*side+y;
                u16 color=palette[(page[128*v+u/2]>>(4*(u&1)))&15];
                u8 *pixel=pixels[y*side+x];
                for(int k=0;k<3;k++)pixel[k]=((color>>(5*k))&31)*255/31;
                pixel[3]=!color?0:id==6?255:(color&0x8000)?128:255;
            }
            glBindTexture(GL_TEXTURE_2D,fxPictures[index++]);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,side,side,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        }
    }
    free(page);
    fclose(f);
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
            // The missile tip's five vertices are pure black in the EU
            // palette. Give its facets a little reflected sky light.
            u32 color=mesh->colors[v];
            if(mesh==&fxMissile && !color && q[1]>0){
                int light=45+(m->m[2][0]*q[0]+m->m[2][2]*q[2])/2048;
                color=light*0x010101+0x120800;
            }
            fxVertex(transform(m,q[0],q[1],q[2]),color,1);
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
        float x=func_80084AD8(a)*radius/4096.f,y=func_80084ADC(a)*radius/4096.f;
        glTexCoord2f(i&1,i>>1);
        fxVertex(fxOffset(fxOffset(p,fxRight,x),fxUp,-y),0xffffff,1);
    }
    glEnd();
    glDisable(GL_TEXTURE_2D);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE);
}
