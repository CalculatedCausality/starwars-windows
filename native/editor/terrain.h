#ifndef ED_TERRAIN_H
#define ED_TERRAIN_H

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int x,y,z,u,v; } EdVertex;
typedef struct { EdVertex p[3]; uint32_t flags; int kind,texture,slot; } EdTriangle;
typedef struct { int x,y,z; uint32_t offset,word; int shared; } EdSlot;
typedef struct {
    EdTriangle *tri;
    EdSlot *slot;
    int triangles,slots,materials,movers;
    int textures;
    uint32_t textureOffset;
} EdTerrain;

static void edTerrainFree(EdTerrain *t){
    free(t->tri);
    free(t->slot);
    *t=(EdTerrain){0};
}

static uint32_t edTerrainWord(const uint8_t *p){
    return p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}

static EdVertex edTerrainPoint(const EdSlot *s,int u,int v,int h){
    if(s->word&0x40000000u)u=(256-u)&511;
    if(s->word&0x80000000u)v=(256-v)&511;
    if(s->word&0x20000000u){int tmp=u;u=v;v=tmp;}
    return (EdVertex){s->x+u,s->y+v,s->z+h,0,0};
}

// Word indices in the world use at most 18 bits for geometry and 17
// for columns. Track references separately from the displayed coordinates.
typedef struct {
    const uint8_t *data;
    size_t base,textures,kinds,rows,lights,states;
    uint8_t *uses;
    int slotCap,triCap;
    unsigned budget;
} EdTerrainReader;

static int edTerrainTake(EdTerrainReader *r,size_t *pos,uint32_t *value){
    if(*pos>=r->textures || !r->budget)return 0;
    --r->budget;
    *value=edTerrainWord(r->data+*pos);
    *pos+=4;
    return 1;
}

static const char *edTerrainBlock(EdTerrainReader *r,EdTerrain *t){
    const EdSlot *s=&t->slot[t->slots-1];
    if(!s->word)return NULL;
    size_t delta=(s->word>>9)&0xffffc;
    if(delta>=r->textures-r->base)return "Block outside geometry";
    size_t pos=r->base+delta;
    EdVertex points[32];
    uint32_t valid=0x1fe,head;
    for(int i=0;i<8;i++)
        points[i+1]=edTerrainPoint(s,(i&1)*256,(i&2)*128,(i&4)*64);
    do{
        if(!edTerrainTake(r,&pos,&head))return "Invalid block header";
        for(int i=head&31;i;i--){
            uint32_t w;
            if(!edTerrainTake(r,&pos,&w))return "Invalid block vertex";
            points[w>>27]=edTerrainPoint(s,((w>>3)&255)*2,((w>>11)&255)*2,256-(int)((w>>20)&127)*4);
            valid|=1u<<(w>>27);
        }
        for(int i=(head>>6)&63;i>=0;i--){
            uint32_t w,kind;
            if(!edTerrainTake(r,&pos,&w))return "Missing face";
            kind=w&4095;
            if(!kind && !edTerrainTake(r,&pos,&kind))return "Missing extended material";
            if(kind>=(unsigned)t->materials)return "Invalid face material";
            const uint8_t *mat=r->data+r->kinds+kind*8;
            int tex=edTerrainWord(mat+4)&4095;
            if(tex>=t->textures)return "Invalid face texture";
            if(!(w>>27)){ // Camera-facing sprite, no polygon.
                if(!edTerrainTake(r,&pos,&w))return "Missing sprite data";
                continue;
            }
            int ids[]={w>>27,(w>>22)&31,(w>>17)&31,(w>>12)&31};
            const uint8_t *uv=r->data+r->textures+24*tex+4;
            static const int order[]={0,1,2,2,1,3};
            for(int j=0;j<(ids[2]==ids[3]?3:6);j+=3){
                if(t->triangles==r->triCap){
                    if(r->triCap>=1048576)return "Too many terrain triangles";
                    r->triCap=r->triCap?2*r->triCap:4096;
                    EdTriangle *next=realloc(t->tri,r->triCap*sizeof *next);
                    if(!next)return "Out of memory for triangles";
                    t->tri=next;
                }
                EdTriangle *tri=&t->tri[t->triangles++];
                tri->flags=edTerrainWord(mat);
                tri->kind=(int)kind;
                tri->texture=tex;
                tri->slot=t->slots-1;
                for(int n=0;n<3;n++){
                    int k=order[j+n];
                    if(!(valid&(1u<<ids[k])))return "Undefined face vertex";
                    tri->p[n]=points[ids[k]];
                    tri->p[n].u=uv[2*k];
                    tri->p[n].v=uv[2*k+1];
                }
            }
        }
    }while(head&32);
    // Never offer a geometry word as an editable slot, even on a bad map.
    memset(r->uses+delta/4,2,(pos-r->base-delta)/4);
    return NULL;
}

