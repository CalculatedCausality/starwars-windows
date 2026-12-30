#ifndef NATIVE_SPACE_LAN_H
#define NATIVE_SPACE_LAN_H
#ifdef __EMSCRIPTEN__
typedef int SOCKET; /* Worker-local channel number, zero for the relay. */
#define INVALID_SOCKET (-1)
#else
#include <winsock2.h>
#include <ws2tcpip.h>
#endif
#include "wire.h"

enum { SL_PORT=37642, SL_GUESTS=SPACE_PLAYERS-1, SL_TIMEOUT=8000 };
enum { SL_TAPS=SPACE_FIRE|SPACE_USE };
typedef struct {
    SOCKET socket;
    int seat,received,sent,size;
    DWORD lastRead,queued;
    SpaceInput input;
    uint8_t taps;
    uint8_t rx[SL_SIZE],tx[SL_SIZE];
} SlPeer;
typedef struct {
    int seat;
    char address[16];
    int started,connecting,sampledTick;
    SOCKET listener;
    uint32_t local,mask;
    SlPeer peers[SL_GUESTS];
} SpaceLan;

#ifdef __EMSCRIPTEN__
#include "../../web/lan.h"
#else
static void slDrop(SlPeer *p){
    if(p->socket!=INVALID_SOCKET)closesocket(p->socket);
    p->socket=INVALID_SOCKET;
    p->seat=-1;
}
static void spaceClose(SpaceLan *net){
    if(net->started){
        for(int i=0;i<SL_GUESTS;i++)slDrop(&net->peers[i]);
        if(net->listener!=INVALID_SOCKET)closesocket(net->listener);
        WSACleanup();
    }
    memset(net,0,sizeof *net);
    net->seat=-1;
}
static int slFail(SpaceLan *net,char error[96],const char *reason){
    spaceClose(net);
    strcpy(error,reason);
    return 0;
}
static int slPrivate(uint32_t a){
    return a>>24==10 || a>>20==0xac1 || a>>16==0xc0a8;
}
static int slDirect(SpaceLan *net,uint32_t a){
    if(net->local==INADDR_LOOPBACK)return a==INADDR_LOOPBACK;
    uint32_t host=a&~net->mask;
    return slPrivate(a) && !((a^net->local)&net->mask) &&
           (net->mask>=0xfffffffeu || (host && host!=~net->mask));
}
/* Query local interfaces only. A guest must be on the selected subnet.
   Prefer home LAN ranges over the 172.16/12 often used by virtual NICs. */
static int slInterface(SpaceLan *net,SOCKET s,uint32_t dest){
    if(dest==INADDR_LOOPBACK){
        net->local=dest;
        net->mask=0xffffffffu;
        return 1;
    }
    INTERFACE_INFO list[128];
    DWORD bytes=0;
    if(WSAIoctl(s,SIO_GET_INTERFACE_LIST,NULL,0,list,sizeof list,&bytes,NULL,NULL))return 0;
    int best=0;
    for(unsigned i=0;i<bytes/sizeof *list;i++){
        INTERFACE_INFO *it=&list[i];
        uint32_t a=ntohl(it->iiAddress.AddressIn.sin_addr.s_addr);
        uint32_t mask=ntohl(it->iiNetmask.AddressIn.sin_addr.s_addr);
        if(!(it->iiFlags&IFF_UP) || !mask || !slPrivate(a))continue;
        if(dest && ((a^dest)&mask))continue;
        int rank=a>>16==0xc0a8?3:a>>24==10?2:1;
        if(rank<=best)continue;
        net->local=a;
        net->mask=mask;
        best=rank;
    }
    return best && (!dest || slDirect(net,dest));
}
static int slNonblock(SOCKET s){
    u_long one=1;
    return ioctlsocket(s,FIONBIO,&one)==0 &&
           setsockopt(s,IPPROTO_TCP,TCP_NODELAY,(const char *)&one,sizeof one)==0;
}
static void slAttach(SlPeer *p,SOCKET s){
    memset(p,0,sizeof *p);
    p->socket=s;
    p->seat=-1;
    p->lastRead=GetTickCount();
}
static void slQueue(SlPeer *p,int size){
    p->sent=0;
    p->size=size;
    p->queued=GetTickCount();
}
static int slStart(SpaceLan *net,const char *ip,int team,int loopback,char error[96]){
    WSADATA wsa;
    spaceClose(net);
    error[0]=0;
    if(team<0 || team>1)return slFail(net,error,"Invalid team");
    if(WSAStartup(MAKEWORD(2,2),&wsa))return slFail(net,error,"Winsock unavailable");
    net->started=1;
    for(int i=0;i<SL_GUESTS;i++){
        net->peers[i].socket=INVALID_SOCKET;
        net->peers[i].seat=-1;
    }
    net->listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    SOCKET s=net->listener;
    if(s==INVALID_SOCKET || !slNonblock(s))return slFail(net,error,"TCP unavailable");
    struct sockaddr_in addr={0};
    addr.sin_family=AF_INET;
    uint32_t dest=loopback?INADDR_LOOPBACK:0;
    if(ip){
        if(inet_pton(AF_INET,ip,&addr.sin_addr)!=1)return slFail(net,error,"Invalid IPv4 address");
        dest=ntohl(addr.sin_addr.s_addr);
        if(dest!=INADDR_LOOPBACK && !slPrivate(dest))
            return slFail(net,error,"Enter a private LAN address");
    }
    if(!slInterface(net,s,dest))return slFail(net,error,"No matching local IPv4 network");
    addr.sin_addr.s_addr=htonl(net->local);
    addr.sin_port=ip?0:htons(SL_PORT);
    BOOL exclusive=TRUE;
    if(!inet_ntop(AF_INET,&addr.sin_addr,net->address,sizeof net->address) ||
       (!ip && setsockopt(s,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,(char *)&exclusive,sizeof exclusive)) ||
       bind(s,(struct sockaddr *)&addr,sizeof addr))
        return slFail(net,error,"Cannot bind local TCP socket");
    if(!ip){
        if(listen(s,SL_GUESTS))return slFail(net,error,"Cannot listen on LAN");
        net->seat=team;
        return 1;
    }
    addr.sin_addr.s_addr=htonl(dest);
    addr.sin_port=htons(SL_PORT);
    if(connect(s,(struct sockaddr *)&addr,sizeof addr)){
        if(WSAGetLastError()!=WSAEWOULDBLOCK)return slFail(net,error,"Cannot connect to host");
        net->connecting=1;
    }
    net->listener=INVALID_SOCKET;
    SlPeer *p=&net->peers[0];
    slAttach(p,s);
    slHeader(p->tx,SL_HELLO);
    p->tx[4]=team;
    slQueue(p,SL_SMALL);
    return 1;
}
static int spaceHost(SpaceLan *net,int seat,int loopback,char error[96]){
    return slStart(net,NULL,seat,loopback,error);
}
static int spaceJoin(SpaceLan *net,const char *ip,int team,char error[96]){
    return slStart(net,ip?ip:"",team,0,error);
}

