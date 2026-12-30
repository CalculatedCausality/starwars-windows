/* The game is paused while this list is visible. Snapshot just the indices
   of items in the live flags, never an independent copy of player state. */
enum { BAG_COLS=4, BAG_ROWS=4, BAG_CELLS=BAG_COLS*BAG_ROWS,
       BAG_X=300, BAG_SCALE=3, BAG_LEFT=119, BAG_TOP=24, BAG_DX=46, BAG_DY=29 };
static struct {
    int flags[ITEM_COUNT],count,selected,first,direct,logFocus;
} inventory;
static void openShipLog(void);

static int inventoryRow(void){return menuRows()-2;}
static void openInventory(int direct){
    if(direct && device)waveOutPause(device);
    menuShow(INVENTORY_MENU);
    inventory.direct=direct;
    inventory.count=carriedItems(inventory.flags);
    inventory.first=inventory.selected=inventory.logFocus=0;
}
static void closeInventory(void){
    if(inventory.direct)resumeGame();
    else{
        menuShow(ROOT_MENU);
        selectRow(inventoryRow(),0);
    }
}
static void inventorySelect(int index){
    if(index<0 || index>=inventory.count)return;
    inventory.logFocus=0;
    inventory.selected=index;
    if(index<inventory.first)inventory.first=index/BAG_COLS*BAG_COLS;
    if(index>=inventory.first+BAG_CELLS)
        inventory.first=index/BAG_COLS*BAG_COLS-BAG_CELLS+BAG_COLS;
}
static void inventoryMove(int key){
    int n=inventory.count,i=inventory.selected,start=i-i%BAG_COLS;
    if(mission.logs>0 && !start && (key==VK_UP || key=='W')){
        inventory.logFocus=1;
        return;
    }
    if(inventory.logFocus && (key==VK_DOWN || key=='S')){
        inventory.logFocus=0;
        return;
    }
    if(!n)return;
    int cols=min(BAG_COLS,n-start);
    switch(key){
    case VK_HOME:i=0;break;
    case VK_END:i=n-1;break;
    case VK_LEFT:case 'A':i=start+(i-start+cols-1)%cols;break;
    case VK_RIGHT:case 'D':i=start+(i-start+1)%cols;break;
    case VK_UP:case 'W':if(start)i-=BAG_COLS;break;
    case VK_DOWN:case 'S':if(start+BAG_COLS<n)i=min(i+BAG_COLS,n-1);break;
    default:return;
    }
    inventorySelect(i);
}
static void inventoryMouse(int x,int y,int click){
    if(mission.logs>0 && x>=158 && x<442 && y>=179 && y<241){
        if(click)openShipLog();
        return;
    }
    if(x>=158 && x<442 && y>=593 && y<655){
        if(click)closeInventory();
        return;
    }
    x=(x-BAG_X)/BAG_SCALE;y/=BAG_SCALE;
    if(x>=279 && x<301 && click){
        if(y>=19 && y<43 && inventory.first)inventorySelect(inventory.first-BAG_COLS);
        if(y>=112 && y<138)inventorySelect(inventory.first+BAG_CELLS);
        return;
    }
    int dx=x-BAG_LEFT,dy=y-BAG_TOP;
    if(dx>=0 && dx<BAG_COLS*BAG_DX && dy>=0 && dy<BAG_ROWS*BAG_DY &&
       dx%BAG_DX<24 && dy%BAG_DY<24)
        inventorySelect(inventory.first+dy/BAG_DY*BAG_COLS+dx/BAG_DX);
}

