"""Check blocked squad steps on the host, including retries across grid cells."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def section(name, start, end):
    source = (Path(__file__).resolve().parents[2] / "native" / name).read_text()
    first = source.index(start)
    return source[first:source.index(end, first)]


def check():
    source = r"""
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { int radius; } Body;
typedef struct { struct {short x,y,z;} at; Body *body; } Actor;
typedef struct { struct { Actor *actor; } post; int next; } Unit;
static struct { Unit units[64]; int head[128][128]; } grid,*drill=&grid;
static Actor actors[64];
static Body hull={55};
static int visits,order[64][2];
"""
    source += section("world.h", "static int queryCell", "static unsigned fixedVertices")
    source += section("play.h", "static int blocksStep", "#ifdef __SSE2__")
    source += r"""
static int visit(int x,int y,int gap,int dx,int dy){
    assert(visits<64);
    order[visits][0]=x;order[visits++][1]=y;
    return blocksStep(x,y,gap,dx,dy);
}
#define blocksStep visit
"""
    source += section("drill.h", "enum { DR_PREFIX", "static void drillShockStep(")
    source += r"""
static void place(int i,int x,int y,int z){
    int *head=&grid.head[queryCell(y)][queryCell(x)];
    actors[i]=(Actor){{x,y,z},&hull};
    grid.units[i]=(Unit){{actors+i},*head};
    *head=i;
}
static void step(DrillRoom *room,int dx,int dy,int clear,int count){
    visits=0;
    assert(drillRoom(actors,dx,dy,room)==clear && visits==count);
    for(int j=0;j<count;j++){
        assert(order[j][0]==actors[0].at.x-actors[j+1].at.x);
        assert(order[j][1]==actors[0].at.y-actors[j+1].at.y);
    }
}
int main(void){
    memset(grid.head,-1,sizeof grid.head);
    place(0,0,0,0);
    place(1,0,-130,0);
    place(2,-130,0,0);
    place(4,0,130,0);
    place(3,130,0,0);
    place(5,0,1,257);
    DrillRoom room={0};
    step(&room,0,-16,0,1);
    step(&room,-16,0,0,2);
    step(&room,16,0,0,3);
    step(&room,0,-16,0,1);
    step(&room,0,16,0,4);
    step(&room,4,0,1,4);

    for(int n=DR_PREFIX-1;n<=DR_PREFIX+1;n++){
        memset(grid.head,-1,sizeof grid.head);
        place(0,240,240,0);
        place(n+1,110,240,0);
        place(n,370,240,0);
        for(int i=n-1;i>0;i--)place(i,420,240+i,0);
        room.count=0;
        step(&room,16,0,0,n);
        step(&room,-16,0,0,n+1);
        step(&room,16,0,0,n);
        step(&room,5,0,1,n+1);
    }
    puts("Squad steps: ordered retries, cell boundaries, shorter steps and overflow passed");
}
"""
    with TemporaryDirectory() as tmp:
        exe = Path(tmp) / "check"
        subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-no-pie",
                        "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                        "-x", "c", "-", "-o", exe], input=source, text=True, check=True)
        subprocess.run([exe], check=True)


if __name__ == "__main__":
    check()
