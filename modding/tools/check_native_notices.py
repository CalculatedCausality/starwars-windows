"""Linux host: nice -n 10 python3 -IB modding/tools/check_native_notices.py"""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / 'native'
menu = (native / 'src/menu3.c').read_text()
begin = menu.index('void showItemHudMessage(s32 item) {')
original = menu[begin:menu.index('\n}', begin)+2].replace('showItemHudMessage', 'reference')

source = r'''
#include <assert.h>
#include <limits.h>
#include <string.h>
typedef unsigned short WCHAR;
typedef int s32;
enum { TEXT_LEVELS=174,TEXT_FORMAT=185,TEXT_LOAD_GAME=195,campaignCount=11 };
static struct { int messageItem; } menu;
static int expected;
static void startHudMessage(int index){expected=index;}
''' + original + r'''
static unsigned lookup;
static int length=2,draws,glyphWidth[256];
static float red,green,blue;
static int discLabel(unsigned index,WCHAR label[64]){
    assert(index<=TEXT_LOAD_GAME);
    lookup=index;
    for(int i=0;i<length;i++)label[i]=201;
    return length;
}
static void glColor3f(float r,float g,float b){red=r;green=g;blue=b;}
static void text(int x,int y,const char *s){
    assert(strlen(s)==2 && (unsigned char)s[0]==201);
    assert(red==green);
    if(y==160)assert(x==310 && blue==red);
    else assert(x==28 && y==60 && blue==0);
    draws++;
}
#include "notices.h"
static void mapping(int item){
    noticeStart(-1);
    lookup=expected=menu.messageItem=0;
    reference(item);
    showItemHudMessage(item,0x4000);
    assert(lookup==(unsigned)expected && isLastHudMessageItem(menu.messageItem));
    assert(notices.messageLeft==(expected?90:0));
}
int main(void){
    mapping(INT_MIN);mapping(INT_MAX);
    for(int item=-1;item<=256;item++)mapping(item);
    for(int level=0;level<campaignCount;level++){
        noticeStart(level);
        assert(lookup==TEXT_LEVELS+(unsigned)level && notices.titleLeft==150);
    }
    lookup=0;
    noticeStart(campaignCount);noticeStart(INT_MAX);
    assert(!lookup && !notices.titleLeft);
    assert(!noticeLabel(UINT_MAX,notices.title) && !lookup);
    length=64;noticeStart(0);
    assert(!notices.titleLeft);
    length=63;noticeStart(0);
    assert(strlen(notices.title)==63);
    length=2;noticeStart(0);
    glyphWidth[201]=10;
    showItemHudMessage(13,0);
    for(int frame=0;frame<=150;frame++){
        draws=0;
        noticeDraw(640,480);
        assert(draws==(frame<150)+(frame<90));
        assert(red==1 && green==1 && blue==1);
        if(!isLastHudMessageItem(13))showItemHudMessage(13,0);
        assert(notices.messageLeft==(frame<90?90-frame:0));
        assert(notices.titleLeft==150-frame);
        noticeTick();
    }
    int color=128;
    for(int left=90;left;left--){
        assert(noticeBrightness(left)==color/128.f);
        if(left-1<16)color-=8;
    }
    showItemHudMessage(10,0);noticeTick();
    showItemHudMessage(10,0);
    assert(notices.messageLeft==90);
    noticeTick();
    length=0;showItemHudMessage(11,0);showItemHudMessage(24,0);
    assert(isLastHudMessageItem(10) && notices.messageLeft==89);
    noticeStart(0);
    assert(!notices.titleLeft && !notices.messageLeft && isLastHudMessageItem(0));
}
'''

root = Path('/tmp/opencode/show/phantom/native-editor/notices')
root.mkdir(parents=True, exist_ok=True)
with TemporaryDirectory(dir=root) as tmp:
    exe = Path(tmp) / 'notices'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Werror', '-I', native,
                    '-x', 'c', '-', '-o', exe], input=source, text=True,
                   env=dict(os.environ, TMPDIR=tmp), check=True)
    subprocess.run([exe], cwd=tmp, check=True)
print('Native notices: recovered item mappings, label bounds, timing, fade and redraw passed')
