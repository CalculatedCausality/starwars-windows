"""Host check: pass an optional game root containing the supplied disc and extracted levels."""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

tools = Path(__file__).resolve().parent
root = tools.parents[1]
native = root / "native"
sys.path[:0] = [str(tools), str(root / "web")]
from scripts import Level
from scene_data import sections

values = {
    "FEDSHIP": "7", "SWAMP": "17", "GUNGA": "017", "GARDEN": "",
    "QUEEN": "457", "ESPA": "12356", "RACE": "01236", "MAUL": "0268",
    "BIGCITY": "4", "ASSAULT": "2457", "FINAL": "5",
}
messages = ["", "Jar Jar has been killed", "Anakin has been killed", "Watto has been killed",
            "The Queen has been killed", "Panaka has been killed", "Padmé has been killed",
            "Qui-Gon has been killed", "T-14 Hyperdrive destroyed"]


def function(file, signature):
    text = (native / file).read_text()
    start = text.index(signature)
    return text[start:text.index("\n}", start) + 2]


def check(game):
    data = sections((game / "disc/SLES_020.34").read_bytes())
    cases = []
    for name, expected in values.items():
        level = Level((game / f"modding/extracted/{name}.LVL").read_bytes())
        calls = [args for n in range(len(level.scripts)) for _, _, op, args in level.steps(n)[0]
                 if op == 54 and args[0] == 14]
        assert all(len(args) == 3 for args in calls)
        assert sorted({args[1] for args in calls}) == list(map(int, expected)), name
        cases.extend(args[1] for args in calls)
    source = r'''
#define main original_test
#include "check_clone_script_effects.c"
#undef main
#include <stdio.h>
#include "menu.h"
typedef unsigned short WCHAR;
static unsigned char labels[196*64];
static unsigned char *assetBlock(const char *key,size_t *len){
    assert(!strcmp(key,"SLBL"));*len=sizeof labels;return labels;
}
''' + function("item_data.h", "static int discLabel(") + function("frontend.h", "static int lossReason(") + r'''
int main(void){
    assert(fread(labels,1,sizeof labels,stdin)==sizeof labels);
    int value;
    while((value=getchar())!=EOF){
        scriptOutcome=2;
        step(14,value);
        assert(scriptOutcome==5+value);
        int index=lossReason(scriptOutcome);
        WCHAR text[64]={0};
        if(index)assert(discLabel(index,text)>0);
        for(int i=0;text[i];i++)putchar(text[i]);
        putchar('\n');
    }
    return 0;
}
'''
    with TemporaryDirectory() as temp:
        exe = Path(temp) / "failure"
        subprocess.run(["cc", "-std=c11", "-DM2CTX", "-I", tools, "-I", native, "-I", native / "include",
                        "-x", "c", "-", "-o", exe], input=source.encode(), check=True)
        result = subprocess.run([exe], input=data["SLBL"] + bytes(cases), stdout=subprocess.PIPE, check=True)
    assert result.stdout.decode("latin1").splitlines() == [messages[i] for i in cases]
    print(f"Passed: {len(cases)} SPECIAL 14 calls, 11 levels, outcomes 5–13 and EU messages")


if __name__ == "__main__":
    check(Path(sys.argv[1]) if len(sys.argv) > 1 else root)
