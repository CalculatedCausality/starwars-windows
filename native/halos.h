// effects.c 80021C70..80022194. Body.halo is a signed 16-bit handle.
// Only live bodies occupy slots. Repeated pickups refresh the same slot.
typedef struct {
    Body *body;
    Actor *owner;
    int health,time,size,mode;
    u32 color;
} NativeHalo;
static NativeHalo *halos;
static int haloCapacity;
static NativeHalo *haloAt(int i){
    return i>=0 && i<haloCapacity && halos[i].body?halos+i:NULL;
}
int func_80021C70(Body *b,void *owner){
    if(!b)return -1;
    int i=0;
    while(i<haloCapacity && halos[i].body && halos[i].body!=b)i++;
    if(i==haloCapacity){
        if(i>INT16_MAX)return -1;
        haloCapacity=i?2*i:16;
        halos=realloc(halos,haloCapacity*sizeof *halos);
        CHECK(halos);
        memset(halos+i,0,(haloCapacity-i)*sizeof *halos);
    }
    Actor *a=owner;
    halos[i]=(NativeHalo){b,a,a?max(1,a->health):1,0,37,1,0x30180c};
    return i;
}
void func_800220AC(int i,int r,int g,int b,int unused){
    NativeHalo *h=haloAt(i);
    if(h)h->color=(r&255)|((g&255)<<8)|((b&255)<<16);
}
void func_80022108(int i,int size){
    NativeHalo *h=haloAt(i);
    if(h)h->size=size>>3;
}
void func_80022174(int i,int mode){
    NativeHalo *h=haloAt(i);
    if(h)h->mode=mode; // SPECIAL 4 stores this; 80021D10 does not test it.
}
void func_80022194(int i){
    NativeHalo *h=haloAt(i);
    if(!h)return;
    if(h->body->halo==i)h->body->halo=-1;
    *h=(NativeHalo){0};
}
static void tickHalos(void){
    for(int i=0;i<haloCapacity;i++){
        NativeHalo *h=halos+i;
        if(h->body && h->time<1024)h->time+=256;
    }
}
