#ifndef NATIVE_SPACE_HULL_PAINT_H
#define NATIVE_SPACE_HULL_PAINT_H
#include <stdint.h>

enum { SP_PLATE=0, SP_SILVER, SP_GOLD, SP_VENT, SP_STRIPE,
       SP_SHIELDS, SP_CORE, SP_AMMO, SP_COUNT };

/* RGB555 ramps: cold steel, polished skin, bronze, then five phosphor
   intensities for each of the three station lamps. */
static const uint8_t spInk[][3]={
    {1,2,3},{3,4,5},{5,6,7},{7,8,9},{9,10,11},{11,12,13},
    {13,14,15},{15,16,17},{16,18,19},{18,19,20},{19,20,21},
    {20,21,22},{21,22,23},{22,23,24},{23,24,25},{24,25,26},
    {25,26,27},{27,28,29},{29,30,30},{31,31,31},
    {23,23,22},{25,25,24},{26,26,25},{27,27,26},{28,28,27},
    {29,29,28},{30,30,29},{31,31,30},
    {9,7,5},{15,12,8},{20,16,10},{26,22,15},
    {2,6,12},{3,11,21},{5,18,30},{11,25,31},{25,31,31},
    {11,3,3},{20,3,2},{30,5,3},{31,12,6},{31,26,19},
    {11,7,2},{20,12,2},{28,17,2},{31,23,5},{31,30,18}
};

static int spArmour(int x,int y,int grain){
    /* Two offset courses. The upper plate steps around the service lock. */
    int lower=y>=28, v=lower?y-28:y, h=lower?36:28;
    int step=v<10?0:v<16?v-10:6;
    if(v>=h-8)step=v<h-2?h-2-v:0;
    int u=(x+64-(lower?17:42)-step)&63;
    int c=(lower?10:11)+grain;
    if(v==0 || u==0)return 3;
    if(v==1 || u==1)return 7;
    if(v==2 || u==2)return (u+v)%13<4?16:13;
    if(u==63 || v==h-1)return 8;
    if(v==h-2 && u<34)return 9;
    if((u==5 || u==59) && (v==5 || v==h-5))return 5;
    if((u==5 || u==59) && (v==6 || v==h-4))return 14;
    if(!lower){
        if(v>=7 && v<=20 && x>=6 && x<=28){
            int a=x-6,b=v-7;
            if(a>11)a=22-a;
            if(b>6)b=13-b;
            if(a+b<2)return c;
            if(!a || !b || a+b==2)return v>17?14:6;
            if(a==1 || b==1 || a+b==3)return v>17?6:12;
            if(x>=11 && x<=23 && v>=11 && v<=15){
                if(v==15)return 12;
                if(v==11 || x==11 || x==23 || x==17)return 2;
                return v==12?31:v==13?30:29;
            }
            return 9+grain;
        }
        if(x>=31 && x<38 && v>=8 && v<19 && v%3!=1)
            return v%3==2?6:13;
    }else{
        if(v>=22 && v<=27 && u>=13 && u<=50){
            if(v==22)return 7;
            if(v==27)return 13;
            if(u>=16 && u<=26)return (u%4==2)?9:v==23?30:29;
            return 8+grain;
        }
        if(v==9 && u>=32 && u<52)return 12;
        if(v==10 && u>=36 && u<54)return 9;
    }
    return c;
}

static int spWing(int x,int y,int grain,int ivory){
    /* Bow the joints and the reflected band together across the span. */
    static const int band[16]={-2,-2,-1,0,1,2,3,3,2,1,0,0,-1,-1,-1,-2};
    int d=x-32, v=(y+d*d/96)&63;
    int u=(x+64-(v<37?13:47))&63;
    int b=band[v/4], c=ivory?24+b/2-(b<0):13+b+(b<0);
    if(v==0 || v==37 || u==0)return ivory?21:8;
    if(v==1 || v==38 || u==1)return ivory?26:16;
    if(v==36 || v==63 || u==63)return ivory?23:11;
    if((v==4 || v==33 || v==41 || v==60) && (u==4 || u==60))
        return ivory?22:9;
    if(!ivory && v>5 && v<31 && u>=7 && u<=15){
        if(u%4==3)return 11+b;
        if(u%4==0)return 14+b;
    }
    return c+grain;
}

static int spLouvre(int x,int y,int grain){
    static const int blade[8]={0,0,1,3,7,5,3,2};
    int u=x&31,v=y&7;
    if(u==0 || u==31)return 1;
    if(u==1)return 6;
    if(u==2)return v==3?1:v==4?7:4;
    if(u==3 || u==30)return 2;
    if(u==4 || u==29)return 0;
    if(v==4 && u>=8 && u<21)return 9+grain;
    if(v==5 && u>=11 && u<20)return 29;
    return blade[v]+(v>=4?grain:0);
}

