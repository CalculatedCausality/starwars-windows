// The original state machine exchanges static blocks at the two endpoints.
// Only rebuild that part of the mesh on an exchange. Poses are level-local.
static int worldChanged;
/* Keep the original signal dispatch. Diagnostics observe the calls, not
   the last target left in Player.button after the animation has ended. */
static unsigned pressedList,plateList;
#define triggerPackedMoverList dispatchButton
#define triggerMoversFromGroundFace dispatchPlate
#include "build/moving.inc"
#undef triggerMoversFromGroundFace
#undef triggerPackedMoverList
void triggerPackedMoverList(s32 list){
    pressedList=(u32)list;
    dispatchButton(list);
}
void triggerMoversFromGroundFace(u32 *ground){
    if(ground==&D_8007A7A8->hero.under.face && *ground && (((Face*)*ground)->flags&FACE_BUTTON))
        plateList=((Face*)*ground)->blocks;
    dispatchPlate(ground);
}
typedef struct {Vec pos,x,y,z;} Frame;
static Vec rotateBy(Frame f,Vec v){
    return addScaled(addScaled(addScaled((Vec){0},f.x,v.x),f.y,v.y),f.z,v.z);
}
static Vec placed(Frame f,Vec v){return addScaled(f.pos,rotateBy(f,v),1);}
static Frame compose(Frame parent,Place p){
    // hand1.c turn_piece: angles have 4096 units per turn.
    float a=p.a/651.89865f,b=p.b/651.89865f,c=p.c/651.89865f;
    float sa=sinf(a),ca=cosf(a),sb=sinf(b),cb=cosf(b),sc=sinf(c),cc=cosf(c);
    return (Frame){
        placed(parent,(Vec){p.x,p.y,p.z}),
        rotateBy(parent,(Vec){cb*cc-sb*sa*sc,sb*cc+cb*sa*sc,-sc*ca}),
        rotateBy(parent,(Vec){-sb*ca,cb*ca,sa}),
        rotateBy(parent,(Vec){cb*sc+sb*sa*cc,sb*sc-cb*sa*cc,cc*ca})};
}
static u8 *pieceMesh(u8 *head,Frame parent,Mover *m,int frame){
    u32 flags=word(head);
    u8 *points=head+4+((flags&PIECE_SOUNDS)?12:0);
    u8 *keys=points+(flags&PIECE_CORNERS);
    u8 *next=keys+*(u16*)keys;
    CHECK(next>head && next<=D_8009A990);
    Place p;
    int event=place_at((u16*)(keys+2),flags,frame,1,&p);
    flags=key_faces(flags,event);
    if(flags&PIECE_SOUNDS){
        s16 *sound=(s16*)(head+4);
        if(event&KEY_SOUND){
            if(!(flags&PIECE_SOUND) && sound[5]<0)playLevelSoundWithMode(sound[4],sound+5,sound,16);
            flags|=PIECE_SOUND;
        }else{
            flags&=~PIECE_SOUND;
            if((event&KEY_SILENCE) && sound[5]>=0)stopSoundChannel(sound[5]);
        }
    }
    if((event&KEY_SHOWS) && !(flags&PIECE_SHOWN)){
        if(m->spawn<D_8009A9A0->spawnCount)D_8009A9A0->spawns[m->spawn]->flags|=1;
        flags|=PIECE_SHOWN;
    }
    *(u32*)head=flags;
    Frame f=compose(parent,p);
    while(flags&PIECE_CORNERS){
        int n=(flags&PIECE_CORNERS)/8;
        Vec pts[64];
        for(int i=0;i<n;i++){
            SVec *v=(SVec*)(points+8*i);
            pts[i]=placed(f,(Vec){v->x,v->y,v->z});
            // hand1.c copy_corner: mover heights use an unsigned origin.
            pts[i].z=(s16)((u16)lroundf(pts[i].z)^0x8000);
        }
        u8 *q=points+n*8+PIECE_KEYS(flags);
        u16 w;
        do{
            CHECK(q+6<=next);
            w=*(u16*)q;
            u32 data=word(q+2);
            if(!(flags&((w&32768)?PIECE_HIDES_2:PIECE_HIDES))){
                // draw_mover_face binds the first UV to n1, the second to n0.
                int ids[]={data>>25&63,w>>10&31,data>>19&63,data>>13&63};
                unsigned kind=data&8191;
                CHECK(ids[0]<n && ids[1]<n && ids[2]<n && ids[3]<n);
                Face *face=(Face*)(D_8009A994+8*kind);
                polygon(pts,ids,kind,(Contact){data>>31?NULL:face,(int)head,-1,f.pos});
            }
            q+=6+(w&1022);
        }while(!(w&1));
        if(!(flags&PIECE_MORE))break;
        flags=(flags&(PIECE_HIDES|PIECE_HIDES_2))|word(q);
        points=q+4;
    }
    for(int i=PIECE_CHILDREN(flags);i;i--)next=pieceMesh(next,f,m,frame);
    return next;
}
typedef struct {Mover *m;int frame;unsigned id,first,end;} ActiveMover;
static ActiveMover *active;
static unsigned moverCount,activeCount;
static void initMoving(void){
    u32 *states=(u32*)D_8009A9A4;
    while(states[moverCount]){
        u32 state=states[moverCount];
        if(state>>15){
            Mover *m=THE_MOVER(state);
            CHECK((u8*)m>=D_8009A998 && (u8*)&m->head<D_8009A990);
            if(AT_END(m->head)==AT_END_AGAIN)states[moverCount]|=MOVER_CALLED;
        }
        moverCount++;
    }
    active=calloc(moverCount+1,sizeof *active);CHECK(active);
    buildSurfaces(1);
}
static unsigned missionFirstVertex,movingVertices;
static void missionEmit(void);
static void advanceMoving(void){
    pressedList=plateList=0;
    unsigned count=0;
    u32 *states=(u32*)D_8009A9A4;
    for(unsigned i=0;i<moverCount;i++){
        u32 state=states[i];
        if(!(state&(MOVER_BACK|MOVER_RUNS|MOVER_WAITS|MOVER_CALLED)))continue;
        if(!(state>>15)){states[i]=1;continue;}
        Mover *m=THE_MOVER(state);
        int frame=0;
        if(move_mover(states+i,m,1,&frame)!=MOVER_STANDS)
            active[count++]=(ActiveMover){m,frame,i+1};
    }
    if(worldChanged){
        vertices=faces=0;
        cells();buildSurfaces(1);
        worldChanged=0;
    }
    vertices=fixedVertices;
    terrainDraw.count=terrainDraw.fixed;
    animCount=animFixed;
    activeCount=count;
    Frame identity={{0},{1,0,0},{0,1,0},{0,0,1}};
    for(unsigned i=0;i<count;i++){
        Mover *m=active[i].m;
        active[i].first=vertices;
        pieceMesh((u8*)&m->head+m->pieces,identity,m,active[i].frame);
        active[i].end=vertices;
    }
    missionFirstVertex=vertices;
    missionEmit();
    movingVertices=vertices;
    for(const NativeCrateFace *c=crateFaces(NULL);c->face;c++){
        Vec points[4];
        for(int j=0;j<4;j++){
            SVec v=c->corners[j];points[j]=(Vec){v.x,v.y,v.z};
        }
        // The lid is stored in perimeter order. Convert it to a strip so
        // standing on either half of the crate gives the same ground hit.
        int lid=points[0].z==points[1].z && points[1].z==points[2].z;
        polygon(points,(int[]){0,1,lid?3:2,lid?2:3},0,(Contact){(Face*)c->face,-1-c->crate,c->crate,points[0]});
    }
    buildSurfaces(0);
}
