// TMPDIR=/tmp/opencode nice -n 12 node web/streams.test.mjs
import assert from "node:assert/strict";
import {readFileSync, writeFileSync, mkdtempSync, unlinkSync, rmdirSync} from "node:fs";
import {tmpdir} from "node:os";
import {execFileSync,spawnSync} from "node:child_process";
import vm from "node:vm";
import {createHash,webcrypto} from "node:crypto";

const block = 1<<20, worker = readFileSync("web/worker.js","utf8");
const turn = () => new Promise(resolve => setImmediate(resolve));
const disk = new Map();
const cache = {
    match:key => disk.has(key) ? new Response(disk.get(key)) : undefined,
    put:async (key,response) => disk.set(key,await response.arrayBuffer()),
    keys:() => [...disk.keys()],
    delete:key => disk.delete(key)
};
function resource(stereo) {
    const count = stereo ? 168 : 2624, start = 16+count*12;
    const size = stereo ? 2*block+4096 : 4096;
    const data = Buffer.alloc(start+size);
    data.write(stereo ? "TPA1MUSC" : "TPA1SPCH");
    data.writeUInt32LE(count,8);
    data.writeUInt32LE(data.length,12);
    for (let i=0; i<count; i++) {
        data.writeUInt32LE(start,16+i*12);
        data.writeUInt32LE(size,20+i*12);
        data.writeInt32LE(stereo ? 140 : -1,24+i*12);
    }
    for (let i=start;i<data.length;i+=16) {
        data[i] = ((i/16)%5)*16 + 7;
        for (let j=2;j<16;j++) data[i+j] = i/16*7+j*31;
    }
    return data;
}
const music=resource(true), speech=resource(false);
const manifest={}, parts=new Map();
for (const [name,data] of [["music",music],["speech",speech]]) {
    const urls=[];
    for (let i=0;i<data.length;i+=block) {
        const bytes=data.subarray(i,i+block);
        const url="https://test/data/"+createHash("sha256").update(bytes).digest("hex")+".dat";
        parts.set(url,bytes);
        urls.push(url);
    }
    manifest[`refs/${name}.tpa`]=[urls,data.length,data.subarray(0,16+12*data.readUInt32LE(8)).toString("base64")];
}
function session({saveData=false, storage=cache, args=[], range=false, crypto}={}) {
    const files={}, pending=[], sync=[], timers=new Set();
    const self={location:{href:"https://test/game/worker.js"},addEventListener(){},
        navigator:{connection:{saveData}}, caches:{open:()=>storage},
        crypto:crypto || {subtle:{async digest(name,bytes){
            assert.equal(name,"SHA-256");
            return createHash("sha256").update(bytes).digest();
        }}}};
    class XMLHttpRequest {
        open(_,url,async) { assert.equal(async,false); this.url=url; }
        send() {
            sync.push(this.url);
            this.status=200;
            this.response=parts.get(this.url);
        }
    }
    const fetch=(url,{signal,priority,headers,cache})=>new Promise(resolve=>{
        signal.addEventListener("abort",()=>resolve(new Response(null,{status:499})));
        pending.push({signal,url,priority,headers,cache,
            finish:(ok=true,data=parts.get(url))=>resolve(new Response(data,{status:ok?(range?206:200):503}))});
    });
    const context={self,performance,importScripts(){},fetch,URL,AbortController,Response,XMLHttpRequest,atob,
        setTimeout(fn,ms){assert([12000,1500].includes(ms));timers.add(fn);return fn;},
        clearTimeout(fn){timers.delete(fn);}};
    vm.runInNewContext(worker,context);
    const assets=structuredClone(manifest);
    if(range) assets["refs/speech.tpa"][0]=assets["refs/speech.tpa"][0][0];
    context.mount({mkdirTree(){}, create(path){return files[path]={};}},assets);
    self.beginStreams(args);
    function read(name,pos=0,size=manifest[`refs/${name}.tpa`][1]) {
        const out=Buffer.alloc(size);
        const ops=files[`/refs/${name}.tpa`].stream_ops;
        for(let n=0;n<size;) {
            const got=ops.read(null,out,n,size-n,pos+n);
            if(!got) break;
            n+=got;
        }
        return out;
    }
    return {self,read,pending,sync,expire(){for(const fn of [...timers])fn();}};
}
const cold=session({args:["--editor"]});
const before=[cold.read("music"),cold.read("speech")];
assert.deepEqual(before,[music,speech]);
const speechURL=manifest["refs/speech.tpa"][0][0];
const corrupt=Buffer.from(speech);
corrupt[16+2624*12+1]|=4;
disk.set(speechURL,corrupt);
const damaged=session();
damaged.self.hintStream(0,0,true);
await turn();
assert(!disk.has(speechURL));
assert.equal(damaged.pending[0].cache,"reload");
damaged.pending[0].finish(true,corrupt);
await turn();
assert.equal(damaged.read("speech").at(-1),0);
assert.equal(damaged.pending[1].cache,"reload");
damaged.pending[1].finish();
await turn();
assert.deepEqual(damaged.read("speech"),speech);
const verified=session({args:["--tour-clip"],crypto:webcrypto});
assert(await verified.self.waitStream(0,speech.length-16));
assert.deepEqual(verified.read("speech"),speech);
assert.equal(verified.pending.length,0);
disk.clear();
const bad=session({storage:null});
bad.self.hintStream(0,0,true);
for(let i=0;i<2;i++){
    await turn();
    bad.pending[i].finish(true,corrupt);
}
await turn();
assert(bad.self.streamFailed(0,speech.length-16));
assert.equal(bad.pending.length,2);
const hung=new Promise(()=>{});
const stuck=session({args:["--tour"],storage:{match:()=>hung,put:()=>hung}});
const waiting=stuck.self.waitStream(0,speech.length-16);
await turn();
stuck.expire();
await turn();
stuck.pending[0].finish();
await turn();
stuck.expire();
assert(await waiting);
const stopping=session({args:["--tour"],storage:{match:()=>hung}});
const waiters=[0,block,block*2].map(pos=>stopping.self.waitStream(1,pos));
await turn();
stopping.self.stopStreams();
assert.deepEqual(await Promise.all(waiters),[false,false,false]);
const hidden=session({storage:null});
const focus=active=>hidden.self.onmessage({data:{type:"focus",active}});
hidden.self.hintStream(1,0,false);
await turn();
focus(false);
hidden.self.hintStream(0,0,false);
await turn();
assert.equal(hidden.pending.length,2);
assert(hidden.pending.every(job=>job.signal.aborted));
focus(true);
await turn();
assert.equal(hidden.pending.length,4);
assert.equal(hidden.pending[2].url,speechURL);
hidden.self.stopStreams();
for(const flag of ["--tour-clip","--tour","--capture","--benchmark","--test-audio","--route"]) {
    const automatic=session({args:[flag],storage:null});
    assert(automatic.self.strictAudio);
    assert.equal(automatic.read("speech").at(-1),0);
    let done=false;
    const waiting=automatic.self.waitStream(0,speech.length-16).then(ok=>{done=ok;});
    await turn();
    assert.equal(done,false);
    automatic.pending[0].finish();
    await waiting;
    assert(done);
    assert.deepEqual(automatic.read("speech"),speech);
    assert.equal(automatic.sync.length,0);
}
const broken=session({args:["--tour-clip"],storage:null});
const failed=broken.self.waitStream(0,speech.length-16);
await turn();
broken.pending[0].finish(false);
await turn();
broken.pending[1].finish(false);
assert.equal(await failed,false);
const saver=session({saveData:true,storage:null,range:true});
saver.self.hintStream(0,0,false);
await turn();
assert.equal(saver.pending.length,0);
saver.self.hintStream(0,0,true);
await turn();
assert.equal(saver.pending[0].priority,"high");
assert.equal(saver.pending[0].headers.Range,`bytes=0-${speech.length-1}`);
saver.pending[0].finish();
await turn();
assert.deepEqual(saver.read("speech"),speech);
assert.equal(saver.sync.length,0);
const down=session({storage:null});
const silent=[down.read("music"),down.read("speech")];
assert.equal(down.sync.length,0);
assert.equal(silent[1].readUInt32LE(20),4096);
assert.equal(silent[1].at(-1),0);
await turn();
down.expire();
await turn();
down.expire();
await turn();
assert.equal(down.pending.length,4);
assert(down.pending.every(job=>job.signal.aborted));
assert.equal(down.read("speech").at(-1),0);
assert.equal(down.sync.length,0);
down.self.stopStreams();
const retry=session({storage:null});
retry.self.hintStream(0,0,true);
await turn();
retry.pending[0].finish(false);
await turn();
retry.pending[1].finish(false);
await turn();
for(let i=0;i<100;i++)retry.read("speech",speech.length-16,16);
assert.equal(retry.pending.length,2);
assert(retry.self.streamFailed(0,speech.length-16));
retry.self.hintStream(0,1,true);
assert(!retry.self.streamFailed(0,speech.length-16));
await turn();
retry.pending[2].finish();
await turn();
assert.deepEqual(retry.read("speech"),speech);
assert.equal(retry.sync.length,0);
const late=session({storage:null});
late.self.hintStream(1,1,true);
await turn();
assert.equal(late.pending.length,2);
assert.deepEqual(late.read("music"),silent[0]);
assert.equal(late.sync.length,0);
late.self.beginStreams();
for(const job of late.pending) { assert(job.signal.aborted); job.finish(); }
await turn();
assert.equal(disk.size,0);
const priority=session({storage:null});
priority.self.hintStream(1,1,true);
priority.self.hintStream(0,2,false);
await turn();
priority.pending[0].finish();
await turn();
assert.equal(priority.pending[2].url,manifest["refs/speech.tpa"][0][0]);
priority.self.stopStreams();
const urgent=session({storage:null});
urgent.self.hintStream(1,1,true);
await turn();
urgent.self.hintStream(0,1,true);
await turn();
assert(urgent.pending.slice(0,2).some(job=>job.signal.aborted));
assert.equal(urgent.pending[2].priority,"high");
assert.equal(urgent.pending[2].url,manifest["refs/speech.tpa"][0][0]);
urgent.self.stopStreams();
const warm=session();
warm.self.hintStream(1,0,true);
warm.self.hintStream(0,0,true);
await turn();
warm.pending[1].finish(false);
await turn();
assert.equal(warm.pending[1].url,warm.pending[2].url);
warm.pending[2].finish();
await turn();
warm.pending[0].finish();
await turn();
assert.equal(warm.pending.length,5);
warm.pending[4].finish(); warm.pending[3].finish();
await turn();
const after=[warm.read("music"),warm.read("speech")];
assert.deepEqual(after,before);
assert.equal(warm.sync.length,0);
const again=session();
again.self.hintStream(1,0,true);
again.self.hintStream(0,0,true);
await turn();
assert.deepEqual(again.read("music"),music);
assert.equal(again.sync.length+again.pending.length,0);
for(let i=0;i<64;i++) disk.set("old"+i,new Response());
disk.delete([...parts.keys()][3]);
const eviction=session();
eviction.self.hintStream(0,0,true);
await turn();
eviction.pending[0].finish();
await turn();
assert.equal(disk.size,64);
const full=session({storage:{put(){throw Error("quota");},match(){}}});
full.self.hintStream(0,0,true);
await turn();
full.pending[0].finish();
await turn();
assert.deepEqual(full.read("speech"),speech);
assert.equal(full.sync.length,0);
// Force the first part out of the 32 MiB memory cache using ordinary reads.
const filler=Array.from({length:32},(_,i)=>"https://test/filler/"+i);
for(const url of filler) parts.set(url,music.subarray(0,block));
manifest["refs/filler.tpa"]=[filler,32*block];
const crowded=session({args:["--editor"]});
crowded.read("music",4096,1);
for(let i=0;i<32;i++) crowded.read("filler",i*block,1);
crowded.read("music",4096,1);
assert.equal(crowded.sync.length,34);
assert.equal(crowded.sync[0],crowded.sync.at(-1));
const evicted=session({storage:null});
evicted.self.hintStream(0,0,true);
await turn();
evicted.pending[0].finish();
await turn();
for(let i=0;i<32;i++) evicted.read("filler",i*block,1);
assert.equal(evicted.read("speech").at(-1),0);
await turn();
assert.equal(evicted.pending.length,2);
assert.equal(evicted.sync.length,32); // filler only
evicted.self.stopStreams();

