#ifndef NATIVE_SPACE_DECK_ART_H
#define NATIVE_SPACE_DECK_ART_H

#include "deck.h"
#include "fleet.h"

/* The first descriptor of each near picture is the full resolution one.
   Keep only opaque, unsplit windows. The remaining pixels in each 64px
   slot belong to neighbouring pictures on the original page. */
enum {
    DA_PLATE,DA_TREAD,DA_SKIRT,DA_BLUE,DA_SILVER,DA_HATCH,DA_PIPES,DA_VENT,
    DA_PANEL,DA_LOCK,DA_LAMP,DA_BAR,DA_BRACE,DA_COIL,DA_PORT,DA_CASING,DA_COUNT
};
static const unsigned daTile[DA_COUNT]={545,557,858,217,295,296,350,487,
                                        245,294,712,104,205,41,645,694};
static GLuint daAtlas,daLists;
typedef struct {float u,v,r,b;} DeckUV;
static DeckUV daUV[DA_COUNT];

static void spaceDeckFree(void){
    if(daLists)glDeleteLists(daLists,2);
    if(daAtlas)glDeleteTextures(1,&daAtlas);
    daLists=daAtlas=0;
}
static int daLoad(void){
    uint8_t table[DA_COUNT*24];
    if(!D_8009A990 || !D_8009A994 || D_8009A994-D_8009A990<859*24)return 0;
    for(int i=0;i<DA_COUNT;i++){
        const uint8_t *p=D_8009A990+24*daTile[i];
        memcpy(table+24*i,p,24);
        int x=0,y=0;
        for(int j=4;j<12;j+=2){
            if(p[j]>x)x=p[j];
            if(p[j+1]>y)y=p[j+1];
        }
        if((p[0]&48) || x<1 || y<1 || x>63 || y>63)return 0;
        float u=((i%4)*64+.5f)/256,v=((i/4)*64+.5f)/256;
        daUV[i]=(DeckUV){u,v,u+x/256.f,v+y/256.f};
    }
    FILE *f=fopen("modding/extracted/FEDSHIP.VRJ","rb");
    if(!f)return 0;
    const size_t size=4+512*476;
    uint8_t *data=malloc(size);
    int ok=data && fread(data,1,size,f)==size && fgetc(f)==EOF && !ferror(f);
    fclose(f);
    WorldDraw g={0};
    if(ok && worldTilesInit(&g.tiles,table,DA_COUNT,0)){
        g.tiles.size=256; /* exactly four rows of four, no auxiliary slots */
        ok=worldUpload(&g,data,size,NULL,DA_COUNT);
        daAtlas=g.texture;
    }else ok=0;
    free(g.tiles.tile);
    free(data);
    return ok;
}

typedef struct {
    int fed,wall,floor;
    unsigned metal,shadow,paint,edge,light;
} DeckFinish;
static const unsigned daPath[]={0x3daeff,0xff4939,0xffb72b};
static void daColor(unsigned c){glColor3ub(c>>16,(c>>8)&255,c&255);}
/* Rectangles use floor plan coordinates, or distance along a wall and
   height. V=0 is the top of a wall panel. */
