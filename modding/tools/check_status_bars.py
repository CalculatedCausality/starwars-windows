"""Check the shared HUD with the same timing as gameplay and skipped renders."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / 'native'
play = (native / 'play.h').read_text()
runtime = (native / 'runtime.h').read_text()
assert '#include "clones/status_bars.h"' in play
assert '#include "clones/player_status.h"' in runtime
assert play.count('statusTick(D_800B7780);') == 1
assert play.count('if(!cinematicBars)statusDraw();') == 1
assert 'lastDraw' not in play
assert 'CHECK(assetRead("HBAR",campaignHud.frameColors,sizeof campaignHud.frameColors));' in play
assert 'CHECK(assetRead("HICO",campaignHud.weaponIcons,sizeof campaignHud.weaponIcons));' in play
assert 'CHECK(assetRead("PAMM",campaignHud.ammoPerPickup,sizeof campaignHud.ammoPerPickup));' in runtime
with (native.parent / 'disc/SLES_020.34').open('rb') as disc:
    disc.seek(0x7ab48 - 0xf800)
    assert disc.read(4) == bytes([72, 127, 72, 0])

source = r'''
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "include/player.h"
_Static_assert(sizeof(NativeStatus)==0x4c && sizeof(((NativeStatus*)0)->items)==6,"save layout");
static int cinematicBars,frames,fills,player,weapon,digits,force,health;
static int pilot,frameRed,fillRed,fillGreen,fillWidth;
static NativeStatus status,alternate,*active=&status;
static int character;
static NativeStatus *activePlayerStatus(void){return active;}
static int activeCharacterIndex(void){return character;}
static int isLastHudMessageItem(int item);
static void showItemHudMessage(int item,int duration);
#include "clones/player_status.h"

// Expected snapshots and callback order from the supplied hud.c contract.
static struct CampaignHud expectedHud;
static NativeStatus expected;
static int lastMessage,queries,messages;
static void compare(void){
    assert(!memcmp(&expectedHud,&campaignHud,sizeof campaignHud));
    assert(!memcmp(&expected,active,sizeof expected));
}
static int isLastHudMessageItem(int item){
    compare();
    assert(item==13 && !queries && !messages);
    queries++;
    return lastMessage==item;
}
static void showItemHudMessage(int item,int duration){
    compare(); // Health messages precede healing; ammo messages follow credit.
    assert(duration==0x4000 && !messages && queries==(item==13));
    messages++;
    lastMessage=item;
}
static void reset(int hp){
    *active=expected=(NativeStatus){.health=hp,.force=63,.weapon=5,.firstWeapon=8};
    campaignHud=expectedHud=(struct CampaignHud){
        .health={111,12},.force={222,23},.weapon={333,34},.enemy={444,45},
        .shownHealth=64,.shownForce=52,.shownEnemy=9,.enemyHealth=10,.clock=1111,
        .ammoPerPickup={7,22,19,4,27,12,81,5,63,38,42,91}
    };
    queries=messages=lastMessage=0;
}
static void checkStatus(void){
    const int hp[]={0,74,75,76,99,100,101};
    for(int item=13;item<=15;item++)for(int i=0;i<7;i++)for(int repeat=0;repeat<2;repeat++){
        reset(hp[i]);
        lastMessage=repeat?13:0;
        int taken=tryCollectHealth(item);
        assert(taken==(hp[i]<100));
        if(!taken){
            assert(queries==1 && messages==1-repeat && lastMessage==13);
        }else if(item==15){
            assert(!queries && !messages);
        }else{
            assert(!queries && messages==1 && lastMessage==item-3);
            expected.health=item==14 || hp[i]>=75?100:hp[i]+25;
            expectedHud.health.target=12288;
        }
        compare();
    }
    reset(80);
    setPlayerHealth(102);
    expected.health=102;expectedHud.health.target=12288;compare();
    reset(80);
    setPlayerHealthAndDisplay(19);
    expected.health=expectedHud.shownHealth=19;expectedHud.health.target=12288;compare();
    reset(80);
    decreasePlayerHealth(12);
    expected.health=68;expectedHud.health.target=12288;compare();
    decreasePlayerHealth(70);
    expected.health=0;compare();
    reset(80);
    setPlayerForceMeter(106);
    expected.force=expectedHud.shownForce=106;expectedHud.force.target=12288;compare();
    NativeStatus original=status;
    active=&alternate;
    for(int slot=0;slot<=12;slot++){
        reset(80);
        setStatusWeapon(slot);
        if(slot!=5)expectedHud.weapon.target=12288;
        expected.weapon=slot;compare();
        reset(80);
        addWeaponAmmo(slot,9);
        expectedHud.weapon.target=12288;expected.ammo[slot]=9;compare();
        reset(80);
        spendWeaponAmmo(slot,3);
        expectedHud.weapon.target=12288;expected.ammo[slot]=-3;compare();
        if(slot>=2){
            reset(80);
            active->ammo[slot]=expected.ammo[slot]=11;
            expected.ammo[slot]+=expectedHud.ammoPerPickup[slot-2];
            expectedHud.weapon.target=12288;
            assert(collectWeaponAmmo(slot+15)==1);
            assert(!queries && messages==1 && lastMessage==slot+12);
            compare();
        }
    }
    assert(!memcmp(&original,&status,sizeof status));
    active=&status;
    reset(80);
    setEnemyHealthBar(-7);
    expectedHud.enemyHealth=expectedHud.enemy.target=0;compare();
    setEnemyHealthBar(125);
    expectedHud.enemyHealth=100;expectedHud.enemy.target=12288;compare();
    campaignHud.enemy.light=9000;
    setEnemyHealthBar(0);
    expectedHud.enemyHealth=expectedHud.enemy.target=0;expectedHud.enemy.light=4096;compare();
}
int lookupFixedSine(int n){return n;}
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
        assert(color[0]==(campaignHud.enemy.light>=4096?255:campaignHud.enemy.light>>4));
        frames++;
    }
    if(x==145 && y==22){
        assert(piece==59 && wider>=-48 && wider<=1);
        assert(!color[1] && !color[2]);
        if(campaignHud.enemy.light>=4096)assert(color[0]==254);
        fills++;
    }
    if(x==20 && (y==208 || y==194)){
        int b=y==208?campaignHud.health.light:campaignHud.force.light;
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
        int b=campaignHud.weapon.light>4096?4096:campaignHud.weapon.light;
        assert(color[0]==20*b/4096 && color[1]==150*b/4096 && color[2]==20*b/4096);
        digits++;
    }
    if(x==260 && y==208){assert(piece==40+active->weapon);weapon++;}
}
#include "clones/status_bars.h"
static int tick;
static void advance(int n){
    while(n-->0){
        statusTick(136+((tick%15)*8%15>=7));
        tick++;
        assert(campaignHud.enemy.light>=0 && campaignHud.enemy.light<=BAR_BRIGHT);
    }
}
static void check(int frame,int fill){
    expectedHud=campaignHud;expected=*active;
    int counts[5];
    for(int i=0;i<3;i++){
        frames=fills=player=weapon=digits=force=health=0;
        statusDraw();
        assert(frames==frame && fills==fill);
        int drawn[]={player,weapon,digits,force,health};
        if(!i)memcpy(counts,drawn,sizeof counts);
        else assert(!memcmp(counts,drawn,sizeof counts));
        compare();
    }
}
int main(void){
    checkStatus();
    campaignHud=(struct CampaignHud){.weapon.light=4096};
    for(int slot=0;slot<=12;slot++){
        setStatusWeapon(slot);
        status.ammo[slot]=250;
        if(slot<12)campaignHud.weaponIcons[slot]=40+slot;
        check(0,0);
        assert(weapon==(slot>0 && slot<12));
        assert(digits==((slot==0 || slot==1 || slot==9)?0:3));
    }
    campaignHud=(struct CampaignHud){.shownHealth=100,.shownForce=100,
        .weaponIcons={[2]=42},.frameColors={[0]={72,127,72},[2]={72,127,72}}};
    status=(NativeStatus){.health=100,.force=100};
    // First picture after fast-forwarding to the ship's health dispenser.
    advance(1320);
    setPlayerHealth(60);setStatusWeapon(2);addWeaponAmmo(2,250);setPlayerForceMeter(100);
    advance(8);check(0,0);
    assert(campaignHud.shownHealth==92);
    assert(campaignHud.weapon.light>=4096 && campaignHud.force.light>=4096 && campaignHud.health.light>=4096);
    assert(player==1 && weapon==1 && digits==3 && health==1 && force==1);
    character=2;active=&alternate;
    alternate=(NativeStatus){.health=60,.weapon=9,.ammo={[9]=250}};
    check(0,0);assert(!force && !digits && !weapon);
    character=0;active=&status;
    advance(52);
    assert(campaignHud.shownHealth==60);
    setPlayerHealth(100);
    advance(1);check(0,0);
    assert(campaignHud.shownHealth==61);
    assert(tick==1381 && player==1 && weapon==1);
    // Real SPECIAL 15: the red fill follows the live percentage; the frame
    // fades out after the script requests zero, even with no redraws.
    setEnemyHealthBar(150);
    advance(100);check(1,1);
    assert(campaignHud.shownEnemy==100 && campaignHud.enemy.light==BAR_BRIGHT);
    setEnemyHealthBar(18);advance(82);check(1,1);
    assert(campaignHud.shownEnemy==18);
    setEnemyHealthBar(0);advance(1);check(1,1);
    advance(200);check(0,0);
    assert(!campaignHud.shownEnemy && !campaignHud.enemyHealth);
    int clock=campaignHud.clock;
    cinematicBars=1;setEnemyHealthBar(70);advance(1381);
    assert(campaignHud.clock>clock && campaignHud.shownEnemy==70 &&
           !campaignHud.enemy.light && campaignHud.enemy.target==BAR_BRIGHT);
    setEnemyHealthBar(0);cinematicBars=0;
    advance(1);check(0,0);
    advance(180000);check(0,0);
    // A pilot never creates a campaign player or borrows its weapon state.
    active=NULL;
    pilot=1;player=health=0;
    drawPlayerHealth(BRIGHT,100,100,0,campaignHud.frameColors[0]);
    assert(frameRed==72 && !fillRed && fillGreen==127 && fillWidth==52);
    drawPlayerHealth(BRIGHT,16,50,0,campaignHud.frameColors[0]);
    assert(frameRed==72 && fillRed==255 && fillGreen==127 && fillWidth==26);
    drawPlayerHealth(BRIGHT,15,1,0,campaignHud.frameColors[0]);
    assert(frameRed==19 && fillRed==127 && fillGreen==5 && fillWidth==3);
    drawPlayerHealth(BRIGHT,15,1,1024,campaignHud.frameColors[0]);
    assert(frameRed==51 && player==4 && health==4);
}
'''
with TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'status'
    subprocess.run(['cc', '-std=c11', '-DM2CTX', '-Wall', '-Werror', '-fsanitize=undefined',
                    '-fno-sanitize-recover=all', '-I', native, '-x', 'c', '-', '-o', exe],
                   input=source, text=True, check=True)
    subprocess.run([exe], check=True, cwd=tmp)
print('Ship HUD: 11 status routines, pickups, callbacks, slots 0–12, campaign and pilot health, blink, Force, enemy fade and redraws passed.')
