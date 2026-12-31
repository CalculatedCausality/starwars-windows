#ifndef CLONES_MOVERS_H
#define CLONES_MOVERS_H

#include <stddef.h>
#include <stdint.h>

// The high 17 state bits locate head in world words. Piece offsets are bytes.
typedef struct {
    uint32_t startFaces;
    int16_t bounds[6];
    uint16_t pieces;
    uint8_t reserved,spawn;
    uint32_t head;
} Mover;
_Static_assert(offsetof(Mover,head)==20,"level mover layout");

enum {
    MOVER_FRAME=0x7ff, MOVER_BACK=0x800, MOVER_RUNS=0x1000,
    MOVER_WAITS=0x2000, MOVER_CALLED=0x4000
};
enum { MOVER_LOOP, MOVER_STAY, MOVER_DISAPPEAR, MOVER_TOGGLE };
enum { MOVER_STANDS, MOVER_SEEN, MOVER_HEARD };
static inline int moverFrameCount(const Mover *m){return m->head>>21;}
static inline int moverEndMode(const Mover *m){return m->head&0x7ff;}

static inline void signalMovers(uint32_t *states,uint32_t list){
    // Four one-based slots, low byte first. A zero ends the entire list.
    while(list&255){
        states[(list&255)-1]|=MOVER_CALLED;
        list>>=8;
    }
}

// Masks run backwards through the list and forwards through the world.
// The low seven bits encode (count-1)*2 plus a last-group flag.
static inline void exchangeMoverFaces(uint32_t *world,uint32_t index,int *changed){
    *changed=1;
    while(world[index]){
        uint32_t group=world[index--];
        uint32_t target=group>>15;
        int count=1+((group>>1)&63);
        while(count--)world[target++]^=world[index--];
        if(group&1)break;
    }
}

static inline int stepMover(uint32_t *world,uint32_t *slot,const Mover *m,
                            int elapsed,int *frame,int *changed){
    uint32_t state=*slot;
    uint32_t head=state>>15;
    uint32_t start=head - offsetof(Mover,head)/sizeof *world;
    unsigned endOffset=(m->head>>11)&1023;
    int length=moverFrameCount(m),mode=moverEndMode(m);
    int time=state&MOVER_FRAME,called=state&MOVER_CALLED;
    state&=~(MOVER_FRAME|MOVER_CALLED);

    if(!(state&(MOVER_RUNS|MOVER_WAITS))){
        if(!called){
            // The all-ones frame hands the endpoint back to static geometry.
            if(time==MOVER_FRAME){
                exchangeMoverFaces(world,head-endOffset,changed);
                *slot=(state^MOVER_BACK)|length;
                return MOVER_STANDS;
            }
            *frame=time;
            return MOVER_SEEN;
        }
        if(!time){
            exchangeMoverFaces(world,start,changed);
        }else{
            time=length;
            if(mode!=MOVER_TOGGLE){
                *slot=state|length;
                *frame=length;
                return state&MOVER_BACK ? MOVER_SEEN : MOVER_STANDS;
            }
            if(!(state&MOVER_BACK) && endOffset)
                exchangeMoverFaces(world,head-endOffset,changed);
            state|=MOVER_BACK;
        }
        state|=MOVER_RUNS;
    }else if(state&MOVER_WAITS){
        // Timed doors count from departure. A fresh call holds the door
        // open or interrupts its return without advancing this tick.
        if(!(state&MOVER_RUNS)){
            time=called ? length : time+elapsed;
            if(!called && time>=mode){
                state^=MOVER_RUNS|MOVER_BACK;
                time=length;
            }
            *slot=state|time;
            *frame=length;
            return MOVER_SEEN;
        }
        if(called){
            *slot=(state^(MOVER_WAITS|MOVER_BACK))|time;
            *frame=time;
            return MOVER_SEEN;
        }
    }

    if(!time && (state&MOVER_BACK)){
        exchangeMoverFaces(world,start,changed);
        *slot=state&~(MOVER_BACK|MOVER_RUNS|MOVER_WAITS);
        return MOVER_STANDS;
    }
    time+=state&MOVER_BACK ? -elapsed : elapsed;
    if(time<0)time=0;
    if(mode==MOVER_LOOP || time<length){
        if(length && time>=length)time%=length;
        *slot=state|time;
        *frame=time;
        return mode==MOVER_LOOP && !called ? MOVER_HEARD : MOVER_SEEN;
    }

    *frame=length;
    *slot=(state&~MOVER_RUNS)|length;
    switch(mode){
    case MOVER_STAY:
    case MOVER_TOGGLE:
        if(!endOffset)return MOVER_STANDS;
        *slot^=MOVER_BACK;
        break;
    case MOVER_DISAPPEAR:
        return state&MOVER_BACK ? MOVER_SEEN : MOVER_STANDS;
    default:
        *slot^=MOVER_WAITS;
    }
    return MOVER_SEEN;
}

