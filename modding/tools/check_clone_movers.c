// Standalone C11 check; requires no level data or generated headers.
#include <assert.h>
#include "../../native/clones/movers.h"

int main(void){
    uint32_t slots[255]={1,2};
    signalMovers(slots,0x03ff0201);
    signalMovers(slots,0x04000301);
    assert(slots[0]==0x4001 && slots[1]==0x4002 && slots[2]==0x4000);
    assert(!slots[3] && slots[254]==0x4000);

    // Three frames outbound, wait until tick five. Reopen during return.
    uint32_t world[32]={[15]=(1<<15)|2,[14]=7,[13]=8,[12]=(4<<15)|1,[11]=9};
    Mover door={.head=(3<<21)|5};
    uint32_t state=(20<<15)|MOVER_CALLED;
    int changed=0,frame=-1;
    const int expected[]={1,2,3,3,3,2,2,3,3,3,2,1,0};
    for(unsigned i=0;i<sizeof expected/sizeof *expected;i++){
        if(i==6)state|=MOVER_CALLED;
        assert(stepMover(world,&state,&door,1,&frame,&changed)==MOVER_SEEN);
        assert(frame==expected[i] && changed==(i==0));
        assert(world[1]==7 && world[2]==8 && world[4]==9);
        changed=0;
    }
    assert(stepMover(world,&state,&door,1,&frame,&changed)==MOVER_STANDS);
    assert(changed && state==(20<<15) && !world[1] && !world[2] && !world[4]);

    // ZXY origin, sparse channels, negative rounding, current key event.
    uint16_t keys[]={30,10,20,(3<<9)|256|1|6,19,9,KEY_SOUND|KEY_HIDES,
                     (1<<9)|128|4,26,KEY_SILENCE|KEY_FACES};
    MoverPose p;
    int event=sampleMoverPose(keys,PIECE_PLACE|PIECE_TURNS,1,&p);
    assert(p.x==16 && p.y==21 && p.z==30 && p.c==6);
    assert(event==(KEY_SOUND|KEY_HIDES) && moverFaceFlags(0,event)==PIECE_HIDES);
    sampleMoverPose(keys,PIECE_PLACE,1,&p);
    assert(p.c==9);
    event=sampleMoverPose(keys,PIECE_PLACE,3,&p);
    assert(event==(KEY_SILENCE|KEY_FACES) && !moverFaceFlags(PIECE_HIDES,event));
    assert(p.x==10 && p.y==26 && p.z==30 && !p.c);
}
