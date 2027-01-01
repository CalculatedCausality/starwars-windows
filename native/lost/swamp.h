#ifndef NATIVE_LOST_SWAMP_H
#define NATIVE_LOST_SWAMP_H

/* Metres, including the flared foot of each cypress. The simulator uses
   these before the level tables and the renderer are available. */
static const float swampPatrol[][2]={
    {-4,25},{3,29},{2,49},{-5,54},{5,58},{-3,78},{4,85},
    {-6,99},{1,105},{6,109},{-2,127},{5,134},{-5,149},{2,156}
};
static const float swampTrees[][3]={
    { 1, 26,1.7f},{ 8, 40,1.5f},{ 0, 54,1.9f},{-7, 68,1.6f},
    {-2, 82,2.1f},{ 4, 96,1.6f},{ 3,111,1.9f},{ 5,124,1.5f},
    {-5,138,2.0f},{-1,153,1.7f}
};
static float swampCentre(float y){
    static const float bend[][2]={{13,0},{40,5},{75,-6},{110,6},{143,-5},{169,0}};
    if(y<=13 || y>=169)return 0;
    for(int i=1;i<6;i++)if(y<=bend[i][0]){
        const float *a=bend[i-1],*b=bend[i];
        float t=(y-a[0])/(b[0]-a[0]);
        return a[1]+(b[1]-a[1])*t*t*(3-2*t);
    }
    return 0;
}
static float swampWidth(float y){
    return 11+1.3f*sinf(.126f*y-.8f)+.65f*cosf(.235f*y);
}

#ifndef SWAMP_COURSE_ONLY
/* SWAMP near descriptors. Some of the plant and root pictures have
   bottom-first UVs. Keep their stem ends tucked into the ground. */
enum {
    SW_LEAVES=51,SW_SPRAY=20,SW_VINE=553,SW_FERN=145,SW_PALM=287,
    SW_RUSH=98,SW_REED=330,SW_FLOWER=288,SW_WATER=34,SW_MUD=114,
    SW_MOSS=305,SW_GRASS=309,SW_ROCK=290,SW_STONES=113,SW_ROOT=60,
    SW_BARK=65,SW_PALE=103,SW_LICHEN=316,SW_TWIGS=322
};
static Vec swampOffset(Vec p,float a,float r,float h){
    return (Vec){p.x+r*cosf(a),p.y+r*sinf(a),p.z+h};
}
static void swampPlant(Vec p,float a,float size,int tile){
    for(int i=0;i<2;i++,a+=1.57f){
        Vec b=swampOffset(p,a,-size*.55f,0);
        riverWall(tile,b.x,b.y,2*(p.x-b.x),2*(p.y-b.y),
                  p.z+size*(i?.78f:1),p.z,i?0xffdaead6:0xffffffff);
    }
}
static void swampCrown(Vec p,float a,float size){
    for(int i=0;i<5;i++,a+=1.256637f){
        Vec tip=swampOffset(p,a,size,-size*(.35f+.17f*cosf(a*3)));
        riverQuad(SW_LEAVES,swampOffset(tip,a-1.57f,size*.66f,0),
                  swampOffset(tip,a+1.57f,size*.66f,0),
                  swampOffset(p,a-1.57f,size*.4f,.5f),
                  swampOffset(p,a+1.57f,size*.4f,.5f),0xffbbe7ca,0xffffffff);
        riverWall(SW_SPRAY,tip.x,tip.y,-size*sinf(a),size*cosf(a),
                  tip.z,tip.z-size*.56f,0xffb6ceaa);
    }
}

/* Fluted roots, narrow trunk at chase-camera height, then a high fork.
   Each adjacent pair of rings shares its full rim, even on leaning trees. */
