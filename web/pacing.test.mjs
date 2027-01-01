// Run from the repo root: node web/pacing.test.mjs
import assert from "node:assert/strict";
import {execFileSync} from "node:child_process";
import {readFileSync,unlinkSync} from "node:fs";
import {tmpdir} from "node:os";
import vm from "node:vm";

let now=0,task,delay;
const self={addEventListener(){}};
class MessageChannel {
    port1={};
    port2={postMessage:()=>{assert(!task);task=()=>this.port1.onmessage();}};
}
vm.runInNewContext(readFileSync("web/worker.js","utf8"),{
    self,importScripts(){},performance:{now:()=>now},MessageChannel,
    setTimeout(fn,ms){assert(!task);delay=Math.max(ms,4);task=fn;}
});
async function frame(work,idle=false,original=12){
    const start=now;
    now+=work;delay=0;
    const wait=self.waitForGameFrame(start,original,idle);
    assert(task);
    const run=task;task=null;
    now+=delay;run();await wait;
    return now-start;
}
const send=data=>self.onmessage({data});
const pad=(bits=0,x=0,y=0,lt=0)=>send({type:"pad",state:[bits,lt,0,x,y,0,0]});
pad(4096,32767,0,255);pad(4096,20000,0,128);pad();
assert.equal(self.takePadEdges(),4096|8|65536);
assert.equal(self.takePadEdges(),0);
pad(1);assert.equal(self.takePadEdges(),1);
pad(1);assert.equal(self.takePadEdges(),0);
pad();pad(0,0,-12000);pad();assert.equal(self.takePadEdges(),2);
pad(4);send({type:"focus",active:false});pad(8);
assert.equal(self.takePadEdges(),0);
assert.equal(await frame(20),32);
send({type:"focus",active:true});
for(const ms of [10,12,16,25])assert.equal(await frame(20,true,ms),20+ms);

const exe=`${tmpdir()}/pacing-${process.pid}`;
execFileSync("cc",["-std=c11","-Wall","-Werror","web/pacing.test.c","-lm","-o",exe]);
try {
    const log=times=>execFileSync(exe,{input:times.join("\n"),encoding:"utf8"});
    const baseline=log(Array(1000).fill(12)).split("\n");
    for(const work of [3,5,10,11,12,15,17,20,24,40,90,"jitter"]){
        const times=[];
        let elapsed=0,credited=0;
        while(elapsed<10000){
            const cost=work==="jitter"?[5,17,12,40,250,9][times.length%6]:work;
            const dt=await frame(cost);
            assert.equal(dt,cost>=12?cost:Math.min(cost+12,17));
            times.push(dt);elapsed+=dt;credited+=Math.min(dt,100);
        }
        const ticks=Math.floor(credited*30/1000);
        assert.equal(log(times),baseline.slice(0,ticks).join("\n")+"\n");
        if(work!=="jitter")console.log(work,"ms",1000*times.length/elapsed,"FPS",ticks,"ticks");
    }
} finally {unlinkSync(exe);}
