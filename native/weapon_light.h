// body.c addWorldLight and hand1.c applyWorldCellLights. Keep gameplay
// coordinates signed and store the light sources separately from the LVL.
typedef struct {
    int x,y,z,bright,fade;
    unsigned rgb;
} WeaponLight;
typedef struct {
    unsigned next,base,restore;
    short x,y,z; // authored corner, in units of 256
} LightVertex;
static struct {
    unsigned char falloff[64];
    WeaponLight *source;
    unsigned count,room;
    LightVertex *vertex;
    unsigned capacity,head[256][256],changed;
    int enabled;
} weaponLight;

// Rebuild with the static mesh, including after a switch replaces a block.
// Indices are one-based so reallocating the mesh cannot invalidate links.
static void resetLightMap(int enabled){
    CHECK(!weaponLight.changed);
    weaponLight.enabled=enabled;
    if(enabled)memset(weaponLight.head,0,sizeof weaponLight.head);
    else weaponLight.count=0;
}
static void lightVertex(unsigned i,unsigned capacity,int x,int y,int z,unsigned base){
    if(base==0xffffffffu)return; // includes unmodulated textures
    if(capacity>weaponLight.capacity){
        CHECK(capacity<=UINT32_MAX/sizeof(LightVertex));
        weaponLight.vertex=realloc(weaponLight.vertex,capacity*sizeof(LightVertex));
        CHECK(weaponLight.vertex);
        weaponLight.capacity=capacity;
    }
    unsigned *head=&weaponLight.head[y&255][x&255];
    weaponLight.vertex[i]=(LightVertex){*head,base,0,x,y,z};
    *head=i+1;
}
void addWorldLight(SVec *at,unsigned rgb,int bright,int time){
    if(!weaponLight.enabled || bright<=0)return;
    if(weaponLight.count==weaponLight.room){
        CHECK(weaponLight.room<=UINT32_MAX/(2*sizeof(WeaponLight)));
        unsigned n=weaponLight.room?weaponLight.room*2:32;
        weaponLight.source=realloc(weaponLight.source,n*sizeof(WeaponLight));
        CHECK(weaponLight.source);
        weaponLight.room=n;
    }
    int fade=time>0?bright*50/time:0;
    weaponLight.source[weaponLight.count++]=(WeaponLight){
        at->x,at->y,at->z,bright,fade>0?fade:bright,rgb
    };
}
// A simulation tick owns the lifetime, even during replay without a draw.
static void fadeWeaponLights(void){
    unsigned alive=0;
    for(unsigned i=0;i<weaponLight.count;i++){
        WeaponLight light=weaponLight.source[i];
        light.bright-=light.fade;
        if(light.bright>10)weaponLight.source[alive++]=light;
    }
    weaponLight.count=alive;
}
static void applyWeaponLights(unsigned *colors){
    CHECK(!weaponLight.changed);
    for(unsigned n=0;n<weaponLight.count;n++){
        WeaponLight s=weaponLight.source[n];
        int red=((s.rgb>>16)&248)*s.bright>>8;
        int green=((s.rgb>>8)&248)*s.bright>>8;
        int blue=(s.rgb&248)*s.bright>>8;
        for(int y=(s.y>>8)-1;y<=(s.y>>8)+2;y++)
        for(int x=(s.x>>8)-1;x<=(s.x>>8)+2;x++){
            int dx=x*256-1-s.x,dy=y*256-1-s.y;
            int xy=(dx*dx>>12)+(dy*dy>>12);
            if(xy>=64)continue;
            for(unsigned j=weaponLight.head[y&255][x&255];j;){
                unsigned i=j-1;
                LightVertex *v=weaponLight.vertex+i;
                j=v->next;
                if(v->x!=x || v->y!=y)continue; // opposite edges can share a bucket
                int dz=v->z*256-1-s.z;
                if(dz<=-512 || dz>=512)continue;
                int d=xy+(dz*dz>>12);
                if(d>=64)continue;
                unsigned f=weaponLight.falloff[d],c=colors[i];
                // worldColors already doubled the disc's modulation channels.
                unsigned r=(c&255)+((red*f>>10)&~3u);
                unsigned g=((c>>8)&255)+((green*f>>10)&~3u);
                unsigned b=((c>>16)&255)+((blue*f>>10)&~3u);
                unsigned lit=(c&0xff000000u)|(r>255?255:r)|
                             (g>255?255:g)<<8|(b>255?255:b)<<16;
                if(lit==c)continue;
                if(c==v->base){
                    v->restore=weaponLight.changed;
                    weaponLight.changed=i+1;
                }
                colors[i]=lit;
            }
        }
    }
}
static void restoreWeaponLights(unsigned *colors){
    while(weaponLight.changed){
        unsigned i=weaponLight.changed-1;
        colors[i]=weaponLight.vertex[i].base;
        weaponLight.changed=weaponLight.vertex[i].restore;
    }
}
static void freeWeaponLights(void){
    free(weaponLight.vertex);
    free(weaponLight.source);
}