static void swampTree(Vec p,float r,float angle,int island){
    Vec ring[5][9];
    float h=10+1.5f*sinf(3*angle);
    float height[]={-.47f,.53f,2.2f,h*.61f,h};
    float radius[]={1,.68f,.39f,.29f,.22f};
    float lean[]={0,0,.06f,.21f,island?.45f:1.1f};
    float variation=cosf(angle*4);
    int bark=variation>.35f?SW_LICHEN:variation<-.6f?SW_PALE:SW_BARK;
    const unsigned light[]={0xff454e37,0xff909c80,0xffbdccb4,0xffa1b197,0xff748971};
    for(int j=0;j<5;j++){
        Vec c=swampOffset(p,angle,lean[j],height[j]);
        for(int i=0;i<8;i++){
            float a=angle+i*.78539816f;
            float flute=i%2 && j<2?.74f:1;
            ring[j][i]=swampOffset(c,a,r*radius[j]*flute,j==1?.21f*sinf(a*3):0);
        }
        ring[j][8]=ring[j][0];
        if(!j)continue;
        for(int i=0;i<8;i++){
            int tile=j==1?SW_MOSS:j==2?SW_ROOT:bark;
            int low=tile==SW_LICHEN?j:j-1,high=2*j-1-low;
            riverQuad(tile,ring[low][i],ring[low][i+1],ring[high][i],ring[high][i+1],
                      light[low],light[high]);
        }
    }
    for(int i=0;i<4;i++){
        float a=angle+i*1.57079633f;
        Vec foot=swampOffset(p,a,r,-.12f),neck=swampOffset(p,a,.28f*r,1.9f);
        Vec ridge=swampOffset(p,a,.72f*r,.84f);
        for(int side=-1;side<=1;side+=2){
            Vec base=swampOffset(p,a+side*.48f,.65f*r,.17f);
            riverQuad(SW_ROOT,foot,base,ridge,neck,0xff788365,0xffcfdbbc);
        }
        swampPlant(swampOffset(p,a+.46f,.7f*r,.12f),a,.5f+.17f*i,i%2?SW_FERN:SW_RUSH);
    }
    Vec top=swampOffset(p,angle,lean[4],h);
    swampCrown(top,angle,3.1f+r);
    Vec fork=swampOffset(p,angle+2.6f,r*1.4f,h-.48f);
    for(int i=0;i<4;i++){
        float a=angle+i*1.57079633f;
        riverQuad(SW_BARK,ring[3][2*i],ring[3][2*i+2],
                  swampOffset(fork,a,.22f,0),swampOffset(fork,a+1.57079633f,.22f,0),
                  0xff798873,0xffabbca2);
    }
    swampCrown(fork,angle+1,2.9f);
    if(!island){
        riverWall(SW_VINE,top.x,top.y,fork.x-top.x,fork.y-top.y,h-4+p.z,h+p.z,0xffffffff);
        riverWall(SW_SPRAY,fork.x-2,fork.y,4,0,fork.z,fork.z-3,0xffffffff);
    }
}

static float swampEdge(float y,int side){
    return swampCentre(y)+side*swampWidth(y);
}
static void swampBank(int side){
    Vec last[5]={0};
    for(int y=-13;y<=199;y+=2){
        if((y+13)%14==0)riverSection(y-7,y+21);
        float x=swampEdge(y,side),a=.39f*y+side*3.8f;
        float rise=1.7f+1.1f*sinf(a)+.36f*cosf(3*a);
        Vec bank[]={{x,y,-.7f},{x+side*.54f,y,.38f+.14f*cosf(a*2)},
                    {x+side*(1.6f+.55f*sinf(2*a)),y,rise},
                    {x+side*5,y,2+.8f*cosf(a)},{x+side*18,y,4.3f}};
        if(y>-13){
            int tile[]={SW_TWIGS,rise>1?SW_ROCK:SW_STONES,SW_GRASS,SW_MOSS};
            unsigned light[]={0xff687563,0xfffdffe4,0xffffffff,0xffddebd4,0xff717e65};
            for(int j=0;j<4;j++)
                riverQuad(tile[j],last[j+1],bank[j+1],last[j],bank[j],light[j+1],light[j]);
        }
        for(int j=0;j<5;j++)last[j]=bank[j];
        swampPlant((Vec){x+side*.18f,y,.01f},a,1.2f+.55f*sinf(4*a),
                   y%3?SW_RUSH:SW_REED);
        swampPlant(bank[1],a,1.05f+.31f*cosf(a),y%5?SW_PALM:SW_FLOWER);
        swampPlant(bank[2],a,1.6f+.7f*cosf(2*a),y%3?SW_FERN:SW_PALM);
        if((y+13)%6==0){
            float t=y+1.1f*sinf(a)+side;
            swampTree((Vec){swampEdge(t,side)+side*(2.5f+.7f*cosf(a)),t,.48f},
                      1.56f+.53f*cosf(3*a),a,0);
        }
        if((y+13)%4==0){
            Vec p={x+side*(8+2*sinf(a)),y+side*1.7f,1.6f};
            swampTree(p,1.25f+.6f*cosf(a),a+2,0);
            riverWall(SW_LEAVES,x+side*13,y-4,side*2,8,11,2,0xff798e72);
            riverWall(SW_SPRAY,x+side*6,y-3,side*2,6,6,1,0xffbbdcad);
        }
    }
}

/* The water descriptor uses the average pass. Keep a continuous bed below
   it and shade the shallows under the crowns on the same four-metre grid. */
