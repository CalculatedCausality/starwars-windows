#ifdef __EMSCRIPTEN__
#include "../web/platform.h"
#include "../web/draw.h"
#include "../web/text.h"
#include "../web/audio.h"
#include "../web/pad.h"
#else
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <GL/gl.h>
#include <io.h>
#include <share.h>
#endif
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <stdint.h>
#include <limits.h>
#include <fcntl.h>
#include <errno.h>
#undef near
#undef far
#include "clones/level_data.h"
#include "task.h"
#include "editor/api.h"
#include "game_data.h"
#include "world_data.h"

Level *D_8009A9A0;
s32 D_8009A9AC;
u8 *D_8009A998, *D_8009A990, *D_8009A994, *D_80099128, *D_8009A99C, *D_8009A9A4;

#define CHECK(x) do { if (!(x)) {fprintf(stderr,"Failed line %d: %s\n",__LINE__,#x);exit(1);} } while(0)
static u8 *file;
static unsigned length;
static u32 word(const u8 *p){u32 w; memcpy(&w,p,4);return w;}
static u8 *span(unsigned offset,unsigned size){
    CHECK(offset<=length && size<=length-offset);
    return file+offset;
}
static int useBuilt,playEdited;
#ifndef __EMSCRIPTEN__
static const char *externalLevel,*externalArt;
#endif
// The editor and game share this process's asset selection. Each caller
// owns a fresh copy: resolveLevel replaces file offsets with host pointers.
unsigned char *gameResource(const char *path,size_t limit,size_t *size){
    return worldRead(ASSET_PATH("world.tpr"),path,limit,size);
}
static u8 *readFile(const char *name,const char *ext,unsigned *size){
    char path[MAX_PATH];
    const char *prefix="";
    if(useBuilt)prefix=!strcmp(name,"FRONT") || !strcmp(name,"TPAGE1")?
        "modding/extracted/":"modding/built/";
    int len=snprintf(path,sizeof path,"%s%s.%s",prefix,name,ext);
    CHECK(len>0 && len<MAX_PATH);
    printf("Loading %s\n",path);
#ifndef __EMSCRIPTEN__
    // Only the explicitly selected Bonus map and its art can be loose.
    // Shared resources always come from the archive, even for external maps.
    if(externalLevel && (!strcmp(name,externalLevel) || !strcmp(name,externalArt))){
        FILE *f=fopen(path,"rb");
        CHECK(f && !fseek(f,0,SEEK_END));
        long n=ftell(f);
        CHECK(n>0 && n<=16*1024*1024 && !fseek(f,0,SEEK_SET));
        u8 *p=malloc(n);
        CHECK(p && fread(p,1,n,f)==(size_t)n);
        fclose(f);
        *size=(unsigned)n;
        return p;
    }
#endif
    size_t n;
    u8 *p=gameResource(path,16*1024*1024,&n);
    CHECK(p && n);
    *size=(unsigned)n;
    return p;
}

static unsigned levelHash;
static unsigned fingerprint(const u8*,unsigned);
static void relocate(const char *name){
    if(!file)file=readFile(name,"LVL",&length);
    levelHash=fingerprint(file,length);
    WorldSections world;
    CHECK(resolveLevel((LevelImage){file,length},&world));
    Level *l=D_8009A9A0=(Level*)file;
    D_8009A998=world.cells;
    D_8009A9AC=world.firstRow;
    D_8009A990=world.textures;
    D_8009A994=world.materials;
    D_80099128=world.rows;
    D_8009A99C=world.lights;
    D_8009A9A4=world.movers;
    printf("%s: %d spawns, %d scripts\n",name,l->spawnCount,l->scriptCount);
}

#include "runtime.h"
#include "crates.h"

