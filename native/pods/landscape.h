#ifndef NATIVE_POD_LANDSCAPE_H
#define NATIVE_POD_LANDSCAPE_H

#include "race.h"

/* One continuous strip, including the floor under the original arena.
   Cross sections run from the racing line outwards on each side:
   sand, two shoulders, scree, eroded ledges, rim and reverse slope. */
enum { POD_EDGE=6, POD_FOOT=8, POD_SPRING=13, POD_RIM=14, POD_BACK=17,
       POD_SPAN=12, POD_BATCH=8 };
typedef struct { Vec p; float light; } PodStone;
typedef struct {
    PodRoad road;
    PodStone side[2][POD_BACK+1];
    float d,turn;
    int arch;
} PodSection;
typedef struct { float u,v; unsigned char rgba[4]; Vec p; } PodGroundVertex;
typedef struct { unsigned first,count; float x0,y0,x1,y1; } PodGroundBatch;
static struct {
    PodGroundVertex *v;
    PodGroundBatch *batch;
    unsigned used,room,batches;
    float length;
} podGround;

static float podLandUnit(float x){return x<0?0:x>1?1:x;}
static float podLandNoise(unsigned i){
    i^=i>>16;i*=0x7feb352du;i^=i>>15;i*=0x846ca68bu;i^=i>>16;
    return (i&65535)/65535.f;
}
static PodStone podLandPoint(PodRoad r,float side,float along,float h,float light){
    return (PodStone){{r.x+r.rx*side-r.ry*along,r.y+r.ry*side+r.rx*along,
                       r.z+r.bank*side+r.grade*along+h},light};
}

/* Texel centres, inclusive crop. Several pictures in the 64-pixel slots
   abut unrelated artwork. Keep the filtering footprint inside each one. */
static void podLandQuad(unsigned tile,int u0,int v0,int u1,int v1,unsigned tint,
                        PodStone a,PodStone b,PodStone c,PodStone d){
    if(podGround.used+6>podGround.room){
        podGround.room=podGround.room?2*podGround.room:16384;
        podGround.v=realloc(podGround.v,podGround.room*sizeof *podGround.v);
        CHECK(podGround.v);
    }
    PodGroundBatch *box=&podGround.batch[podGround.batches-1];
    float u=tile*64%atlasSize+.5f,v=tile*64/atlasSize*64+.5f;
    PodStone q[]={a,b,c,d};
    for(int j=0;j<6;j++){
        int k=triangleOrder[j];
        PodGroundVertex *p=&podGround.v[podGround.used++];
        p->p=q[k].p;
        p->u=(u+((k&1)?u1:u0))/atlasSize;
        p->v=(v+((k&2)?v1:v0))/atlasSize;
        for(int m=0;m<3;m++){
            float channel=((tint>>(16-8*m))&255)*q[k].light;
            p->rgba[m]=(unsigned char)(channel>255?255:channel);
        }
        p->rgba[3]=255;
        if(p->p.x<box->x0)box->x0=p->p.x;
        if(p->p.x>box->x1)box->x1=p->p.x;
        if(p->p.y<box->y0)box->y0=p->p.y;
        if(p->p.y>box->y1)box->y1=p->p.y;
    }
}

/* Clip the outer slopes at the bisector to another stretch of road.
   The neighbouring samples also constrain the inside of tight bends. */
static float podLandRoom(const PodSection *s,int n,int i,int sign){
    PodRoad r=s[i].road;
    float room=r.half+4800;
    for(int j=0;j<n;j++){
        if(i==j)continue;
        float x=s[j].road.x-r.x,y=s[j].road.y-r.y;
        float projection=sign*(x*r.rx+y*r.ry);
        if(projection<=0)continue;
        float limit=.46f*(x*x+y*y)/projection;
        if(limit<room)room=limit;
    }
    return fmaxf(500,room-r.half);
}

/* The original east seating turns across the new approach. Its exposed
   steps rise 64 per 128 across, and 64 per 256 back from y=-9984.
   Run the scree up under those steps, then tuck it behind the first
   column. The west pit has its own floor all the way to x=-14080. */
