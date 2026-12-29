// src/menu3.c: the level title and pickup text have independent lifetimes.
static struct {
    char title[64],message[64];
    int titleLeft,messageLeft,lastItem;
} notices;

_Static_assert(TEXT_LEVELS+campaignCount<=TEXT_FORMAT && TEXT_FORMAT<=TEXT_LOAD_GAME,
               "campaign names must fit the disc label table");

static int noticeLabel(unsigned index,char out[64]){
    WCHAR label[64];
    if(index>TEXT_LOAD_GAME)return 0;
    int n=discLabel(index,label);
    if(n<=0 || n>=64)return 0;
    // discLabel widens Latin-1 bytes; text() indexes 256 bitmap lists.
    for(int i=0;i<n;i++)out[i]=(char)label[i];
    out[n]=0;
    return 1;
}

static void noticeStart(int level){
    memset(&notices,0,sizeof notices);
    if((unsigned)level<campaignCount && noticeLabel(TEXT_LEVELS+level,notices.title))
        notices.titleLeft=150;
}

int isLastHudMessageItem(int item){
    // Full-health pickup checks remember the last item even after it fades.
    return notices.lastItem==item;
}

void showItemHudMessage(int item,int unused){
    (void)unused;
    int index;
    if(item>=10 && item<24)index=item+31;
    else if(item>=28 && item<36)index=item+27;
    else if(item>=150 && item<183)index=item>=155?item-88:item-87;
    else return;
    if(item!=notices.lastItem && !noticeLabel(index,notices.message))return;
    notices.lastItem=item;
    notices.messageLeft=90;
}

static void noticeTick(void){
    if(notices.titleLeft)notices.titleLeft--;
    if(notices.messageLeft)notices.messageLeft--;
}

// The original draws before subtracting 8 from each channel below 16 frames.
static float noticeBrightness(int left){
    return left>=16?1.f:left/16.f;
}

static void noticeDraw(int w,int h){
    if(notices.titleLeft){
        int width=0;
        for(const unsigned char *s=(const unsigned char *)notices.title;*s;s++)
            width+=glyphWidth[*s];
        float c=noticeBrightness(notices.titleLeft);
        glColor3f(c,c,c);
        text((w-width)/2,h*80/240,notices.title);
    }
    if(notices.messageLeft){
        float c=noticeBrightness(notices.messageLeft);
        glColor3f(c,c,0);
        text(w*14/320,h*30/240,notices.message);
    }
    glColor3f(1,1,1);
}