enum {DA_XY,DA_XZ,DA_YZ};
static void daPoint(int plane,float d,float x,float y){
    if(plane==DA_XY)glVertex3f(x,y,d);
    else if(plane==DA_XZ)glVertex3f(x,d,y);
    else glVertex3f(d,x,y);
}
static void daQuad(int plane,float d,float x,float y,float r,float b,
                   DeckUV uv,unsigned low,unsigned high){
    daColor(low);
    glTexCoord2f(uv.u,uv.b);daPoint(plane,d,x,y);
    glTexCoord2f(uv.r,uv.b);daPoint(plane,d,r,y);
    daColor(high);
    glTexCoord2f(uv.r,uv.v);daPoint(plane,d,r,b);
    glTexCoord2f(uv.u,uv.v);daPoint(plane,d,x,b);
}
static void daPanel(int plane,float d,float x,float y,float r,float b,int tile,unsigned color){
    daQuad(plane,d,x,y,r,b,daUV[tile],color,color);
}
static void daMetal(int plane,float d,float x,float y,float r,float b,unsigned low,unsigned high){
    daQuad(plane,d,x,y,r,b,(DeckUV){0},low,high);
}
/* A painted line, including diagonal strokes, stays on the same plane. */
static void daStroke(int plane,float d,float x,float y,float r,float b,float width,unsigned ink){
    float k=.5f*width/hypotf(r-x,b-y),dx=(b-y)*k,dy=(x-r)*k;
    daColor(ink);
    daPoint(plane,d,x-dx,y-dy);daPoint(plane,d,r-dx,b-dy);
    daPoint(plane,d,r+dx,b+dy);daPoint(plane,d,x+dx,y+dy);
}
static void daGrid(int plane,float d,float x,float y,float r,float b,
                   float span,int tile,unsigned low,unsigned high){
    int nx=(int)ceilf((r-x)/span),ny=(int)ceilf((b-y)/span);
    for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){
        float u=x+(r-x)*i/nx,v=y+(b-y)*j/ny;
        daQuad(plane,d,u,v,x+(r-x)*(i+1)/nx,y+(b-y)*(j+1)/ny,daUV[tile],low,high);
    }
}
static void daShell(DeckFinish a){
    /* Authored boxes are shared with flight and walking collision. */
    for(int i=0;i<SPACE_WALLS;i++){
        SpaceVec l=spaceDeckWalls[i].lo,h=spaceDeckWalls[i].hi;
        int cover=l.y==147 && h.y==149;
        for(int side=0;side<2;side++){
            daGrid(DA_XZ,side?h.y:l.y,l.x,l.z,h.x,h.z,9,cover?DA_CASING:a.wall,a.metal,0xffffff);
            daGrid(DA_YZ,side?h.x:l.x,l.y,l.z,h.y,h.z,9,cover?DA_LOCK:a.wall,a.metal,0xffffff);
        }
        if(l.z>0)daGrid(DA_XY,l.z,l.x,l.y,h.x,h.y,8,DA_SKIRT,a.metal,0xffffff);
        daGrid(DA_XY,h.z,l.x,l.y,h.x,h.y,8,DA_PLATE,a.metal,0xffffff);
    }
    /* Broad alternating bands of reflected skylight break up the silver
       plating. Keep the launch apron darker than the berths. */
    for(int i=0;i<20;i++)for(int j=0;j<15;j++){
        float x=i*8-80,y=j*7.6f;
        unsigned bright=a.fed?0xb7cbe1:0xe4f4ff;
        unsigned dark=a.fed?0x758aa6:0x799799;
        if(j<4 || i==0 || i==19)bright=a.metal;
        daQuad(DA_XY,0,x,y,x+8,(j+1)*7.6f,daUV[a.floor],j%2?bright:dark,j%2?dark:bright);
    }
    daGrid(DA_XY,40,-80,0,80,114,12,DA_CASING,a.metal,0xffffff);
    daGrid(DA_XY,0,-57,118,57,134,5,a.floor,a.metal,0xffffff);
    daGrid(DA_XY,8,-57,118,57,134,6,DA_SKIRT,a.metal,0xffffff);
    for(int c=-38;c<=38;c+=38){
        for(int y=114;y<=134;y+=20)
            daGrid(DA_XY,0,c-6,y,c+6,y+4,4,DA_TREAD,0xffffff,0xffffff);
        daGrid(DA_XY,0,c-17,138,c+17,178,5,a.floor,a.metal,0xffffff);
        daGrid(DA_XY,8,c-17,138,c+17,178,6,DA_CASING,a.metal,0xffffff);
    }
}

