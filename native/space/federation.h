#ifndef NATIVE_SPACE_FEDERATION_H
#define NATIVE_SPACE_FEDERATION_H
#include "shipyard.h"

/* The bay is the origin. In the blockade shots (movies 03, 04 and 07)
   the gap between the blunt bows spans about a fifth of the diameter,
   and the ball about a quarter. Keep the full flight deck inside the bow. */
enum { TF_AXIS=464, TF_RADIUS=1340, TF_BALL=352 };

/* One quadrant of a rib, from the dorsal spine down into the service trench.
   The last two columns describe the skin leading to the next chine. */
typedef struct {float x,h; int tile; unsigned tint;} TfChine;
static const TfChine tfRib[]={
    {0,164,248,0xe0e7ec},{62,164,123,0x85929d},{73,151,252,0xdde5eb},
    {143,147,248,0xa0b2bd},{160,132,248,0xd9e4e9},{238,104,252,0xd7dfe1},
    {280,65,248,0xedf3f5},{280,44,123,0x838d95},{264,36,121,0x82929c},
    {264,0,0,0}
};
/* Negative stations fan out from the docking block. The last section of
   the shoulder is tangent to the circular run at station zero. */
static SpaceVec tfPoint(int side,float station,float x,float h){
    float r=TF_RADIUS-280+x,a=-.53f+station*(2.10079633f/36);
    float w=r*cosf(a),y=1000+r*sinf(a);
    if(station<=-1){
        float t=station+2;
        w=TF_AXIS+130*t+(.68f+.44f*t)*x;
        y=182*t;
        h*=5.f/9+.22f*t;
    }else if(station<0){
        float t=station+1,u=1-t;
        float end=r*cosf(.53f),rise=1000-r*sinf(.53f)-182;
        float bend=end-.63f*rise*tanf(.53f);
        w=(TF_AXIS+130+1.12f*x)*u*u+2*u*t*bend+end*t*t;
        y=182+rise*(.74f*u*t+t*t);
        h*=(5.f/9+.22f)*(1-t)+t;
    }else if(station==36){
        w=0;
    }
    return scV(TF_AXIS+side*w,y,20+.206f*y+h);
}
static void tfStrip(int side,float a,float b,float x,float h,float r,float k,
                    int tile,unsigned ink,float u){
    scPanel(tfPoint(side,a,x,h),tfPoint(side,b,x,h),tfPoint(side,b,r,k),
            tfPoint(side,a,r,k),tile,ink,u,1);
}
/* Low stepped buildings follow the curve and the ship's rake. */
static void tfBlock(int side,float a,float b,float x,float w,float l,float h,int tile,unsigned ink){
    tfStrip(side,a,b,x,l,x,h,tile,scShade(ink,.71f),2);
    tfStrip(side,a,b,x+w,l,x+w,h,tile,scShade(ink,.55f),2);
    tfStrip(side,a,b,x,h,x+w,h,248,ink,2);
    for(int i=0;i<2;i++){
        float s=i?b:a;
        scQuad(tfPoint(side,s,x,l),tfPoint(side,s,x+w,l),tfPoint(side,s,x+w,h),
               tfPoint(side,s,x,h),tile,scShade(ink,i?.48f:.87f));
    }
}
static void tfArm(int side){
    for(int i=-2;i<36;i++){
        float a=i,b=i+1;
        for(int edge=-1;edge<=1;edge+=2)for(int up=-1;up<=1;up+=2){
            for(int j=0;j<9;j++){
                TfChine p=tfRib[j],q=tfRib[j+1];
                float lateral=-edge*(.48f*side*cosf(-.53f+i*.05835545f)+.61f*sinf(-.53f+i*.05835545f));
                float light=.54f+.42f*fmaxf(0,.64f*up+(j>=5?.8f:.23f)*lateral);
                if(up<0)light*=.64f;
                unsigned ink=scShade(p.tint,light*(1+.042f*((i*7+j*3+17)%5-2)));
                int steps=i==-1?6:i==-2?3:1;
                for(int n=0;n<steps;n++){
                    float s=a+n/(float)steps,t=a+(n+1.f)/steps;
                    tfStrip(side,s,t,edge*p.x,up*p.h,edge*q.x,up*q.h,p.tile,
                            n==1||n==4?scShade(ink,.89f):ink,1);
                }
                if(i>=0 && i%3==0 && j<7){
                    /* Raised radial clamps, split at each change of slope. */
                    tfStrip(side,a+.04f,a+.12f,edge*p.x*1.009f,up*p.h*1.015f,
                            edge*q.x*1.009f,up*q.h*1.015f,123,SC_DETAIL|0x8c989f,1);
                }
            }
        }
        if(i<0){
            for(int e=-1;e<=1;e+=2)for(int k=0;k<6;k++){
                float s=a+k/6.f,r=e*266;
                tfStrip(side,s+.02f,s+.144f,r,-22,r,-3,215,SC_DETAIL|0x858387,2);
                tfStrip(side,s+.03f,s+.12f,r,10,r,16,213,SC_LIT|0xdfecf4,3);
            }
            continue;
        }
        for(int e=-1;e<=1;e+=2){
            float r=e*265;
            if(i%6==2 || i%6==3){
                tfStrip(side,a+.05f,b-.05f,r,-28,r,28,179,SC_DETAIL|0x889599,1);
                tfStrip(side,a+.2f,b-.2f,e*266,19,e*266,22,223,SC_LIT|0x8ec4cf,1);
            }else{
                for(int n=0;n<6;n++){
                    float s=a+.08f+n*.15f,z=n%3==1?12:9;
                    tfStrip(side,s,s+.09f,r,z,r,z+4,SC_PLAIN,SC_LIT|0xd0e4ed,1);
                }
                tfStrip(side,a+.1f,b-.1f,r,-26,r,-9,215,SC_DETAIL|0x686777,3);
            }
        }
        if(i%6!=0){
            float h=178+(i*7)%11;
            tfBlock(side,a+.01f,b-.03f,-47,94,156,h,123,0xabb8bf);
            tfBlock(side,a+.11f,b-.18f,-37,43,h-4,h+9,203,0xe1e7ea);
            tfStrip(side,a+.1f,b-.14f,-48,169,-48,174,213,SC_LIT|0xd4e6f4,4);
            if(i%3==1){
                tfBlock(side,a+.24f,a+.62f,12,28,h-3,h+20,121,0xe4e9ed);
                tfBlock(side,a+.37f,a+.46f,22,6,h+17,h+39,123,0xe0e3ed);
            }
        }
    }
    for(int i=0;i<4;i++){
        float a=-.98f+i*.25f,h=147+i*10;
        tfBlock(side,a,a+.21f,-48,96,h-32,h,252,0xb9bcca);
        tfBlock(side,a+.04f,a+.17f,-34,68,h-9,h+8,123,0xd4c3a9);
    }
}

