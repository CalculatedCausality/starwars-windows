#ifndef NATIVE_RIVER_BRIDGE_H
#define NATIVE_RIVER_BRIDGE_H

/* GARDEN, movers 1 and 2. The little support under the crown starts 55
   frames after the main span. Sample once, in order, so key_faces keeps
   exactly the campaign's history. Each crossing can then start at its own
   impact tick, including two neighbouring spans at different ages. */
enum { RIVER_FRAMES=225 };
static struct {unsigned first,end;} riverPose[RIVER_FRAMES];
static void riverBridges(void){
    u32 *states=(u32*)D_8009A9A4;
    Mover *span=moverFromState(states[0]),*pier=moverFromState(states[1]);
    CHECK(moverFrameCount(span)==RIVER_FRAMES && moverFrameCount(pier)==120);
    Frame identity={{0},{1,0,0},{0,1,0},{0,0,1}};
    /* Before the sound bank opens. The live impact and rubble sounds are
       placed at the new crossings, not the original world coordinates. */
    for(int f=0;f<RIVER_FRAMES;f++){
        unsigned first=vertices;
        pieceMesh((u8*)&span->head+span->pieces,identity,span,f);
        if(f<55+moverFrameCount(pier))
            pieceMesh((u8*)&pier->head+pier->pieces,identity,pier,max(0,f-55));
        riverPose[f].first=first;riverPose[f].end=vertices;
        for(unsigned i=first;i<vertices;i++){
            Vec *p=&mesh[i].p;
            p->x=(p->x+7424)/128;
            p->y=(p->y+9472)/128;
            p->z=(p->z+24576)/128;
        }
    }
}

/* Sample the actual moving triangles. A tilted half of a slab can still
   carry a foot when the other half has gone. Query the coping separately
   so it can stop a sideways step without becoming an extra floor. */
static float riverStone(int f,float x,float y,unsigned flags){
    float best=-100;
    if(f>=RIVER_FRAMES)return best;
    for(unsigned i=riverPose[f].first;i<riverPose[f].end;i+=3){
        const Face *face=contacts[i/3].kind;
        if(!face || face->flags!=flags)continue;
        Vec a=mesh[i].p,u=sub(mesh[i+1].p,a),v=sub(mesh[i+2].p,a);
        float d=u.x*v.y-v.x*u.y;
        if(fabsf(d)<.001f)continue;
        float s=((x-a.x)*v.y-(y-a.y)*v.x)/d,t=((y-a.y)*u.x-(x-a.x)*u.y)/d;
        if(s>=-.012f && t>=-.012f && s+t<=1.012f)best=fmaxf(best,a.z+s*u.z+t*v.z);
    }
    return best;
}
enum { RIVER_DECK_FLAGS=0x14090000u };
static float riverDeck(int f,float x,float y){return riverStone(f,x,y,RIVER_DECK_FLAGS);}
#endif
