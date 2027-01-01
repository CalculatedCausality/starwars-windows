// FRONT.VRM: glyphs, title palettes, then 4-bit pages with embedded CLUTs.
static u8 *statusFile;
static const u8 *statusPages[32];
static const u8 *statusCredits;
static unsigned statusCreditBytes;
static unsigned statusCount;
// A question is white and its replies yellow. Keep each letter in every
// colour in use: recolouring one texture several times a frame stalls phones.
enum { STATUS_TINTS=6 };
typedef struct {
    GLuint texture;
    u8 tint[3];
    int opaque,blend;
    unsigned used;
} StatusTint;
static struct StatusSprite {
    GLuint mask;
    StatusTint tints[STATUS_TINTS],*now;
} *statusSprites;
static unsigned statusUse;

static void initStatusArt(void){
    unsigned size;
    statusFile=readFile(useBuilt?"FRONT":"modding/extracted/FRONT","VRM",&size);
    CHECK(size>=12 && word(statusFile)<=size-12 && !(word(statusFile)%8));
    statusCount=word(statusFile)/8;
    CHECK(statusCount>59 && statusCount<=4096);
    statusSprites=calloc(statusCount,sizeof *statusSprites);
    CHECK(statusSprites);
    unsigned pos=4+8*statusCount;
    unsigned palettes=word(statusFile+pos);
    CHECK(palettes<=(size-pos-8)/512);
    pos+=4+512*palettes;
    unsigned pages=word(statusFile+pos);
    pos+=4;
    CHECK(pages<=(size-pos)/32776);
    for(unsigned i=0;i<pages;i++,pos+=32776){
        unsigned x=word(statusFile+pos),y=word(statusFile+pos+4);
        CHECK(x<1024 && !(x%64) && y<512 && !(y%256));
        statusPages[x/64+y/256*16]=statusFile+pos+8;
    }
    // The final FRONT record contains the original menu credits. A custom
    // HUD file can omit the record without preventing normal play.
    if(size-pos>=8 && word(statusFile+pos+4)==size-pos-8){
        statusCredits=statusFile+pos+8;
        statusCreditBytes=size-pos-8;
    }
}

static void freeStatusArt(void){
    for(unsigned i=0;i<statusCount;i++){
        for(int j=0;j<STATUS_TINTS;j++)
            if(statusSprites[i].tints[j].texture) glDeleteTextures(1,&statusSprites[i].tints[j].texture);
        if(statusSprites[i].mask) glDeleteTextures(1,&statusSprites[i].mask);
    }
    free(statusSprites);statusSprites=NULL;statusCount=0;
    free(statusFile);statusFile=NULL;
    statusCredits=NULL;statusCreditBytes=0;
    memset(statusPages,0,sizeof statusPages);
}

static unsigned statusExtent(unsigned n){
    unsigned extent=1;
    while(extent<n) extent*=2;
    return extent;
}

