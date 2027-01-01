// Host fixture for drill_host.test.mjs. Read the real routes and donor
// parts. The floor is flat; actor collision cylinders stand in for gameplay.
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <strings.h>
#include <string.h>
#include <time.h>
#define max(a,b) ((a)>(b)?(a):(b))
#define min(a,b) ((a)<(b)?(a):(b))
#define _stricmp strcasecmp
#define BODY_BALL NULL
#define FACE_GROUND(x) ((x)&15)
enum {FACE_NO_STAND=16,FACE_NO_WAY=32,FACE_WATER=64,FACE_WATER_END=128,FACE_MOVES=256,
      FACE_BELT=512,FACE_BUTTON=1024,FACE_SLIDES=2048,FACE_CRATE=4096};
enum {DR_RIFLE,DR_ROLLER,DR_VULTURE,DR_TYPES,DR_LIMIT=4096};
enum {DR_ASSAULT_BANK,DR_FEDSHIP_BANK,DR_BANKS};
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t u8;
typedef struct {short x,y,z,pad;} SVec;
typedef struct {float x,y,z;} Vec;
typedef struct {u32 flags;} Face;
typedef struct {Vec a,u,v,n;struct {Face *kind;} contact;} Surface;
typedef struct {unsigned count,fixed,items[1];} Bucket;
typedef struct {u32 points;u16 firstFace;u8 faces,quads;SVec center;u32 tail[2];} ModelPart;
typedef struct {int unk0;ModelPart *parts;} Model;
typedef struct {char name[36];Model model;} BodyKind;
typedef struct {int what,wayCount;SVec *way;} Spawn;
typedef struct {int spawnCount,kindCount;Spawn **spawns;BodyKind **kinds;u32 *modelFaces;} Level;
typedef struct {SVec at;int around;} Player;
typedef struct {int radius,height,x,y,z;BodyKind *kind;} Body;
typedef struct ListNode {struct ListNode *next;} ListNode;
static struct {ListNode *first;int count;} bodies;
static struct {ListNode node;Body b;} nodes[8192];
static Player player={{-5400,-10240,-24576}},*D_8007A7A8=&player;
static Level map,*D_8009A9A0=&map;
static int battlefield=1,deltaZ=77,cameraDistance=600;
static Bucket grid[128][128];
static Face floorFace;
static Surface surfaces[1]={{{0,0,-24576},{0},{0},{0,0,1},{&floorFace}}};
static int cell(float x){return (int)fmaxf(0,fminf(127,floorf(x/512)+64));}
static int queryCell(int x){return x< -32768?0:x>32767?127:(x+32768)>>9;}
static int isPointInsideFaceXY(SVec *p,Surface *s){deltaZ=s->a.z-p->z;return 1;}
static Vec addScaled(Vec a,Vec b,float f){return (Vec){a.x+b.x*f,a.y+b.y*f,a.z+b.z*f};}
#include "native/heading.h"
#include "drill_sites.h"
#include "drill_material_filter.h"

static u32 word(const u8 *p){u32 x;memcpy(&x,p,4);return x;}
// Capture the exact RGBA uploads from the production decoder, including
// the full unfiltered bank for comparison with each selected model.
typedef struct {unsigned id,width,height;void *triangles;} Material;
enum {GL_NO_ERROR,GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_TEXTURE_MAG_FILTER,GL_LINEAR,
      GL_RGBA,GL_UNSIGNED_BYTE};
static unsigned nextId,bound,live;
static u8 *pixels[4096];
static void glGenTextures(int n,unsigned *id){
    assert(n==1 && nextId<4095);*id=++nextId;live++;
}
static int glGetError(void){return GL_NO_ERROR;}
static void glBindTexture(int target,unsigned id){bound=id;}
static void glTexParameteri(int target,int param,int value){}
static void glTexImage2D(int target,int level,int format,int w,int h,int border,int type,int size,u8 *src){
    assert(bound && !pixels[bound]);
    pixels[bound]=malloc(w*h*4);
    memcpy(pixels[bound],src,w*h*4);
}
static void glDeleteTextures(int n,unsigned *id){
    assert(n==1 && pixels[*id]);free(pixels[*id]);pixels[*id]=NULL;live--;
}
#include "material_decoder.h"
typedef struct {void *data;unsigned bytes;Material *table;unsigned count;} ModelBank;
static ModelBank drillBanks[DR_BANKS];
#define glPushAttrib(mask) ((void)0)
#define glPopAttrib() ((void)0)
#include "drill_decode.h"

