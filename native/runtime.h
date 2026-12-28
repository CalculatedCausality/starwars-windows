#include "player.h"
#include "shot.h"
#include "talk.h"
#include "menu.h"
int func_80031E2C(void);

// Ordinary host objects for the globals referenced by the recovered C.
static List actors={.size=sizeof(Actor)}, bodies={.size=sizeof(Body)};
List *D_8007A144=&actors,*D_8007A094=&bodies;
static Process enemies,bolts,controls;
Process *D_800B7790=&enemies,*D_800B77F8=&enemies,*D_800B6AF0=&bolts,*D_800B84DC=&controls;
Touch D_800B77C4;
Player D_800B8248,*D_8007A7A8=&D_800B8248;
PlayerFunc D_8007A7AC[14],STATE_STAND[6],STATE_SWIM[10],STATE_SLIDE[9],STATE_SABRE_ATTACK[8],
    STATE_PANAKA_ATTACK[8],STATE_PUSH_BLOCK[11],STATE_JUMP[11],STATE_JEDI_JUMP[11],
    STATE_FALL[11],STATE_HANG[11],STATE_SIDLE[7],STATE_FIXED_JUMP[12],STATE_DEATH[14],STATE_TRIPOD_GUN[12];
PlayerAnims D_8007A1C8;
SVec D_8007A238,D_8007A240,D_8007A248,D_8007A250;
s32 D_8007788C,D_80077890,D_80077894,D_80077898,D_8007789C[28],D_8007790C;
s32 D_8007A6F8[4],D_8007AC48,D_80086374,D_800B6AC8,D_800B6AD0=FAR_AWAY,D_800B6AE4;
s16 D_8008897C,D_80088A10,D_80088A0C;
s32 D_800B6F90,D_800B6F98[10][3],D_800B8614,D_800B8624,D_800B8894,D_800B897C[16][77];
u8 D_800B7D12[6];
char *D_8007A708[]={"obiwan.baf","quigon.baf","panaka.baf","queen.baf"};
static int stickX,stickY;
int func_80010BAC(int axis){return axis==1?stickX:stickY;}
void *func_8001F9CC(int unused,const char *name){
    for(int i=0;i<D_8009A9A0->unk18;i++){
        BodyKind *k=D_8009A9A0->unk1C[i];
        if(!strcmp(k->name,name))return k;
    }
    fprintf(stderr,"Missing player model: %s\n",name);exit(1);
}
void func_80029980(int n,int flags,SVec *offset,SVec *turn){}
void func_8002D470(int list){}
int func_800573FC(void){return -1;}
u32 D_80057734;
s32 D_80086364,D_8008635C;
static Viewer camera;
Viewer *D_8007A08C=&camera;
Options D_80077B34;
Talk D_800B84F4;
typedef struct {s32 health,force,weapon,first,ammo[13];u8 items[8];} NativeStatus;
NativeStatus D_800B8630[4],*D_800B2F10;
PlayerWeapon D_8007A258[12];
static PlayerAnims stances[6];
ShotKind D_80079354[41];
typedef int (*ShotAction)(Shot *,int);
int func_800256DC(Shot*,int),func_8002585C(Shot*,int),func_80025B2C(Shot*,int),
    func_80026074(Shot*,int),func_80026358(Shot*,int),func_800265E0(Shot*,int),
    func_800266F0(Shot*,int),func_80026FA4(Shot*,int);
