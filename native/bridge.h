#include "game.h"
#undef ADDR24
#define ADDR24(p) ((void*)(p))
#undef FN
void *nativeFunction(u32 address);
#include "ids.h"
#define FN(name) nativeFunction(ID_##name)
#undef OR_RAM
#define OR_RAM(p) (p)
extern SVec nativeNormal,nativeContact;
#undef SCRATCH
#define SCRATCH(n) ((void*)((n)==0x130?&nativeNormal:(n)==0x138?&nativeContact:NULL))
