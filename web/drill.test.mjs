// node web/drill.test.mjs /path/to/trusted/local/web/build
// Drive the actual Wasm menu and time CPU work with a synchronous GPU sink.
import assert from "node:assert/strict";
import {readFileSync,statSync,readSync,openSync,closeSync} from "node:fs";
import {join} from "node:path";
import vm from "node:vm";

const base=process.argv[2], file=name=>join(base,name);
const wasm=new WebAssembly.Module(readFileSync(file("game.wasm")));
const loader=new vm.Script(readFileSync(file("game.js"),"utf8"),{filename:"game.js"});
const worker=new vm.Script(readFileSync(new URL("worker.js",import.meta.url),"utf8"),{filename:"worker.js"});
const gpu=new vm.Script(readFileSync(new URL("gpu.js",import.meta.url),"utf8"),{filename:"gpu.js"});
const manifest={};
for(const name of ["game.tpr","world.tpr","effects.tpa","music.tpa","speech.tpa"])
    manifest["refs/"+name]=[name,statSync(file(name)).size];
const noop=()=>{}, clock=()=>performance.now();
async function run(count){
    let now=1000,resume,uploads=0,reads=0,voice=0,heap,controls,vertices,readMs,pipelines,buffers;
    // Use the actual pipeline cache and allocation policy. Only the device
    // is a sink; these are creation counts, not GPU timings.
    const pass={setBindGroup:noop,setVertexBuffer:noop,setPipeline:noop,setScissorRect:noop,
        setViewport:noop,setStencilReference:noop,draw:noop,end:noop};
    const device={
        lost:new Promise(noop),queue:{submit:noop,writeBuffer:noop,writeTexture:noop},
        createBuffer({size}){buffers+=size;return {size,destroy:noop};},
        createTexture({size}){return {width:size[0],height:size[1],createView:()=>({}),destroy:noop};},
        createCommandEncoder:()=>({beginRenderPass:()=>pass,copyTextureToTexture:noop,finish:noop}),
        createShaderModule:()=>({getCompilationInfo:()=>({messages:[]})}),
        createBindGroupLayout:noop,createPipelineLayout:noop,
        createSampler:()=>({}),createBindGroup:()=>({}),createRenderPipeline(){pipelines++;return {};}
    };
    const context=vm.createContext({
        console,URL,TextDecoder,TextEncoder,WebAssembly,atob,btoa,AbortController,
        performance:{now:()=>now},location:new URL("file:///worker.js"),
        importScripts:noop,addEventListener:noop,
        setTimeout(fn){assert(!resume);resume=fn;},
        MessageChannel:class {port1={close:noop}; port2={};},
        drawTPMText:({cell})=>({advance:Array(256).fill(10),pixels:new Uint8Array((cell||0)**2*1024)}),
        navigator:{gpu:{requestAdapter:async()=>({requestDevice:async()=>device})}},
        GPUTextureUsage:{},GPUBufferUsage:{},GPUShaderStage:{},
        tpmReadFile(name,start,end){
            const time=clock();
            const bytes=Buffer.alloc(end-start+1),fd=openSync(file(name),"r");
            try {assert.equal(readSync(fd,bytes,0,bytes.length,start),bytes.length);}
            finally {closeSync(fd);}
            reads++;
            readMs+=clock()-time;
            return bytes;
        },
        postMessage(msg){
            if(msg.type==="controls")controls=msg;
            if(msg.type==="movie")context.movieResult=1;
            if(msg.type==="audio" && msg.op==="write"){
                game.waveDevices.get(msg.id).finish(msg.ticket);voice++;
            }
        }
    });
    context.self=context;
    loader.runInContext(context);worker.runInContext(context);
    gpu.runInContext(context);
    const renderer=await context.createTPMGPU({width:1280,height:720,
        getContext:()=>({configure:noop,getCurrentTexture:noop})});
    context.tpmGPU={...renderer,upload(...args){uploads++;renderer.upload(...args);},
        submit(...args){vertices+=args[2];renderer.submit(...args);}};
    // Advance only when instructed. Scheduler speed is not part of this test.
    context.waitForGameFrame=()=>new Promise(resolve=>{resume=resolve;});
    const game=await context.createTPM({noInitialRun:true,
        instantiateWasm(imports,receive){
            const instance=new WebAssembly.Instance(wasm,imports);
            heap=instance.exports.memory;
            receive(instance,wasm);
            return instance.exports;
        },
        print:line=>{if(line.includes("Performance Test")) console.log(line);},printErr:console.error});
    context.mount(game.FS,manifest);
    async function frame(keys=[],label=""){
        for(const key of keys)context.inputs.push([256,key,0],[257,key,0]);
        const fn=resume;
        resume=null;now+=34;
        uploads=reads=voice=vertices=readMs=pipelines=buffers=0;
        const before=heap.buffer.byteLength;
        const start=clock();
        fn();
        for(let i=0;!resume && i<30;i++)await new Promise(setImmediate);
        const ms=clock()-start;
        assert(resume,"worker stopped");
        if(label)console.log(count,label,ms.toFixed(2),"ms",uploads,"uploads",reads,"reads",readMs.toFixed(2),"ms IO",
            pipelines,"pipelines",buffers,"buffer bytes",vertices,"vertices",voice,"audio writes",
            heap.buffer.byteLength-before,"growth",context.gameFrame?.tick,context.gameFrame?.droids);
    }
    resume=()=>game.callMain(["BATTLE"]);
    for(let i=0;i<80 && !(context.gameFrame?.tick>=5);i++)await frame();
    assert(context.gameFrame?.tick>=5);
    const down=n=>Array(n).fill(40);
    await frame([27],"pause");
    const row=controls.rows.findIndex(r=>r.label==="Performance Test");
    assert(row>=0);
    await frame([...down(row),13],"open");
    await frame([...Array(Math.log2(count)-7).fill(39),40,39,...down(4)],"select");
    assert.equal(controls.rows[controls.row].label,"Add mixed squads");
    await frame([13],"add");
    assert.match(controls.note,new RegExp(`Added ${count} of ${count}\\.`));
    await frame([40,13,38],"clear");
    await frame([13],"warm");
    assert.match(controls.note,new RegExp(`Added ${count} of ${count}\\.`));
    await frame([...down(2),13],"resume");
    await frame([],"tick1");
    await frame([],"tick2");
    assert.equal(context.gameFrame.droids,count);
    assert.deepEqual(Array.from(context.gameFrame.shots),[0,0,0]);
}
for(const n of [512,2048,4096])await run(n);