// The PSX uses 128 for neutral tint. Modulate before upload so highlights
// above neutral saturate per texel even with the OpenGL 1.1 fixed pipeline.
static void tintStatusArt(StatusTint *sprite,const u8 *g,const u8 *color){
    unsigned clut=word(g)>>16;
    const u8 *page=statusPages[(g[1]&15)|((g[1]&128)>>3)];
    const u8 *palette=statusPages[((clut>>2)&15)|((clut>>10)&16)];
    CHECK(page && palette && g[5]+g[7]<=256 && g[4]+g[6]<=256);
    palette+=((clut>>6)&255)*128+(clut&3)*32;
    unsigned w=statusExtent(g[7]),h=statusExtent(g[6]);
    u8 *pixels=calloc(w*h,4);
    CHECK(pixels);
    int opaque=0,blend=0;
    for(unsigned y=0;y<g[6];y++) for(unsigned x=0;x<g[7];x++){
        unsigned u=g[5]+x,v=g[4]+y;
        unsigned index=(page[v*128+u/2]>>(4*(u&1)))&15;
        u16 c;
        memcpy(&c,palette+index*2,2);
        if(!c) continue;
        u8 *out=pixels+4*(y*w+x);
        for(int k=0;k<3;k++){
            unsigned component=(((c>>(5*k))&31)*color[k])>>7;
            out[k]=component>31?255:component*255/31;
        }
        if(!sprite)out[3]=out[0]; // grayscale FRONT letters as coverage
        else if(c&0x8000){out[3]=128;blend=1;}
        else {out[3]=255;opaque=1;}
    }
    glTexImage2D(GL_TEXTURE_2D,0,sprite?GL_RGBA8:GL_ALPHA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    if(sprite){
        sprite->opaque=opaque;sprite->blend=blend;
        memcpy(sprite->tint,color,3);
    }
    free(pixels);
}

static void statusRegion(s32 x,s32 y,s32 wider,s32 higher,const u8 *g,int partX,int partY){
    float u=(float)(partX?partX:g[7])/statusExtent(g[7]),v=(float)(partY?partY:g[6])/statusExtent(g[6]);
    s32 right=x+g[7]+wider,bottom=y+g[6]+higher;
    glBegin(GL_QUADS);
    glTexCoord2f(0,0);glVertex2i(x,y);
    glTexCoord2f(u,0);glVertex2i(right,y);
    glTexCoord2f(u,v);glVertex2i(right,bottom);
    glTexCoord2f(0,v);glVertex2i(x,bottom);
    glEnd();
}
static void statusQuad(s32 x,s32 y,s32 wider,const u8 *g){
    statusRegion(x,y,wider,0,g,0,0);
}

static const u8 *bindStatusArt(unsigned index,const u8 *color){
    CHECK(index<statusCount);
    const u8 *g=statusFile+4+index*8;
    struct StatusSprite *sprite=statusSprites+index;
    StatusTint *tint=sprite->tints;
    for(int i=0;i<STATUS_TINTS;i++){
        StatusTint *t=sprite->tints+i;
        if(t->texture && !memcmp(t->tint,color,3)){tint=t;break;}
        if(t->used<tint->used)tint=t; // otherwise an empty slot, then the oldest
    }
    sprite->now=tint;
    tint->used=++statusUse;
    if(!tint->texture){
        glGenTextures(1,&tint->texture);
        glBindTexture(GL_TEXTURE_2D,tint->texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        tintStatusArt(tint,g,color);
    }else{
        glBindTexture(GL_TEXTURE_2D,tint->texture);
        if(memcmp(tint->tint,color,3)) tintStatusArt(tint,g,color);
    }
    return g;
}

static void overlayRegion(s32 x,s32 y,s32 wider,s32 higher,s32 piece,const u8 *color,int partX,int partY){
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_TEXTURE_BIT|GL_CURRENT_BIT);
    glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDisable(GL_FOG);
    glEnable(GL_TEXTURE_2D);glEnable(GL_ALPHA_TEST);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_REPLACE);
    unsigned index=piece&0xfff;
    const u8 *g=bindStatusArt(index,color);
    const StatusTint *sprite=statusSprites[index].now;
    // Only palette entries with bit 15 set participate in semi-transparency.
    int half=piece&0x4000,solid=!half && (piece&0x8000);
    if(solid || sprite->opaque){
        glDisable(GL_BLEND);
        glAlphaFunc(GL_GREATER,solid?0.f:0.75f);
        statusRegion(x,y,wider,higher,g,partX,partY);
    }
    if(!solid && sprite->blend){
        glEnable(GL_BLEND);
        glAlphaFunc(GL_EQUAL,128.f/255.f);
        if(half) glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        else glBlendFunc(GL_ONE,GL_ONE);
        statusRegion(x,y,wider,higher,g,partX,partY);
    }
    glPopAttrib();
}
void drawOverlaySprite(s32 x,s32 y,s32 wider,s32 piece,u8 *color){
    overlayRegion(x,y,wider,0,piece,color,0,0);
}
