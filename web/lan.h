/* Browser transport for native/space/lan.h. The common polling code still
   owns the seats, tap sampling, simulation and wire codec. */
#include <emscripten.h>

_Static_assert(SL_VERSION==2 && SL_SMALL==8 && SL_SIZE==7996 && SL_GUESTS==7,
               "Update web/rooms.py and web/lan.js for the new space protocol");

EM_JS(int, slOpenRoom, (const char *code), {
    return self.spaceRooms.open(code ? UTF8ToString(code) : null);
});
EM_JS(int, slRoomStatus, (void), { return self.spaceRooms.status(); });
EM_JS(int, slNextChannel, (void), { return self.spaceRooms.accept(); });
EM_JS(void, slCloseChannel, (int id), { self.spaceRooms.close(id); });
EM_JS(int, slReadRecord, (int id,uint8_t *dst,int size), {
    return self.spaceRooms.read(id, HEAPU8.subarray(dst, dst+size));
});
EM_JS(int, slSendRecord, (int id,const uint8_t *src,int size), {
    return self.spaceRooms.send(id, HEAPU8.subarray(src, src+size));
});

static void slDrop(SlPeer *p){
    if(p->socket!=INVALID_SOCKET)slCloseChannel(p->socket);
    p->socket=INVALID_SOCKET;
    p->seat=-1;
}
static void spaceClose(SpaceLan *net){
    if(net->started)slCloseChannel(0);
    memset(net,0,sizeof *net);
    net->seat=-1;
}
static int slFail(SpaceLan *net,char error[96],const char *reason){
    if(net->started && net->seat<0 && slRoomStatus()<0)reason="Room unavailable or full";
    spaceClose(net);
    strcpy(error,reason);
    return 0;
}
static void slAttach(SlPeer *p,int id){
    memset(p,0,sizeof *p);
    p->socket=id;
    p->seat=-1;
    p->lastRead=GetTickCount();
}
static void slQueue(SlPeer *p,int size){
    p->size=size;
    p->queued=GetTickCount();
}
static int slStart(SpaceLan *net,const char *code,int team,char error[96]){
    spaceClose(net);
    error[0]=0;
    if(team<0 || team>1)return slFail(net,error,"Invalid team");
    if(code && (strlen(code)!=8 || strspn(code,"0123456789")!=8))
        return slFail(net,error,"Enter the 8-digit room number");
    if(!slOpenRoom(code))return slFail(net,error,"Room service unavailable");
    net->started=1;
    for(int i=0;i<SL_GUESTS;i++)slAttach(net->peers+i,INVALID_SOCKET);
    if(code){
        net->listener=INVALID_SOCKET;
        SlPeer *p=net->peers;
        slAttach(p,0);
        slHeader(p->tx,SL_HELLO);
        p->tx[4]=team;
        slQueue(p,SL_SMALL);
    }else{
        net->seat=team;
        net->connecting=1;
        strcpy(net->address,"Connecting...");
    }
    return 1;
}
static int spaceHost(SpaceLan *net,int team,int loopback,char error[96]){
    (void)loopback;
    return slStart(net,NULL,team,error);
}
static int spaceJoin(SpaceLan *net,const char *code,int team,char error[96]){
    return slStart(net,code?code:"",team,error);
}
static int slFlush(SlPeer *p){
    if(!p->size)return 1;
    if(GetTickCount()-p->queued>=SL_TIMEOUT)return 0;
    int sent=slSendRecord(p->socket,p->tx,p->size);
    if(sent>0)p->size=0;
    return sent>=0;
}
static int slReceive(SlPeer *p,int size){
    if(GetTickCount()-p->lastRead>=SL_TIMEOUT)return -1;
    int r=slReadRecord(p->socket,p->rx,size);
    if(r>0)p->lastRead=GetTickCount();
    return r;
}
static int slAccept(SpaceLan *net){
    int code=slRoomStatus();
    if(code<0)return 0;
    if(!code)return 1;
    if(net->connecting){
        snprintf(net->address,sizeof net->address,"%08d",code);
        net->connecting=0;
    }
    for(int i=0;i<SL_GUESTS;i++){
        if(net->peers[i].socket!=INVALID_SOCKET)continue;
        int id=slNextChannel();
        if(!id)break;
        slAttach(&net->peers[i],id);
    }
    return 1;
}
