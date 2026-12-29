// Include after benchmark.h. The viewer still follows the player, draws the
// world and HUD and pumps messages. Only the clock and presentation change.
enum { RENDER_WARMUP=60, RENDER_BATCH=30 };
static struct {
    LARGE_INTEGER frequency,start;
    double simulationMs,wallMs,worstMs;
    int visible;
    unsigned frames,warmupStreams;
    BenchCounts first,peak,last;
} renderBench;

// Keep the measured camera and controls independent of the desktop. A click
// cannot move focus or capture the mouse, and F cannot toggle free flight.
static LRESULT CALLBACK benchmarkProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATEANDEAT;
    if(msg==WM_CLOSE || (msg==WM_KEYDOWN && w==VK_ESCAPE)){
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd,msg,w,l);
}

static void checkBenchmarkWindow(HWND hwnd){
    CHECK(SendMessageA(hwnd,WM_MOUSEACTIVATE,(WPARAM)hwnd,MAKELPARAM(HTCLIENT,WM_LBUTTONDOWN))==MA_NOACTIVATEANDEAT);
    SendMessageA(hwnd,WM_LBUTTONDOWN,MK_LBUTTON,0);
    SendMessageA(hwnd,WM_RBUTTONDOWN,MK_RBUTTON,0);
    SendMessageA(hwnd,WM_KEYDOWN,'F',0);
    CHECK(following && GetCapture()!=hwnd && !mouse.left && !mouse.right && !mouse.clicks && !mouse.guard);
}

static LARGE_INTEGER renderCounter(void){
    LARGE_INTEGER value;
    CHECK(QueryPerformanceCounter(&value));
    return value;
}

static double renderElapsed(LARGE_INTEGER start){
    LARGE_INTEGER end=renderCounter();
    CHECK(end.QuadPart>start.QuadPart);
    return (end.QuadPart-start.QuadPart)*1000.0/renderBench.frequency.QuadPart;
}

static void renderBenchmarkTick(void){
    CHECK(!device && !recording && !route && following && ticks==renderBench.frames);
    if(ticks<RENDER_WARMUP){
        benchmarkTicks(1);
        return;
    }
    LARGE_INTEGER start=renderCounter();
    benchmarkTicks(1);
    renderBench.simulationMs+=renderElapsed(start);
}

static void renderGLString(GLenum key){
    const GLubyte *s=glGetString(key);
    CHECK(s && *s);
    putchar('"');
    for(;*s;s++){
        if(*s=='"' || *s=='\\')putchar('\\');
        if(*s<32 || *s>=127)printf("\\u%04x",(unsigned)*s);
        else putchar(*s);
    }
    putchar('"');
}

static void renderBenchmarkReport(unsigned count){
    BenchCounts first=renderBench.first,peak=renderBench.peak,last=renderBench.last;
    printf("RENDER_BENCHMARK {\"window\":\"%s\",\"warmup\":%d,\"batch\":%d,\"frames\":%u,\"ticks\":%u,"
           "\"width\":1280,\"height\":720,\"wall_ms\":%.9f,\"ms_per_frame\":%.9f,"
           "\"worst_batch_ms_per_frame\":%.9f,\"simulation_ms\":%.9f,\"ms_per_tick\":%.9f,"
           "\"actors\":[%d,%d,%d],\"combatants\":[%d,%d,%d],\"shots\":[%d,%d,%d],"
           "\"bodies\":[%d,%d,%d],\"health\":%d,\"wave_out\":%d,\"audio_disc\":%d,"
           "\"reverb\":%d,\"classic_squads\":%d,\"trace\":%d,\"gl_version\":",
           renderBench.visible?"visible":"hidden",RENDER_WARMUP,RENDER_BATCH,count,ticks-RENDER_WARMUP,
           renderBench.wallMs,renderBench.wallMs/count,renderBench.worstMs,
           renderBench.simulationMs,renderBench.simulationMs/count,
           first.actors,peak.actors,last.actors,first.combatants,peak.combatants,last.combatants,
           first.shots,peak.shots,last.shots,first.bodies,peak.bodies,last.bodies,
           D_800B2F10->health,!!device,!!discImage,!!reverb.size,!!getenv("TPM_CLASSIC_SQUADS"),
           shockTrace || getenv("TPM_TANK_TRACE") || getenv("TPM_SQUAD_TRACE") || getenv("TPM_ASSAULT_TRACE"));
    renderGLString(GL_VERSION);
    printf(",\"gl_renderer\":");
    renderGLString(GL_RENDERER);
    printf(",\"streamed_frames\":%u}\n",modelStream.frames-renderBench.warmupStreams);
}

static int renderBenchmarkSwap(HDC dc,int w,int h,unsigned duration){
    CHECK(w==1280 && h==720 && ticks==renderBench.frames+1);
    CHECK(glGetError()==GL_NO_ERROR && SwapBuffers(dc));
    renderBench.frames++;
    if(ticks<RENDER_WARMUP)return 0;
    unsigned count=ticks-RENDER_WARMUP;
    if(count%RENDER_BATCH && count!=duration)return 0;

    // Drain warmup and each measured batch. Sampling and setup stay outside
    // the clock. SwapBuffers may wait for VSync; this is elapsed wall time.
    glFinish();
    if(!count){
        CHECK(QueryPerformanceFrequency(&renderBench.frequency) && renderBench.frequency.QuadPart>0);
        renderBench.first=renderBench.peak=benchmarkCounts();
        renderBench.warmupStreams=modelStream.frames;
    }else{
        double ms=renderElapsed(renderBench.start);
        unsigned size=(count-1)%RENDER_BATCH+1;
        renderBench.wallMs+=ms;
        renderBench.worstMs=fmax(renderBench.worstMs,ms/size);
        BenchCounts last=renderBench.last=benchmarkCounts();
        BenchCounts *peak=&renderBench.peak;
        peak->actors=max(peak->actors,last.actors);
        peak->combatants=max(peak->combatants,last.combatants);
        peak->shots=max(peak->shots,last.shots);
        peak->bodies=max(peak->bodies,last.bodies);
    }
    CHECK(glGetError()==GL_NO_ERROR);
    if(count==duration){
        renderBenchmarkReport(count);
        return 1;
    }
    renderBench.start=renderCounter();
    return 0;
}
