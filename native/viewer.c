#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <stdint.h>
#undef near
#undef far
#include "build/relocate.inc"
#include "actor.h"
#include "task.h"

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
static int useBuilt;
static u8 *readFile(const char *name,const char *ext,unsigned *size){
    char path[MAX_PATH];
    if(useBuilt){
        CHECK(snprintf(path,sizeof path,"modding/built/%s.%s",name,ext)<MAX_PATH);
        if(GetFileAttributesA(path)==INVALID_FILE_ATTRIBUTES){
            CHECK(GetLastError()==ERROR_FILE_NOT_FOUND);
            CHECK(_stricmp(name,"GARDEN") || strcmp(ext,"VRM"));
            CHECK(snprintf(path,sizeof path,"modding/extracted/%s.%s",name,ext)<MAX_PATH);
        }
    }else CHECK(snprintf(path,sizeof path,"%s.%s",name,ext)<MAX_PATH);
    printf("Loading %s\n",path);
    FILE *f=fopen(path,"rb");
    CHECK(f && !fseek(f,0,SEEK_END));
    long n=ftell(f);
    CHECK(n>0);
    rewind(f);
    u8 *p=malloc(n);
    CHECK(p && fread(p,1,n,f)==(size_t)n);
    fclose(f);
    *size=n;
    return p;
}

static void relocate(const char *name){
    file=readFile(name,"LVL",&length);
    Level *l=D_8009A9A0=(Level*)span(0,sizeof(Level));
    // Preflight nested offsets dereferenced by the recovered loader.
    for(int i=0;i<3;i++){
        unsigned at=(unsigned[]){24,32,332}[i];
        u32 count=word(file+at);
        CHECK(count<=65535);
        u8 *table=span(word(file+at+4),count*4);
        for(unsigned j=0;j<count;j++){
            u8 *record=span(word(table+4*j),i==0?116:i==1?12:100);
            if(i==0) span(word(record+60),*(u16*)(record+58)*sizeof(AnimSounds));
        }
    }
    u8 *world=span(word(file+20),28);
    unsigned last=0;
    for(int i=8;i<=20;i+=4){
        unsigned off=word(world+i);
        CHECK(off>last && off<=length-(world+28-file));
        last=off;
    }
    CHECK(word(world+20)-word(world+16)>=512);
    l->modelPoints=(u32*)span(word(file),0);
    l->modelFaces=(u32*)span(word(file+4),0);
    func_80012DCC(); func_80012EE0(); func_80012F54(); func_8001300C();
    func_80013060(); func_80013080(); func_800130A0(); func_80013040(); func_80013138();
    printf("%s: %d spawns, %d scripts\n",name,l->spawnCount,l->unk20);
}

#include "runtime.h"