static void daMachinery(DeckFinish a){
    for(int s=-1;s<=1;s+=2){
        for(int i=0;i<6;i++){
            float y=9.5f+19*i;
            daPanel(DA_YZ,s*80,y-7,2,y+7,9,a.fed?DA_PIPES:DA_HATCH,0xffffff);
            daPanel(DA_YZ,s*80,y-7,15,y+7,27,a.fed?DA_COIL:DA_PORT,0xffffff);
            daPanel(DA_YZ,s*80,y-7,30,y+7,37,DA_VENT,0xffffff);
        }
        for(int i=0;i<3;i++){
            float x=s*(19+21*i);
            daPanel(DA_XZ,114,x-5,14,x+5,31,a.fed?DA_PIPES:DA_HATCH,0xffffff);
            daPanel(DA_XZ,114,x-5,32,x+5,36,DA_VENT,0xffffff);
        }
    }
    for(int c=-38;c<=38;c+=38){
        for(int s=-1;s<=1;s+=2){
            float x=c+s*11;
            daPanel(DA_XZ,114,x-2,1,x+2,3.4f,DA_PANEL,0xffffff);
            daPanel(DA_XZ,134,x-2,1,x+2,3.4f,DA_PANEL,0xffffff);
            daPanel(DA_XZ,138,x-3,1,x+3,6,DA_VENT,0xffffff);
            daPanel(DA_XZ,178,x-4,.6f,x+4,7.4f,DA_COIL,0xffffff);
            daPanel(DA_XZ,147,c+s*4-3,.4f,c+s*4+3,4.5f,DA_LOCK,0xffffff);
            daPanel(DA_XZ,149,c+s*4-3,.4f,c+s*4+3,4.5f,DA_BRACE,0xffffff);
            daPanel(DA_XZ,114,c+s*9-.6f,16,c+s*9+.6f,26,DA_LAMP,0xffffff);
            for(int j=0;j<5;j++){
                float y=142+8*j;
                daPanel(DA_YZ,c+s*17,y-3,.7f,y+3,7.3f,j%2?DA_PIPES:DA_COIL,0xffffff);
            }
        }
        daPanel(DA_XZ,178,c-5,.4f,c+5,7.6f,DA_PIPES,0xffffff);
        daPanel(DA_XZ,114,c-4,10,c+4,12,DA_BAR,0xffffff);
    }
    for(int s=-1;s<=1;s+=2)daPanel(DA_YZ,s*57,121,.5f,131,7.5f,DA_PIPES,0xffffff);
}
/* Reuse the resident model textures; fleet owns these names and their
   lifetime. No bank swaps or changes to model sampling parameters. */
static void daFixtures(void){
    const int ids[]={185,223};
    for(int i=0;i<2;i++){
        Material *m=spaceBanks[1].textures+ids[i];
        DeckUV uv={.5f/m->width,.5f/m->height,1-.5f/m->width,1-.5f/m->height};
        glBindTexture(GL_TEXTURE_2D,m->id);
        glBegin(GL_QUADS);
        for(int c=-38;c<=38;c+=38)for(int s=-1;s<=1;s+=2){
            if(i){
                float x=c+s*6.7f;
                daQuad(DA_XZ,178,x-.35f,1,x+.35f,7,uv,0x9ae8ff,0xffffff);
            }else{
                float x=c+s*9;
                daQuad(DA_XZ,118,x-1,1,x+1,3,uv,0xffffff,0xffffff);
                daQuad(DA_XZ,178,x-1,1,x+1,3,uv,0xffffff,0xffffff);
            }
        }
        glEnd();
    }
}

