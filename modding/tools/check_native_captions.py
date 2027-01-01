"""Exercise the real caption renderer with recorded GL calls, without a Windows build."""
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TEMP = Path('/tmp/opencode/show/phantom/native-editor/captions')
DATA = ROOT / 'modding/extracted'

HARNESS = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define COMMON_H
#define GAME_H
#define AT(...)
#define SIZE(...)
typedef unsigned char u8;
typedef int s32;
typedef short s16;
typedef unsigned short u16;
#include "include/talk.h"
#undef TALK_TEXT
static u8 entries[4][65537];
#define TALK_TEXT(i) entries[i]
Talk D_800B84F4;
static struct {int subtitles,speechOn;} D_80077B34;
static u8 statusFile[4+400*8];
static unsigned statusCount=400;
#define FONT_SMALL 243
#define CHECK assert
// Substitute a maximum-width character map.
#define NATIVE_GAME_DATA_H
static int assetRead(const char *name,void *dst,size_t size){
    if(!strcmp(name,"SCOL")){assert(size==84);memset(dst,0,size);return 1;}
    assert(!strcmp(name,"SMAP") && size==256);
    int widest=0;
    for(int i=0;i<157;i++)
        if(statusFile[11+8*(243+i)]>statusFile[11+8*(243+widest)])widest=i;
    memset(dst,widest,size);
    return 1;
}
static int boxes,glyphs,depth,green,colors[21],baseline[4];
static int bounds[2][2];
static float scale;
#define glEnable(...)
#define glDisable(...)
#define glPushAttrib(...)
#define glPopAttrib()
#define glBlendFunc(...)
#define glPushMatrix() (++depth)
#define glPopMatrix() (--depth)
static void glColor4f(float r,float g,float b,float a){
    assert(!r && a==.5f && g+b==32.f/255);
    green=g!=0;
}
static void glRecti(int x,int y,int right,int bottom){
    assert(x==8 && right==312 && y>=0 && bottom<=209);
    bounds[green][0]=y;bounds[green][1]=bottom;boxes++;
}
static void glTranslatef(float x,float y,float z){
    assert(x==10 && !y && !z);scale=1;
}
static void glScalef(float x,float y,float z){
    assert(z==1 && x>0 && y>0);
    if(depth==2){assert(y==1 && x<=1);scale=x;}
}
static void drawOverlaySprite(int,int,int,int,u8*);
#include "captions.h"
static void drawOverlaySprite(int x,int y,int wider,int id,u8 *rgb){
    assert(depth==2 && !wider && id>=243 && id<400);
    u8 *g=statusFile+4+8*id;
    assert(x>=0 && (x+g[7])*scale<=300.001f);
    if(glyphs<4)baseline[glyphs]=y+g[6]-g[0];
    glyphs++;
    for(int i=0;i<21;i++)if(rgb==captionColors[i]){colors[i]++;return;}
    assert(0);
}
static void draw(int w,int h){
    Talk before=D_800B84F4;
    boxes=glyphs=0;memset(colors,0,sizeof colors);
    captionsDraw(w,h);
    assert(!depth && !memcmp(&before,&D_800B84F4,sizeof before));
}
int main(void){
    assert(fread(statusFile,1,sizeof statusFile,stdin)==sizeof statusFile);
    Talk *t=&D_800B84F4;
    *t=(Talk){.on=1,.asks=1,.chosen=-1,.count=2,
        .answers={{.text=1,.color=ANSWER_1},{.text=2,.color=ANSWER_PLAIN}}};
    memcpy(entries[0],"\2@1\r2",6);
    memcpy(entries[1],"\1@3",4);
    memcpy(entries[2],"\1@4",4);
    D_80077B34.subtitles=1;
    draw(1280,720);
    assert(boxes==1 && bounds[0][0]==161 && bounds[0][1]==185);
    assert(glyphs==2 && colors[20]==2 && baseline[0]==170 && baseline[1]==181);
    t->answersNow=1;draw(1920,1080);
    assert(boxes==2 && bounds[1][0]==185 && bounds[1][1]==209);
    assert(glyphs==4 && colors[20]==3 && colors[19]==1 && baseline[2]==194 && baseline[3]==206);
    t->at=1;memcpy(entries[2],"\2@4\r5",6);draw(844,390);
    assert(colors[20]==4 && colors[19]==1);
    const int expected[][9]={{2,3,3,3,3,3,3,3,3},{1,1,2,2,3,3,3,3,3},{1,2,3,3,3,3,3,3,3}};
    for(int mode=0;mode<3;mode++)for(int n=1;n<=ANSWERS;n++){
        D_80077B34.speechOn=mode!=2;t->answerSpeech=mode?-1:0;
        int ticks=mode==0?21:mode==1?7:14;
        t->count=n;t->chosen=n-1;
        for(int i=0;i<n;i++)t->answers[i].text=i==n-1?2:1;
        int flashes=0,last=0;
        int half=1;
        while(half*136*n<=614)half++;
        for(int tick=1;tick<=ticks;tick++){
            t->time=tick*4096/30;draw(844,390);
            int green=colors[5]!=0;
            flashes+=green && !last;last=green;
            int pulse=(tick-1)/(2*half);
            assert(green==(pulse<expected[mode][n-1] && (tick-1)%(2*half)<half));
            assert(colors[5]==2*green && colors[19]==n+1-2*green);
        }
        assert(!last && flashes==expected[mode][n-1]);
    }
    t->count=2;t->answers[1].text=2;entries[2][0]=1;
    D_80077B34.subtitles=0;t->chosen=0;t->time=2867;
    t->answers[0].color=ANSWER_2;entries[2][1]='4';entries[2][2]=0;
    draw(800,600);
    assert(boxes==1 && glyphs==2 && colors[19]==1 && colors[17]==1);
    t->time++;draw(800,600);assert(!boxes && !glyphs);
    t->chosen=-1;t->wait=1;draw(800,600);assert(!boxes && !glyphs);
    *t=(Talk){.on=1,.chosen=-1};
    D_80077B34.subtitles=1;
    unsigned n;
    while(fread(&n,sizeof n,1,stdin)){
        assert(n<=sizeof entries[0] && fread(entries[0],1,n,stdin)==n);
        draw(1366,768);
        assert(boxes==1 && bounds[0][0]==209-12*entries[0][0]);
    }
}
'''


def main():
    with (DATA / 'FRONT.VRM').open('rb') as art:
        payload = bytearray(art.read(4+400*8))
    assert struct.unpack_from('<I', payload)[0] == 400*8
    levels = sorted(DATA.glob('*.LVL'))
    entries = rows = 0
    for path in levels:
        data = path.read_bytes()
        count, table, text, end = struct.unpack_from('<4I', data, 8)
        assert text-table == 4*count
        for i in range(count):
            offset = text + struct.unpack_from('<H', data, table+4*i+2)[0]
            entry = data[offset:data.index(0, offset+1, end)+1]
            assert entry[0] == 1+entry.count(b'\r')+entry.count(b'\n')
            payload.extend(struct.pack('<I', len(entry)) + entry)
            entries += 1
            rows += entry[0]
    assert entries
    TEMP.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=TEMP) as work:
        binary = Path(work) / 'captions'
        subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-I',
                        ROOT / 'native', '-x', 'c', '-', '-o', binary],
                       input=HARNESS.encode(), check=True, cwd=work)
        subprocess.run([binary], input=payload, check=True, cwd=work)
    print(f'{len(levels)} levels, {entries} entries, {rows} rows: '
          'worst-case horizontal fit, panels, colour indices, visibility and state passed')


if __name__ == '__main__':
    main()