static void podLandApproach(PodStone *p,PodRoad r,int sign,float fade,float grit){
    static const float east[]={400,454,560,780,1080,1460,1870,2502,3270,4270};
    static const float west[]={800,1370,2060,2830,3670,4530,5500,6600,7540,8300};
    float rise=podLandUnit((-r.y-9984)/768);
    float shelter=podLandUnit((-r.y-9216)/512);
    for(int j=0;j<=POD_BACK-POD_FOOT;j++){
        float x=sign>0?east[j]:west[j];
        float h=-4;
        if(sign>0){
            if(j>=1)h=fminf(1380+16*grit,512+192*rise+.49f*(x-454));
            if(j>=8)h+=(j-7)*(540+120*grit);
            h=-4+shelter*(h+4);
        }else if(j>=8)h+=shelter*((j==8?330:730)+150*grit);
        PodStone *v=p+POD_FOOT+j;
        PodStone bank=podLandPoint(r,sign*(r.half+x),0,h,.72f+.12f*grit+.04f*(j&1));
        v->p.x+=(bank.p.x-v->p.x)*(1-fade);
        v->p.y+=(bank.p.y-v->p.y)*(1-fade);
        v->p.z+=(bank.p.z-v->p.z)*(1-fade);
        v->light+=(bank.light-v->light)*(1-fade);
    }
}

static void podLandSection(PodSection *s,int n,int i,int outside){
    PodSection *row=s+i;
    PodRoad r=row->road;
    float d=row->d;
    float fade=podLandUnit(fminf(d-2560,podGround.length-13312-d)/2400);
    float sun=.84f*r.rx-.54f*r.ry,shadow=0;
    float span=podLandUnit(1.6f-.48f*abs(row->arch));
    for(int k=0;k<2;k++){
        int sign=k?1:-1;
        PodStone *p=row->side[k];
        float t=d+17033*k;
        float ridge=.5f+.5f*sinf(t*.00032f+1.2f*sinf(t*.00071f));
        float mesa=podLandUnit(2.8f*sinf(t*.00054f+.7f)-.55f);
        float tooth=podLandUnit(1.9f*sinf(t*.00157f)-.91f);
        float wind=.5f+.5f*sinf(t*.00019f);
        float grit=podLandNoise(431*k+i);
        float h=520+1680*ridge+1850*mesa+tooth*(600+1550*wind)+280*grit;
        h=fade*(h+(3100+270*grit-h)*span);
        if(sign*sun>0)shadow=h*fabsf(sun)*1.16f;
        float room=fade?podLandRoom(s,n,i,sign):800;
        float foot=fminf(room*.54f,490+wind*640+grit*195);
        foot=800+fade*(foot-800);
        float depth=fminf(room-foot,880+wind*1230+ridge*760);
        float base=-4*(1-fade);
        p[7]=podLandPoint(r,sign*(r.half+foot*.48f),0,base+fade*(8+grit*27),.90f);
        p[POD_FOOT]=podLandPoint(r,sign*(r.half+foot),0,base+fminf(.085f*h,fade*(50+75*grit)),.71f);
        if(i==0 || i>outside+2)continue;
        /* Alternating recessed seams and sunlit lips. Keep the heavier
           vertical cuts aligned through several strata of the same bluff. */
        static const float setback[]={.16f,.22f,.19f,.32f,.38f,.43f,.68f,.91f,1};
        static const float elevation[]={.12f,.30f,.34f,.47f,.66f,1,.96f,.69f,0};
        static const float value[]={.73f,.66f,.46f,.88f,.70f,.91f,1,.76f,.54f};
        float cut=.072f*sinf(t*.0023f)+.06f*(grit-.5f);
        float light=.86f-.17f*sign*sun+.16f*cosf(t*.0023f);
        for(int j=0;j<9;j++){
            float noise=podLandNoise(37*i+11*k+j)-.5f;
            float x=setback[j]+(cut+.065f*noise)*(j<7);
            float z=h*(elevation[j]+.051f*noise);
            if(j==8)z=-600;
            p[9+j]=podLandPoint(r,sign*(r.half+foot+depth*x),0,base+z,
                                 value[j]*(light+.14f*noise));
        }
        if(fade<1 && d>podGround.length/2)
            podLandApproach(p,r,sign,podLandUnit((-r.y-10752)/1376),grit);
    }
    for(int k=0;k<2;k++)for(int j=0;j<=POD_EDGE;j++){
        float x=(k?1:-1)*r.half*j/POD_EDGE;
        float shade=podLandUnit((shadow-r.half+(sun>0?x:-x))/460);
        float light=(1-.038f*j*j/36.f)*(1-.31f*fmaxf(shade,span));
        row->side[k][j]=podLandPoint(r,x,0,-4*(1-fade),light);
    }
    /* At the exit the raised profile collapses into the arena edge. */
    if(i==0)for(int k=0;k<2;k++)
        for(int j=POD_FOOT+1;j<=POD_BACK;j++)row->side[k][j]=row->side[k][POD_FOOT];
}

