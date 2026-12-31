#ifndef LOST_THEED_H
#define LOST_THEED_H

/* Distances in metres. Flat stretches through the bridge abutments and
   barricades let a tank line up before it commits to the next turn. */
static float theedEase(float y,float a,float b){
    float t=(y-a)/(b-a);
    return t<=0?0:t>=1?1:t*t*(3-2*t);
}
static float theedCentre(float y){
    return 7*theedEase(y,12,34)-15*theedEase(y,64,98)+8*theedEase(y,126,150);
}
static float theedWidth(float y){
    return 12-4*theedEase(y,14,26)-theedEase(y,42,50)
        +7*theedEase(y,60,76)-7*theedEase(y,84,102)
        +6*theedEase(y,126,140)-6*theedEase(y,144,158);
}

/* The footprints below also drive the masonry. Low flower beds and
   truncated columns keep the trailing camera clear when walking past. */
static const float antiCover[][5]={
    {-11, 3,-7,4.6f,1.25f}, {7,3,11,4.6f,1.25f},
    {-6,8,-4,10,2.3f}, {4,8,6,10,2.3f},
    {-12,12,-8,13.6f,1.4f}, {8,12,12,13.6f,1.4f},
    {-6.5f,16,-3.5f,17.5f,1.2f}, {3.5f,16,6.5f,17.5f,1.2f},
    {-8,21,-6,23,2}, {6,21,8,23,2}
};
static const float aatCover[][5]={
    {-11,9,-7,11,1.4f}, {7,9,11,11,1.4f},
    {13,70,15,72,2.6f}, {-14,82,-10,84,1.5f},
    {-11,139,-9,141,2.6f}, {7,143,11,145,1.4f}
};

/* GARDEN palette, packed in the viewer's little-endian RGBA order. */
#define THEED_IVORY 0xffedfbffu
#define THEED_SHADE 0xffb4b1acu
#define THEED_COPPER 0xffadc36au

static void theedBlock(int tile,float x,float y,float w,float d,float z,float h,unsigned tint){
    for(int j=0;j<2;j++){
        riverWall(tile,x,y+j*d,w,0,z,h,tint);
        riverWall(tile,x+j*w,y,0,d,z,h,tint);
    }
    riverPave(tile,x,y,w,d,h,tint);
}
static void theedColumn(float x,float y,float w,float h){
    float foot=w*.16f;
    theedBlock(313,x-w/2,y-w/2,w,w,0,foot,THEED_IVORY);
    theedBlock(330,x-w*.38f,y-w*.38f,w*.76f,w*.76f,foot,h-foot,THEED_IVORY);
    theedBlock(17,x-w/2,y-w/2,w,w,h-foot,h,THEED_IVORY);
}
static void theedCover(const float b[5]){
    float x=b[0],y=b[1],w=b[2]-x,d=b[3]-y,h=b[4];
    if(w==d){
        theedColumn(x+w/2,y+d/2,w,h);
    }else{
        theedBlock(103,x,y,w,d,0,.38f,THEED_IVORY);
        theedBlock(17,x,y,w,d,.38f,.53f,THEED_IVORY);
        theedBlock(18,x+.08f,y+.08f,w-.16f,d-.16f,.53f,h,0xffdfebcd);
        for(int i=0;i<2;i++)
            riverPave(327,x+.08f+i*(w/2-.08f),y+.08f,w/2-.08f,d-.16f,h+.012f,THEED_IVORY);
    }
}
static void theedTree(float x,float y,float r){
    for(int i=0;i<2;i++){
        float dx=i?0:r,dy=i?r:0;
        riverWall(4,x-dx*.55f,y-dy*.55f,dx*1.1f,dy*1.1f,0,r*1.55f,0xffc2eaff);
        riverWall(2,x-dx,y-dy,dx*2,dy*2,r*.78f,r*2.4f,0xffffffff);
        riverWall(594,x-dx*.68f,y-dy*.68f,dx*1.36f,dy*1.36f,0,r*.8f,0xffdfefbd);
    }
}

