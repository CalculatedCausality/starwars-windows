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
static unsigned inputCapacity;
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
        actions=stickX=0;
        recording=0;restoring=1;
        recordInput(0,&actions,&buttons,&block,&p);
        assert(actions==(0x90 | (alt && a!=d ? 8 : 0)));
        assert(stickX==4096*(a-d) && !buttons && !block);
    }
    free(inputs);
}
'''
    with TemporaryDirectory() as tmp:
        exe = Path(tmp) / 'sidestep'
        subprocess.run(['cc', '-std=c11', '-I', NATIVE, '-x', 'c', '-', '-o', exe],
                       input=source, text=True, check=True, env={**os.environ, 'TMPDIR': tmp})
        subprocess.run([exe], check=True, cwd=tmp)
    print('Alt and A/D combinations passed through eight-byte replay frames')


if __name__ == '__main__':
    check()
