"""Exercise sidestep input and the native in-memory replay path on Linux."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


NATIVE = Path(__file__).resolve().parents[2] / 'native'


def check():
    player = (NATIVE / 'include/player.h').read_text()
    save = (NATIVE / 'save.h').read_text()
    actions = '\n'.join(line for line in player.splitlines() if line.startswith('#define ACTION_'))
    frame = save[save.index('typedef struct'):save.index('typedef struct', save.index('InputFrame'))]
    record = save[save.index('static void recordInput'):save.index('static int replayEffect')]
    record += save[save.index('static int replayPad('):save.index('static int swimWallSweep(')]
    record += save[save.index('static int useHoldPerimeters('):save.index('// Keep the same handle')]
    source = r'''
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
typedef int8_t s8;
typedef uint8_t u8;
typedef uint16_t u16;
typedef struct { int attackIdle; } Player;
''' + actions + '\n#include "sidestep.h"\n' + frame + r'''
static InputFrame *inputs;
static unsigned inputCapacity,ticks;
static int recording,restoring,stickX,stickY;
''' + record + r'''
int main(void){
    Player p={0};
    for(int alt=0;alt<=1;alt++)
    for(int a=0;a<=1;a++)
    for(int d=0;d<=1;d++){
        stickX=4096*(a-d);
        int actions=ACTION_RUN|ACTION_NEXT_WEAPON|sidestepAction(alt,stickX);
        int buttons=0,block=0;
        recording=1;restoring=0;
        recordInput(0,&actions,&buttons,&block,&p);
        inputs[0].pad=0xff; // a rating tag can contain every gameplay flag
        actions=stickX=0;
        recording=0;restoring=1;
        recordInput(0,&actions,&buttons,&block,&p);
        assert(actions==(0x90 | (alt && a!=d ? 8 : 0)));
        assert(stickX==4096*(a-d) && !buttons && !block && !useHoldPerimeters());
    }
    ticks=1;
    // The left stick has 256 positions. Values 92..164 centre it.
    for(int raw=0;raw<256;raw++){
        int x=raw>=92 && raw<=164?0:(128-raw)*32;
        int actions=ACTION_JUMP,buttons=0,block=0;
        stickX=x;
        recording=1;restoring=0;
        recordInput(1,&actions,&buttons,&block,&p);
        assert(inputs[1].x==(x==4096?1:x/32));
        assert(inputs[1].pad==(x%4096?SHIMMY_AXIS:0));
        assert(useHoldPerimeters());
        actions=stickX=0;
        recording=0;restoring=1;
        recordInput(1,&actions,&buttons,&block,&p);
        assert(stickX==x && actions==ACTION_JUMP && !buttons && !block && useHoldPerimeters());
    }
    // Field fighter inputs use the whole -100..100 range. Legacy frames
    // keep their original scale, including after a save with new frames.
    for(int turn=-100;turn<=100;turn++){
        int actions=0,buttons=0,block=0;
        stickX=turn*4096;stickY=-stickX;
        recording=1;restoring=0;
        recordInput(1,&actions,&buttons,&block,&p);
        assert(inputs[1].x==turn && inputs[1].y==-turn && !inputs[1].pad);
        inputs[1].pad=KEEP_BURST|BREAK_RIFLE|SWIM_WALLS;
        stickX=stickY=0;
        recording=0;restoring=1;
        recordInput(1,&actions,&buttons,&block,&p);
        assert(!useHoldPerimeters() && stickX==turn*4096 && stickY==-stickX);
    }
    free(inputs);
}
'''
    with TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'sidestep'
        subprocess.run(['cc', '-std=c11', '-I', NATIVE, '-x', 'c', '-', '-o', exe],
                       input=source, text=True, check=True, env={**os.environ, 'TMPDIR': tmp})
        subprocess.run([exe], check=True, cwd=tmp)
    print('Alt, A/D, 256 shimmy positions, 201 fighter turns and legacy replay flags passed')


if __name__ == '__main__':
    check()
