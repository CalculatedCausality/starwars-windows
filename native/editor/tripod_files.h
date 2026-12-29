#ifndef ED_TRIPOD_FILES_H
#define ED_TRIPOD_FILES_H

#include "tripod.h"

/* Supplements belong to the map that owns the artwork. All sizes and
   checksums are checked before either the preview or the game sees a VRM. */
typedef struct {
    uint8_t *patch,*textures;
    size_t bytes,size;
    uint32_t oldHash,newHash;
} EdGunFiles;

static int edReadGunFiles(const EdFiles *f,EdGunFiles *gun,char error[160]){
    char path[96];
    size_t n;
    enum { maxVrm=8+8192+16*32776 };
    snprintf(path,sizeof path,"modding/built/%s.VRM",f->art);
    uint8_t *old=edReadFile(path,maxVrm,&n,NULL,error);
    if(!old)return 0;
    gun->oldHash=edCheck(old,n);
    free(old);
    snprintf(path,sizeof path,"modding/built/%s.TPD",f->art);
    gun->patch=edReadFile(path,ED_TPD_HEADER+ED_TPD_BYTES,&gun->bytes,NULL,error);
    if(!gun->patch)goto fail;
    snprintf(path,sizeof path,"modding/built/%s.TRIPOD.VRM",f->art);
    gun->textures=edReadFile(path,maxVrm,&gun->size,NULL,error);
    if(!gun->textures){free(gun->patch);goto fail;}
    gun->newHash=edCheck(gun->textures,gun->size);
    return 1;
fail:
    return edFail(error,"Rebuild the level pack to restore %s.",path);
}

static int edGunTextures(const EdFiles *f,const EdVersion *v,EdTextures *out,char error[160]){
    if(out)*out=(EdTextures){0};
    if(!edMisCustom(f->name) || !edHasTripod(v))return 1;
    EdGunFiles gun;
    if(!edReadGunFiles(f,&gun,error))return 0;
    int ok=edTripodValid(v,gun.patch,gun.bytes,gun.oldHash,gun.newHash,error);
    free(gun.patch);
    if(ok && out)*out=(EdTextures){gun.textures,(unsigned)gun.size};
    else free(gun.textures);
    return ok;
}

static int edModelChange(const EdFiles *f,const EdVersion *source,const EdVersion *edited,char error[160]){
    if(!memcmp(source->lvl,edited->lvl,8) && !memcmp(source->lvl+24,edited->lvl+24,8))return 1;
    if(!edMisCustom(f->name) || !edHasTripod(edited))
        return edFail(error,"The model table in %s no longer matches the level.",f->name);
    return edGunTextures(f,edited,NULL,error);
}

static int edInsertGun(const EdFiles *f,EdDoc *d,int x,int y,int z,char error[160]){
    EdGunFiles gun;
    if(!edMisCustom(f->name))return edFail(error,"Choose a custom map to place a mounted gun.");
    if(!edReadGunFiles(f,&gun,error))return 0;
    size_t size;
    uint8_t *donor=edReadFile("modding/extracted/ASSAULT.LVL",884116,&size,NULL,error);
    int ok=donor && edAddTripod(d,x,y,z,edShort(d->now.lvl+0x36),
                                gun.patch,gun.bytes,gun.oldHash,gun.newHash,donor,size,error);
    free(donor);free(gun.patch);free(gun.textures);
    return ok;
}
#endif