typedef struct {float x,y,z;} Vec;
typedef struct {Vec p; float u,v;} Vertex;
static Vertex *mesh;
typedef struct {Face *kind;int thing,crate;Vec origin;unsigned char tag,mirrored;} Contact;
static Contact *contacts;
static unsigned vertices,capacity,faces;
static Vec eye;
typedef struct {unsigned index;float z;int phase;} Wave;
static Wave *waves;
static unsigned waveCount,waveCapacity;
static s8 heights[256];
static void waterVertex(unsigned index){
    if(waveCount==waveCapacity){
        waveCapacity=waveCapacity?waveCapacity*2:512;
        waves=realloc(waves,waveCapacity*sizeof *waves);CHECK(waves);
    }
    Vec p=mesh[index].p;
    // Wave direction and timing from body.c draw_world, hand1.c draw_blocks.
    int phase=((s16)0xfc10*(int)p.x+(s16)0xf840*(int)p.y)>>12;
    waves[waveCount++]=(Wave){index,p.z,phase};
}
static void ripple(void){
    unsigned t=((u32)D_8009A9A0->time*120)>>12;
    for(unsigned i=0;i<waveCount;i++){
        Wave v=waves[i];
        int up=heights[(v.phase+t)&255];
        mesh[v.index].p.z=v.z+(D_800B6AD4==6?up>>2:up);
    }
}
static float yaw,pitch;
static int battlefield;
static unsigned atlasSize;
#include "audio.h"
enum { DR_RIFLE,DR_ROLLER,DR_VULTURE,DR_TYPES,DR_LIMIT=4096 };
Script nativeDrillScript;
static int drillStarted;
#include "models.h"
#include "editor/models.h"
#include "terrain_draw.h"
static WorldGroups terrainGroups;
static void terrainGroupStart(int campaign){
    if(campaign){
        _Static_assert(sizeof(WorldGroups)==17,"terrain group record");
        CHECK(assetRead("TGRP",&terrainGroups,sizeof terrainGroups));
    }
    terrainFadeInit(campaign?&terrainGroups:NULL);
}
static Vec point(int x,int y,int z,u32 b,int u,int v,int h){
    if(b&0x40000000) u=(256-u)&511;
    if(b&0x80000000) v=(256-v)&511;
    if(b&0x20000000){int swap=u;u=v;v=swap;}
    return (Vec){x+u,y+v,z+h};
}
static unsigned take(u8 **p){
    CHECK(*p+4<=D_8009A990);
    *p+=4;
    return word(*p-4);
}
static void terrainTile(Vec *points,int *ids,unsigned tex,Contact contact,unsigned flip,const unsigned *colors){
    CHECK(tex<terrainDraw.tiles.count);
    if(vertices+6>capacity){
        capacity=capacity?capacity*2:65536;
        mesh=realloc(mesh,sizeof(Vertex)*capacity);
        contacts=realloc(contacts,sizeof(Contact)*(capacity/3+1));
        CHECK(mesh && contacts && worldReserve(&terrainDraw,capacity));
    }
    unsigned first=vertices,count=ids[2]==ids[3]?3:6;
    contact.mirrored=flip;
    for(unsigned j=0;j<count;j++){
        if(j%3==0)contacts[vertices/3]=contact;
        mesh[vertices++].p=points[ids[triangleOrder[j]]];
    }
    paintFace(first,count,tex,flip,colors,ids);
    faces++;
}
static void terrainPolygon(Vec *points,int *ids,unsigned kind,Contact contact,unsigned flip,const unsigned *colors){
    CHECK(kind<(D_80099128-D_8009A994)/8);
    terrainTile(points,ids,word(D_8009A994+8*kind+4)&4095,contact,flip,colors);
}
static void polygon(Vec *points,int *ids,unsigned kind,Contact contact){
    terrainPolygon(points,ids,kind,contact,0,NULL);
}
#include "holds.h"
static void block(int x,int y,int z,u32 b,unsigned a,unsigned blocks,int layer){
    if(!b) return;
    unsigned delta=(b>>9)&0xffffc;
    CHECK(delta<D_8009A990-D_8009A998);
    u8 *p=D_8009A998+delta;
    Vec points[32]={0};
    unsigned colors[32]={0};
    u8 corner[32]={0,1,2,3,4,5,6,7,8};
    if(!battlefield)worldColors(colors,D_8009A998,D_8009A990-D_8009A998,
                               D_8009A99C,512,a,b,layer);
    for(int i=0;i<8;i++) points[i+1]=point(x,y,z,b,(i&1)*256,(i&2)*128,(i&4)*64);
    unsigned head;
    do{
        head=take(&p);
        u32 ripples=0;
        for(int i=head&31;i;i--){
            unsigned w=take(&p);
            if(w&0x80000)ripples|=1u<<(w>>27);
            points[w>>27]=point(x,y,z,b,((w>>3)&255)*2,((w>>11)&255)*2,256-((w>>20)&127)*4);
            colors[w>>27]=colors[1+(w&7)];
            corner[w>>27]=1+(w&7);
        }
        for(int i=(head>>6)&63;i>=0;i--){
            unsigned w=take(&p),kind=w&4095;
            if(!kind) kind=take(&p);
            if(!(w>>27)){sceneryAdd(x,y,z,b,points,w,kind,take(&p));continue;}
            int ids[]={w>>27,(w>>22)&31,(w>>17)&31,(w>>12)&31};
            unsigned first=vertices;
            CHECK(kind<(D_80099128-D_8009A994)/8);
            Face *face=(Face*)(D_8009A994+8*kind);
            // Dressing is visual only, including for unfiltered sight rays.
            if(battlefield && face->flags==0x80000000u)face=NULL;
            blockHold(x,y,z,b,face,points,ids);
            const unsigned *light=battlefield?NULL:colors;
            if(!face && battlefield==riverLevelId){
                unsigned material=word(D_8009A994+8*kind+4);
                unsigned tint=worldPixel((material>>12)&32767),lightScale=64-(material>>27);
                unsigned bottom=0xff000000u;
                for(int k=0;k<24;k+=8)bottom|=((((tint>>k)&255)*lightScale+32)>>6)<<k;
                colors[ids[0]]=colors[ids[1]]=tint;
                colors[ids[2]]=colors[ids[3]]=bottom;
                light=colors;
            }
            terrainPolygon(points,ids,kind,(Contact){face,0,-1,.tag=b&255},worldWinding(b),light);
            // Extra points inherit a corner's light, even on a sloping face.
            if(weaponLight.enabled)for(unsigned j=first;j<vertices;j++){
                int index=ids[triangleOrder[j-first]];
                Vec at=points[battlefield?index:corner[index]];
                lightVertex(j,capacity,(int)at.x/256,(int)at.y/256,(int)at.z/256,terrainDraw.color[j]);
            }
            terrainFadeRegister(first,vertices-first,word(D_8009A994+8*kind+4),blocks);
            if(ripples){
                for(unsigned j=first;j<vertices;j++)
                    if(ripples&(1u<<ids[triangleOrder[j-first]]))waterVertex(j);
            }
        }
    }while(head&32);
}
static void channelBuild(void);
static void cells(void){
    holds.count=0;
    terrainFadeClear();
    resetLightMap(!battlefield || battlefield==riverLevelId);
    cityRuns=0;
    waveCount=0;
    terrainDraw.count=animCount=0;
    sceneryReset();
    for(int y=0;y<256;y++){
        u8 *p=D_80099128+2*y;
        u16 offset=*(u16*)p;
        if(!offset)continue;
        CHECK(y>=D_8009A9AC && offset<D_8009A99C-p-2);
        p+=offset+2;
        while(*p){
            CHECK(p+2<D_8009A99C && p[0]<p[1]);
            for(int x=p[0];x<p[1];x++){
                unsigned cell=8*((y-D_8009A9AC)*256+x);
                CHECK(cell+8<=D_8009A990-D_8009A998);
                u8 *q=D_8009A998+cell;
                unsigned a=word(q),blocks=word(q+4),start=(blocks&0x1ffff)*4;
                for(int z=(a>>18)&127;z<a>>25;z++,start+=4){
                    CHECK(start+4<=D_8009A990-D_8009A998);
                    int py=(y-128)*256,pz=(z-128)*256;
                    // Coruscant stores the two sides of its mirror separately
                    // (body.c draw_world and hand1.c block_at).
                    if(D_800B6AD4==8){
                        if(pz>=-0x4000){py-=0x4600;pz+=0xa00;}
                        else pz-=0xa00;
                    }
                    unsigned first=vertices;
                    block((x-128)*256,py,pz,word(D_8009A998+start),a,blocks,z-((a>>18)&127));
                    if(!battlefield && vertices!=first)
                        cityRecord(first,x-128,py/256,pz/256);
                }
            }
            p+=2;
        }
    }
    if(battlefield==swampLevelId)channelBuild();
    holds.fixed=holds.count;
    if(holds.fixed>1)qsort(holds.items,holds.fixed,sizeof(Hold),holdOrder);
    terrainDraw.fixed=terrainDraw.count;animFixed=animCount;
    terrainFadeRefresh();
    printf("%u polygons, %u triangles, %u distant quads, %u layered faces, %u animated\n",
           faces,vertices/3,cityCount/6,terrainDraw.fixed,animFixed);
    fflush(stdout);
}
static void captureTo(const char *name,int w,int h){
#ifdef __EMSCRIPTEN__
    /* A window capture is taken from the presented browser canvas. */
    printf("Canvas capture %s %d x %d\n",name,w,h);
#else
    BITMAPFILEHEADER header={0};
    BITMAPINFOHEADER info={0};
    info.biSize=sizeof info;info.biWidth=w;info.biHeight=h;info.biPlanes=1;info.biBitCount=24;
    unsigned bytes=((3*w+3)&~3)*h;
    header.bfType=0x4d42;header.bfOffBits=sizeof header+sizeof info;header.bfSize=header.bfOffBits+bytes;
    void *rgb=malloc(bytes);
    CHECK(rgb);
    glReadPixels(0,0,w,h,GL_BGR_EXT,GL_UNSIGNED_BYTE,rgb);
    FILE *f=fopen(name,"wb");
    CHECK(f);
    CHECK(fwrite(&header,sizeof header,1,f)==1 && fwrite(&info,sizeof info,1,f)==1 &&
          fwrite(rgb,1,bytes,f)==bytes && !fclose(f));
    free(rgb);
#endif
}
static void capture(int w,int h){captureTo("native/build/level.bmp",w,h);}
#include "carrier.h"
#include "world.h"
static int missionActive(void);
#include "horizon.h"
#include "moving.h"
static int following=1;
static int campaignMap; // set by progressionStart, including for unlisted maps
static float cameraDistance=480;
static void follow(void){
    Player *p=D_8007A7A8;
    float d=cameraDistance*cosf(pitch);
    float pivot=battlefield==riverLevelId?128*(4.45f-5.7f*tanf(.32f)):125;
    eye=(Vec){p->at.x-d*sinf(yaw),p->at.y-d*cosf(yaw),p->at.z+pivot-cameraDistance*sinf(pitch)};
    // Campaign cameras clip once along the original arm in cameraBegin().
    // An optional mission must not also lift the eye through a low roof.
    if(campaignMap || !missionActive())return;
    // In narrow gorges bring the camera in front of the walls.
    SVec head={p->at.x,p->at.y,p->at.z+200},want={lroundf(eye.x),lroundf(eye.y),lroundf(eye.z)};
    if(findSphereSweepHitFace(&head,&want,0,40,3,2,1)){
        float x=nativeContact.x-head.x,y=nativeContact.y-head.y,z=nativeContact.z-head.z;
        float len=sqrtf(x*x+y*y+z*z),keep=fmaxf(0,len-30)/fmaxf(1,len);
        // Rise as the camera closes, to keep the player in view.
        eye=(Vec){head.x+x*keep,head.y+y*keep,head.z+z*keep+fmaxf(0,300-len)*.6f};
    }
}
static int fieldAboard(void);
static int channelAboard(void);
static int channelPilot(Player *p,int use);
static void channelTick(Player *p);
static void rideInput(int keys,int *actions);
static void fieldInput(int keys,int *actions,int *buttons);
static int fieldPilot(Player *p,int use,int buttons);
static void fieldCombat(void);
static void fieldHud(int w,int h);
static struct {int clicks,left,right,release,guard,centre,aiming,takeoff,use,fire;} mouse;
static void cancelReply(void);
static int replyEvent(HWND,UINT,WPARAM,LPARAM);
#ifndef __EMSCRIPTEN__
static POINT replyScreen;
#endif
static void resetCombatMouse(void){
    if(mouse.aiming)SetCursor(LoadCursor(NULL,IDC_ARROW));
    memset(&mouse,0,sizeof mouse);
    mouse.centre=1;
}
static void resetMouse(void){
    cancelReply();
    resetCombatMouse();
}
#include "movies.h"
static int menuInput(HWND,UINT,WPARAM,LPARAM);
static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_KEYDOWN || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || msg==WM_MOUSEWHEEL ||
       (msg==WM_MOUSEMOVE && !mouse.aiming))
        padPrompt=0;
    if(msg==WM_KILLFOCUS || msg==WM_CANCELMODE || (msg==WM_ACTIVATEAPP && !w))gamepadDeactivate();
    if(movieInput(msg,w,l))return 0;
    if(menuInput(hwnd,msg,w,l))return 0;
    if(replyEvent(hwnd,msg,w,l))return 0;
    if(fieldAboard()){
        if(msg==WM_SETCURSOR && mouse.aiming && !D_800B84F4.asks && LOWORD(l)==HTCLIENT){SetCursor(NULL);return TRUE;}
        if(msg==WM_KEYDOWN && w=='F')return 0;
        if(msg==WM_KEYDOWN && !(l&(1L<<30))){
            if(w=='W')mouse.takeoff=1;
            if(w==VK_CONTROL)mouse.fire=1;
        }
    }
    if((battlefield==1 || battlefield==swampLevelId) && msg==WM_KEYDOWN && w=='E' && !(l&(1L<<30)))mouse.use=1;
    switch(msg){
    case WM_MOUSEACTIVATE:
        if(LOWORD(l)==HTCLIENT)return MA_ACTIVATE; // deliver the activating click
        break;
    case WM_KILLFOCUS:case WM_CANCELMODE:resetMouse();break;
    case WM_LBUTTONDOWN:
        if(following){
            // A new attack after releasing Block cancels the short tap buffer.
            // Otherwise a quick counterattack is consumed as another guard.
            if(!mouse.right)mouse.guard=0;
            mouse.left=1;mouse.clicks++;SetCapture(hwnd);
        }
        return 0;
    case WM_RBUTTONDOWN:
        if(following){mouse.right=1;mouse.guard=6;SetCapture(hwnd);}
        return 0;
    case WM_LBUTTONUP:case WM_RBUTTONUP:
        if(msg==WM_LBUTTONUP)mouse.left=0;else mouse.right=0;
        if(!mouse.left && !mouse.right && GetCapture()==hwnd)ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        mouse.left=mouse.right=0;
        break;
    }
    if(msg==WM_KEYDOWN && w=='F' && !(l&(1L<<30))){
        resetMouse();
        following=!following;
        if(following){pitch=-.44f;yaw=-D_8007A7A8->around/651.89865f;follow();}
        return 0;
    }
    if(msg==WM_CLOSE || (msg==WM_KEYDOWN && w==VK_ESCAPE)){PostQuitMessage(0);return 0;}
    return DefWindowProcA(hwnd,msg,w,l);
}
static int down(int key){
    if(!(GetAsyncKeyState(key)&0x8000)){movieHeld[key]=0;return 0;}
    return !movieHeld[key];
}
static void move(float dt){
    if(fieldAboard())return;
    yaw+=dt*1.6f*(down(VK_RIGHT)-down(VK_LEFT));
    if(!D_800B84F4.asks)pitch=fmaxf(-1.55f,fminf(1.55f,pitch+dt*1.6f*(down(VK_UP)-down(VK_DOWN))));
    if(following){
        pitch=fmaxf(-1.35f,fminf(-.08f,pitch));
        follow();
        return;
    }
    float d=dt*(down(VK_SHIFT)?4200:950);
    float a=d*(down('W')-down('S')),r=d*(down('D')-down('A'));
    eye.x+=a*sinf(yaw)+r*cosf(yaw);
    eye.y+=a*cosf(yaw)-r*sinf(yaw);
    eye.z+=d*(down('E')-down('Q'));
}
#include "cameras.h"
#include "checks.h"
static unsigned ticks;
#include "progression.h"
#include "save.h"
#include "projection.h"
static void drillThink(Player *p);
#include "play.h"
static int replyEvent(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    // Track the physical press separately from combat, which resets each
    // question tick. Capture lets a release outside the client reach us.
    static int held;
    if(msg==WM_LBUTTONUP || msg==WM_CAPTURECHANGED || msg==WM_KILLFOCUS || msg==WM_CANCELMODE)
        held=0;
    if(msg!=WM_MOUSEMOVE && msg!=WM_LBUTTONDOWN)return 0;
    int x=(short)LOWORD(l),y=(short)HIWORD(l);
    int click=msg==WM_LBUTTONDOWN;
    if(click && held && D_800B84F4.asks)return 1;
    if(click)held=1;
    if(!D_800B84F4.asks)return 0;
    if(click)SetCapture(hwnd);
#ifdef __EMSCRIPTEN__
    // main.js marks physical, unlocked mouse motion, excluding touch input.
    int moved=(w&0x10000)!=0;
#else
    // Windows can send WM_MOUSEMOVE for a stationary cursor on resize.
    POINT screen={x,y};
    if(!ClientToScreen(hwnd,&screen))return click;
    int moved=screen.x!=replyScreen.x || screen.y!=replyScreen.y;
    replyScreen=screen;
#endif
    // Both hosts report left and right in the low two bits, even when
    // the combat buffer was cleared as the question opened.
    if(click || (moved && !held && !(w&3))){
        RECT r;
        if(following && !restoring && !route && GetClientRect(hwnd,&r))
            pointReply(currentTalk,replyAt(currentTalk,x,y,r.right,r.bottom,cinematicBars),click);
    }
    return click; // never pass a question click to the combat buffer
}
#include "drill_sites.h"
#include "drill.h"
#include "shock_checks.h"
#include "frontend.h"
#include "cinema_checks.h"
#include "failure_checks.h"
#include "tour.h"
#include "benchmark.h"
#include "render_benchmark.h"
#ifdef __EMSCRIPTEN__
#define beginGameFrame() double frameStarted=emscripten_get_now()
EM_ASYNC_JS(void,webFrameWait,(double started,DWORD original,int idle),{
    await self.waitForGameFrame(started,original,idle);
});
#define waitForGameFrame(ms,idle) webFrameWait(frameStarted,ms,idle)
#else
#define beginGameFrame() ((void)0)
#define waitForGameFrame(ms,idle) MsgWaitForMultipleObjects(0,NULL,FALSE,ms,QS_ALLINPUT)
#endif
#include "bonus_host.h"
#include "pods/play.h"
#include "space/play.h"
#include "field_fighter.h"
#include "defence/play.h"
#include "crossing/play.h"
#include "lost/play.h"
#include "stap.h"
#include "river_level.h"
#include "swamp_level.h"
#include "scatter.h"