static void daBerth(DeckFinish a,float x,float y){
    /* Octagonal docking shoes for droids; swept split rings for Naboo. */
    int n=a.fed?8:32;
    for(int j=0;j<n;j++){
        float t=(j+.5f)*6.2831853f/n;
        float end=t+6.2831853f/n-(a.fed?.085f:j%8==7?.16f:0);
        float u=cosf(t),v=sinf(t),r=cosf(end),b=sinf(end);
        float outer=a.fed?11:10.6f,inner=outer-(a.fed?1.1f:.65f);
        daColor(a.fed && j%2?a.edge:a.paint);
        glVertex3f(x+inner*u,y+inner*v,0);glVertex3f(x+inner*r,y+inner*b,0);
        glVertex3f(x+outer*r,y+outer*b,0);glVertex3f(x+outer*u,y+outer*v,0);
    }
    for(int s=-1;s<=1;s+=2){
        daStroke(DA_XY,0,x+s*3,y-4,x,y-7,.65f,a.light);
        daStroke(DA_XY,0,x+s*7,y-3,x+s*7,y+3,.36f,a.edge);
        daStroke(DA_XY,0,x+s*4,y+6,x+s*2,y+6,.45f,a.light);
    }
}
static void daApron(DeckFinish a){
    for(int i=0;i<SPACE_PADS;i++){
        SpaceVec pad=spacePad(i);
        daBerth(a,pad.x,pad.y);
    }
    for(int x=-65;x<=65;x+=26){
        for(int y=4;y<=28;y+=6){
            for(int s=-1;s<=1;s+=2)
                daStroke(DA_XY,0,x+s*2,y+2,x,y,.48f,a.light);
        }
    }
    for(int x=-52;x<=52;x+=26){
        daStroke(DA_XY,0,x,1,x,88,.6f,a.shadow);
        for(int y=2;y<88;y+=5)daStroke(DA_XY,0,x+1,y,x+1,y+3,.28f,a.paint);
    }
    for(int s=-1;s<=1;s+=2){
        daStroke(DA_XY,0,s*77,0,s*77,114,1.4f,a.paint);
        for(int i=0;i<37;i++)daStroke(DA_XY,0,s*78,1+i*3,s*79.8f,2+i*3,.8f,a.edge);
    }
}
static void daTrusses(DeckFinish a){
    for(int i=0;i<6;i++){
        float y=i*19+9.5f;
        daMetal(DA_XY,40,-80,y-8,80,y-6,a.shadow,a.edge);
        daMetal(DA_XY,40,-80,y-6,80,y-5,a.metal,a.shadow);
        for(int s=-1;s<=1;s+=2){
            float x=s*80;
            daMetal(DA_YZ,x,y-9.5f,0,y-7.4f,40,a.shadow,a.edge);
            daMetal(DA_YZ,x,y+7.4f,0,y+9.5f,40,a.edge,a.shadow);
            daMetal(DA_YZ,x,y-7.4f,9,y+7.4f,14,a.shadow,a.metal);
            daStroke(DA_YZ,x,y-7,29,y+7,29,1,a.paint);
            for(int k=-1;k<=1;k+=2){
                daStroke(DA_YZ,x,y+k*8,14,y+k*(a.fed?4:1),28,1.3f,a.shadow);
            }
        }
        for(int x=-65;x<=65;x+=26){
            daMetal(DA_XY,40,x-4,y-4,x+4,y+8,a.shadow,a.metal);
        }
    }
    for(int s=-1;s<=1;s+=2)for(int i=0;i<3;i++){
        float x=s*(19+i*21);
        daMetal(DA_XZ,114,x-7,36,x+7,39,a.shadow,a.metal);
        for(int k=-1;k<=1;k+=2){
            float r=x+5.5f*k;
            daMetal(DA_XZ,114,r-.5f,14,r+.5f,36,a.shadow,a.metal);
        }
        daMetal(DA_XZ,114,x-5,31,x+5,32,a.shadow,a.metal);
    }
}
/* The lamps are inlaid on top of the housings. Separate depth bias
   keeps the thin highlights stable at grazing approach angles. */
