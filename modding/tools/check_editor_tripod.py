"""From repository root: nice -n 10 python3 -IB modding/tools/check_editor_tripod.py"""
import os
from pathlib import Path
from struct import pack_into
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_tripod import ROOT, edited
from level import Level
from level_names import BATTLE_VARIANTS
from models import word
from tripod import MAPS, append_tripod, checksum, supplement


HELPER = r'''
#include <strings.h>
#define _stricmp strcasecmp
#include "editor/tripod.h"

static char error[160];
#define CHECK(expr) do { if(!(expr)){ \
    fprintf(stderr,"%s:%d: %s: %s\n",argv[1],__LINE__,#expr,error);return 1; \
} } while(0)
#define REFUSE(expr) do { error[0]=0; CHECK(!(expr) && error[0]); \
    CHECK(d.cursor==cursor && d.total==history && d.now.lvl==current && \
          d.now.serial==serial && d.now.size==length && !memcmp(current,copy,length)); \
    error[0]=0; } while(0)

static void *readFixture(const char *path,size_t *size){
    FILE *f=fopen(path,"rb");
    if(!f || fseek(f,0,SEEK_END))abort();
    long n=ftell(f);
    if(n<=0 || fseek(f,0,SEEK_SET))abort();
    uint8_t *p=malloc(n+1);
    if(!p || fread(p,1,n,f)!=(size_t)n || fclose(f))abort();
    p[n]=0;
    if(size)*size=n;
    return p;
}
static int same(EdVersion *v,const char *path,const char *mis){
    size_t n;
    uint8_t *p=readFixture(path,&n);
    int ok=n==v->size && !memcmp(p,v->lvl,n) && !strcmp(v->mis,mis);
    free(p);
    return ok;
}

int main(int argc,char **argv){
    CHECK(argc==4);
    EdDoc d={.name=argv[1]};
    d.now.lvl=readFixture("before",&d.now.size);
    char *mis=readFixture("mission",NULL);
    d.now.mis=readFixture("mission",NULL);
    size_t size,bytes;
    uint8_t *patch=readFixture("patch",&size),*donor=readFixture("donor",&bytes);
    uint32_t old=strtoul(argv[2],NULL,10),newHash=strtoul(argv[3],NULL,10);
    CHECK(edViewVersion(&d,&d.now,error) && !edHasTripod(&d.now));
    int actors=edCount(&d.now,332);
#define ADD() edAddTripod(&d,-1234,100,250,-1024,patch,size,old,newHash,donor,bytes,error)
#define VALID() edTripodValid(&d.now,patch,size,old,newHash,error)
    for(int i=0;i<2;i++){
        int cursor=d.cursor,history=d.total;
        unsigned serial=d.now.serial;
        size_t length=d.now.size;
        uint8_t *current=d.now.lvl,*copy=malloc(length);
        CHECK(copy);
        memcpy(copy,current,length);
        size--;REFUSE(ADD());size++;
        bytes--;REFUSE(ADD());bytes++;
        donor[358348+24]^=4;REFUSE(ADD());donor[358348+24]^=4;
        old++;REFUSE(ADD());old--;
        newHash++;REFUSE(ADD());newHash--;
        REFUSE(edAddTripod(&d,32768,0,0,0,patch,size,old,newHash,donor,bytes,error));
        REFUSE(edAddTripod(&d,0,0,0,-4097,patch,size,old,newHash,donor,bytes,error));
        for(size_t j=0;j<48;j+=4){patch[j]^=1;REFUSE(ADD());patch[j]^=1;}
        patch[48+2308]^=1;
        edPutWord(patch+40,edCheck(patch+48,size-48));
        REFUSE(ADD());
        patch[48+2308]^=1;
        edPutWord(patch+40,edCheck(patch+48,size-48));
        uint32_t offsets[]={0,4,24,28,32,36,332,336};
        for(size_t j=0;j<sizeof offsets/sizeof *offsets;j++){
            uint32_t at=offsets[j];
            uint32_t saved=edWord(current+at);
            edPutWord(current+at,UINT32_MAX);edPutWord(copy+at,UINT32_MAX);
            REFUSE(ADD());
            edPutWord(current+at,saved);edPutWord(copy+at,saved);
        }
        uint32_t pool=edWord(current);
        current[pool]^=1;copy[pool]^=1;
        REFUSE(ADD());
        current[pool]^=1;copy[pool]^=1;
        if(i){
            uint32_t actor=edOffset(&d.now,332,actors);
            uint32_t model=edOffset(&d.now,24,edCount(&d.now,24)-1);
            uint32_t changes[]={model,model+68,model+116,model+536,actor+24,actor+64,actor+65};
            for(size_t j=0;j<sizeof changes/sizeof *changes;j++){
                uint32_t at=changes[j];
                current[at]^=4;copy[at]^=4;
                REFUSE(VALID());REFUSE(ADD());
                current[at]^=4;copy[at]^=4;
            }
        }else REFUSE(VALID());
        free(copy);
        CHECK(ADD());
        CHECK(edHasTripod(&d.now) && VALID());
        CHECK(d.cursor==i+1 && d.now.selected.type==ED_ACTOR && d.now.selected.id==actors+i);
        CHECK(same(&d.now,i?"second":"first",mis));
    }
    CHECK(edHistory(&d,1,error) && same(&d.now,"first",mis) && VALID());
    CHECK(edHistory(&d,1,error) && same(&d.now,"before",mis) && !edHasTripod(&d.now));
    CHECK(edHistory(&d,0,error) && same(&d.now,"first",mis) && VALID());
    CHECK(edHistory(&d,0,error) && same(&d.now,"second",mis) && VALID());
    CHECK(edAppend(&d,actors,0,error) && VALID());
    /* A later script table can reach 256 entries. Reuse the existing
       script by address; truncating the count or assuming last would break it. */
    EdVersion draft;
    CHECK(edDraft(&d,&draft,error));
    uint32_t scripts=edWord(draft.lvl+36),n=edWord(draft.lvl+32),table=draft.size;
    draft.size+=256*4;
    draft.lvl=realloc(draft.lvl,draft.size);
    CHECK(draft.lvl);
    for(uint32_t i=0;i<256;i++)
        edPutWord(draft.lvl+table+4*i,edWord(draft.lvl+scripts+4*(i<n?i:0)));
    edPutWord(draft.lvl+32,256);edPutWord(draft.lvl+36,table);
    CHECK(edCommit(&d,&draft,error) && VALID() && ADD() && VALID());
    CHECK(edSpawn(&d.now,actors+3)[64]==n-1 && edCount(&d.now,32)==256);
    CHECK(edDraft(&d,&draft,error));
    draft.lvl=realloc(draft.lvl,ED_MAX_LEVEL);
    CHECK(draft.lvl);
    memset(draft.lvl+draft.size,0,ED_MAX_LEVEL-draft.size);
    draft.size=ED_MAX_LEVEL;
    CHECK(edCommit(&d,&draft,error));
    unsigned last=d.last;
    CHECK(!ADD() && d.last==last && d.now.size==ED_MAX_LEVEL && VALID());
    edDocumentFree(&d);
    free(patch);free(donor);free(mis);
    return 0;
}
'''