static ShotAction shotAction(u32 eu){
    if(!eu)return NULL;
    switch(eu-0x30){
    case 0x800256DC:return func_800256DC;
    case 0x8002585C:return func_8002585C;
    case 0x80025B2C:return func_80025B2C;
    case 0x80026074:return func_80026074;
    case 0x80026358:return func_80026358;
    case 0x800265E0:return func_800265E0;
    case 0x800266F0:return func_800266F0;
    case 0x80026FA4:return func_80026FA4;
    // Draw-only callbacks.
    case 0x800256A4:case 0x80026498:case 0x80026B38:case 0x80026D84:
    case 0x8002788C:case 0x80027AC0:return NULL;
    default:fprintf(stderr,"Unknown shot callback %08x\n",eu);exit(1);
    }
}
Shot *D_800B6DDC;
SVec D_80079EDC[6],D_800B6B7C,D_800B6B84,D_800B6B8C,D_800B7810,nativeNormal,nativeContact;
s32 D_8007A378[28][8],D_8007AC4C[21][12],D_800792FC[16][2];
FirstWeapon D_8007A748[4];
s32 D_8007A718[4],D_8007A728[4],D_8007A738[4],D_8007A788[4],D_8007A798[4],D_8007AB2C[12];
s32 D_8007774C,D_8007A148,D_8007A1B8,D_8007A1C0,D_8007A1C4,D_8007AAD0,D_80086814;
Body *D_8007A1BC;
char D_800801D4[]="obiwan.baf",D_800801E0[]="quigon.baf",D_800801EC[]="quiweap.baf",
     D_800801F8[]="panaka.baf",D_80080204[]="queen.baf";
s32 D_800B6AD4,D_800B6AD8=2,D_800B6AE8,D_800B6B74,D_800B6B94,D_800B7780,D_800B77F0;
s16 D_800B77FC;
s32 D_800B7800,D_800B7804,D_800B780C,D_800B7818,D_800B7824,D_800B81F0,D_800B81F4;
Actor *D_800B781C,*D_800B7820;
u8 D_800B7D0C[1250];
s32 D_800B81F8[4],D_800B8214[4],D_800B8224[4],D_800B8208,D_800B820C,D_800B8210,D_800B8234;
struct {s32 who,around;SVec at;} D_800B84E0;
s32 D_800B84F8,D_800B8608,D_800B860C,D_800B8610,D_800B8618,D_800B8620,D_800B8760;
s32 D_800B88A0[39],D_800B88B0,D_800B88C4,D_800B8938=4,D_800BBCC0;

// Read just the EU data records. File pointers are discarded; CPU code
// is never loaded. The EU strike, hit and jump tables are 44 bytes later.
static void table(FILE *exe,long offset,void *out,size_t n){
    CHECK(!fseek(exe,offset,SEEK_SET) && fread(out,1,n,exe)==n);
}
#define PLAYER(id) extern void func_800##id(void);
#include "player-functions.inc"
#undef PLAYER
static PlayerFunc playerFunction(u32 address){
    if(address<=2)return (PlayerFunc)address;
    switch(address){
#define PLAYER(id) case 0x800##id:return func_800##id;
#include "player-functions.inc"
#undef PLAYER
    default:fprintf(stderr,"Unknown player callback %08x\n",address);exit(1);
    }
}
static void stateTable(FILE *exe,long at,PlayerFunc *dest,int count){
    for(int i=0;i<count;i++){
        u32 value;
        table(exe,at+44-0xf800+4*i,&value,4);
        dest[i]=playerFunction(value>2?value-0x30:value);
    }
    CHECK(dest[count-1]==USUAL_ALL);
}
static void loadTables(void){
    FILE *exe=fopen("disc/SLES_020.34","rb");
    CHECK(exe);
#define GET(at,dest) table(exe,(at)-0xf800,dest,sizeof(dest))
    GET(0x7a3a4,D_8007A378);
    GET(0x7ac78,D_8007AC4C);
    GET(0x7a7c4,D_8007A798);
    GET(0x7a1f4,stances);
    D_8007A1C8=stances[0];
    GET(0x7a724,D_8007A6F8);
    GET(0x7a7b4,D_8007A788);
#define STATE(at) stateTable(exe,0x##at,D_800##at,sizeof(D_800##at)/sizeof(PlayerFunc))
    STATE(7A7AC);STATE(7A7E4);STATE(7A7FC);STATE(7A824);STATE(7A848);
    STATE(7A868);STATE(7A888);STATE(7A8B4);STATE(7A8E0);STATE(7A90C);
    STATE(7A938);STATE(7A964);STATE(7A980);STATE(7A9B0);STATE(7A9E8);
#undef STATE
    GET(0x7ab58,D_8007AB2C);
    GET(0x7a774,D_8007A748);
    GET(0x7a284,D_8007A258);
    GET(0x79380,D_80079354);
    GET(0x79f08,D_80079EDC);
#undef GET
    fclose(exe);
    CHECK(D_8007A378[6][0]==71 && D_8007A798[0]==2048 && D_80079354[1].how==45);
    for(int i=0;i<12;i++){
        unsigned delta=(u32)D_8007A258[i].anims-0x8007a1f4;
        CHECK(delta<sizeof stances && delta%sizeof(PlayerAnims)==0);
        D_8007A258[i].anims=&stances[delta/sizeof(PlayerAnims)];
    }
    for(int i=0;i<41;i++){
        D_80079354[i].act=shotAction((u32)D_80079354[i].act);
        D_80079354[i].model=NULL;
    }
    D_800B88A0[38]=D_800B8938;
}