typedef struct {float x,y,z;} Vec;
typedef struct {Vec p; float u,v;} Vertex;
static Vertex *mesh;
static u32 *faceFlags;
static unsigned vertices,capacity,faces;
static Vec eye;
static float yaw,pitch;
static unsigned atlasSize;
#include "models.h"
static GLuint worldTexture;
static void textures(const char *name){
    // VRJ contains 256 strips of 4-bit indices and 16-entry RGB555 palettes.
    unsigned size;
    u8 *data=readFile(name,"VRJ",&size);
    unsigned stride=word(data)&65535;
    CHECK(stride>=16 && size==4+stride*512);
    u16 *pixels=(u16*)(data+4);
    unsigned count=(D_8009A994-D_8009A990)/24;
    atlasSize=1024;
    while(atlasSize<4096 && atlasSize*atlasSize<count*64*64) atlasSize*=2;
    CHECK(count<=4096);
    u8 *rgba=calloc(atlasSize*atlasSize,4);
    CHECK(rgba);
    for(unsigned i=0;i<count;i++){
        u8 *desc=D_8009A990+24*i;
        u32 t=word(desc);
        int x0=((t&15)-5)*256+((t>>15)&255), y0=(t>>23)&255;
        unsigned pal=(t>>6)&255;
        unsigned ox=i*64%atlasSize,oy=i*64/atlasSize*64;
        for(int y=0;y<64;y++) for(int x=0;x<64;x++){
            int sx=x0+x,sy=y0+y;
            if(sx<0 || sx>=stride*4 || sy>=256) continue;
            int index=(pixels[sy*stride+sx/4]>>(4*(sx%4)))&15;
            u16 c=pixels[pal*stride+index];
            u8 *out=rgba+4*((oy+y)*atlasSize+ox+x);
            for(int k=0;k<3;k++) out[k]=((c>>(5*k))&31)*255/31;
            out[3]=c?255:0;
        }
    }
    glGenTextures(1,&worldTexture);glBindTexture(GL_TEXTURE_2D,worldTexture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,atlasSize,atlasSize,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    free(data);free(rgba);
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
static void block(int x,int y,int z,u32 b){
    if(!b) return;
    unsigned delta=(b>>9)&0xffffc;
    CHECK(delta<D_8009A990-D_8009A998);
    u8 *p=D_8009A998+delta;
    Vec points[32]={0};
    for(int i=0;i<8;i++) points[i+1]=point(x,y,z,b,(i&1)*256,(i&2)*128,(i&4)*64);
    unsigned head;
    do{
        head=take(&p);
        for(int i=head&31;i;i--){
            unsigned w=take(&p);
            points[w>>27]=point(x,y,z,b,((w>>3)&255)*2,((w>>11)&255)*2,256-((w>>20)&127)*4);
        }
        for(int i=(head>>6)&63;i>=0;i--){
            unsigned w=take(&p),kind=w&4095;
            if(!kind) kind=take(&p);
            if(!(w>>27)){take(&p);continue;}
            CHECK(kind<(D_80099128-D_8009A994)/8);
            unsigned tex=word(D_8009A994+8*kind+4)&4095;
            CHECK(tex<(D_8009A994-D_8009A990)/24);
            u8 *uv=D_8009A990+24*tex+4;
            int ids[]={w>>27,(w>>22)&31,(w>>17)&31,(w>>12)&31};
            if(vertices+6>capacity){
                capacity=capacity?capacity*2:65536;
                CHECK(capacity<=8388608);
                mesh=realloc(mesh,sizeof(Vertex)*capacity);
                faceFlags=realloc(faceFlags,sizeof(u32)*(capacity/3+1));
                CHECK(mesh && faceFlags);
            }
            int order[]={0,1,2,2,1,3};
            for(int j=0;j<(ids[2]==ids[3]?3:6);j++){
                int k=order[j];
                float u=tex*64%atlasSize+uv[k*2]+.5f;
                float v=tex*64/atlasSize*64+uv[k*2+1]+.5f;
                if(j%3==0)faceFlags[vertices/3]=word(D_8009A994+8*kind);
                mesh[vertices++]=(Vertex){points[ids[k]],u/atlasSize,v/atlasSize};
            }
            faces++;
        }
    }while(head&32);
}
static void cells(void){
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
                unsigned a=word(q),start=(word(q+4)&0x1ffff)*4;
                for(int z=(a>>18)&127;z<a>>25;z++,start+=4){
                    CHECK(start+4<=D_8009A990-D_8009A998);
                    block((x-128)*256,(y-128)*256,(z-128)*256,word(D_8009A998+start));
                }
            }
            p+=2;
        }
    }
    printf("%u polygons, %u triangles\n",faces,vertices/3);
    fflush(stdout);
}
static void capture(int w,int h){
    BITMAPFILEHEADER header={0};
    BITMAPINFOHEADER info={0};
    info.biSize=sizeof info;info.biWidth=w;info.biHeight=h;info.biPlanes=1;info.biBitCount=24;
    unsigned bytes=((3*w+3)&~3)*h;
    header.bfType=0x4d42;header.bfOffBits=sizeof header+sizeof info;header.bfSize=header.bfOffBits+bytes;
    void *rgb=malloc(bytes);
    CHECK(rgb);
    glReadPixels(0,0,w,h,GL_BGR_EXT,GL_UNSIGNED_BYTE,rgb);
    FILE *f=fopen("native/build/level.bmp","wb");
    CHECK(f);
    fwrite(&header,sizeof header,1,f);fwrite(&info,sizeof info,1,f);fwrite(rgb,1,bytes,f);
    fclose(f);free(rgb);
}
#include "world.h"
static int following=1;
static float cameraDistance=480;
static void follow(void){
    Player *p=D_8007A7A8;
    float d=cameraDistance*cosf(pitch);
    eye=(Vec){p->at.x-d*sinf(yaw),p->at.y-d*cosf(yaw),p->at.z+125-cameraDistance*sinf(pitch)};
}
static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_KEYDOWN && w=='F' && !(l&(1L<<30))){
        following=!following;
        if(following){pitch=-.44f;yaw=-D_8007A7A8->around/651.89865f;follow();}
        return 0;
    }
    if(msg==WM_CLOSE || (msg==WM_KEYDOWN && w==VK_ESCAPE)){PostQuitMessage(0);return 0;}
    return DefWindowProcA(hwnd,msg,w,l);
}
static int down(int key){return (GetAsyncKeyState(key)&0x8000)!=0;}
static void move(float dt){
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
#include "play.h"
int main(int argc,char **argv){
    setvbuf(stdout,NULL,_IONBF,0);
    const char *name=NULL;
    int original=0,battle=0,walkProof=0,fight=0,captureProof=0,exitProof=0;
    for(int i=1;i<argc;i++){
        if(!strcmp(argv[i],"--original"))original=1;
        else if(!strcmp(argv[i],"--battle"))battle=1;
        else if(!strcmp(argv[i],"--capture"))captureProof=1;
        else if(!strcmp(argv[i],"--test-exit"))exitProof=1;
        else if(!strcmp(argv[i],"--test-return"))exitProof=2;
        else if(!strcmp(argv[i],"--fight"))fight=1;
        else if(!strcmp(argv[i],"--walk"))walkProof=1;
        else if(!name && argv[i][0]!='-')name=argv[i];
        else {fprintf(stderr,"Unexpected argument: %s\n",argv[i]);return 2;}
    }
    if(!name)name="GARDEN";
    const char *base=strrchr(name,'/');
    if(!base)base=strrchr(name,'\\');
    base=base?base+1:name;
    int garden=!_stricmp(base,"GARDEN");
    char path[MAX_PATH];
    if(base==name && !original){
        CHECK(snprintf(path,sizeof path,"modding/built/%s.LVL",base)<MAX_PATH);
        useBuilt=GetFileAttributesA(path)!=INVALID_FILE_ATTRIBUTES;
    }
    if(original || (base==name && !useBuilt)){
        CHECK(snprintf(path,sizeof path,"modding/extracted/%s",base)<MAX_PATH);
        name=path;
    }
    int proof=fight || walkProof || captureProof || exitProof;
    CHECK(battle+!!exitProof+fight+walkProof<=1);
    CHECK(!garden || exitProof!=2);
    CHECK(!battle || (garden && useBuilt));
    CHECK(!exitProof || (useBuilt && (garden || !_stricmp(base,"FEDSHIP"))));
    CHECK(!fight || garden || !_stricmp(base,"FEDSHIP"));
    relocate(name);
    SVec a=D_8009A9A0->cameraFrom,b=D_8009A9A0->cameraAt;
    eye=(Vec){a.x,a.y,a.z};
    yaw=atan2f(b.x-a.x,b.y-a.y);
    pitch=atan2f(b.z-a.z,hypotf(b.x-a.x,b.y-a.y));
    WNDCLASSA wc={0};
    wc.style=CS_OWNDC;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandle(NULL);
    wc.hCursor=LoadCursor(NULL,IDC_ARROW);wc.lpszClassName="LevelView";
    CHECK(RegisterClassA(&wc));
    HWND hwnd=CreateWindowA(wc.lpszClassName,"Native | W/S move   A/D turn   Shift run   Space jump   Ctrl attack   B block   E use   F free camera",
        WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1280,800,NULL,NULL,wc.hInstance,NULL);
    CHECK(hwnd);
    HDC dc=GetDC(hwnd);
    PIXELFORMATDESCRIPTOR pf={0};
    pf.nSize=sizeof pf;pf.nVersion=1;pf.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
    pf.cColorBits=32;pf.cDepthBits=24;pf.iPixelType=PFD_TYPE_RGBA;
    int index=ChoosePixelFormat(dc,&pf);
    CHECK(index && SetPixelFormat(dc,index,&pf));
    HGLRC rc=wglCreateContext(dc);
    CHECK(rc && wglMakeCurrent(dc,rc));
    printf("%s %s\n",glGetString(GL_VERSION),glGetString(GL_RENDERER));
    textures(name);cells();loadModels(name);
    buildSurfaces();
    if(battle)cameraDistance=950;
    startGame(dc,fight?(garden?10:15):-1,battle,exitProof,garden);
    glEnable(GL_DEPTH_TEST);glEnable(GL_TEXTURE_2D);
    glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,.45f);
    glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glClearColor(.42f,.64f,.83f,1);
    ShowWindow(hwnd,SW_SHOW);
    DWORD prev=GetTickCount();
    int frames=0;
    float pending=0;
    for(;;){
        MSG msg;
        while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT)goto done;
            DispatchMessageA(&msg);
        }
        DWORD now=GetTickCount();
        float dt=proof?1.f/30:fminf(.1f,(now-prev)*.001f);
        pending+=dt;
        while(pending>=1.f/30){
            runTick(!proof && following && GetForegroundWindow()==hwnd,walkProof,fight);
            pending-=1.f/30;
        }
        if(!proof && GetForegroundWindow()==hwnd) move(dt);
        if(following)follow();
        prev=now;
        RECT r;GetClientRect(hwnd,&r);
        int w=r.right,h=r.bottom;
        if(w && h){
            glViewport(0,0,w,h);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            glMatrixMode(GL_PROJECTION);glLoadIdentity();
            double f=2.5*w/h;
            glFrustum(-f,f,-2.5,2.5,4,60000);
            glMatrixMode(GL_MODELVIEW);glLoadIdentity();
            glRotatef(-90-pitch*57.29578f,1,0,0);glRotatef(yaw*57.29578f,0,0,1);
            glTranslatef(-eye.x,-eye.y,-eye.z);
            glBindTexture(GL_TEXTURE_2D,worldTexture);
            glVertexPointer(3,GL_FLOAT,sizeof(Vertex),mesh);
            glTexCoordPointer(2,GL_FLOAT,sizeof(Vertex),&mesh[0].u);
            glDrawArrays(GL_TRIANGLES,0,vertices);
            drawModels();
            overlay(w,h);
            if(proof && frames==(battle?99:fight?41:30)) capture(w,h);
            CHECK(glGetError()==GL_NO_ERROR && SwapBuffers(dc));
            if(++frames==(battle?180:fight?(garden?330:150):31) && proof){
                if(fight)checkFight(garden);
                if(exitProof){
                    SVec expected=garden?(SVec){-5400,-10240,-24450}:exitProof==2?
                        (SVec){-1400,6700,-22016}:(SVec){3712,12928,-22016};
                    CHECK(teleports==1 && !D_800B7818);
                    CHECK(abs(D_8007A7A8->at.x-expected.x)<220 && abs(D_8007A7A8->at.y-expected.y)<220);
                }
                if(battle){
                    printf("Battle: %u shots, energy balls %d, opposing fire %d, errors %d\n",fired,balls,opposing,D_800B7818);
                    CHECK(balls && opposing && !D_800B7818);
                }
                break;
            }
        }
        MsgWaitForMultipleObjects(0,NULL,FALSE,12,QS_ALLINPUT);
    }
done:
    wglMakeCurrent(NULL,NULL);wglDeleteContext(rc);ReleaseDC(hwnd,dc);DestroyWindow(hwnd);
    freeModels();free(mesh);free(faceFlags);freeSurfaces();free(file);
    return 0;
}
