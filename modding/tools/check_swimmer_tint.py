"""Run from the repository root with nice -n 10 python3 -IB modding/tools/check_swimmer_tint.py.

Requires clang, the EU disc and extracted levels. Check CPU vertices before GL.
"""
from pathlib import Path
import runpy
import subprocess
import tempfile


TEST = r'''
    FILE *eu=fopen("disc/SLES_020.34","rb");
    CHECK(eu && !fseek(eu,0x79328-0xf800,SEEK_SET));
    CHECK(fread(D_800792FC,sizeof D_800792FC[0],11,eu)==11);
    fclose(eu);
    D_800B6AD4=atoi(argv[3]);
    const unsigned light[]={0,0x36cf,0x59ab,0x564e};
    const unsigned wet[]={0xff000000,0xff9cb05c,0xffff6844,0xfffc9056};
    CHECK(D_800792FC[D_800B6AD4][0]==light[D_800B6AD4]);

    struct {ListNode node;Body body;Skeleton pose;} e={0};
    bodies.first=&e.node;
    for(unsigned i=0;i<kinds;i++)
        if(!strcmp(all[i].name,"obiwan.baf"))e.body.kind=all+i;
    CHECK(e.body.kind);
    Model *m=&e.body.kind->model;
    CHECK(m->boneCount<=32);
    e.body.flags=BODY_THERE;
    e.body.skeleton=&e.pose;
    player.body=&e.body;
    player.bladeBone=-1;
    player.headBone=-1;
    for(int j=0;j<m->boneCount;j++){
        if(m->bones[j].kind==1)player.headBone=j;
        e.pose.bones[j]=(Matrix){.m={{4096,0,0},{0,4096,0},{0,0,4096}}};
    }
    CHECK(player.headBone==5 && m->bones[5].part>=0);
    Actor actor={0x00204832};
    unsigned dry=0xffffffc6,body=wet[D_800B6AD4];
    struct {int lit;u32 color;Actor *actor;u32 body,head;} cases[]={
        {0,0x2bc18163,NULL,dry,dry},
        {1,0x2bc18163,NULL,body,dry},
        {1,0x2bc18163,&actor,0xff409064,0xff409064},
        {1,0,NULL,0xff000000,0xff000000},
        {0,0,NULL,0xffffffff,0xffffffff}
    };
    for(unsigned k=0;k<sizeof cases/sizeof *cases;k++){
        player.hero.lit=cases[k].lit;
        player.hero.color=cases[k].color;
        e.body.actor=cases[k].actor;
        for(int head=0;head<=1;head++){
            unsigned mask=1u<<player.headBone;
            e.pose.drawn=head?mask:~mask;
            drawModels(modelView());
            unsigned vertices=0,expected=head?cases[k].head:cases[k].body;
            for(unsigned i=0;i<materialCount;i++){
                Material *mat=materials+i;
                for(unsigned j=0;j<mat->count;j++)CHECK(mat->triangles[j].tint==expected);
                vertices+=mat->count;
                flush(mat,0);
            }
            CHECK(vertices && !hull.count);
        }
    }
    printf("%s: light %04x, wet %08x, head/dry %08x; scripted and zero cases passed\n",
           argv[2],light[D_800B6AD4],body,dry);
    return 0;
}
'''


if __name__ == '__main__':
    source = runpy.run_path(str(Path(__file__).with_name('check_model_batch.py')))['source']
    with tempfile.TemporaryDirectory() as folder:
        exe = Path(folder) / 'swimmer'
        code = source(Path('native/models.h').read_text(), tint_test=TEST)
        subprocess.run(['clang', '-std=gnu11', '-O2', '-fwrapv', '-fno-strict-aliasing',
                        '-x', 'c', '-', '-lm', '-o', exe], input=code, text=True, check=True)
        for index, level in enumerate(('FEDSHIP', 'SWAMP', 'GUNGA', 'GARDEN')):
            base = 'modding/extracted/' + level
            subprocess.run([exe, base + '.VRM', base + '.LVL', str(index)], check=True)