void func_8008470C(void *p,int c,int n){memset(p,c,n);}
static unsigned fired;
void *func_80011CB4(int bytes){
    fired++;
    void *p=calloc(1,bytes);
    CHECK(p);
    return p;
}
void func_80011DC4(void *p){free(p);}
// A stable address per live list member. Unlinking while iterating is safe.
void *func_8004E498(List *l){
    ListNode *n=calloc(1,sizeof(*n)+l->size);
    CHECK(n);
    n->next=l->first;l->first=n;l->count++;
    return n+1;
}
void *func_8004E4F8(List *l){l->at=l->first;return l->at?l->at+1:NULL;}
void *func_8004E50C(List *l){
    ListNode *n=l->at;
    l->at=n?n->next:l->first;
    return n?n+1:NULL;
}
List *func_8004E44C(List *l,List *copy){*copy=*l;return copy;}
void func_8004E424(List *copy){CHECK(copy!=&actors && copy!=&bodies);}
void func_8004E53C(List *l,void *p){
    for(ListNode **link=&l->first;*link;link=&(*link)->next){
        ListNode *n=*link;
        if(n+1!=p)continue;
        if(n==l->at)l->at=n->next;
        *link=n->next;
        free(n);l->count--;return;
    }
    CHECK(0);
}
Skeleton *func_80030400(Body *b){
    Skeleton *s=calloc(1,sizeof *s);
    CHECK(s);
    s->body=b;s->anim=calloc(1,sizeof(AnimState));CHECK(s->anim);
    s->anim->skeleton=s;
    return s;
}
int func_80030474(Skeleton *s,Model *model){
    int n=model->boneCount;
    CHECK(n>0 && n<256);
    s->model=(u32)model;
    s->bones=calloc(n,sizeof(Matrix));s->unkC=calloc(n,sizeof(SVec));
    CHECK(s->bones && s->unkC);
    return 1;
}
void func_8003054C(Skeleton *s){
    if(s){free(s->bones);free(s->unkC);free(s->anim);free(s);}
}
int SquareRoot0(int n){return sqrt((unsigned)n);}
int ratan2(int y,int x){return (int)lround(atan2(y,x)*651.8986469);}
int func_80084ADC(int angle){return lround(sin(angle/651.8986469)*4096);}
int func_80084AD8(int angle){return lround(cos(angle/651.8986469)*4096);}
int func_800847F8(s16 *a,s16 *b){
    int sum=0;
    for(int i=0;i<3;i++)sum+=(a[i]-b[i])*(a[i]-b[i]);
    return sum>>12;
}
int func_8006031C(int x,int y,int z,SVec *v){
    double n=sqrt((double)x*x+(double)y*y+(double)z*z);
    if(v)*v=n?(SVec){x*4096/n,y*4096/n,z*4096/n}:(SVec){0,0,4096};
    return n;
}
void func_80058E78(SVec *out,SVec *a,Matrix *m){
    int x=a->x,y=a->y,z=a->z;
    s16 *p=&out->x;
    for(int i=0;i<3;i++)p[i]=(m->m[0][i]*x+m->m[1][i]*y+m->m[2][i]*z)>>12;
}
void func_80058E88(SVec *out,SVec *a,Matrix *m){
    func_80058E78(out,a,m);
    out->x+=m->t[0];out->y+=m->t[1];out->z+=m->t[2];
}
void func_800849AC(SVec *v,Matrix *m){
    m->m[1][0]=v->x;m->m[1][1]=v->y;m->m[1][2]=v->z;
}
int func_80035048(void),func_80043600(void),func_80024918(void);
void func_8004703C(void),func_800471FC(void);
static void enemyTouch(void){func_80035048();}
static void playerTouch(void){func_80043600();}
static void shotTouch(void){func_80024918();}
void *nativeFunction(u32 address){
    switch(address){
    case 0x80035048:return enemyTouch;
    case 0x80024918:return shotTouch;
    case 0x80043600:return playerTouch;
    case 0x8004703C:return func_8004703C;
    case 0x800471FC:return func_800471FC;
    default:return playerFunction(address);
    }
}
// Host integration still missing: audio, vibration, decorative effects,
// scripted camera cuts, moving surfaces and crates. No console back end.
void func_80010BEC(int n){}
void func_8001185C(int n){}
void func_8001337C(int n){}
void func_80013408(int n){}
void func_800144E0(int n,int *over){if(over)*over=-1;}
void func_8001ECA8(int n){}
SVec D_80079288,D_800B6B9C[4][9];
s32 D_8007A058[9],D_8007A07C,D_800B6CBC[2][36];
u8 D_80078A64[88],D_80078ABC[88],D_80078B14[88];
void func_8001FD00(int lists,SVec *at,int gravity,int width,int aging,int blend,int streak,u32 color,u32 end,int life){}
SVec *func_80021188(SVec *p,SVec *v,void *kind,int how){return NULL;}
void func_8002135C(SVec *p){}
int func_800217C4(Body *a,Body *b,u32 c,u32 d,u32 e,u32 f,int life){return -1;}
SVec *func_80023070(int i){return NULL;}
int func_8001ED1C(int n){return 0;}
void func_800201C4(SVec *v,int a,int b,int c,int d){}
int func_8002138C(Body *b){return 0;}
void func_800213E8(Body *b){}
void func_800214FC(Body *b){}
void func_800218DC(int n){}
int func_80021C70(Body *b,void *owner){return -1;}
void func_800220AC(int n,int a,int b,int c,int d){}
void func_80022108(int n,int a){}
void func_80022174(int n,int a){}
void func_80022194(int n){}
int func_800230B0(int k,SVec *at,u32 a,u32 b,int c,int d,int e,int f,SVec *v,SVec *w,void *fn){return -1;}
void func_80028238(int c,SVec *v){}
void func_80028E78(FaceHit *f,SVec *at,int a,int t){}
void func_8002995C(int n){}
void func_80029974(void){}
void func_8002D400(FaceHit *f){}
void func_8002DFB0(int n,s16 *owner,SVec *v){}
void func_8002E3C8(int n){}
void func_8002E49C(int a,int b){}
int func_8002E4F0(int a,int b,s16 *p,s16 *q,int c){return -1;}
void func_8002ECE8(int a,int b){}
void func_8002EE50(int a,int b){}
int func_8002EEC4(int n){return 0;}
void func_8002F340(Skeleton *s){s->hidden=-1;}
void func_8004EB80(int n,int x,int y,int z,int what){}
int func_8004ECE8(int n,SVec *v,int what){return -1;}
void func_8004ED1C(SVec *v,int what){}
void func_8004FCE8(int a,int b,Body *p){}
void func_80050644(Actor *a){}
void func_80050814(Actor *a){}
void func_80054CF4(int n,int on){}
void func_800578F0(SVec *p,FaceHit *f,u32 light){}
int func_8005F838(SVec *p){return FAR_AWAY;}
