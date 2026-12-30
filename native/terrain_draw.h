// Keep the authored descriptors immutable. A door can replace static
// blocks while their textures are mid-animation.
#include "world_light.h"
#include "freight_art.h"
#include "texture_anim.h"
#include "haze.h"
static WorldDraw terrainDraw;
typedef struct {
    unsigned first,count,track,layer;
} AnimatedFace;
static AnimatedFace *animFaces;
static unsigned animCount,animFixed,animRoom;
static WorldAnimations animations;
static unsigned short trackByTile[4096];
static void registerAnimation(unsigned i){
    WorldAnimation a=animations.tiles[i];
    // Tile zero is collision geometry. It has no drawable layer, even if
    // its descriptor has a blend flag. Never animate it or sample it.
    if(!a.target || !a.first)return;
    for(unsigned j=a.first;j<a.first+a.frames;j++)
        CHECK(!((terrainDraw.tiles.tile[a.target].page^terrainDraw.tiles.tile[j].page)&0x4030));
    trackByTile[a.target]=i+1;
}
static unsigned currentTile(unsigned target){
    unsigned track=trackByTile[target];
    return track?animations.tiles[track-1].source:target;
}
#include "city.h"
#include "scenery.h"
#include "world_fade.h"
static unsigned freightSlot;
static void textures(const char *name){
    unsigned size;
    u8 *data=readFile(name,"VRJ",&size);
    unsigned count=worldAnimationTextureCount(D_8009A994-D_8009A990);
    CHECK(worldTilesInit(&terrainDraw.tiles,D_8009A990,count,battlefield?0:128));
    unsigned extra[128],total=count;
    if(!battlefield){
        worldAnimationsInit(&animations,D_8009A998,D_8009A990-D_8009A998,count);
        for(unsigned i=0;i<animations.count;i++)registerAnimation(i);
        terrainFadeSlots();
    }
    if(useBuilt && !_stricmp(name,"FEDSHIP"))freightSlot=freightReserve(&terrainDraw.tiles);
    atlasSize=terrainDraw.tiles.size;
    if(!battlefield)total=cityPictures(count,extra);
    CHECK(freightUpload(&terrainDraw,freightSlot,data,size,extra,total));
    free(data);
}
static const int triangleOrder[]={0,1,2,2,1,3};
static void faceTexture(unsigned first,unsigned count,unsigned tex){
    const u8 *uv=terrainDraw.tiles.tile[tex].uv;
    unsigned u=tex*64%atlasSize,v=tex*64/atlasSize*64;
    for(unsigned j=0;j<count;j++){
        int k=triangleOrder[j];
        mesh[first+j].u=(u+uv[2*k]+.5f)/atlasSize;
        mesh[first+j].v=(v+uv[2*k+1]+.5f)/atlasSize;
    }
}
static void animateTerrain(void){
    fadeWeaponLights();
    if(!animations.count || !worldAnimationsTick(&animations,D_8009A9A0->time))return;
    for(unsigned i=0;i<animCount;i++){
        const AnimatedFace *f=animFaces+i;
        WorldAnimation a=animations.tiles[f->track];
        if(!a.changed)continue;
        faceTexture(f->first,f->count,a.source);
        if(f->layer!=UINT_MAX)terrainDraw.layers[f->layer].texture=a.source;
    }
}
static void paintFace(unsigned first,unsigned count,unsigned target,unsigned flip,
                      const unsigned *colors,const int *ids){
    unsigned tex=currentTile(target);
    WorldTile tile=terrainDraw.tiles.tile[tex];
    if(trackByTile[target]){
        if(animCount==animRoom){
            animRoom=animRoom?2*animRoom:256;
            animFaces=realloc(animFaces,animRoom*sizeof *animFaces);CHECK(animFaces);
        }
        animFaces[animCount++]=(AnimatedFace){first,count,trackByTile[target]-1,
                                               tile.blend?terrainDraw.count:UINT_MAX};
    }
    faceTexture(first,count,tex);
    CHECK(worldFace(&terrainDraw,first,count,tex,flip));
    for(unsigned j=0;j<count;j++)
        terrainDraw.color[first+j]=colors && !(tile.page&0x4000)?colors[ids[triangleOrder[j]]]:0xffffffffu;
}