/* Tapered drums for the skyline and turned fountain bowls. */
static void theedRing(float x,float y,float z,float r,float top,float radius,int tile,unsigned tint){
    for(int j=0;j<12;j++){
        float a=j*.523598776f,b=(j+1)*.523598776f;
        float u=cosf(a),v=sinf(a),s=cosf(b),t=sinf(b);
        unsigned shade=0xff000000u|(((tint&0xfcfcfcu)>>2)*3);
        riverQuad(tile,(Vec){x+radius*u,y+radius*v,top},(Vec){x+radius*s,y+radius*t,top},
                  (Vec){x+r*u,y+r*v,z},(Vec){x+r*s,y+r*t,z},u<0?tint:shade,shade);
    }
}
static void theedTower(float x,float y,float r,float h){
    theedRing(x,y,-3,r,h-4,r,103,THEED_IVORY);
    theedRing(x,y,h-4,r,h,r,426,THEED_IVORY);
    theedRing(x,y,h,r,h+.55f,r*1.08f,17,THEED_IVORY);
    theedRing(x,y,h+.55f,r*1.08f,h+.55f+r*.6f,r*.82f,845,THEED_COPPER);
    theedRing(x,y,h+.55f+r*.6f,r*.82f,h+.55f+r*.95f,r*.22f,845,THEED_COPPER);
    theedRing(x,y,h+.55f+r*.95f,r*.22f,h+2+r,r*.035f,17,THEED_IVORY);
    riverPave(17,x-r*.035f,y-r*.035f,r*.07f,r*.07f,h+2+r,THEED_IVORY);
}
static void theedFountain(float x,float y){
    theedBlock(103,x-2.5f,y-2.5f,5,5,0,.45f,THEED_IVORY);
    riverPave(624,x-2.2f,y-2.2f,4.4f,4.4f,.47f,0xffbea766);
    riverPave(7,x-2.2f,y-2.2f,4.4f,4.4f,.57f,0xffffffff);
    for(int i=0;i<2;i++){
        float z=.45f+i*1.3f,r=1.45f-i*.7f;
        theedRing(x,y,z,.36f,z+.88f,.21f,330,THEED_IVORY);
        theedRing(x,y,z+.88f,.21f,z+1.3f,r,17,THEED_IVORY);
        theedRing(x,y,z+1.3f,r,z+1.32f,.05f,624,0xffcab786);
        for(int j=-1;j<=1;j+=2){
            riverWall(678,x+r*j,y-.17f,0,.34f,z,z+1.3f,0xffffffff);
            riverWall(678,x-.17f,y+r*j,.34f,0,z,z+1.3f,0xffffffff);
        }
    }
}

/* A deep loggia. Dark recessed windows remain visible through the
   cutouts in the original stone arch and balustrade tiles. */