static void tfFace(float x,float y,float l,float r,float b,float t,int tile,unsigned ink){
    scQuad(scV(x+l,y,b),scV(x+r,y,b),scV(x+r,y,t),scV(x+l,y,t),tile,ink);
}
static void tfProw(int side){
    float x=TF_AXIS*(1+side);
    for(int s=-1;s<=1;s+=2){
        /* Follow the actual mouth rib all the way around its perimeter. */
        for(int up=-1;up<=1;up+=2){
            for(int j=0;j<5;j++){
                SpaceVec p=tfPoint(side,-2,side*s*tfRib[j].x,up*tfRib[j].h);
                SpaceVec q=tfPoint(side,-2,side*s*tfRib[j+1].x,up*tfRib[j+1].h);
                scQuad(p,q,scV(q.x,0,20+up*20),scV(p.x,0,20+up*20),
                       j==1||j==3?123:248,scShade(j>=4?0xb9c7cf:0xe1e6ec,up>0?.95f:.54f));
            }
            SpaceVec p=tfPoint(side,-2,side*s*238,up*104);
            SpaceVec q=tfPoint(side,-2,side*s*280,up*65);
            SpaceVec u=tfPoint(side,-2,side*s*280,up*44);
            SpaceVec v=tfPoint(side,-2,side*s*264,up*36);
            scQuad(p,q,u,v,252,up>0?0xc5d3df:0x596572);
            scTri(p,v,scV(p.x,0,v.z),123,0x949da6);
        }
        tfFace(x,0,s*80,s*264*.68f,0,40,SC_PLAIN,0x62636b);
        /* Keep the central 32 m square on each mount exactly at y=0. */
        tfFace(x,-1,s*111,s*113,8,43,248,SC_DETAIL|0xe2c09d);
        tfFace(x,-1,s*147,s*149,8,43,248,SC_DETAIL|0xe2c09d);
        tfFace(x,-1,s*111,s*149,6,8,123,SC_DETAIL|0xc8b495);
        tfFace(x,-1,s*111,s*149,43,45,123,SC_DETAIL|0xc8b495);
        for(int i=0;i<3;i++)
            tfFace(x,-1,s*157,s*171,8+i*9,11+i*9,SC_PLAIN,SC_LIT|0xffb45c);
        tfFace(x,-.5f,s*87,s*100,57,78,215,SC_DETAIL|0x998671);
        tfFace(x,-.5f,s*154,s*174,4,36,203,SC_DETAIL|0xdfc9ac);
        tfFace(x,-.6f,s*106,s*154,-35,-17,179,SC_DETAIL|0xcdaf8e);
        tfFace(x,-.7f,s*112,s*151,49,70,121,SC_DETAIL|0xe5c797);
        tfFace(x,-.7f,s*8,s*86,66,77,123,SC_DETAIL|0x777689);
        for(int i=0;i<13;i++)
            tfFace(x,-1,s*(10+i*6),s*(14+i*6),69,73,SC_PLAIN,SC_LIT|0xffd69b);
        for(int i=0;i<4;i++)
            tfFace(x,-.8f,s*(9+i*19),s*(24+i*19),-44,-26,215,SC_DETAIL|0x776a64);
    }
    /* The second docking block has its blast shutters down. */
    if(side>0)tfFace(x,0,-80,80,0,40,121,0xbebec5);
    tfFace(x,-.6f,-80,80,57,63,213,SC_LIT|0xfad394);
    tfFace(x,-.6f,-80,80,-23,-17,223,SC_LIT|0x6db4cf);
    scBox(scV(x-38,28,108),scV(x+38,85,152),123,0xe5e2da);
    tfFace(x,27,-32,32,140,145,213,SC_LIT|0xffda9f);
}

