/* Only the Windows system font paths use canvas text. The main menu,
   conversation and status lettering still come from the original textures. */
typedef struct {GLuint texture;int cell,advance[256];} WebFont;
static WebFont browserFonts[4];
EM_JS(void,webAtlas,(unsigned char *pixels,int cell,int height,int bold,int *advance),{
    const size=cell*16;
    const ctx=new OffscreenCanvas(size,size).getContext('2d');
    ctx.font=(bold?"bold ":"")+height+"px Arial, sans-serif";
    ctx.fillStyle='#fff';
    for(let i=0;i<256;i++){
        const s=String.fromCharCode(i);
        ctx.fillText(s,(i%16)*cell,Math.floor(i/16)*cell+height);
        HEAP32[(advance>>2)+i]=Math.round(ctx.measureText(s).width);
    }
    HEAPU8.set(ctx.getImageData(0,0,size,size).data,pixels);
});
static unsigned webFont(int height,int bold,int *widths){
    static int count;
    if(++count>=4)abort();
    WebFont *f=&browserFonts[count];
    f->cell=height+10;
    int size=f->cell*16;
    unsigned char *pixels=malloc(size*size*4);
    if(!pixels)abort();
    webAtlas(pixels,f->cell,height,bold,f->advance);
    if(widths)memcpy(widths,f->advance,sizeof f->advance);
    glPushAttrib(GL_TEXTURE_BIT);
    glGenTextures(1,&f->texture);
    glBindTexture(GL_TEXTURE_2D,f->texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,size,size,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    glPopAttrib();
    free(pixels);
    return count;
}
static void webText(unsigned font,int x,int y,const char *text){
    const WebFont *f=&browserFonts[font];
    int d=f->cell;
    y-=d-10;
    glPushAttrib(GL_TEXTURE_BIT|GL_COLOR_BUFFER_BIT|GL_ENABLE_BIT|GL_CURRENT_BIT);
    glEnable(GL_TEXTURE_2D);glDisable(GL_ALPHA_TEST);glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glBindTexture(GL_TEXTURE_2D,f->texture);
    glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    glBegin(GL_QUADS);
    while(*text){
        unsigned ch=(unsigned char)*text++;
        float u=(ch%16)/16.f,v=(ch/16)/16.f;
        glTexCoord2f(u,v);glVertex2i(x,y);
        glTexCoord2f(u+1/16.f,v);glVertex2i(x+d,y);
        glTexCoord2f(u+1/16.f,v+1/16.f);glVertex2i(x+d,y+d);
        glTexCoord2f(u,v+1/16.f);glVertex2i(x,y+d);
        x+=f->advance[ch];
    }
    glEnd();glPopAttrib();
}

enum { FW_NORMAL=400,FW_SEMIBOLD=600,FW_BOLD=700,TA_TOP=0,TA_LEFT=0,TA_RIGHT=2,TA_CENTER=6 };
typedef int HFONT,HGDIOBJ;
#define CreateFontW(h,w,a,b,weight,...) ((weight)*100-(h))
#define SetBkMode(dc,mode) ((void)0)
#define DeleteObject(o) ((void)0)
#define RGB(r,g,b) ((unsigned)(r)|((unsigned)(g)<<8)|((unsigned)(b)<<16))
static int webFace,webAlign;
static unsigned webInk;
static int SelectObject(HDC dc,HFONT font){
    int old=webFace;webFace=font;return old;
}
static void SetTextAlign(HDC dc,int align){webAlign=align;}
static void SetTextColor(HDC dc,unsigned color){webInk=color;}
EM_JS(void,webLine,(int x,int y,int align,int face,int color,const wchar_t *s,int n),{
    const c=self.creditInk;
    c.textAlign=align===6?'center':align===2?'right':'left';
    c.textBaseline='top';
    c.font=Math.floor(face/100)+' '+(face%100)+'px '+(face%100===38?'Georgia,serif':'"Segoe UI",sans-serif');
    c.fillStyle='rgb('+(color&255)+','+((color>>8)&255)+','+((color>>16)&255)+')';
    c.fillText(String.fromCodePoint(...HEAPU32.subarray(s>>2,(s>>2)+n)),x,y);
});
static void TextOutW(HDC dc,int x,int y,const WCHAR *s,int n){
    webLine(x,y,webAlign,webFace,webInk,s,n);
}
static void TextOutA(HDC dc,int x,int y,const char *s,int n){
    WCHAR line[128];
    if(n>128)return;
    for(int i=0;i<n;i++)line[i]=(unsigned char)s[i];
    TextOutW(dc,x,y,line,n);
}
EM_JS(void,webCreditsBegin,(void),{
    self.creditInk=new OffscreenCanvas(1280,720).getContext('2d',{willReadFrequently:true});
});
EM_JS(void,webCreditsEnd,(void *bgra),{
    const p=self.creditInk.getImageData(0,0,1280,720).data;
    for(let i=0;i<p.length;i+=4){
        const a=p[i+3];
        if(a)for(let j=0;j<3;j++)
            HEAPU8[bgra+i+j]=(a*p[i+2-j]+(255-a)*HEAPU8[bgra+i+j])/255;
    }
    self.creditInk=null;
});
