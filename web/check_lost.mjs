import assert from "node:assert/strict";
import {scenarios} from "./headless.mjs";
import routes from "./lost_inputs.json" with {type:"json"};

// de9ce4a bonus-*/log, main route only. One character per input tick:
// horizontal + 1, forward (3), then six times the four-button mask.
const alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const {run}=scenarios(process.argv[2]);
for(const swamp of [true,false]){
    let stopped,frames=0,actions=0,peak=0;
    await run([swamp?"--stap":"--antitank"],{readOnly:true,input(c,f){
        if(!f)return;
        const t=f.tick;
        if(stopped!==undefined){
            assert.equal(t,stopped,"Desktop blur advanced the level");
            if(++frames===6){
                assert.equal(c.controls.mode,"menu");
                assert.match(c.controls.objective,swamp?/Qui-Gon/:/Naboo soldiers/);
                assert(!c.keys.size);
                c.onmessage({data:{type:"focus",active:true}});
                c.inputs.push([16,0,0]);
            }
            return;
        }
        actions|=f.actions;
        if(!swamp)c.onmessage({data:{type:"pad",state:[0,t>=5&&t<8?255:0,t>=10&&t<13?255:0,0,0,0,0]}});
        if(swamp && t>=6){
            if(!f.aboard)c.keys.add(69);
            else {c.keys.delete(69);c.keys.add(87);c.keys.add(32);peak=Math.max(peak,f.vy);}
        }
        if(t>=38){
            stopped=t;
            c.onmessage({data:{type:"focus",active:false,pause:false}});
        }
    }});
    if(!swamp)assert.equal(actions&0xc0,0xc0,"Both triggers must select weapons on foot");
    if(swamp)assert(peak>.5,"Boost must be held on blur");
    assert(frames>=6);
}
await import("./river_level_test.mjs");
await import("./swamp_level_test.mjs");
{
    const name="aat";
    const path=routes[name];
    let won=false,previous=[];
    await run(["--"+name],{readOnly:true,frameMs:(c,ms)=>ms===10?33+Number(c.gameFrame.tick%3===0):ms,
        input(c,f) {
            assert.equal(f.mode,3);
            if(f.phase||f.tick>=path.length) {
                assert.equal(f.phase,1,`${name}: expected win at ${f.tick}, hp ${f.hp}`);
                won=true;
                c.inputs.push([16,0,0]);
                return;
            }
            const code=alphabet.indexOf(path[f.tick]),mask=Math.floor(code/6);
            assert(code>=0);
            const held=[code%3===0,code%3===2,code%6>=3,mask&1,mask&2,mask&4,mask&8];
            [65,68,87,17,32,69,66].forEach((key,i)=>{
                if(held[i]!==previous[i]||key===69&&held[i]) c.inputs.push([held[i]?256:257,key,0]);
            });
            previous=held;
        }});
    assert(won,name);
    console.log(`${name} won`);
}