static const char *lostObjective(void){
    if(menuBattle==swampLevelId){
        if(channel.p.y<7 && !channel.aboard)return "Board the STAP at the water's edge.";
        if(channel.aboard && channel.p.y>170)return "Leave the STAP on the far bank.";
        return "Join Qui-Gon and Jar Jar at the end of the channel.";
    }
    if(conversation.rocket)return "Move clear of the pillars and fire at the tank across the river.";
    if(!conversation.briefed)return "Find the Naboo soldiers near the entrance.";
    return "Find their captain on the left bank and take the launcher.";
}

static void drawFrame(int w,int h,int battle,int shieldTest,const CameraView *inspect){
    CameraView view=cameraBegin();
    if(fieldAboard())fieldView();
    if(battle==swampLevelId)channelView();
    missionView();
    if(inspect)cameraEnd(*inspect);
    if(shieldTest && battle){
        eye=(Vec){-2260,-10560,-24170};yaw=1.93f;pitch=-.22f;
        checkRanks();
    }
    WorldHaze haze=hazeAt(D_800B6AD4,(int)eye.x,(int)eye.y,(int)eye.z,
                          (s8)D_8009A998[-28],(s8)D_8009A998[-27]);
    GLfloat sky[]={(haze.color&255)/255.f,((haze.color>>8)&255)/255.f,
                   ((haze.color>>16)&255)/255.f,1};
    if(!battle)glClearColor(sky[0],sky[1],sky[2],1);
    if(battle==swampLevelId)glClearColor(.54f,.67f,.58f,1);
    WorldFrame frame=worldProjection(w,h,cinematicBars,battle==riverLevelId || battle==swampLevelId);
    glRotatef(-90-pitch*57.29578f,1,0,0);glRotatef(yaw*57.29578f,0,0,1);
    glTranslatef(-eye.x,-eye.y,-eye.z);
    glBindTexture(GL_TEXTURE_2D,terrainDraw.texture);
    drawCity(haze,sky);
    ripple();
    if(battle==swampLevelId){
        glFogfv(GL_FOG_COLOR,(GLfloat[]){.54f,.67f,.58f,1});
        glFogi(GL_FOG_MODE,GL_LINEAR);glFogf(GL_FOG_START,13*128);glFogf(GL_FOG_END,46*128);
        glEnable(GL_FOG);
    }else if(battle){
        int skyId=battle==riverLevelId?1:battle; // share Naboo's skyline
        CHECK((unsigned)(skyId-1)<sizeof horizonPaint/sizeof *horizonPaint);
        drawHorizon(skyId,ticks);
        horizonFog(skyId);
    }
    if(fieldAboard())fieldHills();
    applyWeaponLights(terrainDraw.color);
    worldBegin(&terrainDraw,mesh,eye,yaw,pitch,!battle);
    if(!battle)cityDrawRuns(fixedVertices,haze.bottom/256-128);
    else if(battle==swampLevelId)channelOpaque();
    else worldOpaque(&terrainDraw,mesh,0,fixedVertices);
    glDisable(GL_CULL_FACE);
    worldOpaque(&terrainDraw,mesh,fixedVertices,movingVertices-fixedVertices);
    worldEnd();
    sceneryDraw(0);
    if(battle && battle!=swampLevelId)glDisable(GL_FOG);
    if(battle==riverLevelId || battle==swampLevelId)riverLevelShadows();
    // Models and shields use the same world projection until the HUD.
    ModelView world=modelView();
    drawModels(world);
    if(battle==swampLevelId)channelDraw();
    if(field.ready)fieldDraw();
    drawScatter();
    worldTransparent(&terrainDraw,mesh,!battle);
    if(battle==swampLevelId)glDisable(GL_FOG);
    restoreWeaponLights(terrainDraw.color);
    sceneryDraw(1);
    overlay(frame.w,frame.h,&world);
    worldProjectionEnd(cinematicBars);
    terrainFadeCapture(frame.x,frame.y,frame.w,frame.h);
    cameraEnd(view);
}

// Leave up to 12 ms for input, counting simulation, drawing and the swap
// towards a 60 Hz frame. The simulation still advances in 1/30 s steps.
static DWORD battleFrameWait(int64_t elapsed,int64_t frequency){
    if(elapsed<=0 || frequency<=0)return 12;
    double remaining=1000./60-1000.*elapsed/frequency;
    return (DWORD)fmin(12.,fmax(0.,remaining));
}
#include "weapon_checks.h"
#include "drill_checks.h"
#include "loading.h"
#ifdef __EMSCRIPTEN__
#include "../web/touch.h"
#endif

DWORD editorPlayStart(const char *base,int original,HANDLE *process){
    return launchProcess(base,original," --play-edited",NULL,NULL,NULL,process);
}

