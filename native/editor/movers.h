#ifndef ED_MOVERS_H
#define ED_MOVERS_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int id,x,y,z,frames,delay,mutableDelay;
    uint32_t head;
} EdMover;

static unsigned edMoverHalf(const uint8_t *p){
    return p[0]+256u*p[1];
}

static uint32_t edMoverWord(const uint8_t *p){
    return edMoverHalf(p)|((uint32_t)edMoverHalf(p+2)<<16);
}

static int edMoverSigned(const uint8_t *p){
    return (int)(edMoverHalf(p)^32768u)-32768;
}

// hand1.c place_at and moving.h pieceMesh: walk the piece tree in storage
// order, bounding each key stream and checking it covers the endpoint.
static int edMoverPieces(const uint8_t *p,size_t bytes,unsigned frames){
    unsigned pending=1;
    while(pending){
        if(bytes<4)return 0;
        uint32_t flags=edMoverWord(p);
        pending=pending-1+(flags>>27);
        size_t corners=flags&0x1f8;
        size_t start=4+((flags&2)?12:0)+corners;
        if(start+2>bytes)return 0;
        size_t span=edMoverHalf(p+start),keys=(flags>>18)&510;
        if(span>bytes-start || (span&3) || keys>span ||
           (corners?span-keys<6:span!=keys))return 0;
        size_t pos=2+((flags&0x40000)?6:0);
        unsigned covered=0;
        while(covered<=frames){
            if(pos+2>keys)return 0;
            unsigned key=edMoverHalf(p+start+pos);
            unsigned payload=key&14;
            pos+=2+payload;
            if(pos>keys)return 0;
            for(unsigned fields=key&0x1f1;fields;fields&=fields-1){
                if(payload<2)return 0;
                payload-=2;
            }
            covered+=key>>9;
        }
        p+=start+span;
        bytes-=start+span;
    }
    return 1;
}

// Index includes empty signal slots. sound.c triggerPackedMoverList uses
// one-based numbers. The signed swept box is already in world coordinates;
// BIGCITY's terrain cell remap does not apply to moving.h pieceMesh.
static int edGetMover(const uint8_t *lvl,size_t length,int index,int city,EdMover *out){
    (void)city;
    if(!out || !lvl || index<0 || index>=255 || length<0x34 || length>UINT32_MAX)return 0;
    size_t world=edMoverWord(lvl+20);
    if(world<24 || (world&3) || world>length-28)return 0;
    size_t base=world+28,section[5];
    for(int i=0;i<5;i++){
        size_t off=edMoverWord(lvl+world+8+4*i);
        if((off&3) || off>length-base || (i && off<section[i-1]))return 0;
        section[i]=off;
    }
    if(section[1]-section[0]<24 || section[2]==section[1] ||
       (section[2]-section[1])%8 || section[3]-section[2]<512)return 0;
    size_t states=base+section[4],limit=section[0];
    const uint8_t *data=lvl+base;
    size_t head=0;
    int count=0;
    for(;;count++){
        if(length-states<4)return 0;
        uint32_t state=edMoverWord(lvl+states);
        if(!state)break;
        if(count==255)return 0;
        if(count==index){
            head=4*(state>>15);
            if(head<20 || head>=limit)return 0;
        }
        states+=4;
    }
    if(!head)return 0;
    // Do not edit aliased heads or let pieces run into another header.
    for(int i=0;i<count;i++){
        if(i==index)continue;
        size_t other=4*(edMoverWord(lvl+states-4*(count-i))>>15);
        if(!other)continue;
        if(other>=head){
            if(other-head<24)return 0;
            if(other-20<limit)limit=other-20;
        }else if(head-other<24)return 0;
    }
    const uint8_t *h=data+head;
    uint32_t word=edMoverWord(h);
    unsigned frames=word>>21,end=(word>>11)&1023,delay=word&2047;
    if(!frames || (end && (end<=5 || end>head/4)))return 0;
    size_t pieces=edMoverHalf(h-4);
    if(pieces<8 || (pieces&3) || pieces>limit-head)return 0;
    for(size_t i=4;i<pieces;i+=4){
        if(!!(edMoverWord(h+i)&0x8000)!=(i+4==pieces))return 0;
    }
    if(!edMoverPieces(h+pieces,limit-head-pieces,frames))return 0;
    int centre[3];
    for(int i=0;i<3;i++){
        int a=edMoverSigned(h-16+4*i),b=edMoverSigned(h-14+4*i);
        if(a>b)return 0;
        centre[i]=(a+b)/2;
    }
    *out=(EdMover){index+1,centre[0],centre[1],centre[2],(int)frames,
                   (int)delay,delay>3 && !end,(uint32_t)(base+head)};
    return 1;
}

// Raw AT_END threshold, not time spent open. move_mover starts waiting
// at frames and resets to frames on each call. Modes 0..3 are reserved.
static int edSetDelay(uint8_t *lvl,size_t length,int index,int city,int delay){
    EdMover m;
    if(delay<4 || delay>2047 || !edGetMover(lvl,length,index,city,&m) || !m.mutableDelay)return 0;
    uint8_t *p=lvl+m.head;
    p[0]=(uint8_t)delay;
    p[1]=(uint8_t)((p[1]&0xf8)|(delay>>8));
    return 1;
}
#endif
