#include "weapon_light.h"
// hand1.c: the level owns 128 palette entries followed by a byte count
// and pairs of words. Keep the switches and phases in that same storage.
static u8 glowCurve[128];
static unsigned glowCount;

static void advanceWorldGlows(u32 elapsed){
    u32 base=word(D_8009A99C);
    for(unsigned i=0;i<glowCount;i++){
        u8 *g=D_8009A99C+516+8*i;
        u32 what=word(g),light=word(g+4),speed=(what>>23)&255;
        u32 color=base&0xff000000,amount=0;
        if(what>>31){
            unsigned phase=((light&2047)+((speed*elapsed)>>12))&2047;
            unsigned bright=phase>>3;
            if(phase&1024)bright^=255;
            else if(light>>31){
                if(elapsed)phase=(phase+((light>>26)&48))&2047;
                bright=0;
            }
            light=(light&~2047u)|phase;
            memcpy(g+4,&light,4);
            amount=glowCurve[bright];
        }
        for(int k=0;k<3;k++){
            unsigned channel=((light>>(11+5*k))&31)*8;
            channel+=(((what>>(5*k))&31)*amount)>>4;
            color|=min(channel,255u)<<(8*k);
        }
        if(what>>31)color&=0xfffefefe;
        else if(!speed)color=base;
        memcpy(D_8009A99C+4*(i+1),&color,4);
    }
}

static void loadLights(void){
    // EU disc data: eleven pairs (water tint, ambient RGB), quarter wave.
    FILE *art=fopen("disc/SLES_020.34","rb");
    CHECK(art);
    table(art,0x79328-0xf800,D_800792FC,11*sizeof D_800792FC[0]);
    table(art,0x82480-0xf800,glowCurve,sizeof glowCurve);
    table(art,0x72f00,weaponLight.falloff,sizeof weaponLight.falloff);
    fclose(art);
    u32 end=word(D_8009A998-4),start=word(D_8009A998-8);
    CHECK(end<=length-(D_8009A998-file) && end>=start+516);
    u32 bytes=word(D_8009A99C+512);
    CHECK(!(bytes&7) && bytes<=127*8 && bytes<=end-start-516);
    glowCount=bytes/8;
    advanceWorldGlows(0xc000);
}

void setWorldGlowEnabled(int number,int on){
    for(unsigned i=0;i<glowCount;i++){
        u8 *g=D_8009A99C+516+8*i;
        u32 what=word(g);
        if(((what>>15)&255)!=(u32)number)continue;
        what=(what&0x7fffffff)|((u32)(on!=0)<<31);
        memcpy(g,&what,4);
    }
    advanceWorldGlows(0);
}

static int sampleWorldColor(const SVec *at){
    int x=(at->x+32768)>>8,y=(at->y+32768)>>8,z=at->z+32768;
    if(D_800B6AD4==8){
        if(z>=0x4000){z-=0xa00;y+=70;}
        else z+=0xa00;
    }
    if(y>=256 || y<D_8009A998[-24])return -1;
    const u8 *row=D_80099128+2*y;
    unsigned offset=row[0]+256u*row[1];
    if(!offset || offset+2>=(unsigned)(D_8009A99C-row))return -1;
    const u8 *run=row+2+offset;
    while(*run && x>=run[0]){
        if(D_8009A99C-run<2)return -1;
        if(x<run[1]){
            unsigned pos=8*((y-D_8009A998[-24])*256+x);
            unsigned size=D_8009A990-D_8009A998;
            if(pos+8>size)return -1;
            u32 cell=word(D_8009A998+pos),index=cell&0x3ffff;
            int bottom=(cell>>18)&127;
            z>>=8;
            if(z<bottom || z>(int)(cell>>25))return -1;
            if(index>=128){
                pos=4*(index-128+z-bottom);
                if(pos+4>size)return -1;
                // Packed corner indices only; never follow a tagged address.
                index=word(D_8009A998+pos)&127;
            }
            return word(D_8009A99C+4*index);
        }
        run+=2;
        if(run>=D_8009A99C)return -1;
    }
    return -1;
}

// game_57738.c: Actor and Hero share these fields after FaceHit. Leave
// the fourth short (Hero.lit) untouched.
void updateActorGroundLighting(SVec *at,FaceHit *under,u32 light){
    struct {u32 from,color,ground; s16 x,y,z,pad;} state;
    memcpy(&state,under+1,sizeof state);
    int ground=sampleWorldColor(at);
    if(ground>=0)state.ground=ground;
    unsigned step=min(256u,(state.color>>24)+45);
    if(at->x!=state.x || at->y!=state.y || at->z!=state.z){
        state.from=state.color;
        step=44;
    }
    state.x=at->x;state.y=at->y;state.z=at->z;
    u32 target=0;
    for(int shift=0;shift<24;shift+=8){
        unsigned c=((light>>shift)&255)+(((state.ground>>shift)&255)*9>>4);
        target|=min(c,255u)<<shift;
    }
    if(!state.from)state.from=target;
    state.color=(step-1)<<24;
    for(int shift=0;shift<24;shift+=8){
        unsigned a=(state.from>>shift)&255,b=(target>>shift)&255;
        state.color|=((a*(256-step)+b*step)>>8)<<shift;
    }
    memcpy(under+1,&state,sizeof state);
}
