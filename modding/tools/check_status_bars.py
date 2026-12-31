"""Exercise the Windows HUD code with the same timing as gameplay and skipped renders."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / 'native'
hud = (native / 'src/hud.c').read_text()
setter = hud[hud.index('void setEnemyHealthBar(s32 percent) {'):]
setter = setter[:setter.index('#endif')]
play = (native / 'play.h').read_text()
include = '#include "clones/status_bars.h"'
bindings = play[play.index('typedef struct HudFade'):play.index(include)]
assert play.count('statusTick(D_800B7780);') == 1
assert play.count('if(!cinematicBars)statusDraw();') == 1
assert 'lastDraw' not in play
assert '0x7ab48-0xf800,D_8007AB1C' in play
with (native.parent / 'disc/SLES_020.34').open('rb') as disc:
    disc.seek(0x7ab48 - 0xf800)
    assert disc.read(4) == bytes([72, 127, 72, 0])

source = r'''
#include <assert.h>
#include <stdlib.h>
typedef int s32;
typedef unsigned u32;
typedef unsigned char u8;
typedef short s16;
static s32 D_800B85FC,D_800B8604,D_800B8600,D_800B8608,D_800B860C,D_800B8614,D_800B8610,D_800B8618;
static s32 D_800B8620=100,D_800B8624=100,D_800B8628,D_800B8760,D_800B861C,D_800B8894;
static int cinematicBars,frames,fills,player,weapon,digits,force,health;
static int pilot,frameRed,fillRed,fillGreen,fillWidth;
static u8 D_8007AB1C[4][4]={[0]={72,127,72},[2]={72,127,72}};
static short D_8007AB04[12]={[2]=42};
typedef struct {int health,force,weapon,ammo[13];} NativeStatus;
static NativeStatus status={100,100,0,{0}}, *D_800B2F10=&status;
#define ABS abs
static int lookupFixedSine(int n){return n;}
static void drawOverlaySprite(int x,int y,int wider,int piece,u8 *color){
    if(pilot){
        if(x==20 && y==208){
            assert(piece==58 && !wider);
            frameRed=color[0];player++;
        }else{
            assert(x==25 && y==210 && piece==59 && !color[2]);
            fillRed=color[0];fillGreen=color[1];fillWidth=wider+51;health++;
        }
        return;
    }
    if(x==140 && y==20){
        assert(piece==58 && !wider);
        assert(color[0]==(D_800B8608>=4096?255:D_800B8608>>4));
        frames++;
    }
    if(x==145 && y==22){
        assert(piece==59 && wider>=-48 && wider<=1);
        assert(!color[1] && !color[2]);
        if(D_800B8608>=4096)assert(color[0]==254);
        fills++;
    }
    if(x==20 && (y==208 || y==194)){
        int b=y==208?D_800B85FC:D_800B8604;
        if(b>4096)b=4096;
        assert(color[0]==72*b/4096 && color[1]==127*b/4096 && color[2]==72*b/4096);
        if(y==208)player++;
    }
    if(x==25 && y==196){
        assert(!color[0] && !color[1] && color[2]>0);
        force++;
    }
    if(x==25 && y==210){
        assert(!color[2] && color[1]==127);
        health++;
    }
    if(y==212){
        assert(digits<3 && x==251-8*digits && piece==243+"052"[digits]-'0');
        int b=D_800B8600>4096?4096:D_800B8600;
        assert(color[0]==20*b/4096 && color[1]==150*b/4096 && color[2]==20*b/4096);
        digits++;
    }
    if(x==260 && y==208){assert(piece==42);weapon++;}
}
''' + bindings + include + '\n' + setter + r'''
static int tick;
static void advance(int n){
    while(n-->0){
        statusTick(136+((tick%15)*8%15>=7));
        tick++;
        assert(D_800B8608>=0 && D_800B8608<=BAR_BRIGHT);
    }
}
static void check(int frame,int fill){
    int brightness=D_800B8608;
    for(int i=0;i<3;i++){
        frames=fills=player=weapon=digits=force=health=0;
        statusDraw();
        assert(frames==frame && fills==fill && D_800B8608==brightness);
    }
}
int main(void){
    // First picture after fast-forwarding to the ship's health dispenser.
    advance(1320);
    status.health=60;status.weapon=2;status.ammo[2]=250;
    D_800B860C=D_800B8610=D_800B8614=BAR_BRIGHT;
    advance(8);check(0,0);
    assert(D_800B8600>=4096 && D_800B8604>=4096 && D_800B85FC>=4096);
    assert(player==1 && weapon==1 && digits==3 && health==1 && force==1);
    D_800B8894=2;
    status.weapon=9;status.ammo[9]=250;
    check(0,0);assert(!force && !digits && !weapon);
    D_800B8894=0;status.weapon=2;
    advance(52);
    status.health=100;D_800B860C=BAR_BRIGHT;
    advance(1);check(0,0);
    assert(tick==1381 && player==1 && weapon==1);
    // Real SPECIAL 15: the red fill follows the live percentage; the frame
    // fades out after the script requests zero, even with no redraws.
    setEnemyHealthBar(150);
    advance(100);check(1,1);
    assert(D_800B8628==100 && D_800B8608==BAR_BRIGHT);
    setEnemyHealthBar(18);advance(82);check(1,1);
    assert(D_800B8628==18);
    setEnemyHealthBar(0);advance(1);check(1,1);
    advance(200);check(0,0);
    assert(!D_800B8628 && !D_800B8760);
    int clock=D_800B861C;
    cinematicBars=1;setEnemyHealthBar(70);advance(1381);
    assert(D_800B861C>clock && D_800B8628==70 && !D_800B8608 && D_800B8618==BAR_BRIGHT);
    setEnemyHealthBar(0);cinematicBars=0;
    advance(1);check(0,0);
    advance(180000);check(0,0);
    // A pilot never creates a campaign player or borrows its weapon state.
    D_800B2F10=NULL;
    pilot=1;player=health=0;
    drawPlayerHealth(BRIGHT,100,100,0,D_8007AB1C[0]);
    assert(frameRed==72 && !fillRed && fillGreen==127 && fillWidth==52);
    drawPlayerHealth(BRIGHT,16,50,0,D_8007AB1C[0]);
    assert(frameRed==72 && fillRed==255 && fillGreen==127 && fillWidth==26);
    drawPlayerHealth(BRIGHT,15,1,0,D_8007AB1C[0]);
    assert(frameRed==19 && fillRed==127 && fillGreen==5 && fillWidth==3);
    drawPlayerHealth(BRIGHT,15,1,1024,D_8007AB1C[0]);
    assert(frameRed==51 && player==4 && health==4);
}
'''
with TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'status'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Werror', '-fsanitize=undefined',
                    '-fno-sanitize-recover=all', '-I', native, '-x', 'c', '-', '-o', exe],
                   input=source, text=True, check=True)
    subprocess.run([exe], check=True, cwd=tmp)
print('Ship HUD: campaign and pilot health, low-health blink, ammo, Force, enemy health, fade and skipped draws passed.')