static void theedGallery(float x,float y,float dx,float dy,float backX,float backY,int bays){
    for(int i=0;i<bays;i++,x+=dx,y+=dy){
        riverWall(426,x+backX,y+backY,dx,dy,-3,6,THEED_SHADE);
        riverWall(406,x,y,dx,dy,0,5.8f,THEED_IVORY);
        riverWall(17,x,y,dx,dy,5.8f,6.25f,THEED_IVORY);
        riverWall(41,x,y,dx,dy,7.55f,6.25f,THEED_IVORY);
        riverWall(103,x+backX,y+backY,dx,dy,6,10,THEED_IVORY);
        riverWall(5,x-backX*.025f,y-backY*.025f,dx,dy,3.25f,5.55f,0xffffffff);
        riverQuad(15,(Vec){x+backX,y+backY,10},(Vec){x+dx+backX,y+dy+backY,10},
                  (Vec){x,y,6.25f},(Vec){x+dx,y+dy,6.25f},THEED_COPPER,THEED_SHADE);
        theedColumn(x,y,.95f,5.8f);
    }
    theedColumn(x,y,.95f,5.8f);
}
static void theedFalls(float x,float y){
    riverWall(164,x-3,y-.06f,6,0,-4,6,THEED_SHADE);
    riverWall(406,x-3,y-.15f,6,0,0,7,THEED_IVORY);
    for(int j=-1;j<=1;j++){
        float z=2.8f*j;
        riverQuad(678,(Vec){x-1.8f,y-.25f+z*.08f,z+2.8f},(Vec){x+1.8f,y-.25f+z*.08f,z+2.8f},
                  (Vec){x-1.8f,y-.474f+z*.08f,z},(Vec){x+1.8f,y-.474f+z*.08f,z},0xffffffff,0xffffffff);
    }
    riverPave(823,x-2.6f,y-3,5.2f,2.9f,-2.34f,0xffffffff);
    for(int s=-1;s<=1;s+=2){
        riverWall(103,x+s*2.65f,y,0,-2,-4,6,THEED_IVORY);
        riverWall(330,x+s*2.65f-.45f,y-2,.9f,0,-4,6,THEED_IVORY);
    }
}
static void theedRiver(float y,float span){
    for(int i=-8;i<8;i++)for(int j=0;j<4;j++){
        riverPave(6,i*4,y+j*span/4,4,span/4,-4,0xffac8355);
        riverPave(7,i*4,y+j*span/4,4,span/4,-2.4f,0xffffffff);
    }
    for(int i=-8;i<8;i++){
        riverStonework(i*4,y,4,0,0);
        riverStonework(i*4,y+span,4,0,0);
    }
}
static void theedMosaic(float x,float y,float r){
    for(int s=-1;s<=1;s+=2)for(int t=-1;t<=1;t+=2)
        riverPave(325,x,y+t*r,s*r,-t*r,.012f,THEED_IVORY);
}
static void theedSquare(void){
    for(int i=-6;i<6;i++)for(int j=-3;j<8;j++){
        float x=3*i,y=3*j;
        int edge=i==-5 || i==4 || j==7;
        riverPave(edge?36:33,x,y,3,3,0,edge?THEED_IVORY:0xffdcecff);
    }
    theedMosaic(0,10,3);
    for(int i=-6;i<6;i++){
        riverWall(41,i*3,24,3,0,.68f,0,THEED_IVORY);
        riverPave(11,i*3,23.94f,3,.16f,.69f,THEED_IVORY);
    }
    for(unsigned i=0;i<sizeof antiCover/sizeof *antiCover;i++)theedCover(antiCover[i]);
    theedRiver(24,17);
    for(int i=-7;i<7;i++)for(int j=0;j<5;j++)
        riverPave(130,i*4,41+j*4,4,4,0,THEED_IVORY);
    theedGallery(-27,55,6,0,0,4,9);
    theedTower(0,70,8,14);
    for(int s=-1;s<=1;s+=2){
        theedGallery(s*21,-6,0,6,s*4,0,5);
        theedFountain(s*17.25f,10);
        for(int j=0;j<2;j++)theedTree(16*s,1+j*19,2.45f);
        theedFalls(s*13,41);
        theedTower(s*19,46,4,10);
        theedTower(s*9,63,3,17);
        theedGallery(s*27,41,0,4.67f,s*4,0,3);
        theedTower(s*25,50,4,13);
        for(int j=0;j<5;j++){
            riverWall(41,s*14,-6+j*6,0,6,.82f,0,THEED_IVORY);
            riverPave(18,s*14,-6+j*6,s*7,6,.025f,THEED_IVORY);
        }
        riverPave(33,s*21,-6,s*4,30,0,THEED_SHADE);
        for(int j=0;j<4;j++)riverStonework(s*28,24+j*4.25f,0,4.25f,0);
        theedGallery(s*28,24,0,4.25f,s*4,0,4);
    }
}

/* Build a continuous road from the simulation's cross sections. The
   shoulder changes from planted terraces to open water on each bridge. */