// Saves reopen a named pack level. Treat an explicit path as that same
// level only if Windows resolves it to the canonical built location.
static int builtLevelPath(const char *name,const char *base){
    char path[MAX_PATH],actual[MAX_PATH],expected[MAX_PATH];
    int n=snprintf(path,sizeof path,"modding/built/%s",base);
    if(n<0 || n>=MAX_PATH)return 0;
    DWORD a=GetFullPathNameA(name,MAX_PATH,actual,NULL);
    DWORD b=GetFullPathNameA(path,MAX_PATH,expected,NULL);
    return a && a<MAX_PATH && b && b<MAX_PATH && !_stricmp(actual,expected);
}
static int runGame(int argc,char **argv){
    setvbuf(stdout,NULL,_IONBF,0);
#ifndef __EMSCRIPTEN__
    // Explorer starts in native/build. Locate the assets relative to this exe.
    WCHAR root[MAX_PATH];
    DWORD len=GetModuleFileNameW(NULL,root,MAX_PATH);
    CHECK(len && len<MAX_PATH);
    *wcsrchr(root,L'\\')=0;
    CHECK(SetCurrentDirectoryW(root) && SetCurrentDirectoryW(L"..\\.."));
    packedGame=GetFileAttributesA(INSTALLED_ASSETS "game.tpr")==INVALID_FILE_ATTRIBUTES &&
               GetFileAttributesA("refs/game.tpr")!=INVALID_FILE_ATTRIBUTES;
#endif
    int title=argc==1,load=0,testCarry=0,testTransition=0,testResume=0,declineExit=0;
#ifdef __EMSCRIPTEN__
    if(argc==2 && !strcmp(argv[1],"--original"))title=1;
#endif
    int endCredits=0,cinemaTest=0,returnTitle=0,failureTest=0,waterfallTest=0,editor=0,podrace=0;
    int spaceMode=0,spaceMap=0,spaceTeam=0,spaceAssault=0;
    int defence=0,defenceMap=TD_HANGAR,riverMode=0,lostMode=0,lostTest=0;
    const char *history=NULL;
    HANDLE restored=NULL;
    unsigned retry=0;
    int movie=-1,rollTest=0,carrierTest=0;
    unsigned routeFrame=0,benchmark=0,renderFrames=0;
    CameraView routeView={0};
    int inspectView=0;
    int tour=0;
    unsigned tourFrames=0;
#ifndef __EMSCRIPTEN__
    if(title){
        DWORD ids[2];
        if(GetConsoleProcessList(ids,2)==1)ShowWindow(GetConsoleWindow(),SW_HIDE);
    }
#endif
    const char *name=NULL;
    int original=0,battle=0,walkProof=0,fight=0,captureProof=0,shieldTest=0;
    int weaponTest=0,drillTest=0;
    for(int i=1;i<argc;i++){
        int test=1;
        while(test<=FINISH && strcmp(argv[i],starts[test].option))test++;
        if(test<=FINISH){CHECK(!scenario);scenario=test;continue;}
        if(!strcmp(argv[i],"--editor") || !strcmp(argv[i],"--test-editor")){
            CHECK(!editor);
            editor=!strcmp(argv[i],"--test-editor")?2:1;
        }
        else if(!strcmp(argv[i],"--podrace") || !strcmp(argv[i],"--test-podrace")){
            CHECK(!podrace);
            podrace=!strcmp(argv[i],"--test-podrace")?2:1;
        }
        else if(!strcmp(argv[i],"--river") || !strcmp(argv[i],"--test-river")){
            CHECK(!riverMode);
            riverMode=!strcmp(argv[i],"--test-river")?2:1;
        }
        else if(lostOption(argv[i]) || !strcmp(argv[i],"--test-aat")){
            CHECK(!lostMode);
            lostTest=!strcmp(argv[i],"--test-aat");
            lostMode=lostTest?LM_TANK:lostOption(argv[i]);
        }
        else if(!strcmp(argv[i],"--space") || !strcmp(argv[i],"--test-space")){
            CHECK(!spaceMode);
            spaceMode=!strcmp(argv[i],"--test-space")?2:1;
        }
        else if(!strcmp(argv[i],"--defence") || !strcmp(argv[i],"--test-defence") ||
                !strcmp(argv[i],"--catwalks") || !strcmp(argv[i],"--test-catwalks") ||
                !strcmp(argv[i],"--hangar") || !strcmp(argv[i],"--test-hangar")){
            CHECK(!defence);
            defence=!strncmp(argv[i],"--test-",7)?2:1;
            if(strstr(argv[i],"hangar"))defenceMap=TD_GUNS;
            if(strstr(argv[i],"catwalks"))defenceMap=TD_SHAFT;
        }
        else if(!strcmp(argv[i],"--debris")){CHECK(!spaceMap);spaceMap=1;}
        else if(!strcmp(argv[i],"--federation")){CHECK(!spaceTeam);spaceTeam=1;}
        else if(!strcmp(argv[i],"--assault")){CHECK(!spaceAssault);spaceAssault=1;}
        else if(!strcmp(argv[i],"--play-edited")){CHECK(!playEdited);playEdited=1;}
        else if(!strcmp(argv[i],"--load"))load=1;
        else if(!strncmp(argv[i],"--retry=",8)){
            const char *value=argv[i]+8;
            CHECK(!retry && *value && !value[strspn(value,"0123456789")]);
            retry=strtoul(value,NULL,10);
            unsigned failures=(retry>>16)&255;
            CHECK((retry>>24)<campaignCount && failures && failures<=7 &&
                  failures>=min(7,retry&0xffff));
        }
        else if(!strncmp(argv[i],"--restored=",11)){
            const char *value=argv[i]+11;
            CHECK(!restored && *value && !value[strspn(value,"0123456789")]);
            restored=(HANDLE)(uintptr_t)strtoul(value,NULL,10);
            DWORD flags;
            CHECK(restored && GetHandleInformation(restored,&flags) && (flags&HANDLE_FLAG_INHERIT));
        }
        else if(!strcmp(argv[i],"--credits"))endCredits=1;
        else if(!strcmp(argv[i],"--title"))returnTitle=1;
        else if(!strcmp(argv[i],"--test-cinema"))cinemaTest=1;
        else if(!strcmp(argv[i],"--test-weapons")){
            CHECK(argc==3 && i==1);
            char *end;
            long slot=strtol(argv[++i],&end,10);
            CHECK(!*end && slot>=2 && slot<=11);
            weaponTest=(int)slot;
            name=weaponTest==9?"FINAL":"GARDEN";
            captureProof=1;
        }
        else if(!strcmp(argv[i],"--movie") && i+1<argc){
            CHECK(argc==3);
            movie=routeNumber(argv[++i]);
            CHECK(movie<MOVIE_COUNT);
        }
        else if(!strncmp(argv[i],"--carry=",8))CHECK(decodeCarry(argv[i]+8));
        else if(!strncmp(argv[i],"--rating=",9)){CHECK(!history);history=argv[i]+9;}
        else if(!strcmp(argv[i],"--test-carry"))testCarry=1;
        else if(!strcmp(argv[i],"--test-restart"))testCarry=2;
        else if(!strcmp(argv[i],"--test-transition")){CHECK(!testTransition);testTransition=1;}
        else if(!strcmp(argv[i],"--decline-exit")){CHECK(!declineExit);declineExit=1;}
        else if(!strcmp(argv[i],"--require-defeat") && i+3<argc){
            requireDefeat(argv+i+1);
            i+=3;
        }
        else if((!strcmp(argv[i],"--benchmark") || !strcmp(argv[i],"--benchmark-frames") ||
                 !strcmp(argv[i],"--benchmark-visible")) && i+1<argc){
            renderBench.visible=!strcmp(argv[i],"--benchmark-visible");
            unsigned *duration=!strcmp(argv[i],"--benchmark")?&benchmark:&renderFrames;
            const char *arg=argv[++i];
            CHECK(!benchmark && !renderFrames && *arg && !arg[strspn(arg,"0123456789")]);
            *duration=strtoul(arg,NULL,10);
            CHECK(*duration && *duration<=180000);
        }
        else if(!strcmp(argv[i],"--route-frame") && i+1<argc){
            CHECK(!routeFrame);
            routeFrame=tourTick(argv[++i]);
        }
        else if(!strcmp(argv[i],"--route-view") && i+5<argc){
            CHECK(!inspectView);
            int v[5];
            for(int n=0;n<5;n++){
                const char *start=argv[++i];
                char *end;
                long value=strtol(start,&end,10);
                CHECK(start!=end && !*end && value>=-32768 && value<=32767);
                v[n]=(int)value;
            }
            routeView=(CameraView){{v[0],v[1],v[2]},v[3]/57.29578f,v[4]/57.29578f};
            inspectView=1;
        }
        else if(!strcmp(argv[i],"--test-drill")){CHECK(!drillTest);drillTest=1024;}
        else if(!strcmp(argv[i],"--test-drill-2048")){CHECK(!drillTest);drillTest=2048;}
        else if(!strcmp(argv[i],"--test-drill-4096")){CHECK(!drillTest);drillTest=4096;}
        else if(!strcmp(argv[i],"--test-reinforcements")){CHECK(!drillTest);drillTest=2;}
        else if(!strcmp(argv[i],"--test-menu")){CHECK(!saveTest);saveTest=title=1;}
        else if(!strcmp(argv[i],"--test-load")){CHECK(!saveTest);saveTest=2;load=1;}
        else if(!strcmp(argv[i],"--test-resume")){CHECK(argc==2);saveTest=2;testResume=load=1;}
        else if(!strcmp(argv[i],"--test-waterfall")){CHECK(argc==2);saveTest=2;waterfallTest=load=1;}
        else if(!strcmp(argv[i],"--test-route-save")){CHECK(!saveTest);saveTest=3;}
        else if(!strcmp(argv[i],"--test-menu-load")){CHECK(!saveTest);saveTest=4;}
        else if(!strcmp(argv[i],"--test-failure") && i+1<argc){
            CHECK(!saveTest);
            saveTest=5;
            failureTest=routeNumber(argv[++i]);
            CHECK(failureTest>=5 && failureTest<=13);
        }
        else if(!strcmp(argv[i],"--original"))original=1;
        else if(!strcmp(argv[i],"--battle")){CHECK(!battle);battle=1;}
        else if(!strcmp(argv[i],"--capture"))captureProof=1;
        else if(!strcmp(argv[i],"--tour")){CHECK(!tour);tour=1;}
        else if(!strcmp(argv[i],"--tour-clip") && i+2<argc){
            CHECK(!tour);
            tour=1;
            tourFirst=tourTick(argv[++i]);
            tourLast=tourTick(argv[++i]);
            CHECK(tourFirst<=tourLast);
        }
        else if(!strcmp(argv[i],"--test-shields"))shieldTest=captureProof=1;
        else if(!strcmp(argv[i],"--test-rolls"))rollTest=captureProof=1;
        else if(!strcmp(argv[i],"--test-carrier"))carrierTest=captureProof=1;
        else if(!strcmp(argv[i],"--fight"))fight=1;
        else if(!strcmp(argv[i],"--walk"))walkProof=1;
        else if(!strcmp(argv[i],"--route") && i+1<argc){
            CHECK(!route);
            route=fopen(argv[++i],"r");CHECK(route);
        }
        else if(!name && argv[i][0]!='-')name=argv[i];
        else {fprintf(stderr,"Unexpected argument: %s\n",argv[i]);return 2;}
    }
    if(lostMode){
        CHECK(lostMode!=LM_TANK || argc==2+original);
        if(!lostReady(lostMode)){
            const char *missing="Lost mission files missing.";
            fprintf(stderr,"%s\n",missing);
            if(!lostTest)MessageBoxA(NULL,missing,"Lost missions",MB_ICONERROR);
            return 1;
        }
        if(lostLevel(lostMode)){
            CHECK(!name && !battle && !load);
            name=customLevelName(lostLevel(lostMode));
            lostMode=original=0;
        }
    }
    if(riverMode){
        CHECK(argc==2+original);
        if(!riverReady()){
            const char *missing="Gardens of Theed files missing.";
            fprintf(stderr,"%s\n",missing);
            if(riverMode==1)MessageBoxA(NULL,missing,"Theed river run",MB_ICONERROR);
            return 1;
        }
    }
    if(defence){
        CHECK(argc==2+original+3*!!tourLast && (!tour || (tourLast && defence==1)));
        if(!defenceReady(defenceMap==TD_SHAFT)){
            const char *missing=defenceMap==TD_SHAFT?"Generator files missing.":"Hangar files missing.";
            fprintf(stderr,"%s\n",missing);
            if(defence==1 && !tour)MessageBoxA(NULL,missing,defenceMap==TD_GUNS?"Hangar guns":"Tower defence",MB_ICONERROR);
            return 1;
        }
    }
    CHECK(spaceMode==1 || (!spaceMap && !spaceTeam && !spaceAssault));
    if(spaceMode){
        CHECK(argc==2+original+spaceMap+spaceTeam+spaceAssault+3*!!tourLast);
        CHECK(!tour || (tourLast && spaceMode==1));
        if(!spaceReady()){
            fprintf(stderr,"Missing original space battle files\n");
            if(spaceMode==1 && !tour)MessageBoxA(NULL,"Space battle files missing.","Space battle",MB_ICONERROR);
            return 1;
        }
    }
    if(editor){
        CHECK(argc==2+!!name+original && !playEdited);
        if(!name)name=campaignLevels[0];
        CHECK(!original || !customLevelId(name));
        return nativeEditor(NULL,name,!customLevelId(name),editor==2);
    }
    if(podrace){
        CHECK(argc==2+original+3*!!tourLast && !name && !history && !initialCarry.level);
        CHECK(!tour || (tourLast && podrace==1));
        if(!podRaceReady()){
            fprintf(stderr,"Missing original arena files\n");
            if(podrace==1 && !tour)MessageBoxA(NULL,"Mos Espa Arena files missing.","Podrace",MB_ICONERROR);
            return 1;
        }
    }
    FILE *editedScript=NULL;
    EdTextures editedTextures={0};
    if(playEdited){
        // A playtest owns one verified copy. It cannot join a saved campaign,
        // restore, record inputs, write the save slot or advance to another map.
        CHECK(name && argc==3+original+2*!!route+2*!!routeFrame+6*inspectView);
        CHECK(original==!customLevelId(name));
        char error[160]={0};
        if(!editorPlayData(name,original,&file,&length,&editedScript,&editedTextures,error)){
            fprintf(stderr,"Playtest: %s\n",error);
            if(!route)MessageBoxA(NULL,error,"Playtest",MB_ICONERROR);
            return 1;
        }
        printf("Playing edited %s %s\n",original?"Base":"Bonus",name);
    }
    if(endCredits || cinemaTest || returnTitle){
        CHECK(endCredits+returnTitle<=1 && argc==1+endCredits+cinemaTest+returnTitle+original+!!history);
        title=1;
    }
    CHECK(!failureTest || (name && !title && !load && !route));
    CHECK(!(saveTest || load) || !(walkProof || fight || captureProof || scenario));
    CHECK(!load || (!title && (!saveTest || saveTest==2)));
    CHECK(!restored || load);
    CHECK(!retry || restored);
    CHECK(!history || (endCredits || (name && !load && !battle && !returnTitle && !cinemaTest &&
                       !scenario && !benchmark && !renderFrames)));
    if(history){
        CampaignRating *dest=endCredits?&endingRating:&rating;
        CHECK(decodeState(history,dest,sizeof *dest));
        CHECK(validRating(dest,endCredits?campaignCount:dest->next));
    }
    // An input-only route can start from the exact entry sent to the
    // previous transition's child. beginCarry checks the destination.
    CHECK(!initialCarry.level || !(load || saveTest==2 || battle || scenario));
    CHECK(!testTransition || (route && !routeFrame));
    CHECK(!routeFrame || route);
    CHECK(!inspectView || (routeFrame && !saveTest));
    CHECK(saveTest!=3 || (routeFrame && name && !load && !title));
    CHECK(!defeatCount || (route && !tour));
    CHECK(!route || !battle || (!name && (tour || (routeFrame && !defeatCount))));
    CHECK(!testCarry || (captureProof && initialCarry.level));
    CHECK(!(benchmark || renderFrames) || ((name || battle) && !title && !load && !saveTest && !route &&
        !initialCarry.level && !tour && !scenario && !walkProof && !fight &&
        !captureProof && !testTransition && !testCarry));
    CHECK(!tour || spaceMode || podrace || defence || (route && !routeFrame && !testTransition && !load && !saveTest));
    if(drillTest)CHECK(name && argc==3 && !title && !load && !saveTest && !route);
    if(drillTest>=2048)CHECK(!_stricmp(name,"BATTLE"));
    if(!(name && fixedLevel(customLevelId(name))) && !spaceMode && !podrace && !defence && !riverMode && !lostMode && !playEdited && !tour && movie<0 && !cinemaTest && !weaponTest && !drillTest)saveLocation();
    if(tour)tourOpen();
    if(load){
        if(!readSave(1)){
            const char *message=missingSaveFiles==2?"This version cannot load Expanded saves.":
                                missingSaveFiles?missingPack:"The save is missing or damaged.";
            fprintf(stderr,"%s\n",message);
            if(!saveTest)MessageBoxA(NULL,message,"Load game",MB_ICONERROR);
            return 1;
        }
        name=campaignLevels[saved.level];original=saved.original;battle=saved.battle;
        // Spawn and playback use the recorded frame skills. The carried
        // count takes effect on resume or a confirmed changed-map restart.
        if(!battle && retry)applyRetry(&rating,retry);
    }
    if(battle)name=customLevelName(battle);
    if(!name)name=title?"FEDSHIP":"GARDEN";
    const char *base=name;
    for(const char *p=name;*p;p++)if(*p=='/' || *p=='\\')base=p+1;
    if(saveTest==3)CHECK(base==name && !battle);
    int garden=!_stricmp(base,"GARDEN");
    // Preserve the exact deployment in menus and saves. Simulation, scripts
    // and artwork use the underlying map, including for explicit file paths.
    int deployment=customLevelId(base);
    battle=customMapId(deployment);
    // Saves and defeat witnesses identify a named deployment. Existing
    // custom routes can also play a pack level from its explicit path.
    int customRoute=route && battle && !tour && (!routeFrame || saveTest==3 || defeatCount);
    if(tourLast || defeatCount || saveTest==3 || customRoute){
        const char *safe=getenv("TPM_ROUTE_SAFE");
        CHECK(!safe || strcmp(safe,"1"));
    }
    if(customRoute){
        CHECK(!history);
        if(battle==1 || defeatCount || saveTest==3)
            CHECK(base==name && !strcmp(base,customLevelName(deployment)));
    }
    CHECK(!declineExit || (battle && testTransition));
    if(battle && (base==name || builtLevelPath(name,base)))name=base=customLevelName(deployment);
    CHECK(!(carrierTest || rollTest) || (battle==1 && carrierTest+rollTest+shieldTest==1));
    CHECK(!battle || (!original && !initialCarry.level));
    // Never select an old campaign pack by probing for a .LVL or .MIS,
    // even for explicit paths. Only Bonus maps belong in modding/built.
    original=!battle;
    useBuilt=battle && base==name;
    char path[MAX_PATH];
    if(original){
        for(int i=0;i<campaignCount;i++)
            if(!_stricmp(base,campaignLevels[i])){base=campaignLevels[i];break;}
        CHECK(snprintf(path,sizeof path,"modding/extracted/%s",base)<MAX_PATH);
        name=path;
    }
    int proof=fight || walkProof || captureProof || scenario || benchmark || renderFrames || drillTest;
    if(route){
        CHECK(!proof && !load && !title);
        CHECK(!saveTest || saveTest==3);
        proof=1;
    }
    CHECK(!!battle+fight+walkProof+!!scenario<=1);
    CHECK(!scenario || !_stricmp(base,starts[scenario].level));
    char shared[MAX_PATH];
    const char *mapName=name;
    if(deployment!=battle){
        int n=snprintf(shared,sizeof shared,"%.*s%s",(int)(base-name),name,customLevelName(battle));
        CHECK(n>0 && n<MAX_PATH);
        mapName=shared;
    }
    battlefield=battle;
    CHECK(!fight || garden || !_stricmp(base,"FEDSHIP"));
#ifdef __EMSCRIPTEN__
    HWND hwnd=webWindow(lostMode?lostProc:riverMode?riverProc:defence?tdProc:spaceMode?spaceProc:podrace?podProc:proc);
    HDC dc=wglGetCurrentDC();
    int fixedSize=0;
#else
    WNDCLASSA wc={0};
    wc.style=CS_OWNDC;wc.hInstance=GetModuleHandle(NULL);
    wc.lpfnWndProc=lostMode?lostProc:riverMode?riverProc:defence?tdProc:spaceMode?spaceProc:podrace?podProc:(renderFrames || tour)?benchmarkProc:proc;
    wc.hCursor=LoadCursor(NULL,IDC_ARROW);wc.lpszClassName="LevelView";
    CHECK(RegisterClassA(&wc));
    int fixedSize=tour || weaponTest || drillTest || spaceMode==2 || defence==2 || riverMode==2 || lostTest || podrace==2 || renderFrames;
    HWND hwnd=CreateWindowExA(renderBench.visible?WS_EX_NOACTIVATE:0,wc.lpszClassName,"Star Wars Episode I: The Phantom Menace",
        fixedSize?WS_POPUP:WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1280,fixedSize?720:800,NULL,NULL,wc.hInstance,NULL);
    CHECK(hwnd);
    if(playEdited){
        char caption[96];
        snprintf(caption,sizeof caption,"Playtest: %s %s   |   Esc to pause",original?"Base":"Bonus",base);
        SetWindowTextA(hwnd,caption);
    }
    HDC dc=GetDC(hwnd);
    PIXELFORMATDESCRIPTOR pf={0};
    pf.nSize=sizeof pf;pf.nVersion=1;pf.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
    pf.cColorBits=32;pf.cDepthBits=24;pf.cStencilBits=8;pf.iPixelType=PFD_TYPE_RGBA;
    int index=ChoosePixelFormat(dc,&pf);
    CHECK(index && SetPixelFormat(dc,index,&pf));
    HGLRC rc=wglCreateContext(dc);
    CHECK(rc && wglMakeCurrent(dc,rc));
#endif
    printf("%s %s\n",glGetString(GL_VERSION),glGetString(GL_RENDERER));
    int exitCode=0;
    if(lostMode){
        useBuilt=0;
        exitCode=lostPlay(hwnd,dc,original,lostMode,lostTest);
        goto done;
    }
    if(riverMode){
        useBuilt=0;
        exitCode=riverPlay(hwnd,dc,original,riverMode==2);
        goto done;
    }
    if(defence){
        useBuilt=0;
        exitCode=tdPlay(hwnd,dc,original,defenceMap,defence==2);
        goto done;
    }
    if(spaceMode){
        useBuilt=0;
        exitCode=spacePlay(hwnd,dc,original,spaceMode==2,spaceMap,spaceTeam,spaceAssault);
        goto done;
    }
    if(podrace){
        useBuilt=0;
        exitCode=podPlay(hwnd,dc,original,podrace==2);
        goto done;
    }
    if(movie>=0){
        ShowWindow(hwnd,SW_SHOW);
        if(!playMovie(hwnd,dc,movie)){
            fprintf(stderr,"Movie %d is unavailable. Prepare it with movies.py --native.\n",movie);
            exitCode=1;
        }
        goto cleanupWindow;
    }
#ifndef __EMSCRIPTEN__
    if(battle && !useBuilt){
        externalLevel=name;
        externalArt=mapName;
    }
#endif
    int pictures=!battle && !proof && !playEdited && !saveTest && !cinemaTest;
#ifdef __EMSCRIPTEN__
    pictures=pictures && EM_ASM_INT({return !!self.loadingPictures;});
#endif
    if(pictures && !title && !beginPicture(hwnd,dc,base,!load))goto done;
    relocate(name);
    if(!pictureStep(hwnd,dc,0))goto done;
    cameraReset();
    progressionStart(base);
    if(history && !endCredits){
        CHECK(campaignMap && rating.next==(unsigned)D_800B6AD4 &&
              (initialCarry.level || rating.first==rating.next));
    }else if(campaignMap && !restoring)rating=startRating(D_800B6AD4,1);
    if(campaignMap && !restoring)ratingEntry();
    // Only Bonus maps have a mission script. Include it in the replay
    // fingerprint before accepting the save.
    FILE *script=playEdited?editedScript:battle?missionOpen(mapName):NULL;
    CHECK(!script || battle);
    if(customRoute && !routeFrame)CHECK(script);
    if(load && levelHash!=saved.levelHash){
        if(script)fclose(script);
        int restart=restartChangedSave(hwnd);
        if(!restart){
            const char *message="The level or mission script has changed since you saved.";
            fprintf(stderr,"%s\n",message);
            if(!saveTest)MessageBoxA(NULL,message,"Load game",MB_ICONERROR);
        }
        if(restart<=0)return restart<0 && !saveTest?LOAD_CANCELLED:1;
        load=0;
    }
    SVec a=D_8009A9A0->cameraFrom,b=D_8009A9A0->cameraAt;
    eye=(Vec){a.x,a.y,a.z};
    yaw=atan2f(b.x-a.x,b.y-a.y);
    pitch=atan2f(b.z-a.z,hypotf(b.x-a.x,b.y-a.y));
    CHECK(!(benchmark || renderFrames) || campaignMap || battle);
    if(battle)D_800B6AD4=battle==swampLevelId?1:3;
    terrainGroupStart(campaignMap && !battle);
    textures(mapName);
    if(!pictureStep(hwnd,dc,0))goto done;
    loadModels(mapName,editedTextures);cells();
    if(battle==swampLevelId)channelStart();
    if(!pictureStep(hwnd,dc,0))goto done;
    spiderInstall(D_8009A9A0,original);
    initCrates(D_8009A9A0);
    initMoving();
    if(script)missionLoad(mapName,script);
    if(battle==1)cameraDistance=950;
    if(battle>=2)cameraDistance=680;
    if(battle==riverLevelId)cameraDistance=128*5.7f/cosf(.32f);
    if(scenario==DOOR)cameraDistance=380;
    initAudio(battle==swampLevelId?"SWAMP":battle?"GARDEN":base,(!proof && !saveTest && !cinemaTest) || scenario==AUDIO);
    CHECK(!tourLast || (speechFile && !device));
    recording=!fixedLevel(deployment) && !playEdited && (campaignMap || battle) && (!proof || saveTest==3) && (name==path || base==name);
    srand(1);
    breakTrace=getenv("TPM_BREAK_TRACE")!=NULL;
    if(shieldTest)CHECK((battle==1 || !_stricmp(base,"FEDSHIP")) && !scenario && !fight);
    scatterEnabled=battle || weaponTest==WEAPON_SCATTER;
    if(weaponTest)D_8009A9A0->who=weaponPlayer(weaponTest);
    startGame(dc,weaponTest?weaponEncounter(weaponTest):shieldTest&&!battle?0:fight?(garden?10:15):-1,battle);
    if(battle==1 && !playEdited && D_8007A7A8->who==OBI_WAN){
        fieldStart(hwnd);
        if(load && !field.ready)for(unsigned i=0;i<saved.count;i++){
            if(!(inputs[i].buttons&BUTTON_SELECT))continue;
            const char *message="The saved battle needs the original QUEEN fighter files.";
            fprintf(stderr,"%s\n",message);
            if(!saveTest)MessageBoxA(hwnd,message,"Load game",MB_ICONERROR);
            return 1;
        }
    }
    if(shieldTest && !battle){
        extern void handlePlayerItemPickup(int,Body*);
        static Body item;
        handlePlayerItemPickup(10,&item);
        CHECK((item.flags&8) && D_8007A7A8->shield==0x64000 && haloAt(D_8007A7A8->body->halo));
    }
    finishCarry(testCarry);
    prepareCheck();
    glEnable(GL_DEPTH_TEST);glEnable(GL_TEXTURE_2D);
    glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,.45f);
    glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glClearColor(.42f,.64f,.83f,1);
    if(weaponTest){checkWeapons(weaponTest);goto done;}
    if(!proof && !saveTest && !cinemaTest)ShowWindow(hwnd,SW_SHOW);
    if(renderBench.visible)ShowWindow(hwnd,SW_SHOWNOACTIVATE);
    if(renderFrames)checkBenchmarkWindow(hwnd);
    if(title && !saveTest && !endCredits && !cinemaTest && !returnTitle){
        int result=playMovie(hwnd,dc,2);
        if(result<0 || (result!=2 && playMovie(hwnd,dc,0)<0))goto done;
    }
    int intro=!loading.pixels && !playEdited && !proof && !saveTest && !load && campaignMap && !battle
              ? (title?3:levelMovie(D_800B6AD4)) : -1;
    if(!load && !pictureStep(hwnd,dc,1))goto done;
    menuInit(title,original,deployment,!proof);
    if(endCredits)openCredits(1);
    if(cinemaTest){
        CHECK(intro==3 && campaignMap && !D_800B6AD4 && !initialCarry.level);
        if(returnTitle)checkFreshTitle(hwnd,dc);
        else checkCinema(hwnd,dc,endCredits);
        goto done;
    }
    if(battle)setFallbackMusicTrack(battle==swampLevelId?105:battle==riverLevelId?99:110);
    if(drillTest){
        if(drillTest==2)checkReinforcements(hwnd,dc);
        else checkDrill(hwnd,dc,drillTest);
        goto done;
    }
    if(benchmark){
        benchmarkSimulation(benchmark);
        goto done;
    }
    if(rollTest || carrierTest){
        while(ticks<(carrierTest?1100u:600u)){
            advanceMoving();runTick(0,0,0);audioTick();
            CHECK(!D_800B7818);
            if(carrierTest)testCarrierTick();
        }
        if(rollTest)verifyRolls();
        if(carrierTest)verifyCarrier();
        goto done;
    }
    if(route && !tour){
        CHECK(campaignMap || battle);
        routeWindow=hwnd;
        for(int i=0;i<defeatCount;i++)
            CHECK(defeats[i].id<D_8009A9A0->spawnCount && defeats[i].script<D_8009A9A0->scriptCount);
        while(D_800B6AD8!=3 && (!routeFrame || ticks<routeFrame)){
            advanceMoving();runTick(0,0,0);audioTick();
            CHECK(!D_800B7818 && !D_8007A7A8->dead && !levelFailed());
            if(traceView){
                const Player *p=D_8007A7A8;
                follow();
                CameraView manual=cameraBegin();
                if(fieldAboard())fieldView();
                missionView();
                printf("View %u %u %d %d %d %d %d %d %d %d %.3f %.3f %.3f %.6f %.6f\n",
                       ticks,routeLine,p->at.x,p->at.y,p->at.z,p->around,p->button,
                       p->action==updatePlayerButtonPress,D_800B2F10->health,shotCamera.number,
                       eye.x,eye.y,eye.z,yaw,pitch);
                cameraEnd(manual);
            }
            for(int i=0;i<defeatCount;i++)observeDefeat(&defeats[i]);
            if(battle){
                SVec p=D_8007A7A8->at;
                if(battle==1)CHECK(p.x>=-11264 && p.x<=5120 && p.y>=-16384 && p.y<=-4096 && p.z>=-24576);
                else{
                    int inside=abs(p.x)<=5120 && abs(p.y)<=3072 && p.z>=-24576;
                    if(!inside)
                        fprintf(stderr,"Outside %s at tick %u: %d %d %d, ground %d, falling %d\n",
                                base,ticks,p.x,p.y,p.z,D_8007A7A8->hero.under.distance,D_8007A7A8->state==STATE_FALL);
                    CHECK(inside);
                }
            }
        }
        fclose(route);
        route=NULL;
        routeWindow=NULL;
        for(int i=0;i<defeatCount;i++)if(!defeats[i].done){
            fprintf(stderr,"No confirmed defeat for actor %d script %d label %d by tick %u\n",
                    defeats[i].id,defeats[i].script,defeats[i].label,ticks);
            return 1;
        }
        if(!routeFrame){
            printf("Route won %s at tick %u health %d\n",base,ticks,D_800B2F10->health);
            if(testTransition && battle){
                transitionTest=declineExit?2:1;
                int leaving=progressionAfterTick(hwnd,original);
                if(fixedLevel(battle)){
                    CHECK(!leaving && menuPage==LOST_WIN && menuRows()==3);
                    CHECK(!strcmp(menuText(1),"Start over") && !strcmp(menuText(2),"Main menu"));
                    printf("Victory: %s | %s | %s\n",menuText(0),menuText(1),menuText(2));
                    menuEnabled=1; // Route proofs normally disable menu input.
                    if(declineExit)cinemaKey(hwnd,VK_DOWN);
                    cinemaKey(hwnd,VK_RETURN);
                    CHECK(!menuNotice);
                }else CHECK(leaving);
            }else if(testTransition)testCampaignTransition(hwnd,original);
            goto done;
        }
        CHECK(ticks==routeFrame);
        if(saveTest==3){
            CHECK((campaignMap || customRoute) && menuBattle==deployment);
            CHECK(D_800B6AD8!=3 && !customExit && D_800B2F10->health>0);
            CHECK(saveGame(ticks,original,menuBattle));
            traceInventory(D_8007A7A8);
            if(traceItems){
                openInventory(0);
                inventorySelect(inventory.count-1);
                cinemaCapture="native/build/inventory.bmp";
                drawMenu(hwnd,dc);
                checkShipLog(hwnd,dc);
            }
            printf("Saved route at tick %u\n",ticks);
            goto done;
        }
        if(battle){
            Player *p=D_8007A7A8;
            printf("Battle position %d %d %d ground %d\n",p->at.x,p->at.y,p->at.z,p->hero.under.distance);
        }
        printf("Frame %u scripted %d camera %d talk %d\n",ticks,shotCamera.active,shotCamera.number,D_800B84F4.on);
    }
    if(load){
        for(unsigned i=0;i<saved.count;i++){
            if(!(i%120) && loading.pixels){
                if(!pictureStep(hwnd,dc,0))goto done;
            }else if(!(i%120)){
#ifdef __EMSCRIPTEN__
                emscripten_sleep(0);
#endif
                MSG msg;
                while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
                    if(msg.message==WM_QUIT)goto done;
                    DispatchMessageA(&msg);
                }
                drawMenu(hwnd,dc);
            }
            advanceMoving();runTick(0,0,0);audioTick();
        }
        Player *p=D_8007A7A8;
        if(customExit || levelFailed() || p->dead || p->at.x!=saved.at.x || p->at.y!=saved.at.y || p->at.z!=saved.at.z ||
           D_800B2F10->health!=saved.health || actors.count!=saved.actors || combatStats.kills!=saved.kills){
            const char *message="Could not reproduce the saved game.";
            fprintf(stderr,"%s\n",message);
            if(!saveTest)MessageBoxA(hwnd,message,"Load game",MB_ICONERROR);
            return 1;
        }
        if(!pictureStep(hwnd,dc,1))goto done;
        yaw=saved.viewYaw;pitch=saved.viewPitch;restoring=0;menuShow(PLAYING);
        frameSkill(ticks,0);
        if(campaignMap){
            if(rating.loads<UINT_MAX)rating.loads++;
            ratingEntry();
        }
        printf("Restored %u ticks: %d,%d,%d health %d actors %d\n",ticks,p->at.x,p->at.y,p->at.z,saved.health,actors.count);
        if(waterfallTest){checkWaterfall(hwnd);goto done;}
        if(testResume){
            // Continue a private menu-test save through the live input path.
            // A second load must reproduce both halves of the recording.
            CHECK(saveTest==2 && recording && !restoring && menuBattle==saved.battle);
            for(int i=0;i<100;i++){
                advanceMoving();runTick(0,0,0);audioTick();
                CHECK(!D_800B7818 && !p->dead && !levelFailed() && D_800B6AD8!=3);
            }
            CHECK(saveGame(ticks,original,menuBattle));
            printf("Resaved %u ticks\n",ticks);
            goto done;
        }
        if(saveTest==2)traceInventory(p);
        if(saveTest==2 && saved.initial.level)testCampaignRestart(original);
        if(saveTest==2 && battle==1){
            transitionTest=1;
            CHECK(!restartGame(original,menuBattle));
        }
    }
    // Release the waiting menu only after replay or a confirmed fresh start.
    if(restored){
        CHECK(SetEvent(restored));
        CloseHandle(restored);
    }
    if(load && saveTest==2)goto done;
    LARGE_INTEGER frameHz={0};
    if(battle==1 && !proof && !saveTest && !QueryPerformanceFrequency(&frameHz))
        frameHz.QuadPart=0;
    DWORD prev=GetTickCount();
    int frames=0;
    float pending=0;
    for(;;){
        beginGameFrame();
        MSG msg;
        while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT){
                // Closing a visible timing run early must not report success.
                CHECK(!renderFrames && !tour);
                goto done;
            }
            DispatchMessageA(&msg);
        }
        DWORD now=GetTickCount();
        int key=gamepadPoll(!proof && !saveTest && !cinemaTest && !restoring && !loadWait[0] &&
                            openMovie<0 && (menuPage || (intro<0 && following)) &&
                            GetForegroundWindow()==hwnd,menuPage,now);
        if(key)menuInput(hwnd,WM_KEYDOWN,key,0);
        if(menuPage){
            if(loadWait[0]){
                int result=menuLoadResult();
                if(result>0){
                    if(saveTest==4 || failureTest)puts("Menu received replay confirmation");
                    goto done;
                }
                if(result<0 && failureTest){
                    CHECK(menuPage==LOSS_MENU && D_800B6AD8==failureTest && menuNotice);
                    cinemaKey(hwnd,VK_ESCAPE);
                    CHECK(menuPage==LOSS_MENU && !loadWait[0]);
                    puts("Failed load: failure menu still available");
                    goto done;
                }
                if(result<0 && saveTest==4){
                    CHECK(menuPage==ROOT_MENU && ticks==100 && menuNotice);
                    SendMessageA(hwnd,WM_KEYDOWN,VK_ESCAPE,0);
                    CHECK(!menuPage);
                    advanceMoving();runTick(0,0,0);audioTick();
                    CHECK(ticks==101 && !D_800B7818 && !D_8007A7A8->dead);
                    puts("Failed load: paused game resumed");
                    goto done;
                }
            }else if(saveTest==4){
                CHECK(menuPage==ROOT_MENU && ticks==100);
                menuRow=pauseLoadRow;
                SendMessageA(hwnd,WM_KEYDOWN,VK_RETURN,0);
                CHECK(loadWait[0]);
            }
            if(openMovie>=0){
                gamepadDeactivate();
                if(menuPlayMovie(hwnd,dc)<0)goto done;
                now=GetTickCount();
            }
            if(openEditor){
                openEditor=0;
                gamepadDeactivate();
                const char *start=deployment?customLevelName(deployment):
                                  campaignMap?campaignLevels[D_800B6AD4]:campaignLevels[0];
#ifdef __EMSCRIPTEN__
                // The editor owns the screen until Close. Keep this level
                // and its renderer idle through any nested playtests.
                HANDLE child;
                if(!launchProcess(start,original," --editor",NULL,NULL,NULL,&child)){
                    WaitForSingleObject(child,INFINITE);
                    CloseHandle(child);
                }else menuNotice="Could not open the map editor.";
#else
                if(launchGame(start,original," --editor"))
                    menuNotice="Windows could not open the map editor.";
#endif
                menuDirty=1;
                now=GetTickCount();
            }
            if(menuPage==CREDITS)advanceCredits(now);
            if(titleScreen && !loadWait[0])pumpAudio();
            if(liveLoss && !loadWait[0]){
                pending+=lossFirst?1.f/30:fminf(.1f,(now-prev)*.001f);
                lossFirst=0;
                while(pending>=1.f/30){
                    lossTick();
                    pending-=1.f/30;
                }
#ifdef __EMSCRIPTEN__
                EM_ASM({
                    self.gameFrame=({tick:$0,outcome:$1,actions:$2,control:0,anim:$3,level:$4,hp:$5});
                },ticks,D_800B6AD8,D_80086814,D_8007A7A8->body->anim,D_800B6AD4,D_800B2F10->health);
#endif
            }
            if(failureTest && !loadWait[0] && !lossLeaving)cinemaCapture="native/build/failure.bmp";
            drawMenu(hwnd,dc);
            if(lossLeaving){
                if(!D_8008897C)menuChoose(hwnd);
            }else if(failureTest && !loadWait[0])checkFailureMenu(hwnd,failureTest);
            if(saveTest==1){
                if(!ticks){
                    checkTitleInput(hwnd,dc);
                    if(battle==1){
                        clickMenuRow(hwnd,titleBonusRow);
                        checkArmyMenu(hwnd,dc);
                        cinemaKey(hwnd,VK_ESCAPE);
                        CHECK(menuPage==ROOT_MENU && menuRow==titleBonusRow);
                        cinemaKey(hwnd,VK_HOME);
                    }
                    cinemaKey(hwnd,VK_RETURN);
                    CHECK(!menuPage);
                }else{
                    checkInventoryInput(hwnd,dc);
                    SendMessageA(hwnd,WM_KEYDOWN,VK_DOWN,0);
                    SendMessageA(hwnd,WM_KEYDOWN,VK_RETURN,0);
                    CHECK(readSave(0) && saveSuccess);
                    goto done;
                }
            }
            prev=now;
            MsgWaitForMultipleObjects(0,NULL,FALSE,16,QS_ALLINPUT);
            continue;
        }
        // Build the first moving mesh and skeleton poses before drawing.
        if(intro>=0){
            gamepadDeactivate();
            if(playMovie(hwnd,dc,intro)<0)goto done;
            if(title && pictures && (!beginPicture(hwnd,dc,base,0) || !pictureStep(hwnd,dc,1)))goto done;
            intro=-1;
            resetMouse();
            now=prev=GetTickCount();
        }
        LARGE_INTEGER frameStart;
        int timed=frameHz.QuadPart>0 && actors.count>=512 && QueryPerformanceCounter(&frameStart);
        float dt=proof || saveTest || !ticks?1.f/30:fminf(.1f,(now-prev)*.001f);
        if(renderFrames)renderBenchmarkTick();
        else if(!routeFrame)pending+=dt;
        while(pending>=1.f/30){
            if(!proof && !saveTest && saber.stop){saber.stop--;pending-=1.f/30;continue;}
            advanceMoving();
            if(scenario==MOUSE || scenario==GUARD){
                if(scenario==MOUSE && frames==14){
                    // Block and release between ticks, immediately followed by
                    // the third left-click. All three strikes must play.
                    SendMessageA(hwnd,WM_RBUTTONDOWN,MK_RBUTTON,0);
                    SendMessageA(hwnd,WM_RBUTTONUP,0,0);
                }
                if(frames==1 || frames==7 || frames==14){
                    CHECK(SendMessageA(hwnd,WM_MOUSEACTIVATE,(WPARAM)hwnd,MAKELPARAM(HTCLIENT,WM_LBUTTONDOWN))==MA_ACTIVATE);
                    SendMessageA(hwnd,WM_LBUTTONDOWN,MK_LBUTTON,0);
                    SendMessageA(hwnd,WM_LBUTTONUP,0,0);
                }
                if(frames==64)SendMessageA(hwnd,WM_RBUTTONDOWN,MK_RBUTTON,0);
                if(frames==119)SendMessageA(hwnd,WM_RBUTTONUP,0,0);
            }
            runTick(!proof && !saveTest && following && GetForegroundWindow()==hwnd,walkProof || (saveTest && ticks<55),fight);
            audioTick();
            if(scenario)checkStep(frames);
            if(failureTest)stageFailure(failureTest);
            if(saveTest && battle)CHECK(D_800B6AD8!=3);
            if((!proof || scenario==FINISH) && progressionAfterTick(hwnd,original))goto done;
            if(menuPage){pending=0;break;}
            pending-=1.f/30;
        }
        if(menuPage){prev=now;continue;}
        if(saveTest && !failureTest && ticks>=100)SendMessageA(hwnd,WM_KEYDOWN,VK_ESCAPE,0);
        if(!proof && GetForegroundWindow()==hwnd) move(dt);
        if(following)follow();
        prev=now;
        RECT r;GetClientRect(hwnd,&r);
        int w=r.right,h=r.bottom;
        if(renderFrames){
            CHECK(w==1280 && h==720 && !!IsWindowVisible(hwnd)==renderBench.visible);
            CHECK(!IsIconic(hwnd));
        }
        if(tour)CHECK(w==1280 && h==720);
        if(w && h){
            drawFrame(w,h,battle,shieldTest,inspectView?&routeView:NULL);
#ifdef __EMSCRIPTEN__
            /* Expose the last normal camera frame to browser diagnostics. */
            EM_ASM({
                self.gameFrame=({tick:$0,x:$1,y:$2,z:$3,hp:$4,actors:$5,level:$6,battle:$7,
                    attack:$8,block:$9,speech:$10,droids:$11,control:$12,
                    shots:$13?Array.from(HEAPU32.subarray($13>>2,($13>>2)+3)):[0,0,0],actions:$14,
                    audible:Array.from(HEAPU32.subarray($15>>2,($15>>2)+3))});
            },ticks,D_8007A7A8->at.x,D_8007A7A8->at.y,D_8007A7A8->at.z,D_800B2F10->health,
              actors.count,D_800B6AD4,deployment,mouse.left,mouse.right,startsAudio[SPEECH_BUS],drill?drill->count:0,
              D_8007A7A8->mode==PLAYER_PLAYS && D_8007774C!=INPUT_TALK && !D_800B84F4.on,
              drill?drill->shots:NULL,D_80086814,audible);
            EM_ASM({
                Object.assign(self.gameFrame,{strikes:$0,bladeHits:$1,deflections:$2,blade:$3,heading:$4,
                    hanging:$5,anim:$6});
            },saberStrikes,saberHits,saberDeflections,D_8007A7A8->bladeOut,D_8007A7A8->around,
              D_8007A7A8->state==STATE_HANG,D_8007A7A8->body?D_8007A7A8->body->anim:-1);
            if(drill)EM_ASM({
                Object.assign(self.gameFrame,{shockHits:$0,shockKills:$1,npcShots:$2,npcHits:$3});
            },drill->shockHits,drill->shockKills,drill->npcShots,drill->npcHits);
            if(battle==swampLevelId)EM_ASM({
                Object.assign(self.gameFrame,{aboard:$0,vx:$1,vy:$2,collisions:$3,rounds:$4,
                    kills:$5,reunion:$6,turn:$7,gunHits:$8,scouts:$9});
            },channel.aboard,channel.velocity.x,channel.velocity.y,channel.collisions,
              channel.shots,channel.kills,channel.ending,channel.heading,combatStats.hits,
              channel.kills-!!(channelFallen&65536)-!!(channelFallen&131072));
            if(field.ready)EM_ASM({
                Object.assign(self.gameFrame,{fighter:$0,rounds:$1,gunHits:$2,gunKills:$3});
            },field.ship.mode,field.fired,field.hits,field.kills);
#endif
            if(renderFrames){
                if(renderBenchmarkSwap(dc,w,h,renderFrames))break;
                continue;
            }
            if(tour){
                CHECK(!D_800B7818 && !D_8007A7A8->dead && !levelFailed() && glGetError()==GL_NO_ERROR);
                if(ticks>=tourFirst)tourWrite(w,h);
                if(!tourLast && tourFrames++%150==75){
                    char path[64];snprintf(path,sizeof path,"native/build/tour-%u.bmp",tourFrames/150);
                    captureTo(path,w,h);
                }
                CHECK(SwapBuffers(dc));
                if(D_800B6AD8==3 || ticks==tourLast){
                    CHECK(!tourLast || ticks==tourLast);
                    CHECK(!fclose(tourOut));
                    fclose(route);
                    printf("Recorded through tick %u health %d won %d\n",ticks,D_800B2F10->health,D_800B6AD8==3);
                    break;
                }
                frames++;
                continue;
            }
            if(routeFrame){capture(w,h);CHECK(glGetError()==GL_NO_ERROR);break;}
            if(proof && frames==(battle?99:shieldTest?119:fight?41:30)) capture(w,h);
            if(shieldTest){
                CHECK(glGetError()==GL_NO_ERROR && SwapBuffers(dc));
                if(frames++==119){
                    int count=0,mobile=0;
                    for(int i=0;i<haloCapacity;i++)if(halos[i].body){
                        Body *body=halos[i].body;
                        CHECK(body->halo==i);
                        printf("Halo %d %s at %d %d %d\n",i,body->kind->name,body->x,body->y,body->z);
                        if(_strnicmp(body->kind->name,"destroyr",8))continue;
                        Actor *owner=halos[i].owner;
                        CHECK(owner && owner->body==body && owner->health>0 && owner->anim!=2);
                        if(battle || owner==target->actor)count++;
                        if(battle && squadDistance(owner->at,(SVec){owner->spawn->x,owner->spawn->y,owner->spawn->z})>=240)mobile++;
                    }
                    if(battle)CHECK(mobile>=2 && count>=2 && !shieldedRolls);
                    else CHECK(count==1);
                    CHECK(drawnHalos && !D_800B7818);
                    if(!battle)checkShocks();
                    break;
                }
                continue;
            }
            CHECK(glGetError()==GL_NO_ERROR && SwapBuffers(dc));
            drillFrame();
            if(++frames==checkFrameCount(battle,fight,garden) && proof){
                if(scenario)checkWorld();
                if(fight)checkFight(garden);
                if(battle==1){
                    printf("Battle: %u shots, energy balls %d, opposing fire %d, errors %d\n",fired,balls,opposing,D_800B7818);
                    CHECK(balls && opposing && !D_800B7818);
                    verifyDomes();verifyLaunchers();verifyTanks();
                }
                break;
            }
        }
        if(!proof && !saveTest){
            DWORD wait=12;
            LARGE_INTEGER end;
            if(timed && w && h && GetForegroundWindow()==hwnd && !IsIconic(hwnd) && QueryPerformanceCounter(&end))
                wait=battleFrameWait(end.QuadPart-frameStart.QuadPart,frameHz.QuadPart);
            waitForGameFrame(wait,!w || !h || IsIconic(hwnd));
        }
    }