/* Carve the opening out of the wall's upper band. Both surfaces and
   the two end faces share the spring and crown vertices with the walls. */
static PodStone podLandArchPoint(const PodSection *s,int j,int top){
    PodStone a=s->side[0][POD_SPRING+top],b=s->side[1][POD_SPRING+top];
    if(j==0)return a;
    if(j==POD_SPAN)return b;
    float f=(float)j/POD_SPAN,x=2*f-1;
    float lift=sqrtf(1-x*x)*(top?560:920)+120*podLandNoise(j+37*(s->arch+3)+19*top);
    return (PodStone){{a.p.x+f*(b.p.x-a.p.x),a.p.y+f*(b.p.y-a.p.y),
                        a.p.z+f*(b.p.z-a.p.z)+lift},top?.96f:.51f};
}
static void podLandArch(const PodSection *a,const PodSection *b){
    for(int j=0;j<POD_SPAN;j++){
        for(int t=0;t<2;t++){
            const PodSection *end=t?b:a;
            podLandQuad(50,0,0,63,63,0xffd6af,
                        podLandArchPoint(a,j,t),podLandArchPoint(a,j+1,t),
                        podLandArchPoint(b,j,t),podLandArchPoint(b,j+1,t));
            if(abs(end->arch)==1)
                podLandQuad(9,0,63,63,0,0xffc194,
                            podLandArchPoint(end,j,0),podLandArchPoint(end,j+1,0),
                            podLandArchPoint(end,j,1),podLandArchPoint(end,j+1,1));
        }
    }
}

/* Small amber sill lamps become taller striped pylons on the outside
   of bends. The paired chevrons point towards the approaching apex. */
static void podLandMarker(const PodSection *s,int sign,int arena){
    PodRoad r=s->road;
    int bend=!arena && sign*s->turn<-.115f;
    float side=sign*(r.half+(arena?0:115)),w=arena?21:34;
    float depth=arena?65:32,h=arena?36:bend?434:154;
    PodStone lo[4],hi[4];
    for(int j=0;j<4;j++){
        float x=side+((j==0 || j==3)?-w:w),y=j<2?-depth:depth;
        lo[j]=podLandPoint(r,x,y,-15,.8f);
        hi[j]=podLandPoint(r,x,y,h,1);
    }
    for(int j=0;j<4;j++){
        int m=(j+1)%4;
        if(arena){
            podLandQuad(147,0,43,34,0,0xffffff,lo[j],lo[m],hi[j],hi[m]);
            continue;
        }
        PodStone a=lo[j],b=lo[m];
        for(int l=0;l<7;l++){
            PodStone c=hi[j],d=hi[m];
            c.p.z-=(h+15)*(6-l)/7;d.p.z-=(h+15)*(6-l)/7;
            if(l&1)podLandQuad(167,3,4,30,10,0xff7520,a,b,c,d);
            else podLandQuad(147,0,32,34,11,0xa8a8ac,a,b,c,d);
            a=c;b=d;
        }
    }
    podLandQuad(147,3,2,31,4,0xffffff,hi[0],hi[1],hi[3],hi[2]);
    if(!bend)return;
    podLandQuad(147,0,43,34,0,0x6c6060,
                podLandPoint(r,side-161,-depth-3,h-215,1),podLandPoint(r,side+161,-depth-3,h-215,1),
                podLandPoint(r,side-161,-depth-3,h+11,1),podLandPoint(r,side+161,-depth-3,h+11,1));
    for(int j=0;j<2;j++)for(int t=-1;t<=1;t+=2){
        float x=side+sign*(j*126-63);
        podLandQuad(167,0,0,24,24,0xff9024,
                    podLandPoint(r,x-sign*75,-42,h-102,1),podLandPoint(r,x-sign*10,-42,h-102,1),
                    podLandPoint(r,x+sign*16,-42,h-102+t*100,1),podLandPoint(r,x+sign*81,-42,h-102+t*100,1));
    }
}