/* One record in flight in each direction. Never modify a partial write. */
static int slFlush(SlPeer *p){
    if(!p->size)return 1;
    if(GetTickCount()-p->queued>=SL_TIMEOUT)return 0;
    int n=send(p->socket,(const char *)p->tx+p->sent,p->size-p->sent,0);
    if(n==SOCKET_ERROR)return WSAGetLastError()==WSAEWOULDBLOCK;
    if(!n)return 0;
    p->sent+=n;
    if(p->sent==p->size)p->size=0;
    return 1;
}
/* 1 complete, 0 pending, -1 disconnected. Only complete records renew
   the timeout; bound the work even when a sender never stops writing. */
static int slReceive(SlPeer *p,int size){
    if(GetTickCount()-p->lastRead>=SL_TIMEOUT)return -1;
    int n=recv(p->socket,(char *)p->rx+p->received,size-p->received,0);
    if(n==SOCKET_ERROR)return WSAGetLastError()==WSAEWOULDBLOCK?0:-1;
    if(!n)return -1;
    p->received+=n;
    if(p->received<size)return 0;
    p->received=0;
    p->lastRead=GetTickCount();
    return 1;
}
static int slAccept(SpaceLan *net){
    for(int i=0;i<SL_GUESTS;i++){
        struct sockaddr_in addr;
        int len=sizeof addr;
        SOCKET s=accept(net->listener,(struct sockaddr *)&addr,&len);
        if(s==INVALID_SOCKET){
            int e=WSAGetLastError();
            return e==WSAEWOULDBLOCK || e==WSAECONNRESET;
        }
        int j=0;
        while(j<SL_GUESTS && net->peers[j].socket!=INVALID_SOCKET)j++;
        if(j==SL_GUESTS || !slDirect(net,ntohl(addr.sin_addr.s_addr)) || !slNonblock(s))
            closesocket(s);
        else slAttach(&net->peers[j],s);
    }
    return 1;
}
#endif
/* Keep only rising edges. A repeated held sample followed by a release
   must not cause another action after the original press was consumed. */
