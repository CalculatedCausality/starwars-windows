#ifndef NATIVE_TOUR_H
#define NATIVE_TOUR_H
// `GEONOSIS --tour`: the real simulation filmed by a few fixed cameras.
// Raw bottom-up RGB24, 1280x720 at 30 Hz, on standard output.
enum { TOUR_WARMUP=60, TOUR_SHOT=150, TOUR_SHOTS=5, TOUR_END=TOUR_WARMUP+TOUR_SHOT*TOUR_SHOTS };
static FILE *tourOut;
static void tourOpen(void){
    int fd=_dup(1);
    CHECK(fd>=0 && !_dup2(2,1) && _setmode(fd,_O_BINARY)!=-1);
    tourOut=_fdopen(fd,"wb");
    CHECK(tourOut);
}
static Walker *tourWalker(int kind){
    for(int i=0;i<WALKER_SLOTS;i++)if(walkers[i].kind==kind)return walkers+i;
    CHECK(!"no walker to film");
    return NULL;
}
static void tourLook(float x,float y,float z,float tx,float ty,float tz){
    eye=(Vec){x,y,z};
    yaw=atan2f(tx-x,ty-y);
    pitch=atan2f(tz-z,hypotf(tx-x,ty-y));
}
static void tourCamera(unsigned frame){
    int shot=(frame-TOUR_WARMUP)/TOUR_SHOT;
    float t=((frame-TOUR_WARMUP)%TOUR_SHOT)/(float)TOUR_SHOT;
    const float ground=-24576;
    Walker *big=tourWalker(TRANSPORT),*small=tourWalker(SCOUT);
    if(shot==0){ // over the clone line
        tourLook(-7900+900*t,-1500,ground+1100-250*t,big->at.x,big->at.y*.5f,ground+900);
    }else if(shot==1){ // at the feet of the transport
        tourLook(big->at.x-3300+500*t,big->at.y-2100+900*t,ground+260,big->at.x,big->at.y,ground+1350);
    }else if(shot==2){ // round a scout
        float a=4.1f+1.3f*t;
        tourLook(small->at.x+1800*cosf(a),small->at.y+1800*sinf(a),ground+850,
                 small->at.x,small->at.y,ground+600);
    }else if(shot==3){ // the field from the side
        tourLook(-1800+2600*t,-4300,ground+1900,400+1200*t,200,ground+500);
    }else{ // behind the player
        Player *p=D_8007A7A8;
        tourLook(p->at.x-620+260*t,p->at.y-330,p->at.z+430,big->at.x,big->at.y,p->at.z+800);
    }
}
static void tourWrite(int w,int h){
    CHECK(w==1280 && h==720);
    static unsigned char rgb[1280*720*3];
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,rgb);
    CHECK(fwrite(rgb,1,sizeof rgb,tourOut)==sizeof rgb);
}
#endif