// Compile just the production voice transitions and mix loop on the host.
// Compare with full-clip playback, including an interrupted crossfade,
// a nonzero loop boundary, a replaced line and its completion flag.
const audio=readFileSync("native/audio.h","utf8");
const section=(a,b)=>audio.slice(audio.indexOf(a),audio.indexOf(b));
const harness=`
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
typedef int16_t s16; typedef int32_t s32; typedef uint8_t u8;
typedef int SVec,SoundDef,HWAVEOUT,WAVEHDR,HANDLE;
static unsigned word(const u8 *p){unsigned w;memcpy(&w,p,4);return w;}
static FILE *speechFile,*musicFile;
static int clockTick,mode,waited;
// Simulate a short read at the same boundary as the worker's stream_ops.
static size_t delayedRead(void *dst,size_t size,size_t n,FILE *fp){
    long pos=ftell(fp);
    if(pos>=(fp==speechFile?16+12*2624:16+12*168)){
        int ready=fp==speechFile?7:pos<1048576?2:pos<2097152?5:2510;
        if(mode==2 || ((mode==1 || mode==4 || mode==6) && clockTick<ready) ||
           (mode==3 && clockTick<60) || (mode==5 && !waited))return 0;
    }
    return fread(dst,size,n,fp);
}
#define fread delayedRead
#define EM_JS(...)
#define EM_ASYNC_JS(...)
#define CHECK(ok) do{if(!(ok))exit(3);}while(0)
static int strictStream(void){return mode==5;}
static int streamFailed(int stereo,unsigned at){return mode==6 && !stereo;}
static int waitStream(int stereo,unsigned at){return waited=1;}
static int useBuilt,D_8007AAD0;
static struct {int speech;} D_800B84F4;
static struct {int size;} reverb;
#define mixReverb(a,b) ((void)0)
${section("enum { SPEECH_COUNT",'#include "banks.h"')}
${section("typedef struct {s16 *data",'#include "editor/recording.h"')
    .replace('#include "stream.h"','#define __EMSCRIPTEN__\n#include "stream.h"\n#undef __EMSCRIPTEN__')}
${section("static void stopVoice","static int positionSound")}
${section("static void mixAudio","static void pumpAudio")}
int main(int argc,char **argv){
    mode=atoi(argv[1]);
    speechFile=fopen("s","rb");musicFile=fopen("m","rb");
    int over=0; s16 out[FRAMES*2];
    setFallbackMusicTrack(0);
    for(int tick=0;tick<2560;clockTick++){
        // Data arrives at wall tick 7 while the mixer is paused on tick 6.
        if(mode==4 && clockTick>=6 && clockTick<9)continue;
        if(tick==1 || tick==4 || tick==40)startSpeechStream(2,&over);
        if(tick==10 || tick==17)setPriorityMusicTrack(tick);
        for(int j=0;j<2;j++){
            mixAudio(out);fwrite(out,sizeof out,1,stderr);
        }
        printf("%d %d %.1f %.1f %d\\n",tick,over,voices[0].pos,voices[1].pos,fadeFrames);
        tick++;
    }
}`;
const dir=mkdtempSync(tmpdir()+"/streams-");
function run(source,[m,s],mode=0) {
    writeFileSync(dir+"/m",m); writeFileSync(dir+"/s",s);
    execFileSync("cc",["-O2","-ffp-contract=off","-Inative","-xc","-","-o",dir+"/check"],{input:source});
    const {status,stdout,stderr}=spawnSync(dir+"/check",[String(mode)],{cwd:dir,maxBuffer:20<<20});
    assert.equal(status,0);
    assert.equal(stderr.length,2560*2*735*4);
    return {log:stdout,pcm:stderr};
}
try {
    const reference=harness.replace("streamInfo(streams+bus,","readStream(")
        .replace(/if\(v->clip.frames\)v->clip.data=malloc.*;/,"")
        .replace("streamFrame(streams+i,c,(int)v->pos)","c->data+(int)v->pos*c->channels")
        .replace("streamFrame(&fadingStream,&outgoing.clip,frame)","outgoing.clip.data+frame*2");
    const ref=run(reference,before), streamed=run(harness,after);
    const flagged=run(harness,[music,corrupt]);
    assert.deepEqual(flagged.log,ref.log);
    assert(flagged.pcm.equals(ref.pcm));
    assert(ref.pcm.equals(streamed.pcm));
    assert.deepEqual(streamed.log,ref.log);
    const fallback=run(harness,before);
    assert(fallback.pcm.equals(streamed.pcm));
    assert.deepEqual(fallback.log,streamed.log);
    assert.deepEqual(run(harness,silent).log,ref.log);
    const late=run(harness,before,1), absent=run(harness,before,2), ended=run(harness,before,3);
    const paused=run(harness,before,4);
    const recorder=run(harness,before,5), exhausted=run(harness,before,6);
    for(const result of [late,absent,ended,paused,recorder,exhausted])assert.deepEqual(result.log,ref.log);
    assert(recorder.pcm.equals(ref.pcm));
    const tick=735*2*4;
    assert(!absent.pcm.some(Boolean));
    assert(!late.pcm.subarray(0,5*tick).some(Boolean));
    assert(late.pcm.subarray(5*tick,6*tick).some(Boolean));
    assert(!paused.pcm.subarray(6*tick,7*tick).equals(late.pcm.subarray(6*tick,7*tick)));
    assert(!exhausted.pcm.subarray(8*tick,9*tick).equals(late.pcm.subarray(8*tick,9*tick)));
    assert(exhausted.pcm.subarray(41*tick,42*tick).equals(ref.pcm.subarray(41*tick,42*tick)));
    assert(!ended.pcm.subarray(0,60*tick).some(Boolean));
    assert(ended.pcm.subarray(61*tick,62*tick).equals(ref.pcm.subarray(61*tick,62*tick)));
} finally {
    for(const name of ["m","s","check"]) unlinkSync(dir+"/"+name);
    rmdirSync(dir);
}
console.log("Stream cache, PCM and simulation clocks passed");
