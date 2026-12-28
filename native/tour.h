#ifndef NATIVE_TOUR_H
#define NATIVE_TOUR_H
// `LEVEL --route FILE --tour`: films a played route as raw bottom-up RGB24,
// 1280x720 at 30 Hz, on standard output. The scripted cameras of a mission
// apply here and in play.
static FILE *tourOut;
// --tour-clip FIRST LAST includes both ticks. Each frame is followed by
// its 1,470 stereo samples (signed 16-bit LE, 44.1 kHz). --tour stays RGB.
static unsigned tourFirst,tourLast;
static unsigned tourTick(const char *s){
    CHECK(*s && !s[strspn(s,"0123456789")]);
    unsigned n=strtoul(s,NULL,10);
    CHECK(n && n<=180000);
    return n;
}
static void tourOpen(void){
    int fd=_dup(1);
    CHECK(fd>=0 && !_dup2(2,1) && _setmode(fd,_O_BINARY)!=-1);
    tourOut=_fdopen(fd,"wb");
    CHECK(tourOut);
}
static void missionView(void){
    if(!mission.on)return;
    if(mission.cameraTime){
        const float *c=mission.camera;
        eye=(Vec){c[0],c[1],c[2]};
        yaw=atan2f(c[3]-c[0],c[4]-c[1]);
        pitch=atan2f(c[5]-c[2],hypotf(c[3]-c[0],c[4]-c[1]));
    }
    if(mission.shake){
        float s=fminf(mission.shake,20);
        eye.x+=s*sinf(ticks*2.9f);eye.z+=s*cosf(ticks*3.7f);
    }
}
static void tourWrite(int w,int h){
    CHECK(w==1280 && h==720);
    static unsigned char rgb[1280*720*3];
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,rgb);
    CHECK(glGetError()==GL_NO_ERROR);
    CHECK(fwrite(rgb,1,sizeof rgb,tourOut)==sizeof rgb);
    if(tourLast){
        _Static_assert(sizeof offlineMix==44100/30*2*2,"one stereo tick");
        CHECK(!device && fwrite(offlineMix,1,sizeof offlineMix,tourOut)==sizeof offlineMix);
    }
}
#endif
