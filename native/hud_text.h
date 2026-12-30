#ifndef NATIVE_HUD_TEXT_H
#define NATIVE_HUD_TEXT_H

/* FRONT glyphs in 240-line display units. */
enum { HUD_ICE=0xdae6f0, HUD_GOLD=0xffdc6c, HUD_BLUE=0x9bcce4,
       HUD_FIRE=0xff6742, HUD_GREEN=0x79ffac };

static void hudInk(unsigned rgb){
    glColor3ub(rgb>>16,(rgb>>8)&255,rgb&255);
}

/* Menu text can be scaled by a fractional amount on both axes. Keep a
   filtered alpha mask for it, leaving the original HUD texels untouched. */
static void hudLetter(unsigned id,const u8 *g,int x,int y,unsigned ink,int filtered){
    static const u8 white[3]={255,255,255};
    if(filtered){
        GLuint *mask=&statusSprites[id].mask;
        if(!*mask){
            glGenTextures(1,mask);
            glBindTexture(GL_TEXTURE_2D,*mask);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP);
            tintStatusArt(NULL,g,captionColors[20]);
        }else glBindTexture(GL_TEXTURE_2D,*mask);
    }else bindStatusArt(id,white);
    glColor3ub(0,0,0);
    statusQuad(x+1,y+1,0,g);
    hudInk(ink);
    statusQuad(x,y,0,g);
}

/* Anchor -1: left, 0: centre, 1: right. Fit the actual glyph widths. */
static int hudTextWidth(const char *text,int face){
    int width=0;
    for(const char *s=text;*s;s++){
        unsigned id=face+captionMap[(u8)*s];
        width+=*s==' ' || id>=statusCount?4:statusFile[4+8*id+7]+1;
    }
    return width;
}
static void hudDrawLabel(const char *text,int x,int y,int anchor,int room,int face,unsigned ink,int filtered){
    int width=hudTextWidth(text,face);
    if(!width)return;
    glPushMatrix();
    glTranslatef(x,y,0);
    if(width>room)glScalef((float)room/width,1,1);
    glEnable(GL_TEXTURE_2D);glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER,0);
    if(filtered){
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    }
    int at=-(anchor+1)*width/2;
    for(const char *s=text;*s;s++){
        unsigned id=face+captionMap[(u8)*s];
        if(*s==' ' || id>=statusCount){at+=4;continue;}
        const u8 *g=statusFile+4+8*id;
        hudLetter(id,g,at,g[0]-g[6],ink,filtered);
        at+=g[7]+1;
    }
    if(filtered)glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);glDisable(GL_TEXTURE_2D);
    glPopMatrix();
}
static void hudLabel(const char *text,int x,int y,int anchor,int room,int face,unsigned ink){
    hudDrawLabel(text,x,y,anchor,room,face,ink,0);
}

static void hudBlip(float x,float y,float size,unsigned ink){
    glBegin(GL_QUADS);
    for(int i=1;i>=0;i--){
        float d=size+i;
        hudInk(i?0x080d16:ink);
        glVertex2f(x-d,y);glVertex2f(x,y-d);
        glVertex2f(x+d,y);glVertex2f(x,y+d);
    }
    glEnd();
}

static int hudWidth(int w,int h){
    return max(320,(int)(240.f*w/h+.5f));
}
static void hudBegin(int width){
    captionTables();
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDisable(GL_FOG);
    glDisable(GL_LIGHTING);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);
    glDisable(GL_ALPHA_TEST);glDisable(GL_BLEND);glDisable(GL_TEXTURE_2D);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glMatrixMode(GL_TEXTURE);glPushMatrix();glLoadIdentity();
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
    glOrtho(0,width,240,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
}
static void hudEnd(void){
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);glPopMatrix();
    glMatrixMode(GL_TEXTURE);glPopMatrix();
    glPopAttrib();
}
#endif
