"""Run from WSL with nice -n 10 python3 -IB modding/tools/check_space_lan.py.

Build only the isolated Windows transport probe. Two processes communicate
over 127.0.0.1; no game installation, saves or external network required.
"""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parents[2]
SOURCE = r"""
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>

/* Force fragmented headers, controls and frames on actual TCP sockets. */
static int shortWrite(SOCKET s,const char *buf,int n,int flags){
    return send(s,buf,n>1024?1024:n==8?4:n,flags);
}
#define send shortWrite
#include "lan.h"
#undef send

static char reason[96];
#define REQUIRE(x) do{if(!(x)){fprintf(stderr,"line %d: %s: %s\n",__LINE__,#x,reason);exit(1);}}while(0)
static const SpaceInput stick={-100,73,100,SPACE_FIRE|SPACE_BOOST};
static SpaceLan net[SPACE_PLAYERS];
static SpaceMatch game[SPACE_PLAYERS];

static void codec(void){
    uint8_t buf[SL_SIZE];
    SpaceMatch m={.humans=3,.tick=111,.winner=-1},copy={.tick=99};
    int seat=1;
    REQUIRE(slFrame(buf,&m,&seat,0));
    seat=-1;
    buf[3]++;
    REQUIRE(!slFrame(buf,&copy,&seat,1));
    buf[3]--;
    buf[SL_SIZE-1]=0x40;
    REQUIRE(!slFrame(buf,&copy,&seat,1));
    buf[SL_SIZE-1]=0;
    buf[34]=0xc0; buf[35]=0x7f; /* NaN in first position */
    REQUIRE(!slFrame(buf,&copy,&seat,1));
    REQUIRE(copy.tick==99 && seat==-1);
    SpaceInput in;
    slHeader(buf,SL_INPUT);
    buf[4]=201;
    REQUIRE(!slControls(buf,&in));
    buf[4]=0; buf[7]=8;
    REQUIRE(!slControls(buf,&in));
    REQUIRE(!spaceJoin(net,"255.255.255.255",1,reason));
    REQUIRE(!spaceJoin(net,"localhost",1,reason));
    REQUIRE(!spaceJoin(net,"127.0.0.1",2,reason));
}
static void server(void){
    codec();
    REQUIRE(spaceHost(net,1,1,reason));
    REQUIRE(net->seat==1 && !strcmp(net->address,"127.0.0.1"));
    SpaceInput in[SPACE_SEATS]={{0}};
    in[1].turn=27;
    SpaceMatch *m=game;
    m->map=1; m->winner=-1; m->tickets[0]=60; m->tickets[1]=1;
    m->ship[23].pos.y=-32.5f;
    m->shot[127]=(SpaceShot){{1,2,3},{-4,5,6},17,23,2};
    REQUIRE(spaceServerPoll(net,m,in,1,reason) && m->humans==2);
    puts("ready"); fflush(stdout);
    DWORD start=GetTickCount();
    while(GetTickCount()-start<12000){
        REQUIRE(spaceServerPoll(net,m,in,1,reason));
        REQUIRE(in[1].turn==27 && (m->humans&2));
        int active=0;
        for(int i=0;i<SPACE_SEATS;i++)if(i!=1 && (m->humans&(1u<<i))){
            if(in[i].buttons){
                REQUIRE(in[i].turn==-100 && in[i].climb==73 && in[i].throttle==100 &&
                        in[i].buttons==stick.buttons);
                active++;
            }
        }
        if(active==SL_GUESTS){
            m->winner=0; m->tickets[1]=0; m->ship[0].kills=12; m->tick=741;
        }
        if(m->winner==0 && m->humans==2){
            REQUIRE(!in[0].buttons);
            spaceClose(net);
            REQUIRE(net->seat==-1);
            return;
        }
        Sleep(2);
    }
    REQUIRE(0);
}
static void clients(void){
    for(int j=0;j<SL_GUESTS;j++){
        REQUIRE(spaceJoin(&net[j],"127.0.0.1",j&1,reason));
        REQUIRE(net[j].seat==-1);
    }
    DWORD start=GetTickCount();
    while(GetTickCount()-start<10000){
        unsigned seats=2;
        int done=0;
        for(int j=0;j<SL_GUESTS;j++){
            SpaceMatch *m=&game[j];
            REQUIRE(spaceClientPoll(&net[j],m,stick,1,reason));
            int id=net[j].seat;
            if(id<0)continue;
            REQUIRE((id&1)==(j&1) && !(seats&(1u<<id)));
            seats|=1u<<id;
            REQUIRE(m->map==1 && m->ship[23].pos.y==-32.5f &&
                    m->shot[127].vel.x==-4 && m->shot[127].target==2);
            if(m->winner==0){
                REQUIRE(m->tick==741 && m->ship[0].kills==12 && !m->tickets[1]);
                done++;
            }
        }
        if(done==SL_GUESTS){
            SpaceLan *extra=&net[SL_GUESTS];
            REQUIRE(spaceJoin(extra,"127.0.0.1",0,reason));
            while(spaceClientPoll(extra,game,stick,1,reason)){
                REQUIRE(extra->seat==-1 && GetTickCount()-start<10000);
                Sleep(2);
            }
            REQUIRE(reason[0]);
            net->peers[0].lastRead=GetTickCount()-SL_TIMEOUT;
            REQUIRE(!spaceClientPoll(net,game,stick,1,reason));
            REQUIRE(net->seat==-1 && strstr(reason,"timed out"));
            for(int i=0;i<SPACE_PLAYERS;i++)spaceClose(&net[i]);
            return;
        }
        Sleep(2);
    }
    REQUIRE(0);
}
int main(int argc,char **argv){
    if(argc==2 && !strcmp(argv[1],"host"))server();
    else clients();
    return 0;
}
"""


def main():
    compiler = ROOT / "toolchain/bin/i686-w64-mingw32-clang.exe"
    with TemporaryDirectory(prefix="space-lan-", dir=ROOT / "logs") as tmp:
        folder = Path(tmp)
        win = subprocess.check_output(["wslpath", "-w", tmp], text=True).strip()
        env = dict(os.environ, TEMP=win, TMP=win,
                   WSLENV="TEMP:TMP:" + os.environ.get("WSLENV", ""))
        (folder / "probe.c").write_text(SOURCE, encoding="ascii")
        exe = str(folder / "probe.exe")
        subprocess.run([str(compiler), "-std=gnu11", "-O2", "-Wall", "-Wextra",
                        "-Werror", "-I../../native/space", "probe.c", "-lws2_32",
                        "-o", "probe.exe"], cwd=folder, env=env, check=True, timeout=90)
        with subprocess.Popen([exe, "host"], cwd=folder, env=env,
                              stdout=subprocess.PIPE, text=True) as host:
            if host.stdout.readline().strip() != "ready":
                raise RuntimeError("Host startup failed")
            subprocess.run([exe], cwd=folder, env=env, check=True, timeout=15)
            if host.wait(timeout=15):
                raise RuntimeError(f"Host failed: {host.returncode}")
        print("Windows TCP loopback passed: 7 guests, full lobby, fragmented I/O,"
              " controls, snapshots, validation, timeout and seat release")


if __name__ == "__main__":
    main()
