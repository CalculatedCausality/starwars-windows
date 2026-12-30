#ifndef ED_VALIDATE_MIS_H
#define ED_VALIDATE_MIS_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../items.h"
#include "../mission_log.h"

/* Read the unrelocated LVL. All offsets below come from Level, Spawn and
   relocateWorldSections. Check the range before forming a pointer. */
static uint32_t edMisWord(const uint8_t *p){
    return p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}

static int edMisMaterial(const uint8_t *lvl,size_t size,int id){
    size_t w=edMisWord(lvl+0x14);
    if(w>size || size-w<28)return 0;
    size_t tex=edMisWord(lvl+w+8),kinds=edMisWord(lvl+w+12),rows=edMisWord(lvl+w+16);
    size_t base=w+28;
    if(tex>=kinds || kinds>=rows || rows>size-base || (size_t)id>=(rows-kinds)/8)return 0;
    /* viewer.c: polygon() also checks the texture selected by the material. */
    return (edMisWord(lvl+base+kinds+8*(size_t)id+4)&4095)<(kinds-tex)/24;
}

static const uint8_t *edMisSpawn(const uint8_t *lvl,size_t size,int id){
    size_t table=edMisWord(lvl+0x150);
    if(!table || table>size || (size_t)id>=(size-table)/4)return NULL;
    size_t at=edMisWord(lvl+table+4*(size_t)id);
    if(!at || at>size || size-at<0x64)return NULL;
    const uint8_t *s=lvl+at;
    unsigned ways=s[0x62]+256u*s[0x63];
    if(ways>32767 || ways>(size-at-0x64)/8 ||
       edMisWord(lvl+0x20)>INT32_MAX || edMisWord(lvl+0x18)>INT32_MAX ||
       s[0x40]>=edMisWord(lvl+0x20) || s[0x41]>=edMisWord(lvl+0x18))return NULL;
    return s;
}

static int edMisCustom(const char *name){
    if(!strcmp(name,"BATTLE") || !strcmp(name,"BATTLE512") ||
       !strcmp(name,"BATTLE1024") || !strcmp(name,"BATTLE2048"))return 1;
    if(!strcmp(name,"CANYON"))return 2;
    if(!strcmp(name,"RELAY"))return 3;
    if(!strcmp(name,"GEONOSIS"))return 4;
    return 0;
}

/* The editor writes decimal integers, including for native float fields.
   Reject partial conversions, exponents and overflow on both ILP32 and LP64. */
static int edMisNumber(const char *s,int low,int high,int *out){
    int negative=*s=='-';
    if(negative)++s;
    if(!*s)return 0;
    int64_t n=0;
    for(;*s;s++){
        if(*s<'0' || *s>'9')return 0;
        n=n*10+(*s-'0');
        if(n>2147483647)return 0;
    }
    if(negative)n=-n;
    if(n<low || n>high)return 0;
    *out=(int)n;
    return 1;
}

typedef struct {
    char name[24];
    int box[6],visible,crusher,button,rock,shuttle,lock;
    size_t plateLine;
} edMisPiece;

typedef struct {
    char name[24];
    int count,ordered,bounded;
    size_t markedLine;
} edMisGroup;

static int edMisFindPiece(const edMisPiece *pieces,int count,const char *name){
    for(int i=0;i<count;i++)if(!strcmp(pieces[i].name,name))return i;
    return -1;
}

static int edMisFindGroup(const edMisGroup *groups,int count,const char *name){
    for(int i=0;i<count;i++)if(!strcmp(groups[i].name,name))return i;
    return -1;
}

static int edMisTravel(const edMisPiece *p,const int *v){
    for(int i=0;i<3;i++)
        if(p->box[i*2]+v[i]<-32768 || p->box[i*2+1]+v[i]>32767)return 0;
    return 1;
}

/* As in edit_mission.py, a plate identifies its route even if its hold
   time changes. Other routes compare conditions in any order. */