static void slSample(SlPeer *p,SpaceInput input){
    p->taps|=input.buttons&~p->input.buttons&SL_TAPS;
    if(input.buttons&SPACE_USE_TAP)p->taps|=SPACE_USE;
    input.buttons&=~SPACE_USE_TAP;
    p->input=input;
}
static int slGuest(SlPeer *p,uint32_t taken){
    for(int i=0;i<32;i++){
        int r=slReceive(p,SL_SMALL);
        if(r<=0)return r==0;
        if(p->seat>=0){
            SpaceInput input;
            if(!slControls(p->rx,&input))return 0;
            slSample(p,input);
        }else{
            uint8_t *v=p->rx;
            if(!slKind(v,SL_HELLO) || v[4]>1 || v[5] || v[6] || v[7])return 0;
            for(int pass=0;pass<2 && p->seat<0;pass++)
                for(int seat=v[4]^pass;seat<SPACE_SEATS;seat+=2)
                    if(!(taken&(1u<<seat))){p->seat=seat;break;}
            if(p->seat<0)return 0;
        }
    }
    return 1;
}
static int spaceServerPoll(SpaceLan *net,SpaceMatch *m,SpaceInput in[SPACE_SEATS],
                           int sendFrame,char error[96]){
    if(!net->started || net->listener==INVALID_SOCKET || !slAccept(net))
        return slFail(net,error,"LAN listener unavailable");
    uint32_t taken=1u<<net->seat;
    for(int i=0;i<SL_GUESTS;i++){
        int id=net->peers[i].seat;
        if(id>=0)taken|=1u<<id;
    }
    for(int i=0;i<SPACE_SEATS;i++)if(i!=net->seat)in[i]=(SpaceInput){0};
    m->humans=1u<<net->seat;
    for(int i=0;i<SL_GUESTS;i++){
        SlPeer *p=&net->peers[i];
        if(p->socket==INVALID_SOCKET)continue;
        /* Retire the previous tick before reading any post-step arrivals.
           Polling twice in a waiting lobby consumes nothing. */
        if(net->sampledTick!=m->tick)p->taps=0;
        if(!slGuest(p,taken) || !slFlush(p)){slDrop(p);continue;}
        if(p->seat<0)continue;
        taken|=1u<<p->seat;
        m->humans|=1u<<p->seat;
        in[p->seat]=p->input;
        if(m->winner>=0)p->taps=0;
        in[p->seat].buttons|=p->taps;
        if((p->taps&SPACE_USE) && (m->ship[p->seat].held&SPACE_USE_HELD))
            in[p->seat].buttons|=SPACE_USE_TAP;
    }
    net->sampledTick=m->tick;
    if(sendFrame)for(int i=0;i<SL_GUESTS;i++){
        SlPeer *p=&net->peers[i];
        if(p->seat<0 || p->size)continue;
        if(!slFrame(p->tx,m,&p->seat,0))return slFail(net,error,"Invalid host match state");
        slQueue(p,SL_SIZE);
        if(!slFlush(p)){
            m->humans&=~(1u<<p->seat);
            in[p->seat]=(SpaceInput){0};
            slDrop(p);
        }
    }
    return 1;
}
static int spaceClientPoll(SpaceLan *net,SpaceMatch *m,SpaceInput input,int sendInput,char error[96]){
    SlPeer *p=&net->peers[0];
    if(!net->started || p->socket==INVALID_SOCKET || net->listener!=INVALID_SOCKET)
        return slFail(net,error,"Offline");
    if(GetTickCount()-p->lastRead>=SL_TIMEOUT)return slFail(net,error,"Host timed out");
#ifndef __EMSCRIPTEN__
    if(net->connecting){
        fd_set out,bad;
        FD_ZERO(&out); FD_SET(p->socket,&out);
        bad=out;
        struct timeval wait={0};
        int ready=select(0,NULL,&out,&bad,&wait);
        if(ready<0 || FD_ISSET(p->socket,&bad))return slFail(net,error,"Cannot reach host");
        if(!ready)return 1;
        net->connecting=0;
    }
#endif
    if(!slFlush(p))return slFail(net,error,"Lost connection to host");
    for(int i=0;i<8;i++){
        int r=slReceive(p,SL_SIZE);
        if(r<0)return slFail(net,error,"Host disconnected or game full");
        if(!r)break;
        if(!slFrame(p->rx,m,&net->seat,1))return slFail(net,error,"Invalid or incompatible host");
    }
    if(sendInput && net->seat>=0){
        slSample(p,input);
        if(m->winner>=0)p->taps=0;
        if(p->size)return 1;
        slHeader(p->tx,SL_INPUT);
        p->tx[4]=100+input.turn;
        p->tx[5]=100+input.climb;
        p->tx[6]=100+input.throttle;
        /* A release may have been sampled while the previous Use was in flight. */
        if((p->taps&SPACE_USE) && (p->tx[7]&SPACE_USE))p->taps|=SPACE_USE_TAP;
        p->tx[7]=p->input.buttons|p->taps;
        p->taps=0; /* The queued record now owns these edges until flushed. */
        slQueue(p,SL_SMALL);
        if(!slFlush(p))return slFail(net,error,"Lost connection to host");
    }
    return 1;
}
#ifdef __EMSCRIPTEN__
#undef INVALID_SOCKET
#endif
#endif
