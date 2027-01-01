// Focused release 3 diagnostics: node web/check_battle_rules.mjs PAGES
import assert from "node:assert/strict";
import {scenarios,editedSave,rows} from "./headless.mjs";
import {sha} from "./story_checks.mjs";

const {route,run,replay,version}=scenarios(process.argv[2]);
assert.equal(version,0x504d0003);

// The route-only bounds assertion stops on landing. Resume one tick
// before it with the same run, forward and jump keys, then back away.
const landing=await route("BATTLE2048",326,{record:true});
const {log}=await run(["--load"],{save:landing.save,readOnly:true,
    trace:["TPM_MOVER_TRACE=326:431","TPM_SURFACE_TRACE=-3574,-10355,-24400"],
    frameMs:(_,ms)=>ms?34:ms,input(c,f) {
        if(!f?.tick) return;
        c.keys.clear();
        const keys=f.tick===326?[87,16,32]:f.tick<339?[]:f.tick<359?[83,16,32]:[83,16];
        for(const key of keys) c.keys.add(key);
        if(f.tick>=430) c.inputs.push([16,0,0]);
    }});
assert.match(log,/^Control 327 -3574 -10355 -24580 /m);
assert.match(log,/^Deck 327 0 -24576 0$/m);
assert.match(log,/^Control 328 -3574 -10355 -24576 /m);
assert.match(log,/^Control 430 -4619 -10285 -24576 /m);
console.log("BATTLE2048: landed, back on ground next tick, retreated 1045 units");

// Both contacts consult pad bit 32. Isolate the earlier droid contact
// from the first sling impact, which runs before tickShocks at tick 56.
const opening=await route("BATTLE",60,{input:"0 0 0 61 -\n",record:true});
for(const [disable,state,starts] of [[null,15,30],[48,4,30],[56,15,16]]) {
    const sample=disable===null?opening.save:editedSave(opening.save,b=>{b[8*disable+7]&=~32;});
    const {prefix}=await replay(sample,"TPM_SHOCK_TRACE=1");
    assert.equal(rows(prefix,/^Shock 56 .* start /).length,starts);
    assert.equal(rows(prefix,/^Shock 48 slot 0 pulse /)[0],`Shock 48 slot 0 pulse actor 219 hp 19 state ${state}`);
}

// Flags record which rules ran, not just which were available. After
// changing a rule, contacts happen on different frames. Set every enabled
// rule on every eligible frame, retaining actual stick and button input.
const {save}=await route("BATTLE",900,{input:"0 0 0 901 -\n",record:true});
const trace=["TPM_BREAK_TRACE=1","TPM_SHOCK_TRACE=1"];
const digest=lines=>sha(lines.join("\n")).slice(0,32);
for(const [label,block,lightning,shock,breakup] of [
    ["current",12,32,"32e8e0d748ffb2ed95ca391db68c300b","5fed2a4e318aaa1eb14a2111e973b327"],
    ["legacy cannon",4,32,"3c99f69e61b3fb855df786c34b2f489a","932a0730586c1e65204573304154b7e1"],
    ["legacy destroyer",8,32,"bbd2ed2bba3884d758e34c5f2eb244bb","d2f86e80c79539fe37079e7a4b63796c"],
    ["4b578e4",12,0,"e38d94fa9e3213ad1514b102a966755e","c9ed2db1e8d270adb08c18366cc3edda"],
    ["b0647d5",0,0,"b0de12fde747675cf36af7ccb7d5e314","7904ed4dfc80e64c15dbc86381560f3e"]
]) {
    const copy=editedSave(save,b=>{
        for(let i=0;i<b.length;i+=8) {
            b[i+3]=(b[i+3]&3)|block; // original destroyer 4, tank 8
            b[i+6]|=192; // wide distance and shock contacts
            if(i) b[i+7]=(b[i+7]&~32)|3|lightning; // burst, rifle, sling/droid
        }
    });
    // The saved endpoint still describes the current rules. Compare the
    // entire replay before its endpoint check; never rewrite that state.
    const mismatch=block===4||!lightning;
    const {log}=await run(["--test-load"],{save:copy,trace,readOnly:true,code:mismatch?1:0});
    if(mismatch) assert.match(log,/Could not reproduce the saved game\./);
    else assert.match(log,/Restored 900 ticks:/);
    const prefix=log.split("\nRestored ")[0];
    const pulses=rows(prefix,/^Shock /),parts=rows(prefix,/^(Break|Wreck|Plate|Signal|Salvo) /);
    assert.equal(digest(pulses),shock,label);
    assert.equal(digest(parts),breakup,label);
    // First droid malfunction predates the first sling impact (20+36).
    assert(pulses.includes(`Shock 48 slot 0 pulse actor 219 hp 19 state ${lightning?15:4}`));
    if(label==="current") {
        assert.match(prefix,/^Shock 56 .* start /m);
        assert.match(prefix,/^Shock 176 .* pulse actor 175 hp -1 state 15$/m);
        assert.match(prefix,/^Break 207 actor 175 /m);
    }
    console.log(label,pulses.length,"shock events,",parts.length,"breakup and order events");
}
