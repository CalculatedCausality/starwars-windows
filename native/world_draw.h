#ifndef WORLD_DRAW_H
#define WORLD_DRAW_H

#include "world_tiles.h"

/* Indirection is for drawing only. Reversing corners in mesh itself would
   also reverse the game's collision normals and reorder water vertices. */
typedef struct {unsigned first,texture,count;} WorldLayer;
typedef struct {float depth;unsigned id;} WorldDepth;
typedef struct {Vertex vertex;unsigned color;} WorldFragment;
typedef struct {
    WorldTiles tiles;
    GLuint texture;
    unsigned *index,*color,capacity;
    WorldLayer *layers;
    unsigned count,fixed,room;
    WorldDepth *sorted;
    WorldFragment *batch;
    unsigned next,visible;
    Vec eye,forward;
} WorldDraw;

static void worldFree(WorldDraw *g){
    if(g->texture)glDeleteTextures(1,&g->texture);
    free(g->tiles.tile);free(g->index);free(g->color);
    free(g->layers);free(g->sorted);free(g->batch);
    *g=(WorldDraw){0};
}
static int worldUpload(WorldDraw *g,const uint8_t *vrj,size_t size,const unsigned *extra,unsigned total){
    uint32_t *rgba=worldPixels(&g->tiles,vrj,size,extra,total);
    if(!rgba)return 0;
    glGenTextures(1,&g->texture);
    glBindTexture(GL_TEXTURE_2D,g->texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    int w=g->tiles.size;
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,w,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    free(rgba);
    return g->texture && glGetError()==GL_NO_ERROR;
}
static int worldReserve(WorldDraw *g,unsigned vertices){
    if(vertices<=g->capacity)return 1;
    unsigned *index=realloc(g->index,vertices*sizeof *index);
    if(!index)return 0;
    g->index=index;
    unsigned *color=realloc(g->color,vertices*sizeof *color);
    if(!color)return 0;
    g->color=color;g->capacity=vertices;
    return 1;
}
static int worldFace(WorldDraw *g,unsigned first,unsigned count,unsigned texture,int flip){
    for(unsigned j=first;j<first+count;j+=3){
        g->index[j]=j;
        g->index[j+1]=texture?j+1+flip:j;
        g->index[j+2]=texture?j+2-flip:j;
    }
    if(!texture || !g->tiles.tile[texture].blend)return 1;
    if(g->count==g->room){
        unsigned n=g->room?2*g->room:256;
        WorldLayer *l=realloc(g->layers,n*sizeof *l);
        if(!l)return 0;
        g->layers=l;
        WorldDepth *s=realloc(g->sorted,n*sizeof *s);
        if(!s)return 0;
        g->sorted=s;
        if(!g->batch && !(g->batch=malloc(6*512*sizeof *g->batch)))return 0;
        g->room=n;
    }
    g->layers[g->count++]=(WorldLayer){first,texture,count};
    return 1;
}
static void worldBegin(WorldDraw *g,const Vertex *v,Vec eye,float yaw,float pitch,int cull){
    g->eye=eye;
    g->forward=(Vec){sinf(yaw)*cosf(pitch),cosf(yaw)*cosf(pitch),sinf(pitch)};
    g->next=g->visible=0;
    glPushAttrib(GL_ENABLE_BIT|GL_POLYGON_BIT|GL_CURRENT_BIT|GL_TEXTURE_BIT|GL_COLOR_BUFFER_BIT);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glBindTexture(GL_TEXTURE_2D,g->texture);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glEnable(GL_TEXTURE_2D);glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,.45f);
    glDisable(GL_BLEND);
    if(cull){
        glEnable(GL_CULL_FACE);glFrontFace(GL_CCW);glCullFace(GL_BACK);
    }else glDisable(GL_CULL_FACE);
    glEnableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glColorPointer(4,GL_UNSIGNED_BYTE,0,g->color);
    glVertexPointer(3,GL_FLOAT,sizeof *v,v);
    glTexCoordPointer(2,GL_FLOAT,sizeof *v,&v->u);
}
static void worldEnd(void){glPopClientAttrib();glPopAttrib();}

/* Ranges arrive in ascending order, including the gaps between city
   blocks. The same visible set feeds the pass after the actors. */
