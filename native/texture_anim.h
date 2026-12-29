#ifndef WORLD_TEXTURE_ANIM_H
#define WORLD_TEXTURE_ANIM_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    unsigned target, source; /* zero-based tile indices; source is the current frame */
    unsigned first, frames, speed;
    int changed;
} WorldAnimation;

typedef struct {
    uint32_t previous, often, seldom;
    unsigned count;
    WorldAnimation tiles[128]; /* largest supplied level has 47 */
} WorldAnimations;

/* Count complete near descriptors at stride 24. The last far descriptor
   in original levels straddles the start of the face-kind table. */
static inline unsigned worldAnimationTextureCount(size_t bytes){
    return bytes>4096u*24u ? 0 : (unsigned)(bytes/24 + (bytes%24>=12));
}

/* hand1.c:3445. Read backwards to the zero speed (only two bytes
   required). Custom geometry may end here without any animation table.
   Reject the whole list on error, leaving a safe, static map. */
static int worldAnimationsInit(WorldAnimations *a,const unsigned char *world,
                               size_t bytes,unsigned textures){
    a->previous=a->often=a->seldom=a->count=0;
    if(!world || !textures || textures>4096) return 0;
    unsigned n=0;
    while(bytes>=2){
        unsigned speed=world[bytes-2] | (unsigned)world[bytes-1]<<8;
        if(!speed){
            a->count=n;
            return (int)n;
        }
        if(bytes<6 || n>=sizeof a->tiles/sizeof a->tiles[0]) return 0;
        bytes-=6;
        const unsigned char *p=world+bytes;
        unsigned frames=p[0], target=p[1] | (p[2]&15u)<<8;
        unsigned first=(p[2]>>4) | (unsigned)p[3]<<4;
        if(frames<2 || target>=textures || first+frames>textures ||
           (target>=first && target<first+frames)) return 0;
        /* Sources must stay immutable, and each target has one writer. */
        for(unsigned i=0;i<n;i++){
            const WorldAnimation *t=&a->tiles[i];
            if(target==t->target || (target>=t->first && target<t->first+t->frames) ||
               (t->target>=first && t->target<first+frames)) return 0;
        }
        WorldAnimation *t=&a->tiles[n++];
        t->target=t->source=target;
        t->first=first;
        t->frames=frames;
        t->speed=speed;
        t->changed=0;
    }
    return 0;
}

/* Once per level update, including the first. Use level time, not delta.
   Keep the original 32-bit wrap before extracting the frame number. */
static int worldAnimationsTick(WorldAnimations *a,unsigned time){
    uint32_t passed=(uint32_t)time-a->previous-184u;
    a->previous=time;
    a->often++;
    a->seldom+=2;
    if(passed<0x80000000u){
        a->often++;
        a->seldom+=passed>=75 ? 2 : 1;
    }
    int changes=0;
    for(unsigned i=0;i<a->count;i++){
        WorldAnimation *t=&a->tiles[i];
        unsigned speed=t->speed&0x7fff;
        unsigned period=(t->speed&0x8000) ? t->frames : 2*t->frames-2;
        uint32_t phase=speed<300 ? (uint32_t)speed*time :
                       speed<960 ? a->often<<16 : a->seldom<<17;
        unsigned frame=(phase>>17)%period;
        if(frame>=t->frames) frame=period-frame;
        unsigned source=t->first+frame;
        t->changed=source!=t->source;
        t->source=source;
        changes+=t->changed;
    }
    return changes;
}

#endif