typedef struct {int plate,count,condition[4][5];} edMisRoute;
static int edMisSameRoute(const edMisRoute *a,const edMisRoute *b){
    if(a->plate || b->plate)return a->plate==b->plate;
    if(a->count!=b->count)return 0;
    int used=0;
    for(int i=0;i<a->count;i++){
        int j=0;
        while(j<b->count && ((used&(1<<j)) ||
              memcmp(a->condition[i],b->condition[j],sizeof a->condition[i])))j++;
        if(j==b->count)return 0;
        used|=1<<j;
    }
    return 1;
}

/* Validate one complete script, without changing either input. Preserving
   original records (including say text) is the caller's editing policy. */
static int edValidateMis(const char *text,size_t length,const uint8_t *lvl,size_t lvlSize,
                         int materials,int movers,const char *name,char error[160]){
    size_t line=1,ruleLine=0,pitLine=0;
    error[0]=0;
    if(!length)return 1;
#define ED_MIS_FAIL_AT(where,...) do { \
    int prefix=snprintf(error,160,"Line %zu: ",(size_t)(where)); \
    snprintf(error+prefix,160-(size_t)prefix,__VA_ARGS__); return 0; \
} while(0)
#define ED_MIS_FAIL(...) ED_MIS_FAIL_AT(line,__VA_ARGS__)
    if(!text || !lvl || lvlSize<0x154 || !name)ED_MIS_FAIL("Open a complete level before checking its script.");
    if(movers<0 || movers>254)ED_MIS_FAIL("This level has no room for mission mover states.");
    if(edMisWord(lvl+0x14c)>32768)ED_MIS_FAIL("The level has too many actors for a signed 16-bit ID.");
    int base=(int)edMisWord(lvl+0x14c),map=edMisCustom(name);
    edMisPiece pieces[192]={0};
    uint8_t placed[ITEM_COUNT]={0};
    edMisGroup groups[32]={0};
    edMisRoute route={0},routes[128];
    int np=0,ng=0,nr=0,na=0,ns=0,nroute=0,pickups=0,emitters=0,pits=0,tiles=0;
    int overlay=0,retained=0,escort=0,hasFloor=0,floorZ=0,highestPit=-32769;
    int inActions=0,ending=0,latest=0,nonStart=0,sawRetain=0,closedRule=0;
    for(size_t pos=0;pos<length;line++){
        size_t start=pos;
        while(pos<length && text[pos]!='\n'){
            if(pos-start>=510)ED_MIS_FAIL("Shorten the line to 509 bytes.");
            pos++;
        }
        size_t len=pos-start;
        int newline=pos<length;
        if(newline){
            pos++;
            if(len && text[start+len-1]=='\r')len--;
        }
        if(len>509)ED_MIS_FAIL("Shorten the line to 509 bytes.");
        char buf[510],*t[256];
        int n=0;
        for(size_t i=0;i<len;i++){
            unsigned char c=(unsigned char)text[start+i];
            if((c<32 && c!='\t') || c==127)ED_MIS_FAIL("Remove the control character. Use LF or CRLF between lines.");
            buf[i]=(c==' ' || c=='\t')?0:(char)c;
            if(buf[i] && (!i || !buf[i-1]))t[n++]=buf+i;
        }
        buf[len]=0;
        if(!n)continue;
        int v[12]={0};
#define ED_MIS_IS(i,s) (!strcmp(t[i],s))
#define ED_MIS_COUNT(k) do { if(n!=(k))ED_MIS_FAIL("Expected %d fields including %.23s. Found %d.",(k),t[0],n); } while(0)
#define ED_MIS_NUM(i,lo,hi,dst) do { \
    if(!edMisNumber(t[i],lo,hi,&(dst)))ED_MIS_FAIL("Use a whole number from %d to %d in field %d.",lo,hi,(i)+1); \
} while(0)
#define ED_MIS_COORD(i,count) do { \
    for(int axis=0;axis<(count);axis++)ED_MIS_NUM((i)+axis,-32768,32767,v[axis]); \
} while(0)
        if(ED_MIS_IS(0,"overlay")){
            if(line!=1 || len!=7 || !newline)ED_MIS_FAIL("Put overlay alone on line 1 and end it with a newline.");
            overlay=1;
        }else if(ED_MIS_IS(0,"retain") || ED_MIS_IS(0,"endretain")){
            if(!overlay || !newline || len!=strlen(t[0]) || retained==ED_MIS_IS(0,"retain"))
                ED_MIS_FAIL("Keep the paired retain and endretain lines in the overlay.");
            if(!sawRetain && line!=2)ED_MIS_FAIL("Put the first retain on line 2 for old saves.");
            if(nr && !inActions)ED_MIS_FAIL("Finish the rule before the retain boundary.");
            closedRule=nr!=0;
            sawRetain=1;
            retained=!retained;
        }else if(ED_MIS_IS(0,"when")){
            ED_MIS_COUNT(1);
            if(nr && !inActions)ED_MIS_FAIL_AT(ruleLine,"Add an if condition and a do action to this rule.");
            if(++nr>128)ED_MIS_FAIL("Use at most 128 rules.");
            ruleLine=line;
            route=(edMisRoute){0};
            inActions=ending=latest=nonStart=closedRule=0;
        }else if(ED_MIS_IS(0,"if")){
            if(!nr || inActions || n<2)ED_MIS_FAIL("Put an if condition after when and before any do actions.");
            if(route.count==4)ED_MIS_FAIL("Use at most four conditions per rule.");
            int *c=route.condition[route.count++];
            if(ED_MIS_IS(1,"start")){
                ED_MIS_COUNT(2);
                continue;
            }
            nonStart=1;
            if(ED_MIS_IS(1,"enter")){
                ED_MIS_COUNT(6);
                ED_MIS_COORD(2,4);
                if(v[0]>=v[1] || v[2]>=v[3])ED_MIS_FAIL("Give the entry area a positive width and depth.");
                c[0]=1;
                memcpy(c+1,v,4*sizeof(int));
            }else if(ED_MIS_IS(1,"dead") || ED_MIS_IS(1,"marked")){
                ED_MIS_COUNT(3);
                int g=edMisFindGroup(groups,ng,t[2]);
                if(g<0)ED_MIS_FAIL("Define group %.23s first.",t[2]);
                c[0]=2;c[1]=g;
                if(ED_MIS_IS(1,"marked")){
                    if(!overlay || map!=1 || !groups[g].count)ED_MIS_FAIL("Use marked with a populated group in a BATTLE overlay.");
                    c[0]=3;groups[g].markedLine=line;
                }
            }else if(ED_MIS_IS(1,"stand") || ED_MIS_IS(1,"hold") || ED_MIS_IS(1,"press") || ED_MIS_IS(1,"sequence")){
                int sequence=ED_MIS_IS(1,"sequence"),hold=ED_MIS_IS(1,"hold");
                ED_MIS_COUNT(sequence?5:hold?4:3);
                int p=edMisFindPiece(pieces,np,t[2]);
                if(p<0)ED_MIS_FAIL("Define piece %.23s first.",t[2]);
                c[1]=p;
                if(sequence || ED_MIS_IS(1,"press")){
                    if(!pieces[p].button)ED_MIS_FAIL("Make %.23s a button first.",t[2]);
                    c[0]=4;
                    if(sequence){
                        int q=edMisFindPiece(pieces,np,t[3]);
                        if(q<0 || q==p || !pieces[q].button)ED_MIS_FAIL("Choose two different buttons for the sequence.");
                        c[0]=5;c[2]=q;
                        ED_MIS_NUM(4,1,32767,c[3]);
                    }
                }else{
                    if(route.plate)ED_MIS_FAIL("Use only one stand or hold condition per rule.");
                    if(hold)ED_MIS_NUM(3,1,32767,c[2]);
                    route.plate=p+1;pieces[p].plateLine=line;
                }
            }else ED_MIS_FAIL("Unknown condition: %.23s.",t[1]);
        }else if(ED_MIS_IS(0,"do")){
            if(closedRule || !route.count || n<3)ED_MIS_FAIL("After an if condition, use do followed by a delay and an action.");
            if(ending)ED_MIS_FAIL("Put win or exit last in the rule.");
            if(++na>256)ED_MIS_FAIL("Use at most 256 actions.");
            inActions=1;
            int delay;
            ED_MIS_NUM(1,0,2147483647,delay);
            if(ED_MIS_IS(2,"win") || ED_MIS_IS(2,"exit")){
                int exitMap=ED_MIS_IS(2,"exit");
                ED_MIS_COUNT(exitMap?4:3);
                if(exitMap){
                    int dest=edMisCustom(t[3]);
                    if(!map || !dest || dest==map)ED_MIS_FAIL("Choose a different custom map. All BATTLE sizes share one map.");
                    if(!nonStart)ED_MIS_FAIL("Add a condition other than start before exiting.");
                    if(*t[1]=='-')ED_MIS_FAIL("Remove the minus sign from the exit delay.");
                }
                if(delay<latest)ED_MIS_FAIL("Set the ending delay to at least %d ticks so earlier actions can finish.",latest);
                for(int j=0;j<nroute;j++)if(edMisSameRoute(&route,routes+j))
                    ED_MIS_FAIL("Another ending uses this trigger. Choose a different one.");
                routes[nroute++]=route;ending=1;
            }else if(ED_MIS_IS(2,"signal")){
                ED_MIS_COUNT(4);
                if(!overlay)ED_MIS_FAIL("Use signal only in an overlay.");
                if(*t[1]=='-')ED_MIS_FAIL("Remove the minus sign from the signal delay.");
                ED_MIS_NUM(3,1,movers,v[0]);
            }else if(ED_MIS_IS(2,"log")){
                MissionLog log;
                size_t off=(size_t)(t[2]-buf)+3;
                while(off<len && !buf[off])off++;
                if(*t[1]=='-')ED_MIS_FAIL("Remove the minus sign from the log delay.");
                if(!parseMissionLog(&log,text+start+off,len-off))
                    ED_MIS_FAIL("Keep the log title, six text lines and two detail lines separated by |.");
            }else if(ED_MIS_IS(2,"say")){
                size_t off=(size_t)(t[2]-buf)+3;
                while(off<len && text[start+off]==' ')off++;
                if(n<4 || len-off>63)ED_MIS_FAIL("Keep the objective text between 1 and 63 bytes.");
            }else if(ED_MIS_IS(2,"wake") || ED_MIS_IS(2,"bombard")){
                ED_MIS_COUNT(4);
                int g=edMisFindGroup(groups,ng,t[3]);
                if(g<0)ED_MIS_FAIL("Define group %.23s first.",t[3]);
                if(ED_MIS_IS(2,"bombard")){
                    if(!overlay || map!=1 || !groups[g].count)ED_MIS_FAIL("Use bombard with a populated group in a BATTLE overlay.");
                    if(*t[1]=='-')ED_MIS_FAIL("Remove the minus sign from the bombard delay.");
                    groups[g].ordered=1;
                }
            }else if(ED_MIS_IS(2,"camera")){
                ED_MIS_COUNT(10);
                ED_MIS_COORD(3,6);
                ED_MIS_NUM(9,1,32767,v[6]);
                if(v[0]==v[3] && v[1]==v[4])ED_MIS_FAIL("Move the camera target along X or Y.");
            }else if(ED_MIS_IS(2,"checkpoint") || ED_MIS_IS(2,"checkpoint3") || ED_MIS_IS(2,"blast") || ED_MIS_IS(2,"dust")){
                int depth=ED_MIS_IS(2,"checkpoint3"),dust=ED_MIS_IS(2,"dust");
                ED_MIS_COUNT(6+depth+dust);
                ED_MIS_COORD(3,3+depth);
                if(dust)ED_MIS_NUM(6,1,512,v[3]);
            }else if(ED_MIS_IS(2,"shake")){
                ED_MIS_COUNT(4);
                ED_MIS_NUM(3,1,32767,v[0]);
            }else if(ED_MIS_IS(2,"move") || ED_MIS_IS(2,"fall") || ED_MIS_IS(2,"show") ||
                     ED_MIS_IS(2,"hide") || ED_MIS_IS(2,"run")){
                int move=ED_MIS_IS(2,"move"),fall=ED_MIS_IS(2,"fall");
                ED_MIS_COUNT(move?8:fall?5:4);
                int p=edMisFindPiece(pieces,np,t[3]);
                if(p<0)ED_MIS_FAIL("Define piece %.23s first.",t[3]);
                if((move || fall) && pieces[p].shuttle)ED_MIS_FAIL("Edit the shuttle path for %.23s instead.",t[3]);
                if(move){
                    ED_MIS_COORD(4,3);
                    ED_MIS_NUM(7,1,32767,v[3]);
                    if(!edMisTravel(pieces+p,v))ED_MIS_FAIL("Shorten the move to keep %.23s within the map.",t[3]);
                }else if(fall)ED_MIS_NUM(4,0,32767,v[0]);
                else if(ED_MIS_IS(2,"run") && !pieces[p].shuttle)ED_MIS_FAIL("Give %.23s a shuttle path first.",t[3]);
                else if(ED_MIS_IS(2,"show") && route.plate!=p+1)pieces[p].visible=1;
            }else ED_MIS_FAIL("Unknown action: %.23s.",t[2]);
            if(delay>latest)latest=delay;
        }else if(ED_MIS_IS(0,"floor")){
            ED_MIS_COUNT(2);
            if(hasFloor)ED_MIS_FAIL("Use only one mission floor.");
            ED_MIS_NUM(1,-32768,32767,floorZ);
            hasFloor=1;
        }else if(ED_MIS_IS(0,"pit") || ED_MIS_IS(0,"keep")){
            ED_MIS_COUNT(6);
            int pit=ED_MIS_IS(0,"pit");
            ED_MIS_COORD(pit?1:2,4);
            if(v[0]>=v[1] || v[2]>=v[3])ED_MIS_FAIL("Give the area a positive width and depth.");
            if(pit){
                if(++pits>128)ED_MIS_FAIL("Use at most 128 pits.");
                ED_MIS_NUM(5,-32768,32767,v[4]);
                if(v[4]>highestPit){highestPit=v[4];pitLine=line;}
            }else{
                int g=edMisFindGroup(groups,ng,t[1]);
                if(g<0)ED_MIS_FAIL("Define group %.23s first.",t[1]);
                if(groups[g].bounded)ED_MIS_FAIL("Use one keep area per group.");
                groups[g].bounded=1;
            }
        }else if(ED_MIS_IS(0,"smoke") || ED_MIS_IS(0,"embers")){
            ED_MIS_COUNT(7);
            if(++emitters>64)ED_MIS_FAIL("Use at most 64 smoke and ember sources in total.");
            ED_MIS_COORD(1,3);
            ED_MIS_NUM(4,1,32767,v[3]);
            if(ED_MIS_IS(0,"smoke"))ED_MIS_NUM(5,1,32767,v[4]);
            else ED_MIS_NUM(5,0,0,v[4]);
            const char *rgb=t[6];
            if(rgb[0]=='0' && (rgb[1]=='x' || rgb[1]=='X'))rgb+=2;
            if(!*rgb || strlen(rgb)>6 || rgb[strspn(rgb,"0123456789abcdefABCDEF")])
                ED_MIS_FAIL("Use one to six hexadecimal digits for the colour.");
        }else if(nr)ED_MIS_FAIL("Check %.23s and put declarations before the first rule.",t[0]);
        else if(ED_MIS_IS(0,"cityEscort")){
            ED_MIS_COUNT(1);
            if(!overlay || strcmp(name,"BIGCITY") || escort)ED_MIS_FAIL("Use cityEscort once in a BIGCITY overlay.");
            escort=1;
        }else if(ED_MIS_IS(0,"item")){
            ED_MIS_COUNT(5);
            int flag;
            ED_MIS_NUM(1,ITEM_FIRST_FLAG,ITEM_LAST_FLAG,flag);
            if(placed[flag-ITEM_FIRST_FLAG])ED_MIS_FAIL("Item %d is already on this map.",flag);
            placed[flag-ITEM_FIRST_FLAG]=1;
            ED_MIS_COORD(2,3);
        }else if(ED_MIS_IS(0,"lock")){
            ED_MIS_COUNT(3);
            int id=edMisFindPiece(pieces,np,t[1]);
            if(id<0 || !pieces[id].button)ED_MIS_FAIL("Define button %.23s before locking it.",t[1]);
            if(pieces[id].lock)ED_MIS_FAIL("Button %.23s already has a lock.",t[1]);
            ED_MIS_NUM(2,ITEM_FIRST_FLAG,ITEM_LAST_FLAG,pieces[id].lock);
        }else if(ED_MIS_IS(0,"pickup")){
            ED_MIS_COUNT(6);
            if(!overlay)ED_MIS_FAIL("Put overlay on line 1 before adding pickups.");
            if(pickups==32 || base+pickups>32767)ED_MIS_FAIL("No pickup slots remain.");
            ED_MIS_COORD(1,5);
            if(v[0]!=base+pickups)ED_MIS_FAIL("Use the next free actor ID, %d, for this pickup.",base+pickups);
            const uint8_t *s=v[1]>=0 && v[1]<base?edMisSpawn(lvl,lvlSize,v[1]):NULL;
            if(!s || s[0x40]!=(strcmp(name,"FEDSHIP")?0:2) || s[0x62]!=1 || s[0x63] ||
                !(s[0x18]==10 || (s[0x18]>=13 && s[0x18]<28 && s[0x18]!=16)))
                ED_MIS_FAIL("Copy a stationary shield, health pack or ammo pickup with the level's idle script.");
            pickups++;
        }else if(ED_MIS_IS(0,"group")){
            if(ng==32 || n<2 || n>26)ED_MIS_FAIL("Use up to 32 named groups with at most 24 actors each.");
            if(strlen(t[1])>23 || edMisFindGroup(groups,ng,t[1])>=0)ED_MIS_FAIL("Choose a unique group name of up to 23 bytes.");
            edMisGroup *g=groups+ng++;
            memcpy(g->name,t[1],strlen(t[1])+1);
            g->count=n-2;
            for(int j=2;j<n;j++){
                int id;
                ED_MIS_NUM(j,0,32767,id);
                if(id>=base+pickups || (id<base && !edMisSpawn(lvl,lvlSize,id)))
                    ED_MIS_FAIL("Actor %d is unavailable. Choose an actor from this level or an earlier pickup.",id);
            }
        }else if(ED_MIS_IS(0,"piece")){
            ED_MIS_COUNT(13);
            if(np==192)ED_MIS_FAIL("Use at most 192 pieces.");
            if(strlen(t[1])>23 || edMisFindPiece(pieces,np,t[1])>=0)ED_MIS_FAIL("Choose a unique piece name of up to 23 bytes.");
            ED_MIS_COORD(2,6);
            int span[3];
            for(int j=0;j<3;j++){
                int width=v[2*j+1]-v[2*j];
                if(width<=0)ED_MIS_FAIL("Put the smaller %c coordinate first and give the piece some thickness.","XYZ"[j]);
                span[j]=(width+255)/256;
            }
            /* missionEmit tiles five faces every frame. Budget even hidden
               pieces as boxes, since they may be shown later. */
            int cost=span[0]*span[1]+2*(span[0]+span[1])*span[2];
            if(cost>4096 || (tiles+=cost)>16384)ED_MIS_FAIL("Shrink the piece. Allow 4096 face tiles per piece and 16384 per map.");
            for(int j=8;j<=9;j++){
                int id;
                if(materials<2 || !edMisNumber(t[j],1,materials-1,&id) || !edMisMaterial(lvl,lvlSize,id))
                    ED_MIS_FAIL("Choose a %s material with a valid texture in this level.",j==8?"top":"side");
            }
            for(int j=10;j<=12;j++)ED_MIS_NUM(j,0,1,v[j-4]);
            edMisPiece *p=pieces+np++;
            memcpy(p->name,t[1],strlen(t[1])+1);
            memcpy(p->box,v,sizeof p->box);
            p->visible=!v[6];p->crusher=v[8];
        }else if(ED_MIS_IS(0,"button") || ED_MIS_IS(0,"rock") || ED_MIS_IS(0,"shuttle")){
            ED_MIS_COUNT(ED_MIS_IS(0,"shuttle")?8:2);
            int id=edMisFindPiece(pieces,np,t[1]);
            if(id<0)ED_MIS_FAIL("Define piece %.23s first.",t[1]);
            edMisPiece *p=pieces+id;
            if(ED_MIS_IS(0,"button")){
                if(p->button || p->rock || p->shuttle)ED_MIS_FAIL("Choose a piece without a button, rock or shuttle path.");
                if(++ns>24 || movers+1+ns>255)ED_MIS_FAIL("Remove a button. This level has no free switch slots.");
                p->button=1;
            }else if(ED_MIS_IS(0,"rock")){
                if(p->rock || p->crusher || p->button)ED_MIS_FAIL("Choose a piece without a rock, crusher or button.");
                p->rock=1;
            }else{
                if(p->shuttle || p->button)ED_MIS_FAIL("Choose a piece without a shuttle path or button.");
                ED_MIS_COORD(2,3);
                ED_MIS_NUM(5,1,32767,v[3]);
                ED_MIS_NUM(6,0,32767,v[4]);
                ED_MIS_NUM(7,0,1,v[5]);
                if(!v[0] && !v[1] && !v[2])ED_MIS_FAIL("Set shuttle travel on at least one axis.");
                if(!edMisTravel(p,v))ED_MIS_FAIL("Shorten the shuttle path to stay within the map.");
                p->shuttle=1;
            }
        }else ED_MIS_FAIL("Unknown mission command: %.23s.",t[0]);
    }
    if(retained)ED_MIS_FAIL("Close the retained section with endretain.");
    if(nr && !inActions)ED_MIS_FAIL_AT(ruleLine,"Add an if condition and a do action to this rule.");
    if(hasFloor && highestPit>=floorZ)ED_MIS_FAIL_AT(pitLine,"Lower the pit floor below %d.",floorZ);
    for(int i=0;i<np;i++)if(pieces[i].plateLine && !pieces[i].visible)
        ED_MIS_FAIL_AT(pieces[i].plateLine,"Make %.23s visible or show it from another rule.",pieces[i].name);
    for(int i=0;i<ng;i++)if(groups[i].markedLine && !groups[i].ordered)
        ED_MIS_FAIL_AT(groups[i].markedLine,"Add a bombard action for %.23s.",groups[i].name);
#undef ED_MIS_COORD
#undef ED_MIS_NUM
#undef ED_MIS_COUNT
#undef ED_MIS_IS
#undef ED_MIS_FAIL
#undef ED_MIS_FAIL_AT
    return 1;
}
#endif
