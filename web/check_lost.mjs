import assert from "node:assert/strict";
import {scenarios} from "./headless.mjs";
import routes from "./lost_inputs.json" with {type:"json"};

// de9ce4a bonus-*/log, main route only. One character per input tick:
// horizontal + 1, forward (3), then six times the four-button mask.
const alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const {run}=scenarios(process.argv[2]);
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