static void worldOpaque(WorldDraw *g,const Vertex *v,unsigned first,unsigned count){
    if(!count)return;
    glDrawElements(GL_TRIANGLES,count,GL_UNSIGNED_INT,g->index+first);
    for(;g->next<g->count;g->next++){
        WorldLayer l=g->layers[g->next];
        if(l.first>=first+count)break;
        if(l.first<first)continue;
        Vec sum={0};
        for(unsigned j=l.first;j<l.first+l.count;j++){
            Vec p=v[j].p;
            sum.x+=p.x;sum.y+=p.y;sum.z+=p.z;
        }
        Vec f=g->forward;
        float depth=(sum.x/l.count-g->eye.x)*f.x+(sum.y/l.count-g->eye.y)*f.y+
                    (sum.z/l.count-g->eye.z)*f.z;
        if(depth>=-512)g->sorted[g->visible++]=(WorldDepth){depth,g->next};
    }
}
static int worldCompareDepth(const void *a,const void *b){
    const WorldDepth *p=a,*q=b;
    if(p->depth!=q->depth)return p->depth<q->depth?1:-1;
    return (p->id>q->id)-(p->id<q->id);
}
static void worldBlendMode(unsigned mode){
    /* Average and additive are used by all eleven supplied levels.
       The third mode is reverse subtraction on supporting GL drivers. */
    static void (APIENTRY *equation)(GLenum);
    if(mode==3 && !equation){
        PROC p=wglGetProcAddress("glBlendEquation");
        if((uintptr_t)p>3 && (uintptr_t)p!=UINTPTR_MAX)
            memcpy(&equation,&p,sizeof equation);
    }
    if(equation)equation(mode==3?0x800B:0x8006);
    if(mode==1)glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    else if(mode==3 && !equation)glBlendFunc(GL_ZERO,GL_ONE_MINUS_SRC_COLOR);
    else glBlendFunc(GL_ONE,GL_ONE);
}
static void worldTransparent(WorldDraw *g,const Vertex *v,int cull){
    if(!g->visible)return;
    qsort(g->sorted,g->visible,sizeof *g->sorted,worldCompareDepth);
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_POLYGON_BIT|
                 GL_TEXTURE_BIT|GL_CURRENT_BIT);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glEnable(GL_BLEND);glEnable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
    glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,.01f);
    glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,g->texture);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glFrontFace(GL_CCW);glCullFace(GL_BACK);
    glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    WorldFragment *batch=g->batch;
    glVertexPointer(3,GL_FLOAT,sizeof *batch,batch);
    glColorPointer(4,GL_UNSIGNED_BYTE,sizeof *batch,&batch->color);
    glTexCoordPointer(2,GL_FLOAT,sizeof *batch,&batch->vertex.u);
    unsigned used=0,mode=0;
    int sided=-1;
    for(unsigned i=0;i<g->visible;i++){
        unsigned id=g->sorted[i].id;
        WorldLayer l=g->layers[id];
        WorldTile tile=g->tiles.tile[l.texture];
        unsigned mix=(tile.page>>4)&3;
        int front=cull && id<g->fixed;
        if(used && (mode!=mix || sided!=front || used+l.count>6*512)){
            glDrawArrays(GL_TRIANGLES,0,used);used=0;
        }
        if(mode!=mix){worldBlendMode(mix);mode=mix;}
        if(sided!=front){
            if(front)glEnable(GL_CULL_FACE);else glDisable(GL_CULL_FACE);
            sided=front;
        }
        int row=g->tiles.size/64,slot=tile.blend,src=l.texture;
        float du=(slot%row-src%row)/(float)row,dv=(slot/row-src/row)/(float)row;
        for(unsigned j=0;j<l.count;j++){
            unsigned at=g->index[l.first+j];
            Vertex point=v[at];
            point.u+=du;point.v+=dv;
            unsigned rgba=g->color[at];
            if(mode==1)rgba=(rgba&0xffffff)|0x80000000u;
            batch[used++]=(WorldFragment){point,rgba};
        }
    }
    if(used)glDrawArrays(GL_TRIANGLES,0,used);
    glPopClientAttrib();glPopAttrib();
}
#endif
