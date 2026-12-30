#ifndef ED_MESH_H
#define ED_MESH_H

#include "pieces.h"
#include "spatial.h"
typedef struct {float x,y,z;} Vec;
typedef struct {Vec p;float u,v;} Vertex;
#include "../freight_art.h"
#include "../world_light.h"

typedef struct {
    WorldDraw draw;
    Vertex *vertices;
    unsigned fixed,total,freightSlot;
    EdTerrain pieces; /* slot holds the originating event for edTrace. */
    int room,custom,cull;
} EdMesh;

static void edMeshFree(EdMesh *m){
    worldFree(&m->draw);
    free(m->vertices);
    edTerrainFree(&m->pieces);
    *m=(EdMesh){0};
}

static int edMeshPiece(void *ctx,const EdTriangle *t,int event){
    EdMesh *m=ctx;
    if(m->pieces.triangles==m->room){
        int n=m->room?2*m->room:256;
        EdTriangle *p=realloc(m->pieces.tri,n*sizeof *p);
        if(!p)return 0;
        m->pieces.tri=p;m->room=n;
    }
    EdTriangle *p=m->pieces.tri+m->pieces.triangles++;
    *p=*t;p->slot=event;
    return 1;
}

static int edMeshPieceHit(const EdMesh *m,EdRay ray,int ceiling,int floorOnly,int *event,EdVec *hit){
    int i;
    if(!edTrace(&m->pieces,ray,ceiling,floorOnly,&i,hit))return 0;
    if(event)*event=m->pieces.tri[i].slot;
    return 1;
}

/* EdTerrain has positions and UVs, but coincident points can have different
   light sources. Replay just the local point IDs of each validated block. */
static void edMeshLight(const EdDoc *d,int first,int end,unsigned *out){
    const EdTerrain *t=&d->terrain;
    const EdSlot *s=t->slot+t->tri[first].slot;
    const uint8_t *world=d->now.lvl+edWord(d->now.lvl+20),*base=world+28;
    unsigned bytes=edWord(world+8),lights=edWord(world+20),states=edWord(world+24);
    int y=s->y/256+128,z=s->z/256+128;
    if(d->city){
        if(s->z>=-0x4000){y+=0x46;z-=10;}
        else z+=10;
    }
    unsigned cell=8*((y-world[4])*256+s->x/256+128);
    if(cell+8>bytes || states-lights<512)return;
    unsigned a=edWord(base+cell),colors[32]={0};
    worldColors(colors,base,bytes,base+lights,512,a,s->word,z-(int)((a>>18)&127));
    EdTerrainReader r={.data=base,.textures=bytes,.budget=bytes/4};
    size_t pos=(s->word>>9)&0xffffc;
    uint32_t head,w,skip;
    do{
        if(!edTerrainTake(&r,&pos,&head))return;
        for(int i=head&31;i;i--){
            if(!edTerrainTake(&r,&pos,&w))return;
            colors[w>>27]=colors[1+(w&7)];
        }
        for(int i=(head>>6)&63;i>=0;i--){
            if(!edTerrainTake(&r,&pos,&w))return;
            if(!(w&4095) && !edTerrainTake(&r,&pos,&skip))return;
            if(!(w>>27)){
                if(!edTerrainTake(&r,&pos,&skip))return;
                continue;
            }
            unsigned id[]={w>>27,(w>>22)&31,(w>>17)&31,(w>>12)&31};
            static const int order[]={0,1,2,2,1,3};
            for(int j=0;j<(id[2]==id[3]?3:6) && first<end;j+=3,first++)
                for(int k=0;k<3;k++)out[3*first+k]=colors[id[order[j+k]]];
        }
    }while((head&32) && first<end);
}

static int edMeshTriangle(EdMesh *m,const EdTriangle *t,unsigned at,int flip){
    WorldDraw *g=&m->draw;
    unsigned tex=t->texture,size=g->tiles.size;
    if(tex>=g->tiles.count || !worldFace(g,at,3,tex,flip))return 0;
    unsigned u=tex*64%size,v=tex*64/size*64;
    for(int j=0;j<3;j++){
        EdVertex p=t->p[j];
        m->vertices[at+j]=(Vertex){{p.x,p.y,p.z},(u+p.u+.5f)/size,(v+p.v+.5f)/size};
        if(g->tiles.tile[tex].page&0x4000)g->color[at+j]=0xffffffffu;
    }
    return 1;
}

