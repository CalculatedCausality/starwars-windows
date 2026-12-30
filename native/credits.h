// FRONT.VRM ends with a table of little-endian string offsets. Read the
// original text in place. Only trim the blank lead-in and tail of the roll.
static struct {
    unsigned first,end;
    int position,paused,ending;
    DWORD start;
} credits;
enum { CREDIT_STEP=39, CREDIT_TOP=134, CREDIT_BOTTOM=642 };

static unsigned creditOffset(unsigned i){
    const u8 *p=statusCredits+2*i;
    return p[0]+256u*p[1];
}
static int readCredits(void){
    if(!statusCredits || statusCreditBytes<2)return 0;
    unsigned offset=creditOffset(0);
    if(!offset || (offset&1) || offset>statusCreditBytes)return 0;
    unsigned count=offset/2;
    credits.first=count;
    credits.end=0;
    for(unsigned i=0;i<count;i++){
        if(creditOffset(i)!=offset || offset>=statusCreditBytes)return 0;
        const u8 *s=statusCredits+offset;
        const u8 *end=memchr(s,0,statusCreditBytes-offset);
        if(!end || end-s>127)return 0;
        offset+=(unsigned)(end-s)+1;
        if(s==end)continue;
        if(*s=='\\'){
            if(s[1]=='y' || s[1]=='b')s+=2;
            else if(s[1]=='m' && (s[2]=='0' || s[2]=='1')){
                if(s[2]=='1' && !memchr(s+3,1,end-s-3))return 0;
                s+=3;
            }else return 0;
        }
        if(s==end)continue;
        if(i<credits.first)credits.first=i;
        credits.end=i+1;
    }
    return credits.end>credits.first;
}
static int hasResults(void){return credits.ending && endingRating.next==campaignCount;}
static void openCredits(int ending){
    credits.ending=ending;
    if(!readCredits()){
        if(hasResults()){menuShow(RATING);return;}
        menuNotice="Credits unavailable in FRONT.VRM.";
        menuDirty=1;
        return;
    }
    credits.position=credits.paused=0;
    credits.start=GetTickCount();
    menuShow(CREDITS);
}
static void leaveCredits(void){
    menuShow(hasResults()?RATING:ROOT_MENU);
    if(!credits.ending)menuRow=creditsRow;
}
static void advanceCredits(DWORD now){
    if(credits.paused)return;
    // 64 pixels per second, independent of the window's redraw rate.
    unsigned pos=(unsigned)((uint64_t)(now-credits.start)*64/1000);
    if(pos>=CREDIT_BOTTOM-CREDIT_TOP+(credits.end-credits.first)*CREDIT_STEP){
        leaveCredits();
        return;
    }
    if(credits.position!=(int)pos){credits.position=pos;menuDirty=1;}
}
static int creditsInput(UINT msg,WPARAM key,LPARAM l){
    if(msg==WM_KEYDOWN && !(l&(1L<<30))){
        if(key==VK_SPACE){
            credits.paused=!credits.paused;
            if(!credits.paused)credits.start=GetTickCount()-credits.position*1000/64;
            menuDirty=1;
        }else if(key==VK_ESCAPE || key==VK_RETURN)leaveCredits();
    }
    if(msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN)leaveCredits();
    return msg==WM_KEYDOWN || msg==WM_LBUTTONDOWN || msg==WM_RBUTTONDOWN || msg==WM_MOUSEMOVE;
}
static void drawCreditText(HDC dc,int x,int y,int align,const u8 *s,int length){
    // The EU names include Latin-1 accents, regardless of the Windows locale.
    WCHAR text[128];
    CHECK((unsigned)length<128);
    for(int i=0;i<length;i++)text[i]=s[i];
    SetTextAlign(dc,TA_TOP|align);
    TextOutW(dc,x,y,text,length);
}
static void drawCreditsBackdrop(HDC dc,u32 *pixels,const u16 art[240][320]){
    // Keep the disc title above the scrolling lines, as in menu2.c.
    for(int i=0;i<MENU_W*MENU_HEIGHT;i++)pixels[i]=RGB(24,12,4);
    for(int y=0;y<110;y++)for(int x=0;x<400;x++){
        unsigned c=art[21+y/2][66+x/2];
        unsigned r=(c&31)*8,g=((c>>5)&31)*8,b=((c>>10)&31)*8;
        // Blend out the dark surround at the edge of the title illustration.
        unsigned a=min(16,max(0,(int)(r+g+b)/6-12));
        pixels[(y+10)*MENU_W+440+x]=RGB((a*b+(16-a)*24)/16,(a*g+(16-a)*12)/16,(a*r+(16-a)*4)/16);
    }
    SetBkMode(dc,TRANSPARENT);
}
static void drawCredits(HDC dc,u32 *pixels,const u16 art[240][320]){
    drawCreditsBackdrop(dc,pixels,art);
    HFONT normal=CreateFontW(-27,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe UI");
    HFONT heading=CreateFontW(-29,0,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Segoe UI");
    HGDIOBJ old=SelectObject(dc,normal);
    int y=CREDIT_BOTTOM-96-credits.position;
    for(unsigned i=credits.first;i<credits.end && y<CREDIT_BOTTOM;i++,y+=CREDIT_STEP){
        if(y<CREDIT_TOP)continue;
        const u8 *s=statusCredits+creditOffset(i);
        if(!*s)continue;
        int mode=*s=='\\'?s[1]:0;
        const u8 *column=NULL;
        if(mode=='m'){
            if(s[2]=='1')column=(const u8*)strchr((const char*)s+3,1);
            s+=3;
        }else if(mode)s+=2;
        int light=min(60,min(y-CREDIT_TOP,CREDIT_BOTTOM-y));
        int r=mode=='y'?255:mode=='b'?130:225;
        int g=mode=='y'?220:mode=='b'?194:235;
        int b=mode=='y'?108:248;
        SelectObject(dc,mode=='y'?heading:normal);
        SetTextColor(dc,RGB(r*light/60,g*light/60,b*light/60));
        if(column){
            drawCreditText(dc,616,y,TA_RIGHT,s,column-s);
            drawCreditText(dc,664,y,TA_LEFT,column+1,strlen((const char*)column+1));
        }else drawCreditText(dc,640,y,TA_CENTER,s,strlen((const char*)s));
    }
    char hint[64];
    snprintf(hint,sizeof hint,"Space to %s    Esc for %s",credits.paused?"resume":"pause",
             hasResults()?"results":"main menu");
    SelectObject(dc,normal);
    SetTextAlign(dc,TA_TOP|TA_CENTER);
    SetTextColor(dc,RGB(155,204,228));
    TextOutA(dc,640,670,hint,strlen(hint));
    SelectObject(dc,old);
    DeleteObject(normal);DeleteObject(heading);
}
