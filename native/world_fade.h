#ifndef WORLD_FADE_H
#define WORLD_FADE_H
#include "world_groups.h"

/* Viewer only. Layer numbers survive buffer growth and moving-mesh rebuilds. */
typedef struct {unsigned layer,what,blocks;} TerrainFadeFace;
static struct {
    const WorldGroups *groups;
    TerrainFadeFace *faces;
    unsigned count,room;
    int dirty,history,projected;
    uint8_t brightness[8];
    GLuint texture;
    int width,height,tw,th,limit;
    float planes[3][4];
} terrainFade;

/* Reserve only for authored group textures, including their animation
   sources. Keep the original unsplit slot for full light and other users. */
static void terrainFadeSlots(void){
    if(!terrainFade.groups)return;
    WorldTiles *t=&terrainDraw.tiles;
    unsigned slots=t->count+t->extra;
    for(unsigned i=0;i<t->count;i++)slots+=!!t->tile[i].blend;
    for(size_t i=0;i<(size_t)(D_80099128-D_8009A994)/8;i++){
        unsigned what=word(D_8009A994+8*i+4),tex=what&4095;
        if(!(what>>24) || !tex || tex>=t->count || t->tile[tex].blend || t->tile[tex].split)continue;
        t->tile[tex].split=slots;slots+=2;
        if(trackByTile[tex]){
            WorldAnimation a=animations.tiles[trackByTile[tex]-1];
            for(unsigned j=a.first;j<a.first+a.frames;j++){
                if(t->tile[j].split)continue;
                t->tile[j].split=slots;slots+=2;
            }
        }
    }
    /* At most three slots per near descriptor plus 128 distant slots. */
    while(slots>(t->size/64)*(t->size/64))t->size*=2;
}

static void terrainFadeClear(void){
    terrainFade.count=terrainFade.history=0;
    terrainFade.dirty=1;
}
static void terrainFadeRegister(unsigned first,unsigned count,unsigned what,unsigned blocks){
    unsigned tex=what&4095,mask=what>>24;
    if(!terrainFade.groups || !tex || !mask || (mask==255 && !(blocks>>24)))return;
    WorldDraw *g=&terrainDraw;
    CHECK((count==3 || count==6) && count<=g->capacity && first<=g->capacity-count && tex<g->tiles.count);
    if(terrainFade.count==terrainFade.room){
        CHECK(terrainFade.room<=UINT32_MAX/(2*sizeof(TerrainFadeFace)));
        unsigned n=terrainFade.room?terrainFade.room*2:256;
        TerrainFadeFace *p=realloc(terrainFade.faces,n*sizeof *p);
        CHECK(p);
        terrainFade.faces=p;terrainFade.room=n;
    }
    unsigned src=currentTile(tex);
    if(!g->tiles.tile[src].blend){
        CHECK(g->tiles.tile[src].split);
        CHECK(worldLayer(g,first,count,src,g->index[first+1]==first+2));
        if(trackByTile[tex]){
            CHECK(animCount && animFaces[animCount-1].first==first);
            animFaces[animCount-1].layer=g->count-1;
        }
    }
    CHECK(g->count && g->layers[g->count-1].first==first);
    terrainFade.faces[terrainFade.count++]=(TerrainFadeFace){g->count-1,what,blocks};
    if(!(what&0x800000))terrainFade.history=1;
}
static void terrainFadeRefresh(void){
    const WorldGroups *groups=terrainFade.groups;
    if(!groups || !terrainFade.count)return;
    if(!terrainFade.dirty && !memcmp(terrainFade.brightness,groups->brightness,8))return;
    terrainFade.dirty=0;
    memcpy(terrainFade.brightness,groups->brightness,8);
    for(unsigned i=0;i<terrainFade.count;i++){
        TerrainFadeFace f=terrainFade.faces[i];
        WorldLayer *l=terrainDraw.layers+f.layer;
        WorldTile t=terrainDraw.tiles.tile[l->texture];
        WorldGroupDraw d=worldGroupFace(groups,f.what,f.blocks,t.page);
        if(l->scale==d.scale && l->gray==d.gray && l->mode==d.mode)continue;
        l->scale=d.scale;l->gray=d.gray;l->mode=d.mode;
        worldIndices(&terrainDraw,l->first,l->count,d.scale && !d.gray && (!d.mode || t.blend),l->flip);
    }
}

