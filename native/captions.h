// src/hud.c and src/menu3.c: use the same FRONT glyphs as the status HUD.
// Selection, readiness, speech and the conversation clock belong to runTick.
#include "game_data.h"
static u8 captionColors[21][4],captionMap[256];

static void captionTables(void){
    static int loaded;
    if(loaded)return;
    // EU data addresses are 0x2c above D_80077B90 and D_8007858C,
    // as for the adjacent level movie table in movies.h.
    FILE *exe=openEUTables();
    CHECK(exe);
    table(exe,0x77bbc-0xf800,captionColors,sizeof captionColors);
    table(exe,0x785b8-0xf800,captionMap,sizeof captionMap);
    fclose(exe);
    loaded=1;
}

static void captionBox(int lines,int rows,int green){
    if(!rows)return;
    int y=209-12*lines;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0,green?32.f/255:0,green?0:32.f/255,.5f);
    glRecti(8,y,312,y+12*rows);
    glDisable(GL_BLEND);
}

static const u8 *captionGlyph(u8 c){
    unsigned id=FONT_SMALL+captionMap[c];
    if(c==' ' || c==160 || id>=statusCount)return NULL;
    return statusFile+4+8*id;
}

static void captionLine(const u8 *entry,int lines,int how){
    const u8 *s=entry+1;
    int color=how==ANSWER_1?1:how==ANSWER_2?5:how==ANSWER_NONE?20:*s=='@'?19:17;
    if(*s=='@')s++;
    int y=218-12*lines;
    while(*s){
        const u8 *end=s;
        int width=0;
        while(*end && *end!='\r' && *end!='\n'){
            const u8 *g=captionGlyph(*end++);
            width+=g?g[7]+1:4;
        }
        // Preserve authored breaks. Only compress a row exceeding both gutters.
        glPushMatrix();
        glTranslatef(10,0,0);
        if(width>300)glScalef(300.f/width,1,1);
        int x=0;
        for(;s<end;s++){
            const u8 *g=captionGlyph(*s);
            if(g)drawOverlaySprite(x,y+g[0]-g[6],0,FONT_SMALL+captionMap[*s],captionColors[color]);
            x+=g?g[7]+1:4;
        }
        glPopMatrix();
        if(*s)s++;
        y+=11;
    }
}

static void captionsDraw(int w,int h){
    const Talk *t=&D_800B84F4;
    if(!t->on || t->wait || (t->chosen>=0 && t->time>=2868) || w<=0 || h<=0)return;
    const u8 *prompt=D_80077B34.subtitles && t->text>=0?TALK_TEXT(t->text):NULL;
    int count=t->answersNow?t->count:0;
    if(!prompt && !count)return;
    // Reserve space for pending replies even before they become visible.
    int rows=0;
    for(int i=0;i<t->count;i++)rows+=*TALK_TEXT(t->answers[i].text);
    int lines=rows+(prompt?*prompt:0);
    captionTables();
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_CURRENT_BIT);
    glDisable(GL_FOG);
    glPushMatrix();
    glScalef(w/320.f,h/240.f,1);
    if(prompt)captionBox(lines,*prompt,0);
    if(count)captionBox(rows,rows,1);
    if(prompt)captionLine(prompt,lines,ANSWER_NONE);
    for(int i=0;i<count;i++){
        const u8 *reply=TALK_TEXT(t->answers[i].text);
        captionLine(reply,rows,t->answers[i].color);
        rows-=*reply;
    }
    glPopMatrix();
    glPopAttrib();
}
