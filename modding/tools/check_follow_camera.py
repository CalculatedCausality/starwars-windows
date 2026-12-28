"""Linux host: nice -n 10 python3 -IB modding/tools/check_follow_camera.py"""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

native = Path(__file__).resolve().parents[2] / 'native'
world = (native / 'world.h').read_text()
cameras = (native / 'cameras.h').read_text()
viewer = (native / 'viewer.c').read_text()

source = r'''
#include <assert.h>
#include <math.h>
#define FACE_NO_STAND 3
#define FACE_NO_WAY 4
typedef struct {float x,y,z;} Vec;
typedef struct {unsigned flags;} Face;
typedef struct {Face *kind;int crate;} Contact;
typedef struct {short x,y,z;} SVec;
typedef struct {Vec at;} Player;
typedef struct {int x,y,z,mode,unk1C[2],at[3];} Viewer;
static struct {Viewer view;int active,fixed,actorTarget;} shotCamera;
static Player player,*D_8007A7A8=&player;
static Vec eye;
static float yaw=.7f,pitch=-.44f;
static int following=1,mission,battlefield,sweeps;
static int missionActive(void){return mission;}
static int crateVisible(int id){return id==0;}
static SVec nativeContact;
#define findSphereSweepHitFace(head,want,...) ((void)(head),(void)(want),++sweeps,0)
'''
# Compile the render path with the actual grid, vector maths and roof helper.
source += world[world.index('typedef struct {Vec a,u,v,n;'):world.index('static unsigned cursor')]
source += 'static Surface *surfaces;\n'
source += world[world.index('static Vec sub'):world.index('static SVec narrow')]
source += world[world.index('static int cell'):world.index('static unsigned fixedVertices')]
source += viewer[viewer.index('static int campaignMap;'):viewer.index('static struct {int clicks')]
source += cameras[cameras.index('static void cameraBelowRoof'):]
source += r'''
static void check(Vec want){
    CameraView saved=cameraBegin();
    assert(!bucket);
    Vec delta=sub(eye,want);
    assert(dot(delta,delta)<.0001f);
    if(!shotCamera.active)assert(yaw==saved.yaw && pitch==saved.pitch);
    cameraEnd(saved);
    assert(eye.x==saved.eye.x && eye.y==saved.eye.y && eye.z==saved.eye.z);
    assert(yaw==saved.yaw && pitch==saved.pitch);
}
int main(void){
    Face wall={1},roof={0x08000806};
    Surface faces[]={
        {{700,0,0},{0,512,0},{0,0,512},{1,0,0},{&wall}},
        {{550,0,0},{0,0,512},{0,512,0},{-1,0,0},{&wall}},
        // QUEEN roof above the ledge, second triangle of the sloped quad.
        {{-15872,7424,-21504},{0,-256,0},{256,0,256},{-0.70710678f,0,0.70710678f},{&roof}}
    };
    surfaces=faces;
    unsigned ids[]={0,1,2};
    Bucket *b=&grid[cell(64)][cell(550)];
    *b=(Bucket){ids,2,2,2};
    player.at=(Vec){300,64,0};
    eye=(Vec){780,64,125};
    check(eye);
    campaignMap=1;
    check((Vec){518,64,125});
    following=0;check(eye);following=1;
    mission=1;
    follow();assert(!sweeps);
    campaignMap=0;
    follow();assert(!battlefield && sweeps==1); // unlisted map with its own MIS
    battlefield=1;follow();assert(sweeps==2);
    battlefield=0;mission=0;follow();assert(sweeps==2);
    campaignMap=1;mission=1;
    eye=(Vec){780,64,125};
    check((Vec){518,64,125});
    b->fixed=1;check((Vec){518,64,125}); // moving panel in front of a static wall
    faces[1].contact.crate=1;check((Vec){668,64,125}); // hidden crate
    faces[1].contact.crate=-1;mission=0;
    shotCamera.active=1;shotCamera.fixed=1;shotCamera.view.x=750;
    check((Vec){750,0,0});shotCamera.active=0;
    b->fixed=1;check((Vec){668,64,125});
    b->fixed=0;check(eye);
    b->fixed=2;wall.flags=0;check(eye);wall.flags=1;
    eye.y=player.at.y=450;check(eye); // outside triangle
    player.at=(Vec){-15707,7222,-21664};
    eye=(Vec){-16147,7222,-21339};
    grid[cell(7222)][cell(-15844)]=(Bucket){ids+2,1,1,1};
    Vec arm={-440,0,200};
    check(addScaled((Vec){-15707,7222,-21539},arm,200.f/640-32/sqrtf(dot(arm,arm))));
    mission=1;
    check(addScaled((Vec){-15707,7222,-21539},arm,200.f/640-32/sqrtf(dot(arm,arm))));
}
'''

with TemporaryDirectory(dir='/tmp/opencode') as directory:
    binary = Path(directory) / 'follow'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Werror', '-x', 'c', '-',
                    '-lm', '-o', binary], input=source, text=True, check=True)
    subprocess.run([binary], check=True)
