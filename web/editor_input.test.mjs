import {readFileSync} from "node:fs";
import assert from "node:assert/strict";
import test from "node:test";
const read=name=>readFileSync(new URL(name,import.meta.url),"utf8");
test("movement and flight queues preserve boundaries and use the last position",()=>{
    const source=read("editor.c").split("EM_JS(void, mapInit,")[1].split("\n});")[0];
    let receive;
    const self={addEventListener:(_,fn)=>receive=fn};
    Function("self",source.slice(source.indexOf("{")+1))(self);
    const send=(op,x,tool=0)=>receive({data:{type:"editor",op:"nav",token:3,
        args:[op,800,600,1,-1,0,1,1,100000,...(op===10?[x]:[1,x,20,0,0,0,tool])]}});
    send(3,10);
    for(let i=0;i<120;i++)send(4,i);
    send(4,126,2);
    send(5,126,2);
    for(let i=0;i<120;i++)send(10,i*16);
    const rows=self.tpmMap.commands.map(c=>c.args);
    assert.deepEqual(rows.map(a=>a[0]),[3,4,4,5,10]);
    assert.equal(rows[1][10],119);
    assert.equal(rows[4][9],1904);
    send(3,100);send(4,120);send(4,101);send(5,101);
    const move=self.tpmMap.commands.at(-2);
    assert.deepEqual([...(move.path||[]),move.args].map(a=>a[10]),[120,101]);
});
test("editing protects F1/F5 and modified keyup still stops flight",()=>{
    const js=read("editor.js"),root={},events=[];
    Function("root","canvas","nav","$","mode3d",js.slice(js.indexOf("root.onkeydown"),js.indexOf("observer=new ResizeObserver")))(
        root,{},(...a)=>events.push(a),()=>({}),true);
    const target={matches:()=>true,closest:()=>null};
    for(const key of ["F1","F5"])root.onkeydown({key,target,type:"keydown",stopPropagation(){},preventDefault(){events.push("blocked")}});
    root.onkeyup({key:"w",code:"KeyW",target,type:"keyup",altKey:true,stopPropagation(){}});
    assert.deepEqual(events.map(e=>e[0]),[9]);
});
test("lost capture forwards a cancellation with the original pointer ID",()=>{
    const js=read("editor.js"),events=[];
    const canvas={addEventListener(name,handler){this[name]=handler}};
    const handlers=js.slice(js.indexOf("for(const [i,name]"),js.indexOf("canvas.oncontextmenu"));
    Function("canvas","nav","state","busy","$",handlers)(canvas,(...a)=>events.push(a),{},false,()=>({selectedIndex:0}));
    canvas.lostpointercapture({pointerId:51,offsetX:0,offsetY:0,button:-1,pointerType:"touch",shiftKey:false});
    assert.equal(events[0][0],6);
    assert.equal(events[0][1][0],51);
});