def spawn(data, donor, model, script):
    level = Level(data)
    at = word(donor, word(donor, 336)+120*4)
    record = bytearray(donor[at:at+108])
    pack_into('<h', record, 18, -1024)
    pack_into('<BB', record, 64, script, model)
    for offset in (68, 100):
        pack_into('<3h', record, offset, -1234, 100, 250)
    level.pad()
    level.table.append(len(level.g))
    level.g.extend(record)
    return level.finish()


def run(tmp):
    env = dict(os.environ, TMPDIR=str(tmp))
    exe = tmp / 'test'
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O1', '-Wall', '-Wextra',
                    '-Werror', '-Wno-unused-function', '-g', '-fsanitize=address,undefined',
                    '-fno-sanitize-recover=all', '-fno-omit-frame-pointer', '-no-pie',
                    '-I', ROOT.parent / 'native', '-x', 'c', '-', '-lm', '-o', exe],
                   cwd=tmp, env=env, input=HELPER, text=True, check=True)
    donor = (ROOT / 'extracted/ASSAULT.LVL').read_bytes()
    textures = (ROOT / 'extracted/ASSAULT.VRM').read_bytes()
    (tmp / 'donor').write_bytes(donor)
    built = ROOT / 'built'
    for name in (*MAPS, *BATTLE_VARIANTS):
        art = 'BATTLE' if name in BATTLE_VARIANTS else name
        original = (built / f'{name}.LVL').read_bytes()
        vrm = (built / f'{art}.VRM').read_bytes()
        mis = (built / f'{art}.MIS').read_bytes()
        patch, augmented = supplement((built / f'{art}.LVL').read_bytes(), vrm, donor, textures)
        (tmp / 'patch').write_bytes(patch)
        for before in (original, edited(original)):
            model, script = word(before, 24), word(before, 32)
            first = spawn(append_tripod(before, vrm, patch, augmented), donor, model, script)
            (tmp / 'before').write_bytes(before)
            (tmp / 'first').write_bytes(first)
            (tmp / 'second').write_bytes(spawn(first, donor, model, script))
            (tmp / 'mission').write_bytes(mis if before == original else mis+b'\n\n')
            subprocess.run([exe, name, str(checksum(vrm)), str(checksum(augmented))],
                           cwd=tmp, env=env, check=True)
        print(name, 'stock + edited: golden append, reuse, refusal and history passed', flush=True)


if __name__ == '__main__':
    with TemporaryDirectory(prefix='editor-tripod-') as folder:
        run(Path(folder))