/* The command module has narrow illuminated decks above and below a
   continuous grey equator. Follow its curvature all the way around. */
static SpaceVec tfOrbit(float radius,float angle,float z){
    return scV(TF_AXIS+radius*cosf(angle),1000+radius*sinf(angle),z);
}
static void tfCourse(float r,float z,float R,float Z,int tile,unsigned ink,int n){
    for(int i=0;i<n;i++){
        float a=i*6.28318531f/n,b=(i+1)*6.28318531f/n;
        float light=.52f+.49f*fmaxf(0,-.48f*cosf(a)-.61f*sinf(a)+(r>R?.39f:0));
        scQuad(tfOrbit(r,a,z),tfOrbit(r,b,z),tfOrbit(R,b,Z),tfOrbit(R,a,Z),
               tile,(ink&SC_LIT)==SC_LIT?ink:scShade(ink,light));
    }
}
static void tfCommand(int control){
    scGlobe(scV(TF_AXIS,1000,226),scV(TF_BALL,TF_BALL,TF_BALL),48,24,248,0xb8c6cf);
    for(int s=-1;s<=1;s+=2){
        for(int row=0;row<2;row++){
            float h=row?256:162;
            float r=sqrtf(TF_BALL*TF_BALL-h*h);
            float slope=h/r;
            tfCourse(r+7*slope+2,226+s*(h-7),r-7*slope+2,226+s*(h+7),121,SC_DETAIL|0x929fa7,48);
            for(int i=0;i<96;i++){
                if((i+row)%7==1)continue;
                float a=i*.06544985f,b=a+(i%3?.032f:.014f);
                float lo=r+2*slope+3,hi=r-2*slope+3;
                scQuad(tfOrbit(lo,a,226+s*(h-2)),tfOrbit(lo,b,226+s*(h-2)),
                       tfOrbit(hi,b,226+s*(h+2)),tfOrbit(hi,a,226+s*(h+2)),
                       SC_PLAIN,SC_LIT|(i%5?0xd8ded5:0xffdda4));
            }
        }
    }
    for(int i=0;i<12;i++){
        float a=i*.52359878f,b=a+.081f;
        scQuad(tfOrbit(354,a,217),tfOrbit(354,b,217),tfOrbit(354,b,235),
               tfOrbit(354,a,235),223,SC_LIT|0xdcefff);
    }
    if(control){
        tfCourse(172,529,143,554,123,0xa9b7c2,24);
        tfCourse(143,554,120,571,248,0xd7e2eb,24);
        tfCourse(120,571,120,588,121,0x8e989f,24);
        tfCourse(121,576,121,583,213,SC_LIT|0xe6e6cd,24);
        tfCourse(120,588,84,603,248,0xc0ccd8,24);
        scGlobe(scV(TF_AXIS,1000,598),scV(96,96,26),24,8,248,0xd9e2ee);
        for(int i=-1;i<=1;i++){
            float x=TF_AXIS+i*53;
            scBox(scV(x-9,992,610),scV(x+9,1008,642),123,0xd7e2e7);
            scBox(scV(x-3,997,640),scV(x+3,1003,i?673:710),248,0xdce7f0);
        }
    }
    /* Tapered, sloping neck embedded in both the sphere and the aft hoop. */
    for(int s=-1;s<=1;s+=2){
        float x=TF_AXIS+s*115,X=TF_AXIS+s*201;
        scPanel(scV(x,1280,216),scV(X,1910,305),scV(X,1910,528),scV(x,1280,384),252,0x9daab4,7,2);
        scPanel(scV(TF_AXIS,1280,422),scV(TF_AXIS,1910,545),scV(X,1910,528),scV(x,1280,384),248,0xd5dfe5,7,2);
        scPanel(scV(TF_AXIS,1280,175),scV(TF_AXIS,1910,310),scV(X,1910,305),scV(x,1280,216),123,0x788792,7,2);
        for(int i=0;i<6;i++){
            float y=1360+i*70,h=439+i*14;
            scBox(scV(TF_AXIS+s*66-23,y,h-52),scV(TF_AXIS+s*66+23,y+53,h+24),121,0xb7c6cc);
        }
    }
}
static void tfEngine(float x,float y,float z,float scale){
    /* Longitudinal section doubles back into a recessed luminous throat. */
    static const TfChine bell[]={
        {0,91,252,0xc5b9a8},{146,105,123,0xe7ccad},{169,105,248,0xc7a47e},
        {185,81,215,0x827875},{232,90,123,0xb2a59a},{242,86,248,0xe4cbb6},
        {242,73,123,0x7e8697},{193,58,223,0x78bdd9},{183,43,0,0}
    };
    for(int i=0;i<20;i++){
        float a=i*.314159265f,b=(i+1)*.314159265f;
        SpaceVec p[2];
        for(int j=0;j<9;j++){
            float r=bell[j].h*scale,Y=y+bell[j].x*scale;
            SpaceVec u=scV(x+r*cosf(a),Y,z+r*sinf(a)),v=scV(x+r*cosf(b),Y,z+r*sinf(b));
            if(j){
                unsigned c=bell[j-1].tint;
                scQuad(p[0],p[1],v,u,bell[j-1].tile,j==8?c:scShade(c,.62f+.28f*sinf(a)));
            }
            p[0]=u;p[1]=v;
        }
        scTri(p[0],p[1],scV(x,y+183*scale,z),SC_PLAIN,0xb2ebff);
    }
}
/* In the custom assault Naboo has taken one of the blockade ships.
   Both docking blocks retain Federation armour and the same flight line. */
static void scFederation(int control){
    for(int s=-1;s<=1;s+=2){
        tfArm(s);
        tfProw(s);
        tfEngine(TF_AXIS+s*124,2225,488,1);
        tfEngine(TF_AXIS+s*374,2162,477,.88f);
        tfEngine(TF_AXIS+s*574,2120,451,.72f);
    }
    tfCommand(control);
    if(!control){
        /* Identify the occupied berth from outside by its blue approach
           lights. The colour belongs to the runway, not the whole hull. */
        for(int s=-1;s<=1;s+=2){
            tfFace(0,-1.1f,s*81,s*85,-4,44,223,SC_LIT|0x78dfff);
            tfFace(0,-1.1f,s*6,s*85,40,44,223,SC_LIT|0x78dfff);
            tfFace(0,-1.1f,s*6,s*85,-4,0,223,SC_LIT|0x78dfff);
        }
    }
}
#endif
