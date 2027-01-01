// menu3.c, in the original 320x240 coordinate system. Draw back to
// front here because the console inserted each primitive at the head.
static void lossFrame(int y,int w,int h,int color){
    const u8 *ink=captionColors[color];
    int x=LOSS_X-w/2;
    for(int j=0;j<3;j++)for(int i=0;i<3;i++){
        if(j==1 && h==48)continue;
        int left=x+(i==0?0:i==1?24:w-24);
        int top=y+(j==0?0:j==1?24:h-24);
        static const int piece[3][3]={{25,24,26},{21,22,23},{19,18,20}};
        overlayRegion(left,top,i==1?w-56:0,j==1?h-56:0,0x4000|piece[j][i],
                      ink,i==1?4:0,j==1?4:0);
    }
}
static void lossText(const char *line,int x,int y,const u8 *color){
    for(;*line;line++){
        unsigned id=FONT_BIG+captionMap[(u8)*line];
        if(*line==' ' || (u8)*line==160 || id>=statusCount){x+=4;continue;}
        const u8 *g=statusFile+4+8*id;
        overlayRegion(x,y+g[0]-g[6],0,0,id,color,0,0);
        x+=g[7]+1;
    }
}
static void drawLoss(void){
    // SCOL in existing packs stops at 20. SLES_020.34 0x683bc + 28*4.
    static const u8 reasonInk[]={9,123,127},disabled[]={64,64,64};
    if(failureReason[0]){
        char line[64];
        for(int i=0;i<64;i++)if(!(line[i]=(char)failureReason[i]))break;
        lossFrame(146,200,48,15);
        lossText(line,LOSS_X-hudTextWidth(line,FONT_BIG)/2,176,reasonInk);
    }
    lossFrame(74,120,72,13);
    for(int i=0;i<3;i++){
        const char *line=menuText(i);
        lossText(line,LOSS_X-hudTextWidth(line,FONT_BIG)/2,100+i*LOSS_STEP,
                 menuDisabled(i)?disabled:captionColors[i==menuRow?17:20]);
    }
    int touch=0;
#ifdef __EMSCRIPTEN__
    touch=EM_ASM_INT({return !!self.lastTouch;});
#endif
    if(!touch){
        int width=hudTextWidth(lossLabels[3],FONT_SMALL);
        const char *key=padPrompt?"A":"Enter";
        int extra=max(0,hudTextWidth(key,FONT_BIG)-11);
        overlayRegion(254-width,197,width+25+extra,16,0x4000|22,captionColors[20],4,4);
        lossText(lossLabels[3],259-width,216,captionColors[7]);
        lossText(key,264,216,captionColors[7]);
    }
    if(menuNotice)hudLabel(menuNotice,160,61,0,292,FONT_SMALL,HUD_GOLD);
}
