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
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define FACE_NO_STAND 3
#define FACE_NO_WAY 4
#define FACE_SLIDES 0x10
#define FACE_TWO_SIDES 0x800
typedef struct {float x,y,z;} Vec;
typedef struct {unsigned flags,unk4;} Face;
typedef struct {Face *kind;int crate;} Contact;
typedef struct {short x,y,z;} SVec;
typedef struct {Vec at;int around,mode;} Player;
typedef struct {int x,y,z,mode,unk1C[2],at[3];} Viewer;
typedef struct {int x,y,z,around,up;} LevelCamera;
enum { PLAYER_PLAYS=1,cameraBlendTicks=10 };
static struct {Viewer view;int active,fixed,actorTarget,groundBlend,framed,leftFrame;} shotCamera;
static Player player,*D_8007A7A8=&player;
static Vec eye;
static float yaw=.7f,pitch=-.44f;
static int following=1,mission,battlefield,sweeps,D_800B6AD4;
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
source += cameras[cameras.index('static float cameraRoof'):]
source += r'''
static void check(Vec want){
    CameraView saved=cameraBegin();
    assert(!bucket);
    Vec delta=sub(eye,want);
    if(dot(delta,delta)>=.0001f)
        fprintf(stderr,"eye %f,%f,%f expected %f,%f,%f\n",eye.x,eye.y,eye.z,want.x,want.y,want.z);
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
    // A wall cap begins beyond the point where the original arm passes
    // its height. A lower, straight arm hits the wall almost immediately.
    Face cap={0x80c};
    Surface alcove[]={
        {{0,236,0},{512,0,0},{0,0,512},{0,-1,0},{&roof}},
        {{-512,172,0},{1024,0,0},{0,0,160},{0,-1,0},{&wall}},
        {{0,172,160},{512,0,0},{0,64,0},{0,0,1},{&cap}},
        {{512,172,160},{-1024,0,0},{0,0,-160},{0,-1,0},{&wall}}
    };
    surfaces=alcove;
    unsigned room[]={0,1,2,3};
    b=&grid[cell(64)][cell(64)];
    *b=(Bucket){room,4,4,4};
    grid[cell(64)][cell(-64)]=*b;
    player.at=(Vec){64,64,0};
    // Looking towards -Y puts the follow camera behind us at +Y.
    const float bearing=3.14159265f;
    player.around=2048;
    yaw=bearing;pitch=-.44f;
    follow();
    Vec wanted=eye;
    Vec initial=cameraClearArm((Vec){64,64,125},wanted);
    assert(initial.z>160 && initial.y>172);
    assert(cameraRoof(initial,125,initial.z,0x80c)==160);
    for(int scripted=0;scripted<2;scripted++){
        mission=scripted;
        CameraView save=cameraBegin();
        assert(!bucket && eye.z<160 && eye.y<172);
        assert(hypotf(eye.x-64,eye.y-64)>170 && fabsf(yaw-bearing)<=1.048f);
        assert(fabsf(pitch-atan2f(105-eye.z,hypotf(eye.x-64,eye.y-64)))<.001f);
        cameraEnd(save);
        assert(yaw==bearing && pitch==-.44f && eye.z==wanted.z);
    }
    cap.flags=FACE_NO_WAY;
    check(initial);
    cap.flags=0x80c;
    // The steepest allowed manual pitch puts the unobstructed eye over
    // the same cap without hitting either wall on the way there.
    player.at.y=80;
    pitch=-1.35f;
    follow();
    assert(hypotf(eye.x-64,eye.y-80)<256);
    assert(cameraRoof(eye,125,eye.z,0x80c)==160);
    check(eye);
    shotCamera.active=1;shotCamera.fixed=1;shotCamera.view.x=64;
    shotCamera.view.y=204;shotCamera.view.z=210;
    check((Vec){64,204,210});
    shotCamera.fixed=-1;shotCamera.view.at[2]=-150;
    shotCamera.groundBlend=cameraBlendTicks;
    check((Vec){64,204,96});

    // Mos Espa: a follow slot looks through the top of a nearby wall.
    // Keep its bearing and see over it, then use a low angle under a beam.
    Face trim={0},beam={FACE_NO_WAY};
    Surface passage[]={
        {{-256,156,-256},{1280,0,0},{0,0,1280},{0,-1,0},{&trim,-1}},
        {{-512,-200,160},{2048,0,0},{0,1800,0},{0,0,1},{&beam,-1}}
    };
    surfaces=passage;
    *b=(Bucket){room,1,1,1};
    grid[cell(64)][cell(-64)]=*b;
    player.at=(Vec){64,64,0};
    shotCamera.view=(Viewer){.x=64,.y=498,.z=329,.at={64,64,0}};
    Vec raw={64,498,329},head={64,64,125};
    shotCamera.fixed=1;check(raw);
    shotCamera.fixed=-1;shotCamera.actorTarget=1;check(raw);
    shotCamera.actorTarget=0;shotCamera.view.mode=1;check(raw);
    shotCamera.view.mode=0;
    for(int low=0;low<=1;low++){
        b->fixed=b->count=1+low;
        grid[cell(64)][cell(-64)]=*b;
        for(int slot=0;slot<=1;slot++){
            shotCamera.active=slot;
            shotCamera.groundBlend=slot*cameraBlendTicks;
            yaw=bearing;pitch=-.44f;follow();
            CameraView saved=cameraBegin();
            Vec delta=sub(eye,head),clipped=sub(cameraClearArm(head,eye),eye);
            assert(!bucket && dot(delta,delta)>300*300 && dot(clipped,clipped)<.001f);
            if(low)assert(eye.z<125 && eye.y<156 && pitch>0);
            else assert(eye.z>450 && eye.y<156 && cosf(yaw)<-.99f);
            assert(fabsf(pitch-atan2f(-delta.z,hypotf(delta.x,delta.y)))<.001f);
            assert(fabsf(delta.x*cosf(yaw)-delta.y*sinf(yaw))<.01f);
            cameraEnd(saved);
            assert(yaw==bearing && pitch==-.44f && eye.z==saved.eye.z);
        }
    }
    // A player can walk out of the frame after a scripted meeting. A
    // deliberate cutaway, free camera and an actor shot must stay intact.
    memset(grid,0,sizeof grid);
    shotCamera.active=1;shotCamera.fixed=10;
    shotCamera.view=(Viewer){.x=64,.y=-480,.z=125,.mode=2};
    LevelCamera slot={64,-480,125,0,0};
    player.mode=PLAYER_PLAYS;
    cameraFramePlayer(1,&slot);
    assert(shotCamera.framed==1 && !shotCamera.leftFrame);
    player.at.x=1000;
    cameraFramePlayer(0,&slot);
    assert(shotCamera.leftFrame);
    follow();check(eye);
    cameraFramePlayer(1,&slot);
    assert(shotCamera.framed==-1 && !shotCamera.leftFrame);
    player.at.x=64;
    cameraFramePlayer(0,&slot);
    player.at.x=1000;
    cameraFramePlayer(0,&slot);
    assert(shotCamera.framed==-1 && !shotCamera.leftFrame);
    check((Vec){64,-480,125});
    // A fresh cut can still be panning from a place in view.
    player.at.x=64;slot.x=2000;
    cameraFramePlayer(1,&slot);
    assert(shotCamera.framed==-1 && !shotCamera.leftFrame);
    shotCamera.actorTarget=1;
    player.at.x=1000;
    cameraFramePlayer(0,&slot);
    assert(!shotCamera.leftFrame && !shotCamera.framed);
    check((Vec){64,-480,125});
    // Manual half-turn, consecutive partial ground transitions, no redraw drift.
    player.at=(Vec){64,64,0};player.around=0;
    shotCamera.actorTarget=0;shotCamera.fixed=-1;
    shotCamera.view=(Viewer){.x=64,.y=-64,.z=824,.at={64,64,0}};
    for(int i=1;i<=cameraBlendTicks;i++){
        shotCamera.groundBlend=i;
        yaw=bearing;pitch=-.44f;follow();
        CameraView saved=cameraBegin();
        assert(cosf(yaw)<-.999f && eye.y>64);
        assert(fabsf(pitch-atan2f(125-eye.z,eye.y-64))<.001f);
        cameraEnd(saved);
        assert(yaw==bearing && pitch==-.44f && shotCamera.groundBlend==i);
    }
    // A textured overhead grille crosses the arm even when the eye is
    // outside its footprint. Preserve the ground camera angles on entry.
    Face grate={FACE_SLIDES|8,36};
    Surface panel={{170,0,560},{0,256,0},{-256,0,0},{0,0,1},{&grate,-1}};
    surfaces=&panel;
    *b=(Bucket){room,1,1,1};
    shotCamera.view=(Viewer){.x=216,.y=64,.z=819,.at={64,64,0},.unk1C={0,1024}};
    shotCamera.groundBlend=cameraBlendTicks;
    player.around=1024;yaw=-bearing/2;
    Vec high={216,64,819};
    assert(cameraClearArm(head,high).z==high.z);
    CameraView original=cameraBegin();
    assert(eye.z<560 && eye.z>525 && eye.x<170);
    assert(fabsf((eye.x-64)*694-(eye.z-125)*152)<.02f);
    assert(fabsf(yaw-original.yaw)<.0001f && fabsf(pitch-atan2f(-694,152))<.0001f);
    cameraEnd(original);
    grate.unk4=0;check(high);
    grate.unk4=36;shotCamera.fixed=1;check(high);
    following=0;
    check(eye);

    // Turn away from each freight switch, including from inside the open
    // transmitter cabinet. Keep the console behind the player in the shot
    // without changing the orbit used for input, replay and the next draw.
    memset(grid,0,sizeof grid);
    shotCamera.active=shotCamera.groundBlend=0;
    following=1;
    shipViews[0]=(ConsoleView){{3884,11134,-21834},0,-1,180};
    shipViews[1]=(ConsoleView){{8498,11904,-21834},1,0,-184};
    shipViews[2]=(ConsoleView){{3712,2022,-23882},0,1,-140};
    Vec stations[]={{3880,11209,-22016},{8434,11894,-22016},{3713,2061,-24064}};
    for(int i=0;i<3;i++){
        player.at=stations[i];
        Vec target=player.at;target.z+=125;
        ConsoleView c=shipViews[i];
        for(int turn=0;turn<8;turn++){
            yaw=turn*bearing/4;pitch=-.44f;follow();
            shipViewCount=0;check(eye);
            shipViewCount=3;
            CameraView saved=cameraBegin();
            Vec arm=sub(eye,target);
            assert(arm.x*c.dx+arm.y*c.dy<-350 && arm.z>100 && arm.z<120);
            assert(fabsf(yaw-atan2f(-arm.x,-arm.y))<.001f);
            assert(fabsf(pitch-atan2f(-arm.z,hypotf(arm.x,arm.y)))<.001f);
            cameraEnd(saved);
            assert(yaw==turn*bearing/4 && pitch==-.44f);
        }
        following=0;check(eye);following=1;
        shotCamera.active=1;check(high);shotCamera.active=0;
        player.at.z-=256;check(eye);
    }
    player.at=(Vec){7800,11904,-22016};
    eye=(Vec){7424,11904,-21680};
    CameraView beamView=cameraBegin();
    assert(eye.z==-21792 && pitch<0 && pitch>-.3f);
    cameraEnd(beamView);
    player.at.y=11600;check(eye);

    // Base and Expanded share the same entrance. Cover an orbit back
    // towards it, a low manual view, the drop and an unrelated level.
    shipViewCount=0;
    player.at=(Vec){4980,11904,-22016};
    for(int side=-1;side<=1;side+=2){
        yaw=side*bearing/2;pitch=-.44f;follow();
        CameraView saved=cameraBegin();
        assert(eye.z==-21792 && eye.x==saved.eye.x && yaw==saved.yaw);
        assert(fabsf(pitch-atan2f(-99,fabsf(eye.x-4980)))<.001f);
        cameraEnd(saved);
        assert(eye.z==saved.eye.z && pitch==-.44f);
    }
    D_800B6AD4=1;check(eye);D_800B6AD4=0;
    shotCamera.active=1;check(high);shotCamera.active=0;
    player.at.z-=32;follow();check(eye);
    player.at.z+=32;pitch=-.1f;follow();check(eye);
}
'''

with TemporaryDirectory(dir='/tmp/opencode') as directory:
    binary = Path(directory) / 'follow'
    subprocess.run(['cc', '-std=c11', '-Wall', '-Werror', '-x', 'c', '-',
                    '-lm', '-o', binary], input=source, text=True, check=True)
    subprocess.run([binary], check=True)