/* Only publish complete ranges. A failed edit can be retried with the same atlas. */
static int edMeshRefresh(EdMesh *m,const EdDoc *d,char error[160]){
    const EdTerrain *t=&d->terrain;
    WorldDraw *g=&m->draw;
    m->fixed=m->total=g->count=g->fixed=g->visible=0;
    m->pieces.triangles=0;
    if(!g->texture || (unsigned)t->textures!=g->tiles.count)
        return edFail(error,"Reload the level to update the texture atlas.");
    if(!edPieces(d,edMeshPiece,m,error)){
        m->pieces.triangles=0;
        return 0;
    }
    unsigned count=3u*(t->triangles+m->pieces.triangles);
    if(count>g->capacity){
        Vertex *v=realloc(m->vertices,count*sizeof *v);
        if(!v)goto fail;
        m->vertices=v;
        if(!worldReserve(g,count))goto fail;
    }
    if(count)memset(g->color,255,count*sizeof *g->color);
    for(int i=0;i<t->triangles;){
        int first=i,slot=t->tri[i].slot;
        int flip=worldWinding(t->slot[slot].word);
        while(i<t->triangles && t->tri[i].slot==slot)i++;
        if(!m->custom)edMeshLight(d,first,i,g->color);
        for(int j=first;j<i;j++)
            if(!edMeshTriangle(m,t->tri+j,3*j,flip))goto fail;
    }
    g->fixed=g->count;
    for(int i=0;i<m->pieces.triangles;i++)
        if(!edMeshTriangle(m,m->pieces.tri+i,3*(t->triangles+i),0))goto fail;
    m->fixed=3*t->triangles;m->total=count;
    if(m->freightSlot)for(int i=0;i<m->pieces.triangles;){
        int first=i,slot=m->pieces.tri[i].slot;
        while(i<m->pieces.triangles && m->pieces.tri[i].slot==slot)i++;
        const EdEvent *e=d->events+slot;
        freightSkin(m->vertices+m->fixed+3*first,3*(i-first),g->tiles.size,m->freightSlot,
                    e->values[0],atoi(e->values[7]),atoi(e->values[8]),(FreightState){0});
    }
    return 1;
fail:
    m->pieces.triangles=0;
    return edFail(error,"Could not prepare the level triangles.");
}

static int edMeshLoad(EdMesh *m,const EdFiles *f,const EdDoc *d,char error[160]){
    edMeshFree(m);
    m->custom=customLevelId(f->name);
    char path[MAX_PATH];
    snprintf(path,sizeof path,"%s/%s.VRJ",f->source,f->art);
    if(!m->custom && !f->original && packedCampaignLevel(f->name) && edMissing(path))
        snprintf(path,sizeof path,"modding/extracted/%s.VRJ",f->art);
    size_t size;
    uint8_t *vrj=edReadFile(path,ED_MAX_LEVEL,&size,NULL,error);
    if(!vrj)return 0;
    WorldTiles *tiles=&m->draw.tiles;
    int ok=worldTilesInit(tiles,d->now.lvl+d->terrain.textureOffset,d->terrain.textures,0);
    if(ok && !f->original && !_stricmp(f->name,"FEDSHIP"))m->freightSlot=freightReserve(tiles);
    if(ok)ok=freightUpload(&m->draw,m->freightSlot,vrj,size,NULL,tiles->count);
    free(vrj);
    /* After upload all UVs come from EdTriangle. Undo may release the LVL. */
    for(unsigned i=0;tiles->tile && i<tiles->count;i++)tiles->tile[i].uv=NULL;
    if(!ok)edFail(error,"Could not load textures from %s.",path);
    if(ok && edMeshRefresh(m,d,error))return 1;
    edMeshFree(m);
    return 0;
}

static void edMeshOpaque(EdMesh *m,EdCamera c){
    if(!m->total)return;
    m->cull=!m->custom && !glIsEnabled(GL_CLIP_PLANE0);
    Vec eye={c.eye.x,c.eye.y,c.eye.z};
    worldBegin(&m->draw,m->vertices,eye,c.yaw,c.pitch,m->cull);
    worldOpaque(&m->draw,m->vertices,0,m->fixed);
    if(m->fixed<m->total){
        glDisable(GL_CULL_FACE);
        worldOpaque(&m->draw,m->vertices,m->fixed,m->total-m->fixed);
    }
    worldEnd();
}

static void edMeshBlend(EdMesh *m){
    worldTransparent(&m->draw,m->vertices,m->cull);
}
#endif
