// src/spu.c starts with reverb off. TPM_REVERB=1 opts into estimated
// environments; the preset registers themselves come from the EU disc.
static struct {
    float ram[32768],input[2],wet[2];
    u16 reg[32];
    unsigned size,pos,half;
} reverb;

static void initReverb(FILE *exe,const char *level){
    memset(&reverb,0,sizeof reverb);
    const char *enabled=getenv("TPM_REVERB");
    if(!enabled || strcmp(enabled,"1") || !level)return;
    // Room, Studio A/B/C, Hall, Space. Leave custom maps dry.
    static const struct {const char *name;unsigned mode;} rooms[]={
        {"FEDSHIP",4},{"SWAMP",2},{"GUNGA",6},{"GARDEN",3},
        {"QUEEN",5},{"ESPA",1},{"RACE",2},{"MAUL",2},
        {"BIGCITY",4},{"ASSAULT",5},{"FINAL",6}
    };
    for(unsigned i=0;i<sizeof rooms/sizeof rooms[0];i++){
        if(_stricmp(level,rooms[i].name))continue;
        unsigned mode=rooms[i].mode,start;
        // SPU work area starts and tap addresses are in eight-byte units.
        if(fseek(exe,0x6df80+4*mode,SEEK_SET) || fread(&start,4,1,exe)!=1 ||
           start<0xe000 || start>=0x10000 ||
           fseek(exe,0x6dfb4+68*mode,SEEK_SET) ||
           fread(reverb.reg,sizeof reverb.reg,1,exe)!=1)return;
        reverb.size=(0x10000-start)*4;
        return;
    }
}

static float rvGain(int n){return (s16)reverb.reg[n]/32768.f;}
static unsigned rvTap(int n,int delta){
    return (reverb.pos+reverb.size+4*reverb.reg[n]+delta)%reverb.size;
}
static void rvStore(unsigned at,float x){
    reverb.ram[at]=x>32767?32767:x< -32768?-32768:x;
}

// Approximate the SPU's 22.05 kHz reflections, four comb taps and two
// all-pass stages. Keep the sample pair across odd-sized mixer blocks.
static void mixReverb(float *mix,const float *send){
    float *ram=reverb.ram;
    for(int j=0;j<FRAMES;j++,mix+=2,send+=2){
        if(!reverb.half){
            for(int c=0;c<2;c++)reverb.input[c]=send[c];
        }else{
            for(int c=0;c<2;c++){
                float in=(reverb.input[c]+send[c])*.5f*rvGain(30+c);
                for(int side=0;side<2;side++){
                    int dest=10+8*side+c,src=16+8*side+(c^side);
                    float old=ram[rvTap(dest,-1)];
                    float echo=ram[rvTap(src,0)]*rvGain(7);
                    rvStore(rvTap(dest,0),old+rvGain(2)*(in+echo-old));
                }
            }
            for(int c=0;c<2;c++){
                float x=0;
                for(int k=0;k<4;k++)
                    x+=rvGain(3+k)*ram[rvTap(12+2*k+(k>=2?4:0)+c,0)];
                for(int k=0;k<2;k++){
                    int dest=26+2*k+c;
                    float delayed=ram[rvTap(dest,-4*reverb.reg[k])],gain=rvGain(8+k);
                    unsigned tap=rvTap(dest,0);
                    rvStore(tap,x-gain*delayed);
                    x=delayed+gain*ram[tap];
                }
                reverb.wet[c]=x*.18f;
            }
            if(++reverb.pos==reverb.size)reverb.pos=0;
        }
        reverb.half^=1;
        for(int c=0;c<2;c++)mix[c]+=reverb.wet[c];
    }
}