static void daHighlights(DeckFinish a){
    for(int i=0;i<6;i++){
        float y=i*19+9.5f;
        for(int s=-1;s<=1;s+=2){
            float x=s*80;
            daMetal(DA_YZ,x,y-7,10,y+7,10.65f,a.paint,a.paint);
            daMetal(DA_YZ,x,y-5,12,y+5,12.6f,a.light,0xffffff);
            for(int k=-1;k<=1;k+=2)
                daStroke(DA_YZ,x,y+k*8,14,y+k*(a.fed?4:1),28,.45f,a.edge);
            for(int j=-65;j<=65;j+=26){
                float r=j+s*2.5f;
                daMetal(DA_XY,40,r-.55f,y-3,r+.55f,y+7,a.light,0xffffff);
            }
        }
    }
    for(int s=-1;s<=1;s+=2)for(int i=0;i<3;i++){
        float x=s*(19+i*21);
        daMetal(DA_XZ,114,x-6,37,x+6,37.6f,a.light,0xffffff);
    }
}
static void daRoutes(DeckFinish a){
    for(int i=0;i<3;i++){
        int c=38*(i-1);
        unsigned ink=daPath[i];
        for(int s=-1;s<=1;s+=2){
            float x=c+4*s;
            daStroke(DA_XY,0,c+17*s,91,x,101,.7f,ink);
            daStroke(DA_XY,0,x,101,x,141,.7f,ink);
            daStroke(DA_XY,0,x,141,c+11*s,146,.7f,ink);
            daStroke(DA_XY,0,c+11*s,146,c+11*s,166,.7f,ink);
            daStroke(DA_XY,0,c+11*s,166,c+8*s,166,.7f,ink);
            for(int y=114;y<=134;y+=20){
                float r=c+6*s;
                daMetal(DA_XZ,y,c+6*s,0,c+6.2f*s,7,a.shadow,ink);
                daMetal(DA_XZ,y,c+6.7f*s,0,c+8*s,7,a.shadow,ink);
                daMetal(DA_XZ,y,c+6.2f*s,.3f,c+6.7f*s,7,ink,0xffffff);
                daMetal(DA_YZ,r,y,0,y+4,1,ink,ink);
                daMetal(DA_XZ,y+4,c+6*s,0,c+7*s,7,ink,ink);
            }
            daStroke(DA_XZ,114,c+7.7f*s,8.7f,c+12*s,13,.95f,ink);
            daStroke(DA_XZ,114,c+12*s,13,c+12*s,32,.95f,ink);
            daMetal(DA_XZ,147,c+8*s,0,c+7*s,5,a.shadow,ink);
            daMetal(DA_XZ,149,c+8*s,0,c+7*s,5,a.shadow,ink);
            daMetal(DA_XY,8,c+9*s,140,c+10*s,176,a.light,0xffffff);
            daMetal(DA_XY,8,c-17,126+s*5,c+17,126+s*5+.65f,a.light,0xffffff);
        }
        for(int y=114;y<=134;y+=20){
            daMetal(DA_XZ,y,c-8,7,c+8,7.95f,ink,ink);
            daMetal(DA_XZ,y+4,c-7,7,c+7,7.95f,ink,ink);
        }
        daMetal(DA_XZ,114,c-8,8,c+8,9.5f,a.shadow,ink);
        daMetal(DA_XZ,178,c-17,7.4f,c+17,8,ink,ink);
        daMetal(DA_XY,5,c-8,147,c+8,149,a.shadow,ink);
        for(int y=96;y<=136;y+=8)for(int s=-1;s<=1;s+=2)
            daStroke(DA_XY,0,c+s*1.8f,y,c,y+1.5f,.45f,ink);
    }
}
static void daCompile(int team){
    DeckFinish a=team?
        (DeckFinish){1,DA_SKIRT,DA_BLUE,0x849ab5,0x172234,0xffac36,0x9ec6da,0xb1eaff}:
        (DeckFinish){0,DA_SILVER,DA_SILVER,0x93b1ab,0x103c37,0xffce30,0x176258,0xfff3c6};
    glNewList(daLists+team,GL_COMPILE);
    glBindTexture(GL_TEXTURE_2D,daAtlas);
    glBegin(GL_QUADS);
    daShell(a);
    glEnd();
    glEnable(GL_POLYGON_OFFSET_FILL);
    /* A small slope term also covers subpixel rounding along oblique walls. */
    glPolygonOffset(-.015f,-4);
    glBegin(GL_QUADS);
    daMachinery(a);
    glEnd();
    glPolygonOffset(-.03f,-8);
    daFixtures();
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_QUADS);
    daApron(a);
    daTrusses(a);
    glEnd();
    glPolygonOffset(-.045f,-12);
    glBegin(GL_QUADS);
    daHighlights(a);
    daRoutes(a);
    glEnd();
    glEndList();
}
static int spaceDeckInit(char error[160]){
    spaceDeckFree();
    if(!spaceBanks[1].textures || spaceBanks[1].textureCount<=223){
        snprintf(error,160,"Missing FEDSHIP fleet materials for hangar.");
        return 0;
    }
    glPushAttrib(GL_TEXTURE_BIT);
    int ok=daLoad();
    glPopAttrib();
    if(ok && (daLists=glGenLists(2))!=0){
        daCompile(0);
        daCompile(1);
        if(glGetError()==GL_NO_ERROR)return 1;
    }
    spaceDeckFree();
    snprintf(error,160,"Could not prepare hangar materials from FEDSHIP.VRJ.");
    return 0;
}
static void spaceDeckDraw(int team){
    if(!daLists || (unsigned)team>1)return;
    glPushAttrib(GL_ENABLE_BIT|GL_TEXTURE_BIT|GL_CURRENT_BIT|GL_POLYGON_BIT|
                 GL_DEPTH_BUFFER_BIT|GL_LIGHTING_BIT);
    glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);glDisable(GL_POLYGON_OFFSET_FILL);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);
    glEnable(GL_TEXTURE_2D);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glShadeModel(GL_SMOOTH);
    glCallList(daLists+team);
    glPopAttrib();
}
#endif
