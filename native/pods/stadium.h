#ifndef NATIVE_POD_STADIUM_H
#define NATIVE_POD_STADIUM_H

/* Keep runs in cells() order so both passes use the original paint, UVs,
   winding and texture layers. The viewer owns the mesh and atlas. */
typedef struct {unsigned first,count;} PodStadiumRun;
static PodStadiumRun *podStands;
static unsigned podStandCount;

static void podStadiumFree(void){
    free(podStands);
    podStands=NULL;
    podStandCount=0;
}

static int podStadiumTriangle(const Vertex *v){
    int west=1,east=1,bridge=1;
    for(int j=0;j<3;j++){
        Vec p=v[j].p;
        if(p.x< -15360 || p.x>4096 || p.y< -10752 || p.y>7680)return 0;
        west&=p.x<=-7424 && p.y<=7168;
        /* The east colonnade projects beyond the wall at -2816. Its front
           reaches -3000 (270 clear of the road), and the last column
           straddles y=7168. Keep the two extra cell rows on this side. */
        east&=p.x>=-2816 || (p.x>=-3000 &&
               ((p.y>=-9472 && p.y<=-5632) || p.y>=6912));
        bridge&=p.y>=3072 && p.y<=4352 && p.z>=-25504;
    }
    return west || east || bridge;
}

static void podStadiumInit(void){
    podStadiumFree();
    CHECK(D_8009A9A0->spawnCount>117);
    unsigned room=0;
    for(unsigned i=0;i<vertices;){
        if(!podStadiumTriangle(mesh+i)){i+=3;continue;}
        unsigned first=i;
        do{i+=3;}while(i<vertices && podStadiumTriangle(mesh+i));
        if(podStandCount==room){
            room=room?room*2:128;
            podStands=realloc(podStands,room*sizeof *podStands);
            CHECK(podStands);
        }
        podStands[podStandCount++]=(PodStadiumRun){first,i-first};
    }
}

static void podStadiumDraw(void){
    worldBegin(&terrainDraw,mesh,eye,yaw,pitch,1);
    for(unsigned i=0;i<podStandCount;i++)
        worldOpaque(&terrainDraw,mesh,podStands[i].first,podStands[i].count);
    worldEnd();
    /* 111 and 112 are parked pods on the approach to the finish. */
    for(int i=109;i<=117;i++){
        if(i==111 || i==112)continue;
        const Spawn *s=D_8009A9A0->spawns[i];
        editorModelDraw(s->kind,s->x,s->y,s->z,s->around);
    }
    worldTransparent(&terrainDraw,mesh,1);
}

#endif
