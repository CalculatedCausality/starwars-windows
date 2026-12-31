#pragma once

// Shared with the editor's bounded sampler. One turn spans 256 key units.
static inline s32 interpolateBonePosition(s32 from,s32 to,s32 part){
    return from+(((to-from)*part)>>12);
}

static inline s32 interpolateBoneAngle(s32 from,s32 to,s32 part){
    s32 delta=(to-from)*16;
    if(delta>2048)delta-=4096;
    if(delta<-2048)delta+=4096;
    return from*16+((delta*part)>>12);
}