static const char *edTerrainCells(EdTerrainReader *r,EdTerrain *t,int city){
    int first=r->data[r->base-24];
    for(int y=0;y<256;y++){
        size_t p=r->rows+2*y;
        unsigned distance=r->data[p]+256u*r->data[p+1];
        if(!distance)continue;
        p+=2;
        if(y<first || distance>=r->lights-p)return "Invalid row pointer";
        p+=distance;
        if(p<r->rows+512)return "Row overlaps pointer table";
        int end=0;
        while(r->data[p]){
            if(r->lights-p<3)return "Unterminated row";
            int left=r->data[p];
            if(left<end || left>=r->data[p+1])return "Invalid column range";
            end=r->data[p+1];
            p+=2;
            for(int x=left;x<end;x++){
                size_t cell=8*((y-first)*256+x);
                if(cell+8>r->textures-r->base)return "Column outside geometry";
                r->uses[cell/4]=r->uses[cell/4+1]=2;
                const uint8_t *column=r->data+r->base+cell;
                uint32_t a=edTerrainWord(column);
                int low=(a>>18)&127,high=a>>25;
                size_t start=4*(edTerrainWord(column+4)&0x1ffff);
                if(low>high || start+4*(high-low)>r->textures-r->base)return "Invalid column span";
                for(int z=low;z<high;z++,start+=4){
                    if(t->slots==r->slotCap){
                        if(r->slotCap>=1048576)return "Too many terrain slots";
                        r->slotCap=r->slotCap?2*r->slotCap:4096;
                        EdSlot *next=realloc(t->slot,r->slotCap*sizeof *next);
                        if(!next)return "Out of memory for slots";
                        t->slot=next;
                    }
                    int py=(y-128)*256,pz=(z-128)*256;
                    if(city){
                        if(pz>=-0x4000){py-=0x4600;pz+=0xa00;}
                        else pz-=0xa00;
                    }
                    uint32_t off=(uint32_t)(r->base+start);
                    if(r->uses[start/4]<2)r->uses[start/4]++;
                    t->slot[t->slots++]=(EdSlot){(x-128)*256,py,pz,off,edTerrainWord(r->data+off),0};
                    const char *problem=edTerrainBlock(r,t);
                    if(problem)return problem;
                }
            }
        }
    }
    for(int i=0;i<t->slots;i++)
        t->slot[i].shared=r->uses[(t->slot[i].offset-r->base)/4]>1;
    return NULL;
}

// Supply a fresh output (free any previous terrain before reusing it).
// All offsets are absolute LVL bytes. No pointers into lvl survive this call.
static int edTerrainRead(EdTerrain *out,const uint8_t *lvl,size_t length,int city,char error[160]){
    EdTerrainReader r={0};
    const char *problem="Invalid LVL world header";
    *out=(EdTerrain){0};
    if(error)error[0]=0;
    if(!lvl || length<0x18+0x1c || length>UINT32_MAX)goto fail;
    size_t world=edTerrainWord(lvl+0x14);
    if(world<0x18 || world>length-0x1c || (world&3))goto fail;
    r.data=lvl;
    r.base=world+0x1c;
    size_t *sections[]={&r.textures,&r.kinds,&r.rows,&r.lights,&r.states};
    problem="Invalid LVL terrain sections";
    for(int i=0;i<5;i++){
        size_t off=edTerrainWord(lvl+world+8+i*4);
        if((off&3) || off>length-r.base)goto fail;
        *sections[i]=r.base+off;
    }
    if(r.base>=r.textures || r.textures>=r.kinds || r.kinds>=r.rows ||
       r.rows>r.lights || r.lights-r.rows<512 || r.lights>r.states ||
       (r.rows-r.kinds)%8 || r.kinds-r.textures<24)goto fail;
    // EU texture sections include 20 trailing bytes.
    out->textures=(int)((r.kinds-r.textures)/24);
    out->textureOffset=(uint32_t)r.textures;
    out->materials=(int)((r.rows-r.kinds)/8);
    problem="Unterminated mover list";
    for(size_t p=r.states;;p+=4){
        if(length-p<4)goto fail;
        if(!edTerrainWord(lvl+p))break;
        out->movers++;
    }
    size_t bytes=r.textures-r.base;
    r.uses=calloc(bytes/4,1);
    problem="Out of memory for terrain references";
    if(!r.uses)goto fail;
    r.budget=16777216; // Bound repeated expansion of shared blocks, including sprites.
    problem=edTerrainCells(&r,out,city);
    if(problem)goto fail;
    free(r.uses);
    return 1;
fail:
    free(r.uses);
    edTerrainFree(out);
    if(error)strcpy(error,problem);
    return 0;
}

static int edGround(const EdTerrain *t,int x,int y,int nearZ,int *z,int *triangle){
    int best=-1,height=0;
    int64_t distance=INT64_MAX;
    for(int i=0;i<t->triangles;i++){
        const EdTriangle *f=&t->tri[i];
        if(f->flags&0x80000009u)continue;
        const EdVertex *a=f->p,*b=a+1,*c=a+2;
        if((x<a->x && x<b->x && x<c->x) || (x>a->x && x>b->x && x>c->x) ||
           (y<a->y && y<b->y && y<c->y) || (y>a->y && y>b->y && y>c->y))continue;
        float ux=b->x-a->x,uy=b->y-a->y,uz=b->z-a->z;
        float vx=c->x-a->x,vy=c->y-a->y,vz=c->z-a->z;
        float nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;
        if(!nz || fabsf(nz)*(1/sqrtf(nx*nx+ny*ny+nz*nz))<=.65f)continue;
        float dx=x-a->x,dy=y-a->y;
        float u=(dx*vy-dy*vx)/nz,v=(dy*ux-dx*uy)/nz;
        if(u<0 || v<0 || u+v>1.00001f)continue;
        int h=(int)lroundf(a->z+u*uz+v*vz);
        int64_t d=(int64_t)h-nearZ;
        if(d<0)d=-d;
        // world.h puts each pressure plate at the front of its bucket.
        if(d<distance || (d==distance && (f->flags&0x40000))){
            best=i;height=h;distance=d;
        }
    }
    if(best<0)return 0;
    *z=height;
    if(triangle)*triangle=best;
    return 1;
}
#endif