static void podLandStrip(const PodSection *a,const PodSection *b,int i,int arena){
    int bridge=abs(a->arch)<=1 && abs(b->arch)<=1;
    for(int k=0;k<2;k++){
        const PodStone *p=a->side[k],*q=b->side[k];
        int apron=arena && a->road.y< -9216;
        int pit=!k && (apron || (!arena && a->d>=podGround.length-14336));
        for(int j=0;j<(!arena || apron?POD_BACK:POD_FOOT);j++){
            if(bridge && j==POD_SPRING)continue;
            unsigned seed=113*i+17*j+53*k;
            int mirror=(i+k)&1;
            if(j<POD_FOOT || (pit && j<15)){
                int detail=!arena && j>=POD_EDGE && podLandNoise(seed)<.19f;
                int tile=detail?865:((j+2*k+i/7)%4?2:5);
                int u=detail?51:63;
                podLandQuad(tile,(j&1)?u:0,mirror?63:0,(j&1)?0:u,mirror?0:63,
                            j<POD_EDGE?0xfff7eb:0xf3d9c0,p[j],p[j+1],q[j],q[j+1]);
            }else{
                int tile=j==POD_FOOT?43:j==15?5:(j==10 || j==13 || podLandNoise(seed)<.2f)?9:50;
                unsigned tint=j==10 || j==11?0xeaa37c:j>=POD_RIM?0xffdbb0:0xffbc90;
                podLandQuad(tile,mirror?63:0,tile==43?61:63,mirror?0:63,0,tint,
                            p[j],q[j],p[j+1],q[j+1]);
            }
        }
        int sign=k?1:-1;
        if(i%(arena?4:sign*a->turn<-.115f?3:6)==0)podLandMarker(a,sign,arena || i==0);
    }
    if(bridge)podLandArch(a,b);
}

static void podLandscapeInit(float length){
    CHECK(length>30000 && length<300000 && atlasSize && terrainDraw.texture && terrainDraw.tiles.count>865);
    if(podGround.v && podGround.length==length)return;
    free(podGround.batch);
    podGround.used=podGround.batches=0;
    podGround.length=length;
    int outside=(int)ceilf((length-15872)/320),n=outside+62;
    PodSection *s=calloc(n,sizeof *s);
    podGround.batch=calloc((n+POD_BATCH-1)/POD_BATCH,sizeof *podGround.batch);
    CHECK(s && podGround.batch);
    for(int i=0;i<n;i++){
        float d=i<outside?2560+(length-15872)*i/outside:length-13312+256*(i-outside);
        if(d>=length)d-=length;
        s[i].d=d;s[i].road=podRoad(d);s[i].arch=99;
        PodRoad ahead=podRoad(d+2250);
        s[i].turn=s[i].road.ry*ahead.rx-s[i].road.rx*ahead.ry;
    }
    /* Three distinct crossings, biased to the straighter portions. */
    for(int j=0;j<3;j++){
        int mid=outside*(2+3*j)/10,best=mid;
        for(int i=mid-10;i<=mid+10;i++)
            if(fabsf(s[i].turn)<fabsf(s[best].turn))best=i;
        for(int i=-3;i<=3;i++)s[best+i].arch=i;
    }
    for(int i=0;i<n;i++)podLandSection(s,n,i,outside);
    for(int i=0;i<n;i++){
        if(!(i%POD_BATCH))
            podGround.batch[podGround.batches++]=(PodGroundBatch){podGround.used,0,1e9f,1e9f,-1e9f,-1e9f};
        podLandStrip(s+i,s+(i+1)%n,i,i>=outside);
        PodGroundBatch *b=&podGround.batch[podGround.batches-1];
        b->count=podGround.used-b->first;
    }
    free(s);
}

static void podLandscape(float distance){
    PodRoad r=podRoad(distance);
    glPushAttrib(GL_ENABLE_BIT|GL_CURRENT_BIT|GL_TEXTURE_BIT|GL_DEPTH_BUFFER_BIT|GL_LIGHTING_BIT);
    glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glDisable(GL_ALPHA_TEST);
    glDisable(GL_LIGHTING);glShadeModel(GL_SMOOTH);
    glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,terrainDraw.texture);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glInterleavedArrays(GL_T2F_C4UB_V3F,sizeof *podGround.v,podGround.v);
    for(unsigned i=0;i<podGround.batches;i++){
        const PodGroundBatch *b=&podGround.batch[i];
        float dx=fmaxf(0,fmaxf(b->x0-r.x,r.x-b->x1)),dy=fmaxf(0,fmaxf(b->y0-r.y,r.y-b->y1));
        if(dx*dx+dy*dy<24500.f*24500.f)glDrawArrays(GL_TRIANGLES,b->first,b->count);
    }
    glPopClientAttrib();glPopAttrib();
}
#endif
