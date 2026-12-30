// Recompose the supplied 320 x 240 ETITLE. The two figures retain the
// original aspect ratio. Only the narrow strip of corridor between them
// widens, leaving room for the choices. Place the original logo once.
static float titleFade(float a,float b,float value){
    float t=(value-a)/(b-a);
    return t<=0?0:t>=1?1:t*t*(3-2*t);
}
static void titleSample(const u16 art[240][320],float x,float y,float rgb[3]){
    x=fminf(319,fmaxf(0,x-.5f));
    y=fminf(239,fmaxf(0,y-.5f));
    int l=(int)x,t=(int)y,r=min(319,l+1),b=min(239,t+1);
    unsigned a=art[t][l],c=art[t][r],d=art[b][l],e=art[b][r];
    float u=x-l,v=y-t;
    for(int k=0;k<3;k++,a>>=5,c>>=5,d>>=5,e>>=5)
        rgb[k]=((1-v)*((a&31)*(1-u)+(c&31)*u)+v*((d&31)*(1-u)+(e&31)*u))*(255.f/31);
}
static void titleBackdrop(u32 *pixels,const u16 art[240][320],int title){
    float scale=title?3.55f:listPage()?1.94f:2.32f;
    float top=title?-33:listPage()?-31:-34;
    for(int x=0;x<MENU_W;x++){
        float dx=x+.5f-MENU_MID;
        float sx=160+(fabsf(dx)<192?dx/18:(dx+(dx<0?160:-160))/3);
        float lx=160+dx/scale;
        float clear=sx<160?titleFade(46,69,sx):titleFade(287,262,sx);
        float edge=titleFade(55,68,lx)*titleFade(273,264,lx);
        float room=.088f+.912f*titleFade(116,287,fabsf(dx));
        float corridor[3];
        titleSample(art,sx,75.2f,corridor);
        for(int y=0;y<MENU_HEIGHT;y++){
            float rgb[3],ly=(y+.5f-top)/scale;
            titleSample(art,sx,(y+.5f)/3,rgb);
            if(y<225 && clear>0){
                float f=titleFade(46,225,y);
                for(int k=0;k<3;k++)rgb[k]+=clear*(corridor[k]*f-rgb[k]);
            }
            float brightness=room*(1-.37f*titleFade(582,739,y));
            for(int k=0;k<3;k++)rgb[k]*=brightness;
            if(edge>0 && ly>16 && ly<80){
                float logo[3],f=edge*titleFade(16,22,ly)*titleFade(80,73,ly);
                titleSample(art,lx,ly,logo);
                for(int k=0;k<3;k++)rgb[k]+=f*(logo[k]-rgb[k]);
            }
            pixels[y*MENU_W+x]=RGB(rgb[2],rgb[1],rgb[0]);
        }
    }
}

static void drawOptions(void){
    int title=titleScreen && menuPage==ROOT_MENU;
    if(!title){
        const char *heading=menuPage==DRILL_MENU?"Performance Test":menuPage==STORY_MENU?storyPages[storyPage].title:
            playEdited?"Playtest Paused":menuPage==LEVELS?"Campaign Levels":menuPage==BONUS_GAMES?"Bonus Games":
            menuPage==ARMIES?"Gungan Battle":menuPage==DEFENCE_MAPS?"Tower defence":menuPage==MOVIES?"Movies":
            menuPage==LOADING?"Restoring Game":menuPage==LOSS_MENU?"Mission Failed":"Paused";
        int y=listPage()?139:menuPage==LOADING?319:192;
        frontLine(heading,MENU_MID,y,3.25f,2.65f,390,FONT_BIG,HUD_GOLD);
    }
    if(menuPage==DRILL_MENU)frontLine(drillStats,MENU_MID,237,2.3f,2.3f,454,FONT_SMALL,HUD_ICE);
    if(menuPage==LOADING){
        char progress[64];
        snprintf(progress,sizeof progress,"Loading %s  %u%%",menuBattle?customLevelName(menuBattle):campaignLevels[D_800B6AD4],
            saved.count?100*ticks/saved.count:0);
        frontLine(progress,MENU_MID,385,2,2,388,FONT_SMALL,HUD_ICE);
        return;
    }
    if(menuPage==STORY_MENU){
        static const char *const lines[][4]={
            [JOIN_PLAINS]={"The Gungans draw the droid army","away from Theed.",
                           "Run past both inner catapults,","then charge between the rocks."},
            [FLY_ORBIT]={"The droid army is still fighting.","Take a Naboo starfighter.",
                         "Silence both guns. Fire into","the hangar and fly clear."},
            [PLAINS_WON]={"The tanks and carrier are down.","The way to Theed is clear."}
        };
        int page=storyPage==FLY_ORBIT || storyPage==PLAINS_WON?storyPage:JOIN_PLAINS;
        for(int i=0;i<4;i++)if(lines[page][i])
            frontLine(lines[page][i],MENU_MID,266+31*i+(i>1?18:0),2.4f,2.4f,404,
                      FONT_SMALL,i<2?HUD_ICE:0xf7f4e9);
    }
    if(menuPage==LOSS_MENU){
        const char *level=currentLevelName();
        char why[64];
        if(failureReason[0]){
            int i=0;
            for(;failureReason[i];i++)why[i]=(char)failureReason[i];
            why[i]=0;level=why;
        }
        if(level)frontLine(level,MENU_MID,255,2.25f,2.25f,396,FONT_SMALL,HUD_ICE);
    }
    int step=rowStep(),bar=min(54,step-2);
    int first=rowTop()+step/2;
    int offset=(int)roundf(slideOffset(GetTickCount()));
    frontPicture(7,MENU_MID-MENU_HALF,first+menuRow*step+offset-bar/2,
                 2*MENU_HALF,bar,0,10);
    float sx=listPage()?2.65f:3.35f;
    float sy=listPage()?1.86f:2.7f;
    for(int i=0;i<menuRows();i++){
        int disabled=!hasSave && !playEdited && ((menuPage==ROOT_MENU && i==loadRow()) || (menuPage==LOSS_MENU && !i));
        if(drillStarted && menuPage==ROOT_MENU && i==1)disabled=1;
        unsigned ink=disabled?0x9698a5:i==menuRow && !offset?0xffef26:0xf7f4e9;
        frontLine(menuText(i),MENU_MID,first+i*step,sx,sy,368,FONT_BIG,ink);
    }
    if(title && !menuNotice){
        static char copyright[3][64];
        for(int i=0;i<3;i++){
            if(!copyright[i][0])noticeLabel(150+i,copyright[i]);
            frontLine(copyright[i],MENU_MID,635+i*22,1.75f,1.75f,560,FONT_SMALL,0xbcb6a9);
        }
    }else{
        const char *hint=menuNotice?menuNotice:menuPage==STORY_MENU?"Click or use arrows and Enter":
            menuPage==DRILL_MENU?"Adding droids turns off saving for this level.":
            menuPage==ROOT_MENU && drillStarted?"Performance Test    Restart or load to save again.":
            menuPage==ARMIES?"Counts include reinforcements":
            listPage() || menuPage==DEFENCE_MAPS?"Esc to go back":
            menuPage==LOSS_MENU?"Click or use arrows and Enter":"I for inventory     Esc to resume";
        frontLine(hint,MENU_MID,680,2,2,558,FONT_SMALL,menuNotice?HUD_GOLD:0xcac4b4);
    }
}
