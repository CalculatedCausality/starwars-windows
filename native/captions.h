// src/hud.c and src/menu3.c: use the same FRONT glyphs as the status HUD.
// Selection, readiness, speech and the conversation clock belong to runTick.
#include "game_data.h"
#include "caption_rows.h"
static u8 captionColors[21][4],captionMap[256];

static void captionTables(void){
    static int loaded;
    if(loaded)return;
    CHECK(assetRead("SCOL",captionColors,sizeof captionColors));
    CHECK(assetRead("SMAP",captionMap,sizeof captionMap));
    loaded=1;
}

static void captionBox(int lines,int rows,int green){
    if(!rows)return;
    int y=captionTop(lines);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0,green?32.f/255:0,green?0:32.f/255,.5f);
    glRecti(CAPTION_LEFT,y,CAPTION_RIGHT,y+CAPTION_STEP*rows);
    glDisable(GL_BLEND);
}

// FRONT labels are C strings. Dialogue has authored line breaks; both
// dialogue and the failure overlay treat byte 160 as a four-unit space.
enum { FRONT_LABEL, FRONT_OVERLAY, FRONT_DIALOGUE };
typedef struct {
    const u8 *next;
    int face,style,width,x;
    unsigned id;
    const u8 *glyph;
} FrontLine;
static int frontNext(FrontLine *line){
    while(*line->next){
        u8 c=*line->next;
        if(line->style==FRONT_DIALOGUE && (c=='\r' || c=='\n'))break;
        line->next++;
        line->id=line->face+captionMap[c];
        if(c==' ' || (line->style!=FRONT_LABEL && c==160) || line->id>=statusCount){
            line->width+=4;
            continue;
        }
        line->glyph=statusFile+4+8*line->id;
        line->x=line->width;
        line->width+=line->glyph[7]+1;
        return 1;
    }
    return 0;
}
static int frontWidth(FrontLine line){
    while(frontNext(&line)){}
    return line.width;
}
static const u8 *frontOverlay(FrontLine line,int x,int y,u8 *color){
    while(frontNext(&line)){
        const u8 *g=line.glyph;
        drawOverlaySprite(x+line.x,y+g[0]-g[6],0,line.id,color);
    }
    return line.next;
}

static void captionLine(const u8 *entry,int lines,int how){
    const u8 *s=entry+1;
    // FRONT colours 1 and 17 are identical yellow. Use the prompt's white for focus.
    int color=how==ANSWER_1 || how==ANSWER_NONE?20:how==ANSWER_2?5:*s=='@'?19:17;
    if(*s=='@')s++;
    int y=captionTop(lines)+9;
    while(*s){
        FrontLine line={.next=s,.face=FONT_SMALL,.style=FRONT_DIALOGUE};
        int width=frontWidth(line);
        // Preserve authored breaks. Only compress a row exceeding both gutters.
        glPushMatrix();
        glTranslatef(10,0,0);
        if(width>300)glScalef(300.f/width,1,1);
        s=frontOverlay(line,0,y,captionColors[color]);
        glPopMatrix();
        if(*s)s++;
        y+=11;
    }
}

static int replyInk(const Talk *t,int i){
    if(t->chosen<0)return i==t->at?ANSWER_1:ANSWER_PLAIN;
    if(i!=t->chosen)return ANSWER_PLAIN;
    // hud.c advances blink once per answer, toggling above 614. At 30 Hz
    // that's 5, 3, 2 or 1 ticks per half-cycle.
    // Anchor the first green frame to confirmation, independent of idle blink.
    int half=t->count==1?5:t->count==2?3:t->count<=4?2:1;
    int tick=(t->time*30+2048)/4096;
    int phase=(tick>0?tick-1:0)/half;
    // Only start pulses that fit before the script can replace the reply:
    // muted (2048), missing (1024), or the overlay cutoff (2868).
    int available=!D_80077B34.speechOn?14:t->answerSpeech<0?7:21;
    return phase<6 && !(phase&1) && (phase+1)*half<=available?ANSWER_2:ANSWER_PLAIN;
}

static void captionsDraw(int w,int h){
    const Talk *t=&D_800B84F4;
    if(!t->on || t->wait || (t->chosen>=0 && t->time>=2868) || w<=0 || h<=0)return;
    const u8 *prompt=D_80077B34.subtitles && t->text>=0?TALK_TEXT(t->text):NULL;
    int count=t->answersNow?t->count:0;
    if(!prompt && !count)return;
    // Reserve space for pending replies even before they become visible.
    int rows[ANSWERS+1];
    replyRows(t,rows);
    int lines=rows[0]+(prompt?*prompt:0);
    captionTables();
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_CURRENT_BIT);
    glDisable(GL_FOG);
    glPushMatrix();
    glScalef(w/320.f,h/240.f,1);
    if(prompt)captionBox(lines,*prompt,0);
    if(count)captionBox(rows[0],rows[0],1);
    if(prompt)captionLine(prompt,lines,ANSWER_NONE);
    for(int i=0;i<count;i++){
        const u8 *reply=TALK_TEXT(t->answers[i].text);
        captionLine(reply,rows[i],replyInk(t,i));
    }
    glPopMatrix();
    glPopAttrib();
}