/* BACK is defined before swap even for hidden capture windows. After swap
   its contents are unspecified. A transition may start on any next tick. */
static void terrainFadeCapture(int x,int y,int w,int h){
    if(!terrainFade.history)return;
    terrainFade.projected=0;
    terrainFade.width=0;
    if(!terrainFade.limit)glGetIntegerv(GL_MAX_TEXTURE_SIZE,&terrainFade.limit);
    if(w<=0 || h<=0 || w>terrainFade.limit || h>terrainFade.limit || w>16384 || h>16384)return;
    int tw=1,th=1;
    while(tw<w)tw*=2;
    while(th<h)th*=2;
    if(tw>terrainFade.limit || th>terrainFade.limit)return;
    glPushAttrib(GL_TEXTURE_BIT|GL_PIXEL_MODE_BIT);
    glReadBuffer(GL_BACK);
    if(!terrainFade.texture)glGenTextures(1,&terrainFade.texture);
    glBindTexture(GL_TEXTURE_2D,terrainFade.texture);
    if(tw!=terrainFade.tw || th!=terrainFade.th){
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,tw,th,0,GL_RGB,GL_UNSIGNED_BYTE,NULL);
        terrainFade.tw=tw;terrainFade.th=th;
    }
    glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,x,y,w,h);
    glPopAttrib();
    terrainFade.width=w;terrainFade.height=h;
}

/* S,T,Q = bias * projection * modelview. Keep Q through clipping and
   interpolation so the previous image stays screen aligned across slopes. */
static void terrainFadeProject(void){
    float p[16],m[16];
    glGetFloatv(GL_PROJECTION_MATRIX,p);
    glGetFloatv(GL_MODELVIEW_MATRIX,m);
    float sx=.5f*terrainFade.width/terrainFade.tw,sy=.5f*terrainFade.height/terrainFade.th;
    for(int i=0;i<4;i++){
        float x=0,y=0,q=0;
        for(int k=0;k<4;k++){
            x+=p[4*k]*m[4*i+k];
            y+=p[4*k+1]*m[4*i+k];
            q+=p[4*k+3]*m[4*i+k];
        }
        terrainFade.planes[0][i]=(x+q)*sx;
        terrainFade.planes[1][i]=(y+q)*sy;
        terrainFade.planes[2][i]=q;
    }
    terrainFade.projected=1;
}
static float terrainFadeDot(const float *a,Vec p){
    return a[0]*p.x+a[1]*p.y+a[2]*p.z+a[3];
}
static void terrainFadeBehind(const Vertex *v,WorldLayer l){
    if(!terrainFade.width)return;
    if(!terrainFade.projected)terrainFadeProject();
    glPushAttrib(GL_TEXTURE_BIT|GL_CURRENT_BIT|GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT);
    glDisable(GL_FOG);
    glBindTexture(GL_TEXTURE_2D,terrainFade.texture);
    /* GL 1.1 clamps primary color to one. Add the excess separately. */
    for(int gray=l.gray;gray>0;gray-=128){
        float c=gray>=128?1.f:gray/128.f;
        glColor4f(c,c,c,1);
        glBegin(GL_TRIANGLES);
        for(unsigned j=0;j<l.count;j++){
            unsigned at=l.first+j;
            if(l.flip && j%3)at=j%3==1?at+1:at-1;
            Vec p=v[at].p;
            glTexCoord4f(terrainFadeDot(terrainFade.planes[0],p),terrainFadeDot(terrainFade.planes[1],p),
                         0,terrainFadeDot(terrainFade.planes[2],p));
            glVertex3f(p.x,p.y,p.z);
        }
        glEnd();
        if(gray>128){glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);}
    }
    glPopAttrib();
}
static void terrainFadeInit(const WorldGroups *groups){
    terrainFade.groups=groups;
    terrainDraw.behind=terrainFadeBehind;
}
static void terrainFadeFinish(void){
    if(terrainFade.texture)glDeleteTextures(1,&terrainFade.texture);
    free(terrainFade.faces);
    memset(&terrainFade,0,sizeof terrainFade);
    terrainDraw.behind=NULL;
}
#endif
