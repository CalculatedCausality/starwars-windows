"""Exercise the runtime's node index, cursors and halo cleanup under ASan/UBSan."""
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
HARNESS = r'''
#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#define M2CTX
#include "actor.h"
#define CHECK assert
#define max(a,b) ((a)>(b)?(a):(b))
static List actors={.size=sizeof(Actor)},bodies={.size=sizeof(Body)};
static unsigned releases,actorReleases;
static Actor *detached;
static void detachSquadActor(Actor *a){
    assert(a && !detached);
    detached=a;
    actorReleases++;
}
static void detachSounds(void *p,unsigned n){
    assert(p && (n==sizeof(Body) || n==sizeof(Actor)));
    assert(detached==(n==sizeof(Actor)?p:NULL));
    detached=NULL;
    releases++;
}
RUNTIME

static void verify(List *l,void **expected,int n){
    assert(l->count==n && (unsigned)n<=l->capacity);
    assert(!!n==!!l->nodes);
    List copy;
    ListNode *cursor=l->at;
    copyListCursor(l,&copy);
    firstListItem(&copy);
    for(int i=n-1;i>=0;i--){
        assert(copy.at==l->nodes[i]);
        assert(nextListItem(&copy)==expected[i]);
    }
    assert(!nextListItem(&copy) && copy.at==l->first && l->at==cursor);
    releaseObjectList(&copy);
}
static void cycle(List *l){
    void *items[2049];
    int n=0;
    for(int r=0;r<9000 || n;r++){
        if(r<9000 && (!n || (n<2049 && (r<2049 || rand()%2)))){
            ListNode *cursor=l->at;
            items[n++]=prependListItem(l);
            assert(l->at==cursor);
        }else{
            int i=rand()%n;
            if(r%3==1)i=n-1;
            if(r%3==2)i=0;
            l->at=(r&1)?l->nodes[i]:l->nodes[rand()%n];
            ListNode *want=l->at==l->nodes[i]?l->at->next:l->at;
            removeListItem(l,items[i]);
            assert(l->at==want);
            n--;
            memmove(items+i,items+i+1,(n-i)*sizeof *items);
        }
        verify(l,items,n);
    }
    assert(!l->first && !l->at && !l->capacity);
}
int main(void){
    srand(17);
    cycle(&actors);
    assert(actorReleases==releases);
    cycle(&bodies);
    for(int i=0;i<2;i++){
        Actor *a=prependListItem(&actors);
        Body *b=prependListItem(&bodies);
        b->halo=createBodyHalo(b,a);
        int slot=b->halo;
        if(i){
            removeListItem(&actors,a);
            assert(!haloAt(slot) && b->halo==-1);
            removeListItem(&bodies,b);
        }else{
            removeListItem(&bodies,b);
            assert(!haloAt(slot));
            removeListItem(&actors,a);
        }
    }
    free(halos);
    assert(actorReleases && actorReleases<releases && !detached);
    printf("Two lists through 2,049 live nodes: traversal, mutation, cursors and %u releases matched\n",releases);
}
'''


def main():
    runtime = (ROOT / 'native/runtime.h').read_text()
    functions = runtime[runtime.index('void *prependListItem('):runtime.index('Skeleton *createBodySkeleton(')]
    with tempfile.TemporaryDirectory(dir='/tmp/opencode') as parent:
        exe = Path(parent) / 'lists'
        subprocess.run(['clang', '-O2', '-std=gnu11', '-no-pie', '-fsanitize=address,undefined',
                        '-fno-sanitize-recover=all', '-Inative/include', '-Inative',
                        '-x', 'c', '-', '-o', exe], cwd=ROOT, text=True, check=True,
                       input=HARNESS.replace('RUNTIME', functions))
        subprocess.run([exe], check=True)


if __name__ == '__main__':
    main()
