// Keep the LVL collision deck in engine units. Append the authored SWAMP
// quads with their original vertex colours, UVs and section boundaries.
static void channelBuild(void){
    unsigned start=vertices;
    riverGroups=0;
    lostBuild(LM_SWAMP);
    for(unsigned i=start;i<vertices;i++){
        Vec *p=&mesh[i].p;
        p->x*=128;p->y*=128;p->z=p->z*128+D_8009A9A0->cameraAt.z;
    }
}
static void channelOpaque(void){
    SVec p=D_8007A7A8->at;
    for(int i=0;i<riverGroups;i++){
        RiverGroup g=riverGroup[i];
        if(g.hi*128<eye.y-256 || g.lo*128>eye.y+76*128)continue;
        if(i>=swampIslands && i<swampIslands+lostObstacles(LM_SWAMP)){
            const float *t=swampTrees[i-swampIslands];
            if(t[1]*128<p.y && fabsf(t[0]*128-p.x)<(t[2]+.8f)*128)continue;
        }
        worldOpaque(&terrainDraw,mesh,g.first,g.end-g.first);
    }
}