static unsigned swampShade(float x,float y){
    float d=swampWidth(y)-fabsf(x-swampCentre(y));
    for(unsigned i=0;i<sizeof swampTrees/sizeof *swampTrees;i++){
        float dx=x-swampTrees[i][0],dy=y-swampTrees[i][1];
        d=fminf(d,sqrtf(dx*dx+dy*dy)-swampTrees[i][2]);
    }
    float k=.59f+.32f*fminf(1,fmaxf(0,d*.27f))+.08f*sinf(x*1.7f+y*.45f);
    return 0xff000000u|((unsigned)(255*k)<<16)|((unsigned)(250*k)<<8)|(unsigned)(223*k);
}
static int swampIslands;
// Keep the original mission's four-metre paving intact. On the collision
// deck, share each corner between adjacent patches and curl the lip down
// into the water. The walking strip stays level to the physical shoreline.
static Vec swampShorePoint(int end,int i,int j){
    float x=i*1.5f+.31f*sinf(i*5.1f+j*1.7f)+.74f*sinf(j*.91f);
    float edge=end?171:7,side=end?1:-1;
    float depth=j*1.5f+.24f*cosf(i*2.4f+j);
    if(!j)depth=-.48f-.38f*sinf(x*1.3f)-.08f*cosf(x*3);
    float rise=fmaxf(0,fabsf(x)-8.6f)*.22f;
    return (Vec){x,edge+side*depth,j?rise:0};
}
static void swampShore(int end){
    float edge=end?171:7,side=end?1:-1;
    riverSection(end?169:-19,end?201:9);
    for(int i=-12;i<12;i++){
        Vec a=swampShorePoint(end,i,0),b=swampShorePoint(end,i+1,0);
        riverQuad(SW_TWIGS,a,b,(Vec){a.x,a.y-.42f*side,-.5f},
                  (Vec){b.x,b.y-.42f*side,-.5f},0xffc6cdae,0xff685f4c);
        for(int j=1;j<=18;j++){
            Vec c=swampShorePoint(end,i,j),d=swampShorePoint(end,i+1,j);
            float x=(a.x+b.x)*.5f,t=x*2.7f+j*1.3f;
            int tile=i==-1 || i==0?SW_MUD:SW_GRASS;
            unsigned light=swampShade(x,a.y);
            riverQuad(tile,a,b,c,d,light,swampShade(x,c.y));
            if(fabsf(x)>3.65f && fabsf(x)<10 && sinf(t*3.3f)>.4f){
                Vec p={x,a.y+(.66f+.55f*cosf(t))*side,a.z-.04f};
                swampPlant(p,t,1.1f+.53f*sinf(t),j==1?SW_RUSH:i%3?SW_FERN:SW_PALM);
                swampPlant(swampOffset(p,t,.55f,0),t+1,.61f,SW_FERN);
            }
            a=c;b=d;
        }
    }
    for(int s=-1;s<=1;s+=2){
        for(int j=0;j<3;j++){
            float y=edge+side*(2.1f+6*j+s*.8f);
            // The dry deck ends at |x|=9. Keep even the widest foot and
            // its projecting roots beyond that rail, leaving both paths open.
            swampTree((Vec){s*11.6f,y,.12f},2.15f,1.6f*s+j,1);
            for(int k=-1;k<=1;k+=2){
                Vec root={s*11.4f,y,.57f},bend={s*(10.2f+.32f*k),y+k,.31f};
                Vec tip={s*(9.1f+.15f*j),y+k*1.85f,.09f};
                Vec ridge={bend.x,bend.y+.14f,.36f};
                riverQuad(SW_ROOT,root,bend,(Vec){root.x,y,.98f},ridge,0xff766957,0xffcbd4ae);
                riverQuad(SW_ROOT,bend,tip,ridge,(Vec){tip.x,tip.y+.19f,0},0xff766957,0xffb7bb96);
            }
        }
        for(int j=0;j<9;j++){
            float x=s*(3.75f+.72f*j);
            swampPlant((Vec){x,edge-.24f*side,-.12f},x,.8f+.38f*sinf(x*4),j%3?SW_REED:SW_RUSH);
        }
    }
}
static void lostSwampBuild(int shore){
    for(int y=-17;y<199;y+=4){
        if((y+17)%20==0)riverSection(y,y+20);
        int wet=y>=7 && y<171;
        if(shore && !wet)continue;
        for(int x=-24;x<24;x+=4){
            int tile=wet?SW_MUD:fabsf(x+2.f)<4?SW_STONES:SW_MOSS;
            riverPave(tile,x,y,4,4,wet?-.52f:0,wet?0xfffbd2a8:0xffffffff);
            if(wet){
                terrainTile((Vec[]){{x,y+4,-.06f},{x+4,y+4,-.06f},{x,y,-.06f},{x+4,y,-.06f}},
                            (int[]){0,1,2,3},SW_WATER,(Contact){0},0,
                            (unsigned[]){swampShade(x,y+4),swampShade(x+4,y+4),
                                         swampShade(x,y),swampShade(x+4,y)});
            }else if(y==3 || y==171){
                riverWall(SW_MUD,x,y==3?7:171,4,0,-.54f,0,0xffa5b795);
            }
        }
    }
    if(shore){swampShore(0);swampShore(1);}
    swampBank(-1);
    swampBank(1);
    swampIslands=riverGroups;
    for(unsigned i=0;i<sizeof swampTrees/sizeof *swampTrees;i++){
        const float *t=swampTrees[i];
        riverSection(t[1]-5,t[1]+5);
        swampTree((Vec){t[0],t[1],0},t[2],2.4f*i,1);
    }
    for(int end=0;end<2;end++){
        float y=end?194:-15;
        riverSection(y-6,y+6);
        for(int x=-14;x<=14;x+=4){
            float a=x*1.3f;
            swampTree((Vec){x,y+sinf(a),0},1.9f,a,0);
            swampPlant((Vec){x+2,y,-.1f},a,2.6f,SW_PALM);
            riverWall(SW_LEAVES,x-3,y+(end?3:-1),6,0,8,-1,0xff778b6f);
        }
    }
}
#endif
#endif