static int spWarning(int x,int y,int grain){
    int v=y&31,u=(x+32-v)&31;
    if(v==0 || v==31)return 0;
    if(v==1 || v==27)return 7;
    if(v==2 || v==29)return 4;
    if(v==3 || v==28 || v==30)return 2;
    if((x&31)==4 || (x&31)==5){
        if(v==6 || v==24)return 1;
        if(v==7 || v==25)return 8;
    }
    if(u<16)return v==4?5:v==26?1:3+grain;
    if(v==4 || u==16)return 45;
    if(v==26 || u==31)return 43;
    return 44+grain;
}

/* Half of each two-pixel-wide stencil, read from the centre out.
   A dark space between the field and emitter keeps them distinct at 16px. */
static const char spField[22][12]={
    "44432      ",
    "2223442    ",
    "    12342  ",
    "332   1342 ",
    "12332   232",
    "   232   33",
    "    132  13",
    "     13   2",
    "      2   1",
    " 4         ",
    " 34        ",
    "  34       ",
    "2  34      ",
    "32  34     ",
    "432  34    ",
    "44322234   ",
    "34444444   ",
    "43         ",
    "43         ",
    "33333      ",
    "444443     ",
    "222222     "
};
static const char spReactor[22][12]={
    "44442      ",
    "33332 2    ",
    " 43  343   ",
    " 43   343  ",
    " 43    343 ",
    " 43 2   32 ",
    "343 32    2",
    "222  32  23",
    "    232  23",
    "44  2333344",
    "443  222244",
    "443  222244",
    "44  2333344",
    "    232  23",
    "222  32  23",
    "343 32    2",
    " 43 2   32 ",
    " 43    343 ",
    " 43   343  ",
    " 43  343   ",
    "33332 2    ",
    "44442      "
};
static const char spRocket[19][10]={
    "    4    ",
    "   343   ",
    "   443   ",
    "  34432  ",
    "  44432  ",
    "  22222  ",
    "  44332  ",
    "  44332  ",
    "  44332  ",
    "  44332  ",
    "  44332  ",
    " 3443322 ",
    " 4344323 ",
    "432443223",
    "43 222 32",
    "4  444  2",
    "   232   ",
    "    3    ",
    "    2    "
};
static int spSign(int id,int x,int y,int grain){
    int a=x<32?x:63-x,b=y<32?y:63-y;
    int edge=a<b?a:b,cut=a+b-6;
    int base=32+5*(id-SP_SHIELDS);
    if(edge>cut)edge=cut;
    if(edge<1)return 0;
    if(edge==1)return x+y<64?10:3;
    if(edge==2)return 5+grain;
    if(edge==3)return 3;
    if(edge==4)return 0;
    if(a>=6 && a<=8 && b>=6 && b<=8)return b==8?6:0;
    if(a==6 && b>=24)return base+(b%4==0?0:2);
    if(edge>=10){
        int row=(y-10)/2,col=(31-a)/2;
        char ink;
        if(id==SP_AMMO){
            int u=(x-10)/2;
            if(u>=12){u-=12;row-=3;}
            ink=(u<9 && row>=0 && row<19)?spRocket[row][u]:' ';
        }else ink=id==SP_CORE?spReactor[row][col]:spField[row][col];
        if(ink!=' ')return base+(ink-'0');
    }
    return edge<=6?2:1+(y%4==0 && grain>0);
}

/* Packed RGB, top row first. No state shared between uploads. */
static void spacePaint(int id,uint8_t rgb[64*64*3]){
    uint32_t seed=0x947b;
    for(int y=0;y<64;y++)for(int x=0;x<64;x++){
        seed=1664525u*seed+1013904223u;
        int g=seed>>27,grain=(g==0)-(g==31),c;
        switch(id){
        case SP_PLATE:c=spArmour(x,y,grain);break;
        case SP_SILVER:case SP_GOLD:c=spWing(x,y,grain,id==SP_GOLD);break;
        case SP_VENT:c=spLouvre(x,y,grain);break;
        case SP_STRIPE:c=spWarning(x,y,grain);break;
        case SP_SHIELDS:case SP_CORE:case SP_AMMO:c=spSign(id,x,y,grain);break;
        default:c=0;break;
        }
        for(int k=0;k<3;k++){
            int v=spInk[c][k];
            *rgb++=(uint8_t)((v<<3)|(v>>2));
        }
    }
}
#endif
