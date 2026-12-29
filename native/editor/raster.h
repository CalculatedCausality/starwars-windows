#ifndef ED_RASTER_H
#define ED_RASTER_H

#include "terrain.h"
#include <limits.h>

typedef struct {
    uint32_t *tiles;
    int count;
} EdAtlas;

static void edAtlasFree(EdAtlas *a){
    free(a->tiles);
    *a=(EdAtlas){0};
}

// Like edTerrainRead, takes a fresh output and retains no file pointers.
static int edAtlasRead(EdAtlas *a,const uint8_t *lvl,size_t length,const EdTerrain *t,
                       const uint8_t *vrj,size_t vrjLength,int city,char error[160]){
    const char *problem="Invalid LVL texture table";
    if(error)error[0]=0;
    if(!a)goto fail;
    *a=(EdAtlas){0};
    if(!t || !lvl || t->textures<1 || t->textures>4096 ||
       t->textureOffset>length || (length-t->textureOffset)/24<(size_t)t->textures)goto fail;
    problem="Invalid VRJ texture strips";
    if(!vrj || vrjLength<4)goto fail;
    int stride=vrj[0]+256*vrj[1];
    if(stride<16 || vrjLength!=4+512u*stride)goto fail;
    problem="Out of memory for textures";
    if((size_t)t->textures>SIZE_MAX/4096/sizeof *a->tiles)goto fail;
    a->tiles=calloc((size_t)t->textures*4096,sizeof *a->tiles);
    if(!a->tiles)goto fail;
    a->count=t->textures;
    // Lift shadow detail for the unlit map view. Apply once per palette,
    // keeping black and full intensity fixed.
    unsigned channel[32];
    for(int i=0;i<32;i++)channel[i]=(unsigned)(255*sqrt(i/31.0)+.5);
    // BIGCITY tile zero is collision only. The second palette bank in
    // city.h belongs to distant scenery, outside the static block mesh.
    for(int i=city?1:0;i<a->count;i++){
        uint32_t d=edTerrainWord(lvl+t->textureOffset+24*i);
        int left=((int)(d&15)-5)*256+(int)((d>>15)&255),top=(d>>23)&255;
        const uint8_t *pal=vrj+4+2*stride*((d>>6)&255);
        uint32_t colors[16];
        for(int j=0;j<16;j++){
            unsigned c=pal[2*j]+256u*pal[2*j+1];
            // Preserve opaque black separately from transparent zero.
            colors[j]=c?0xff000000u | channel[c&31]<<16 |
                         channel[(c>>5)&31]<<8 | channel[(c>>10)&31]:0;
        }
        for(int y=0;y<64 && top+y<256;y++){
            const uint8_t *row=vrj+4+2*stride*(top+y);
            for(int x=0;x<64;x++){
                int sx=left+x;
                if(sx<0 || sx>=4*stride)continue;
                a->tiles[i*4096+y*64+x]=colors[(row[sx/2]>>(4*(sx&1)))&15];
            }
        }
    }
    return 1;
fail:
    if(error)strcpy(error,problem);
    return 0;
}

// Clip before converting to integer, including when zoomed far off screen.
static int edRasterBound(double x,int end){
    return x<=0?0:x>=end?end:(int)x;
}

static int edRaster(const EdTerrain *t,const EdAtlas *a,uint32_t *pixels,int w,int h,
                    double centreX,double centreY,double scale,int ceiling){
    if(!t || !a || !a->tiles || !pixels || w<=0 || h<=0 ||
       a->count!=t->textures || a->count<1 || a->count>4096 ||
       t->triangles<0 || (t->triangles && !t->tri) ||
       !isfinite(centreX) || !isfinite(centreY) || !(scale>0) || !isfinite(scale) ||
       (size_t)w>SIZE_MAX/sizeof *pixels/h || (size_t)w>SIZE_MAX/sizeof(int)/h)return 0;
    size_t count=(size_t)w*h;
    int *depth=malloc(count*sizeof *depth);
    if(!depth)return 0;
    for(size_t i=0;i<count;i++){
        depth[i]=INT_MIN;
        pixels[i]=0x101820;
    }
    for(int i=0;i<t->triangles;i++){
        const EdTriangle *f=t->tri+i;
        // edGround's slope and collision tests, plus edit_mission.py's
        // exclusion of fall-through surfaces from the editable floor view.
        if(f->flags&0x8000000bu)continue;
        if((unsigned)f->texture>=(unsigned)a->count){free(depth);return 0;}
        const EdVertex *p=f->p,*q=p+1,*r=p+2;
        if(p->z>ceiling && q->z>ceiling && r->z>ceiling)continue;
        float ux=q->x-p->x,uy=q->y-p->y,uz=q->z-p->z;
        float vx=r->x-p->x,vy=r->y-p->y,vz=r->z-p->z;
        float nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx;
        if(!nz || fabsf(nz)*(1/sqrtf(nx*nx+ny*ny+nz*nz))<=.65f)continue;
        double left=fmin(p->x,fmin(q->x,r->x)),right=fmax(p->x,fmax(q->x,r->x));
        double low=fmin(p->y,fmin(q->y,r->y)),high=fmax(p->y,fmax(q->y,r->y));
        int x0=edRasterBound(w*.5+(left-centreX)*scale,w);
        int x1=edRasterBound(w*.5+(right-centreX)*scale+1,w);
        int y0=edRasterBound(h*.5-(high-centreY)*scale,h);
        int y1=edRasterBound(h*.5-(low-centreY)*scale+1,h);
        if(x0>=x1 || y0>=y1)continue;
        const uint32_t *tile=a->tiles+4096*f->texture;
        // Evaluate barycentric coordinates at pixel centres. Increment
        // across each scanline, restarting at the left edge on every row.
        double dx=centreX-p->x+(x0+.5-w*.5)/scale;
        double du=(double)vy/nz/scale,dv=-(double)uy/nz/scale;
        for(int y=y0;y<y1;y++){
            double dy=centreY-p->y-(y+.5-h*.5)/scale;
            double u=(dx*vy-dy*vx)/nz,v=(dy*ux-dx*uy)/nz;
            size_t k=(size_t)y*w+x0;
            for(int x=x0;x<x1;x++,k++,u+=du,v+=dv){
                if(!(u>=-1e-9 && v>=-1e-9 && u+v<=1.000000001))continue;
                double z=p->z+u*uz+v*vz;
                int height=(int)(z<0?z-.5:z+.5);
                if(height>ceiling || height<depth[k] ||
                   (height==depth[k] && !(f->flags&0x40000)))continue;
                int s=(int)(p->u+.5+u*(q->u-p->u)+v*(r->u-p->u));
                int b=(int)(p->v+.5+u*(q->v-p->v)+v*(r->v-p->v));
                if((unsigned)s>=64 || (unsigned)b>=64)continue;
                uint32_t color=tile[b*64+s];
                if(!color)continue;
                depth[k]=height;
                pixels[k]=color&0xffffff;
            }
        }
    }
    free(depth);
    return 1;
}
#endif