done:
    if(channel.mode)channelCastFree();
    free(loading.pixels);
    if(field.ready){
        resetMouse();
        if(field.hills)glDeleteLists(field.hills,1);
        spaceFleetFree();
    }
    gamepadDeactivate();
    closeLoadWait();
    free(inputs);
    closeAudio();
    freeStatusArt();
    if(menuTexture)glDeleteTextures(1,&menuTexture);
    if(stepTexture)glDeleteTextures(1,&stepTexture);
    if(fxPictures[0])glDeleteTextures(FX_SMOKE+SMOKE_FRAMES,fxPictures);
    for(int i=0;i<SMOKE_FRAMES;i++)free(missileSmoke[i].points);
    terrainFadeFinish();
    freeWeaponLights();
    worldFree(&terrainDraw);
    free(animFaces);free(cityMesh);
    sceneryFree();
    free(cityRun);
    free(waves);freeCrates();free(active);freeModels();free(mesh);free(contacts);free(holds.items);freeSurfaces();free(file);
    drillModelsFree();
    drillForgetRoutes();
    free(drill);
    free(shocks);free(halos);free(squad);free(tankPilots);free(mission.states);free(mission.spawns);
    free(spider.spawns);free(spider.scripts);
cleanupWindow:
#ifndef __EMSCRIPTEN__
    wglMakeCurrent(NULL,NULL);wglDeleteContext(rc);ReleaseDC(hwnd,dc);DestroyWindow(hwnd);
#endif
    return exitCode;
}

int main(int argc,char **argv){
    int code=runGame(argc,argv);
#ifdef __EMSCRIPTEN__
    // Asyncify resumes the Wasm export directly after a dialog or sleep.
    // callMain's implicit exit already ran while that export was suspended.
    // Notify the worker before returning: exit() would throw ExitStatus
    // into a Promise callback. Worker finish() also guards normal onExit.
    EM_ASM({Module['onExit']?.($0);},code);
#endif
    return code;
}