static void frontLine(const char *s,float x,float y,float sx,float sy,int room,int face,unsigned ink){
    glPushMatrix();
    glTranslatef(x,y+(face==FONT_BIG?6.5f:4.f)*sy,0);
    glScalef(sx,sy,1);
    hudDrawLabel(s,0,0,0,(int)(room/sx),face,ink,1);
    glPopMatrix();
}
static void frontPicture(unsigned id,int x,int y,int w,int h,int mode,int tint){
    if(id>=statusCount)return;
    const u8 *g=statusFile+4+id*8;
    if(!g[7] || !g[6])return;
    // Adjacent frame pieces and the two halves of the portrait must meet
    // even when their common edge lands exactly on a window pixel centre.
    glPushAttrib(GL_ENABLE_BIT|GL_TEXTURE_BIT|GL_COLOR_BUFFER_BIT);
    glEnable(GL_TEXTURE_2D);glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,0);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_REPLACE);
    bindStatusArt(id,captionColors[tint]);
    if(mode!=0x8000){
        glEnable(GL_BLEND);
        if(mode==0x4000)glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        else glBlendFunc(GL_ONE,GL_ONE);
    }
    float du=1.f/statusExtent(g[7]),dv=1.f/statusExtent(g[6]);
    float l=.01f*du,t=.01f*dv,r=(g[7]-.01f)*du,b=(g[6]-.01f)*dv;
    glBegin(GL_QUADS);
    glTexCoord2f(l,t);glVertex2i(x,y);
    glTexCoord2f(r,t);glVertex2i(x+w,y);
    glTexCoord2f(r,b);glVertex2i(x+w,y+h);
    glTexCoord2f(l,b);glVertex2i(x,y+h);
    glEnd();
    glPopAttrib();
}
static void inventoryFrame(int y,int h,int tint){
    // menu3.c: 24-unit corners, each edge and the centre stretched separately.
    static const u8 parts[3][3]={{25,24,26},{21,22,23},{19,18,20}};
    const int widths[]={24,157,24},heights[]={24,h-48,24};
    for(int row=0;row<3;row++){
        int x=96;
        for(int col=0;col<3;col++){
            frontPicture(parts[row][col],x,y,widths[col],heights[row],0x4000,tint);
            x+=widths[col];
        }
        y+=heights[row];
    }
}
static void inventoryPortrait(const char *title,int resume,const char *controls){
    frontPicture(0,0,0,600,360,0x8000,20);
    frontPicture(1,0,360,600,360,0x8000,20);
    frontLine(title,300,78,4,3.55f,510,FONT_BIG,HUD_GOLD);
    const char *level=currentLevelName();
    if(level)frontLine(level,300,142,2.25f,2.25f,510,FONT_SMALL,HUD_ICE);
    frontPicture(7,158,597,284,54,0,10);
    frontLine(resume?"Resume":"Back",300,624,3,2.6f,260,FONT_BIG,0xffff42);
    frontLine(controls,300,675,2,2,530,FONT_SMALL,HUD_ICE);
}
static void inventoryFocus(int x,int y,int w,int h){
    glDisable(GL_TEXTURE_2D);glDisable(GL_BLEND);glDisable(GL_ALPHA_TEST);
    glColor3ub(255,0,0);
    for(int k=0;k<2;k++){
        int a=x-k,b=y-k,r=x+w+k,d=y+h+k;
        glRecti(a,b,r+1,b+1);glRecti(a,d,r+1,d+1);
        glRecti(a,b,a+1,d);glRecti(r,b,r+1,d);
    }
}
static void drawInventory(void){
    inventoryPortrait("Inventory",inventory.direct,"Arrows to browse     Esc to exit");
    if(mission.logs>0){
        frontPicture(7,158,183,284,54,0,10);
        frontLine("Ship log (J)",300,210,3,2.6f,260,FONT_BIG,inventory.logFocus?0xffff42:HUD_ICE);
        if(inventory.logFocus)inventoryFocus(158,183,284,54);
    }
    glPushMatrix();
    glTranslatef(BAG_X,0,0);glScalef(BAG_SCALE,BAG_SCALE,1);
    inventoryFrame(16,127,14);
    inventoryFrame(145,87,13);
    if(!inventory.count){
        frontLine("No items collected",198,80,1.15f,1.15f,182,FONT_BIG,HUD_ICE);
        frontLine("Keys and quest items appear here.",198,188,1,1,182,FONT_SMALL,HUD_ICE);
    }else{
        if(inventory.first)frontPicture(13,284,24,10,10,0x8000,20);
        if(inventory.first+BAG_CELLS<inventory.count)frontPicture(10,284,120,10,10,0x8000,20);
        for(int i=0;i<BAG_CELLS && inventory.first+i<inventory.count;i++){
            int x=BAG_LEFT+i%BAG_COLS*BAG_DX,y=BAG_TOP+i/BAG_COLS*BAG_DY;
            int id=inventory.flags[inventory.first+i]-ITEM_FIRST_FLAG;
            frontPicture(itemArt[id].picture,x,y,24,24,0x8000,20);
            if(inventory.first+i!=inventory.selected)continue;
            if(!inventory.logFocus)inventoryFocus(x,y,24,24);
            char description[sizeof itemArt[id].description];
            strcpy(description,itemArt[id].description);
            int line=0;
            for(char *s=description;s;line++){
                char *next=strchr(s,'\n');
                if(next)*next++=0;
                hudDrawLabel(s,106,166+line*14,-1,185,FONT_SMALL,line?HUD_ICE:HUD_GOLD,1);
                s=next;
            }
        }
    }
    glPopMatrix();
}