static u8 *readData(const char *path,unsigned *size){
    FILE *f=fopen(path,"rb");assert(f);
    fseek(f,0,SEEK_END);*size=ftell(f);rewind(f);
    u8 *p=malloc(*size);assert(p && fread(p,1,*size,f)==*size);
    fclose(f);return p;
}
static void materials(unsigned id,const char *lvl,const char *vrm){
    unsigned n,m;
    u8 *data=readData(lvl,&n),*textures=readData(vrm,&m),used[8192]={0};
    unsigned count=word(textures)/8;
    Level l={.kindCount=word(data+24),.modelFaces=(u32*)(data+word(data+4))};
    l.kinds=calloc(l.kindCount,sizeof *l.kinds);
    for(int i=0;i<l.kindCount;i++){
        u8 *k=data+word(data+word(data+28)+4*i);
        BodyKind *kind=l.kinds[i]=calloc(1,sizeof *kind);
        memcpy(kind->name,k,36);
        kind->model=(Model){word(k+64),(ModelPart*)(data+word(k+68))};
    }
    memcpy(data,&l,sizeof l);
    Material *all=NULL;
    unsigned total;
    assert(decodeMaterials(textures,m,&all,&total,NULL) && total==count);
    ModelBank *bank=drillBanks+id;
    bank->data=data;bank->bytes=n;
    for(int kind=DR_VULTURE;kind>=DR_RIFLE;kind--){
        if(drillBankId(kind)!=id)continue;
        assert(drillMaterials((Level*)data,n,kind,count,used));
        Material *prior=bank->table;
        assert(drillDecode(bank,kind,textures,m) && bank->count==count);
        assert(!prior || prior==bank->table);
        unsigned uploads=nextId;
        assert(drillDecode(bank,kind,textures,m) && nextId==uploads);
        for(unsigned i=0;i<count;i++){
            unsigned texture=bank->table[i].id;
            assert(!!texture==!!used[i]);
            if(texture)assert(!memcmp(pixels[all[i].id],pixels[texture],all[i].width*all[i].height*4));
        }
    }
    unsigned largest=0,selected=0;
    for(unsigned i=0;i<count;i++){
        unsigned bytes=all[i].width*all[i].height*4;
        if(bytes>largest)largest=bytes;
        if(used[i] && bytes>selected)selected=bytes;
    }
    assert(largest==(id?16384:8192) && selected==(id?8192:4096));
    freeMaterialData(all,total);
    drillModelsFree();drillModelsFree();
    assert(!live && !bank->table && !bank->data);
    for(unsigned i=0;i<count;i++)if(used[i])printf("%u ",i);
    puts("");
    for(int i=0;i<l.kindCount;i++)free(l.kinds[i]);
    free(l.kinds);free(textures);
}
static void obstacle(SVec at,int r){
    int i=bodies.count++;
    assert(i<8192);
    nodes[i].node.next=bodies.first;bodies.first=&nodes[i].node;
    nodes[i].b=(Body){r,240,at.x,at.y,at.z};
}
int main(int argc,char **argv){
    assert(argc==6);
    materials(0,argv[1],argv[2]);materials(1,argv[3],argv[4]);
    unsigned bytes;
    u8 *data=readData(argv[5],&bytes);
    map.spawnCount=word(data+332);
    map.spawns=calloc(map.spawnCount,sizeof *map.spawns);
    for(int i=0;i<map.spawnCount;i++){
        u8 *p=data+word(data+word(data+336)+i*4);
        Spawn *s=map.spawns[i]=calloc(1,sizeof *s);
        s->wayCount=*(short*)(p+98);s->way=(SVec*)(p+100);
        obstacle(*(SVec*)(p+68),i==17?1900:55);
    }
    for(int y=32;y<56;y++)for(int x=42;x<74;x++)grid[y][x]=(Bucket){1,1,{0}};
    for(int mode=0;mode<3;mode++){
        int want=mode==0?512:mode==1?2048:4096;
        int heavy=min(want,2048);
        bodies.count=map.spawnCount;bodies.first=&nodes[bodies.count-1].node;
        int added=0;
        clock_t start=clock();
        for(int kind=2;kind>=0;kind--){
            DrillSite sites[4096];
            int n=drillSites(sites,kind==2?heavy/8:kind?heavy/4:want-added,kind,0,1234+kind,want>=2048);
            for(int j=0;j<n;j++){
                SVec a=sites[j].at;
                obstacle(a,kind==2?168:kind?105:55);
                printf("%d %d %d %d %d %d\n",kind,a.x,a.y,a.z,sites[j].angle,sites[j].group);
            }
            added+=n;
        }
        assert(deltaZ==77 && added==want);
        fprintf(stderr,"%d placement %.2f ms\n",added,1e3*(clock()-start)/CLOCKS_PER_SEC);
    }
    for(int i=0;i<map.spawnCount;i++)free(map.spawns[i]);
    free(map.spawns);free(data);
    return 0;
}