static void theedRoad(void){
    for(int y=-12;y<176;y+=2){
        int bridge=(y>=26 && y<42) || (y>=110 && y<126);
        float a=theedCentre(y),b=theedCentre(y+2),w=theedWidth(y),v=theedWidth(y+2);
        for(int s=-1;s<=1;s+=2){
            float x=a+s*w,u=b+s*v;
            for(int j=0;j<4;j++){
                float l=j*.25f,r=l+.25f;
                riverQuad(j==3?36:8,(Vec){b+s*v*l,y+2,0},(Vec){b+s*v*r,y+2,0},
                          (Vec){a+s*w*l,y,0},(Vec){a+s*w*r,y,0},
                          j==3?THEED_SHADE:THEED_IVORY,j==3?THEED_SHADE:THEED_IVORY);
            }
            riverWall(41,x,y,u-x,2,.92f,0,THEED_IVORY);
            riverQuad(11,(Vec){u,y+2,.92f},(Vec){u+s*.24f,y+2,.92f},
                      (Vec){x,y,.92f},(Vec){x+s*.24f,y,.92f},THEED_IVORY,THEED_IVORY);
            if(bridge){
                riverStonework(x,y,u-x,2,0);
                if((y-26)%4==0){
                    float pier=(s>0?fmaxf(x,u):fminf(x,u))+s*.55f;
                    theedBlock(103,pier-.5f,y+.5f,1,1,-4,0,THEED_SHADE);
                    theedColumn(pier,y+1,1,1.65f);
                }
            }else{
                riverQuad(18,(Vec){u,y+2,0},(Vec){u+s*4,y+2,0},
                          (Vec){x,y,0},(Vec){x+s*4,y,0},THEED_IVORY,THEED_IVORY);
                riverQuad(33,(Vec){u+s*4,y+2,0},(Vec){s*32,y+2,0},
                          (Vec){x+s*4,y,0},(Vec){s*32,y,0},THEED_SHADE,THEED_SHADE);
            }
        }
    }
}
static void theedGate(void){
    /* Vault clears even the high chase camera as it passes underneath. */
    for(int s=-1;s<=1;s+=2){
        for(int j=0;j<5;j++){
            float x=s*(7+j*5);
            riverWall(103,x,161,s*5,0,0,8,THEED_IVORY);
            riverWall(426,x,161,s*5,0,8,14,THEED_IVORY);
            riverWall(17,x,161,s*5,0,14,15,THEED_IVORY);
        }
        theedTower(s*13,165,4,18);
        theedColumn(s*8.5f,159.5f,3,14);
        for(int j=0;j<3;j++)riverWall(73,s*7,161+j*5,0,5,0,14,THEED_SHADE);
        for(int j=0;j<8;j++){
            float a=j*.19634954f,b=(j+1)*.19634954f;
            float x=s*7*cosf(a),u=s*7*cosf(b),z=8+5*sinf(a),h=8+5*sinf(b);
            riverQuad(103,(Vec){x,161,14},(Vec){u,161,14},(Vec){x,161,z},(Vec){u,161,h},
                      THEED_IVORY,THEED_SHADE);
            riverQuad(17,(Vec){x*1.12f,160.96f,z+.65f},(Vec){u*1.12f,160.96f,h+.65f},
                      (Vec){x,160.96f,z},(Vec){u,160.96f,h},THEED_IVORY,THEED_IVORY);
            riverQuad(73,(Vec){x,161,z},(Vec){u,161,h},(Vec){x,175,z},(Vec){u,175,h},
                      THEED_SHADE,0xff66544a);
        }
    }
    riverWall(17,-7,161,14,0,14,15,THEED_IVORY);
    riverWall(714,-7,174,14,0,0,14,0xff76635c);
    theedTower(0,185,9,19);
}
static void theedAvenue(void){
    theedRoad();
    theedMosaic(0,4,3);
    theedMosaic(theedCentre(80),80,5);
    theedMosaic(theedCentre(142),142,4);
    for(unsigned i=0;i<sizeof aatCover/sizeof *aatCover;i++)theedCover(aatCover[i]);
    for(int i=0;i<2;i++){
        float y=26+i*84;
        theedRiver(y,16);
        for(int s=-1;s<=1;s+=2){
            float x=theedCentre(y+16)+s*14;
            theedFalls(x,y+16);
            theedTower(x,y+21,3.5f,12+i*4);
        }
    }
    for(int s=-1;s<=1;s+=2){
        for(int i=0;i<2;i++){
            float y=i?110:54,x=theedCentre(y)+s*8.5f;
            theedColumn(x,y,2.8f,6);
            riverWall(406,x+s*1.4f,y,s*6,0,0,6,THEED_IVORY);
            theedTower(x+s*10,y+1,3.6f,11);
        }
        for(int j=0;j<3;j++){
            float y=(float[]){-6,56,128}[j];
            theedGallery(s*24,y,0,6,s*4,0,j==1?9:5);
        }
        for(int j=0;j<5;j++)theedTower(s*(30+j%2*4),16+j*34+s*5,5,14+(j%3)*4);
        for(int j=0;j<15;j++){
            float y=2+j*10;
            if((y>=26 && y<=56) || (y>=106 && y<=126) || j==8 || j==14)continue;
            theedTree(theedCentre(y)+s*(theedWidth(y)+2.4f),y,2.3f+.45f*(j%3));
        }
        theedFountain(theedCentre(80)+s*19,80);
        theedFountain(theedCentre(142)+s*17,142);
    }
    theedGate();
}
static void lostTheedBuild(int mode){
    if(mode==2)theedSquare();
    else theedAvenue();
}
#undef THEED_IVORY
#undef THEED_SHADE
#undef THEED_COPPER
#endif