enum {
    PIECE_MORE=1, PIECE_SOUNDS=2, PIECE_TURNS=4, PIECE_CORNERS=0x1f8,
    PIECE_HIDES=0x200, PIECE_HIDES_2=0x400, PIECE_SHOWN=0x1000,
    PIECE_SOUND=0x2000, PIECE_PLACE=0x40000
};
static inline unsigned moverKeyBytes(uint32_t flags){return (flags>>18)&510;}
static inline int moverChildCount(uint32_t flags){return flags>>27;}
enum {
    KEY_SOUND=1, KEY_SILENCE=2, KEY_FACES_2=4, KEY_HIDES_2=8,
    KEY_HIDES=16, KEY_FACES=32, KEY_SHOWS=64
};
static inline uint32_t moverFaceFlags(uint32_t flags,int event){
    if(event&KEY_HIDES)flags|=PIECE_HIDES;
    if(event&KEY_HIDES_2)flags|=PIECE_HIDES_2;
    if(event&KEY_FACES)flags&=~PIECE_HIDES;
    if(event&KEY_FACES_2)flags&=~PIECE_HIDES_2;
    return flags;
}

typedef struct {int x,y,z,a,b,c;} MoverPose;
// In a key's first word bits 1..3 count the fields that follow. The
// channel mask straddles that count. Bits 9..15 give the frame duration.
enum { KEY_X=256, KEY_Y=128, KEY_Z=64, KEY_A=32, KEY_B=16, KEY_C=1 };
static inline const uint16_t *nextMoverKey(const uint16_t *key){
    return key+1+((*key&14)>>1);
}
static inline int readMoverKey(const uint16_t *key,MoverPose *pose){
    const uint16_t *value=key+1;
    if(*key&KEY_X)pose->x=(int16_t)*value++;
    if(*key&KEY_Y)pose->y=(int16_t)*value++;
    if(*key&KEY_Z)pose->z=(int16_t)*value++;
    if(*key&KEY_A)pose->a=(int16_t)*value++;
    if(*key&KEY_B)pose->b=(int16_t)*value++;
    if(*key&KEY_C)pose->c=(int16_t)*value++;
    return value==nextMoverKey(key) ? 0 : (int16_t)*value;
}
static inline int moverBlend(int from,int to,int fraction){
    return from+(((to-from)*fraction)>>12);
}
static inline int sampleMoverPose(const uint16_t *key,uint32_t flags,int frame,MoverPose *pose){
    MoverPose base={0};
    if(flags&PIECE_PLACE){
        base.z=(int16_t)key[0];
        base.x=(int16_t)key[1];
        base.y=(int16_t)key[2];
        key+=3;
    }
    while(frame>=(*key>>9)){
        frame-=*key>>9;
        key=nextMoverKey(key);
    }
    *pose=base;
    int event=readMoverKey(key,pose);
    if(frame){
        // Truncate the 12-bit fraction before applying signed displacements.
        int fraction=(frame<<12)/(*key>>9);
        MoverPose next=base;
        readMoverKey(nextMoverKey(key),&next);
        pose->x=moverBlend(pose->x,next.x,fraction);
        pose->y=moverBlend(pose->y,next.y,fraction);
        pose->z=moverBlend(pose->z,next.z,fraction);
        if(flags&PIECE_TURNS){
            pose->a=moverBlend(pose->a,next.a,fraction);
            pose->b=moverBlend(pose->b,next.b,fraction);
            pose->c=moverBlend(pose->c,next.c,fraction);
        }
    }
    return event;
}
#endif
