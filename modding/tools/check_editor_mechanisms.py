"""Exercise the editor's static FACE_BUTTON links in memory on Linux."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


CHECK = r'''
#include <strings.h>
#define _stricmp strcasecmp
#include "editor/mechanisms.h"
#include "levels.h"

static char error[160];
static int groups,links,uses,floors,shared,signals,movers,changed,multi,rejected,packed;
#define TEST(x) do { if(!(x)){fprintf(stderr,"%s:%d: %s: %s\n",name,__LINE__,#x,error);exit(1);} } while(0)
#define REFUSE(x) do { error[0]=0;TEST(!(x) && error[0]);error[0]=0; } while(0)

static void *load(const char *dir,const char *name,const char *ext,size_t *size){
    char path[128];
    snprintf(path,sizeof path,"modding/%s/%s.%s",dir,name,ext);
    FILE *f=fopen(path,"rb");
    if(!f)perror(path);
    TEST(f && !fseek(f,0,SEEK_END));
    long n=ftell(f);
    TEST(n>0 && !fseek(f,0,SEEK_SET));
    char *p=malloc(n+1);
    TEST(p && fread(p,1,n,f)==(size_t)n && !fclose(f));
    p[n]=0;
    if(size)*size=n;
    return p;
}

static void level(const char *name,const char *dir,const char *mission){
    EdDoc d={.name=name,.city=!strcmp(name,"BIGCITY")};
    d.now.lvl=load(dir,name,"LVL",&d.now.size);
    d.now.mis=mission?load("built",mission,"MIS",NULL):calloc(1,1);
    TEST(d.now.mis && edViewVersion(&d,&d.now,error));
    EdVersion old;
    TEST(edDraft(&d,&old,error));
    size_t world=edWord(old.lvl+20);
    size_t mat=world+28+edWord(old.lvl+world+12);
    size_t states=world+28+edWord(old.lvl+world+24);
    EdMechanism *rows=NULL;
    int count=edMechanisms(&d,&rows,error);
    TEST(count>=0);
    groups+=count;
    int done=0,seenShared=0,ship=mission && !strcmp(name,"FEDSHIP"),panels=0;
    for(int i=0;i<count;i++){
        EdMechanism *m=rows+i;
        TEST(m->slot>=0 && m->slot<d.terrain.slots);
        TEST(m->offset==mat+8*m->kind+8);
        TEST(m->flags&0x40000);
        TEST(m->use==!!(m->flags&256));
        int duplicate=0,located=0;
        for(int j=0;j<count;j++)if(i!=j && m->kind==rows[j].kind){
            TEST(m->slot!=rows[j].slot);
            duplicate=1;
        }
        TEST(duplicate==m->shared);
        for(int j=0;j<d.terrain.triangles;j++){
            EdTriangle *f=d.terrain.tri+j;
            if(f->slot!=m->slot || f->kind!=m->kind)continue;
            const EdVertex *v=f->p;
            if(abs(3*m->x-v[0].x-v[1].x-v[2].x)<=1 &&
               abs(3*m->y-v[0].y-v[1].y-v[2].y)<=1 &&
               abs(3*m->z-v[0].z-v[1].z-v[2].z)<=1)located=1;
        }
        TEST(located);
        uses+=m->use;floors+=m->floor;shared+=m->shared;
        int n=0;
        while(n<4 && old.lvl[m->offset+n]){
            int id=old.lvl[m->offset+n];
            TEST(id==m->target[n] && id<=d.terrain.movers);
            EdRef source={0},target={0};
            TEST(edMechFollow(m,n,0,&source) && source.type==ED_BLOCK && source.id==m->slot);
            TEST(edMechMatch(m,n,ED_MECH_SELECTED,source));
            TEST(edMechMatch(m,n,ED_MECH_ALL,source));
            TEST(edMechMatch(m,n,ED_MECH_FLOOR,source)==m->floor);
            TEST(edMechMatch(m,n,ED_MECH_USE,source)==m->use);
            TEST(edMechMatch(m,n,ED_MECH_OTHER,source)==(!m->floor && !m->use));
            if(edWord(old.lvl+states+4*(id-1))>>15){
                EdMover known;
                TEST(edGetMover(old.lvl,old.size,id-1,d.city,&known));
                TEST(!m->signalOnly[n] && m->mover[n].id==id && m->mover[n].head==known.head);
                TEST(edMechFollow(m,n,1,&target) && target.type==ED_MOVER && target.id==id-1);
                TEST(edMechMatch(m,n,ED_MECH_SELECTED,target));
                target.id++;
                TEST(!edMechMatch(m,n,ED_MECH_SELECTED,target));
                movers++;
            }else{
                TEST(m->signalOnly[n] && !m->mover[n].id);
                TEST(!edMechFollow(m,n,1,&target) && target.type==ED_PLAYER);
                TEST(!edMechMatch(m,n,ED_MECH_SELECTED,((EdRef){ED_MOVER,id-1,0})));
                signals++;
            }
            n++;links++;
        }
        TEST(n==m->count && n);
        EdRef unused={0};
        TEST(!edMechFollow(m,n,0,&unused) && !edMechMatch(m,n,ED_MECH_ALL,unused));
        if(i==0){
            REFUSE(edRetargetMechanism(&d,m,0,0,error));
            REFUSE(edRetargetMechanism(&d,m,0,d.terrain.movers+1,error));
            REFUSE(edRetargetMechanism(&d,m,-1,1,error));
            REFUSE(edRetargetMechanism(&d,m,n,1,error));
            TEST(!d.total && !d.cursor);
        }
        int index=n-1,target=m->target[index]==1?2:1;
        if(ship && m->slot==696){
            TEST(m->kind==509 && m->use && m->count==1 && m->mover[0].id==20);
            panels++;
        }
        if(ship && m->slot==9545){
            TEST(m->kind==975 && m->floor && n==2 && m->target[0]==1 && m->target[1]==41);
            target=20;
        }
        if(m->shared){
            if(!seenShared++){
                REFUSE(edRetargetMechanism(&d,m,index,target,error));
                rejected++;
            }
            continue;
        }
        if(done && (n==1 || done>1))continue;
        if(!edRetargetMechanism(&d,m,index,target,error)){
            TEST(strstr(error,"Mover ") && strstr(error,"share"));
            continue;
        }
        TEST(d.cursor==1 && d.now.selected.id==m->slot && d.now.selected.type==ED_BLOCK);
        if(ship && m->slot==9545){
            TEST(edWord(d.now.lvl+m->offset)==0x1401);
            panels++;
        }
        size_t at=m->offset+index;
        uint8_t before=old.lvl[at];
        old.lvl[at]=target;
        TEST(d.now.size==old.size && !memcmp(old.lvl,d.now.lvl,old.size) && !strcmp(old.mis,d.now.mis));
        REFUSE(edRetargetMechanism(&d,m,index,before,error));
        TEST(edHistory(&d,1,error));
        old.lvl[at]=before;
        TEST(!memcmp(old.lvl,d.now.lvl,old.size) && !strcmp(old.mis,d.now.mis));
        TEST(edHistory(&d,0,error));
        old.lvl[at]=target;
        TEST(!memcmp(old.lvl,d.now.lvl,old.size) && !strcmp(old.mis,d.now.mis));
        TEST(edHistory(&d,1,error));
        old.lvl[at]=before;
        if(!packed){
            /* Exercise byte four, an early terminator with trailing bytes,
               and an alias in a valid table on a private copy. */
            EdVersion draft;
            TEST(edDraft(&d,&draft,error));
            edPutWord(draft.lvl+m->offset,0x04030201);
            TEST(edCommit(&d,&draft,error));
            EdMechanism *copy=NULL;
            TEST(edMechanisms(&d,&copy,error)==count);
            TEST(copy[i].count==4 && copy[i].target[3]==4);
            TEST(edRetargetMechanism(&d,copy+i,3,5,error));
            TEST(edWord(d.now.lvl+m->offset)==0x05030201);
            free(copy);
            TEST(edHistory(&d,1,error) && edHistory(&d,1,error));
            TEST(edDraft(&d,&draft,error));
            edPutWord(draft.lvl+m->offset,0x04030001);
            edPutWord(draft.lvl+0x158,1);
            edPutWord(draft.lvl+0x15c,m->offset);
            TEST(edCommit(&d,&draft,error));
            TEST(edMechanisms(&d,&copy,error)==count);
            TEST(copy[i].count==1 && copy[i].target[0]==1);
            REFUSE(edRetargetMechanism(&d,copy+i,2,2,error));
            TEST(!edRetargetMechanism(&d,copy+i,0,2,error));
            TEST(strstr(error,"dedicated"));
            free(copy);
            TEST(edHistory(&d,1,error));
            packed++;
        }
        done=n;changed++;multi+=n>1;
    }
    TEST(!count || done);
    TEST(!ship || panels==2);
    TEST(!memcmp(old.lvl,d.now.lvl,old.size) && !d.cursor);
    free(rows);
    d.now.size=states+4*d.terrain.movers;
    TEST(edMechanisms(&d,&rows,error)<0 && !rows);
    edVersionFree(&old);
    edDocumentFree(&d);
}

int main(void){
    const char *name="totals";
    for(int i=0;i<campaignCount;i++)level(campaignLevels[i],"extracted",NULL);
    printf("Original: %d groups (%d use, %d floor, %d shared), %d links (%d movers, %d signal only)\n",
           groups,uses,floors,shared,links,movers,signals);
    TEST(groups==1526 && uses==179 && floors==715 && shared==456);
    TEST(links==1596 && movers==1589 && signals==7);
    for(int i=0;i<campaignCount;i++){
        const char *base=campaignLevels[i];
        level(base,packedCampaignLevel(base)?"built":"extracted",base);
    }
    int campaign=groups;
    for(int i=0;i<customCount;i++){
        int id=customIdAt(i);
        level(customLevelName(id),"built",customLevelName(customMapId(id)));
    }
    printf("%d original + %d expanded + %d custom (%d custom groups): %d edits, %d multi, %d shared refusals\n",
           campaignCount,campaignCount,customCount,groups-campaign,changed,multi,rejected);
    TEST(groups==campaign && changed && multi && rejected && packed);
}
'''


def main():
    root = Path(__file__).resolve().parents[2]
    with TemporaryDirectory(dir="/tmp/opencode") as tmp:
        exe = Path(tmp) / "mechanisms"
        flags = ["-std=c11", "-O1", "-Wall", "-Wextra", "-Wno-unused-function"]
        if os.environ.get("SANITIZE") == "1":
            flags += ["-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                      "-fno-omit-frame-pointer", "-no-pie"]
        env = dict(os.environ, TMPDIR=tmp)
        subprocess.run([os.environ.get("CC", "cc"), *flags, "-iquote", "native", "-xc", "-", "-lm",
                        "-o", exe], input=CHECK, text=True, cwd=root, env=env, check=True)
        subprocess.run([exe], cwd=root, env=env, check=True)


if __name__ == "__main__":
    main()
