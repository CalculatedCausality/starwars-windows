import assert from "node:assert/strict";
import {loadGame} from "./headless.mjs";
import {shockFiles} from "./lost_shock_fixture.mjs";

const game=loadGame(process.argv[2]);
const {log}=await game.play(["--stap","--test-failure","5"],{
    readOnly:true,lines:[],setup(fs){fs.mkdirTree("/native/build");}
});
assert.match(log,/Restart point: Swamp STAP\n/);
assert.match(log,/Live failure: neutral frames, rating and entrance preserved/);
console.log(log.match(/Failure menu:.*/)[0]);

const route=async steps=>(await game.play(["--stap","--route","input","--route-frame",
    String(steps.reduce((n,[t])=>n+t,0)-1)],{readOnly:true,trace:"TPM_BREAK_TRACE=1",
    route:steps.map(([n,k])=>`0 0 0 ${n} ${k}\n`).join("")})).log;
const combat=await route([[5,"-"],[1,"O"],[30,"WATG"],[130,"ATG"]]);
assert.deepEqual([...combat.matchAll(/^STAP \d+ rider (\d+) bike parts (\d+)$/gm)]
    .map(m=>m.slice(1)),[["2","3"],["3","3"]]);
assert.match(combat,/Actor 2 .* health 1 state 5 [\s\S]*Actor 2 .* health -5 state 1 label 3 place 0 anim 5/);
assert.match(combat,/Trace 150 /);
assert.doesNotMatch(combat.split("Trace 150 ").at(-1),/^Actor 2 /m);
console.log("Scout dismounted, played death animation 5 and left the actor list");

const samples=new Map();
await game.play(["--stap"],{readOnly:true,input(c,f){
    if(!f)return;
    if(f.tick>=130){c.inputs.push([16,0,0]);return;}
    samples.set(f.tick,f);
    const t=f.tick;
    const held=[t===7||t===13||t===19||t===58,t>=21&&t<45||t>=65,t>=21&&t<45,t>=26&&t<30];
    [69,87,32,68].forEach((key,i)=>{
        if(held[i])c.keys.add(key);else c.keys.delete(key);
    });
}});
for(const [tick,aboard] of [[10,1],[16,0],[23,1],[61,1]])assert.equal(samples.get(tick)?.aboard,aboard);
assert(samples.get(30).turn>0);
assert(Math.abs(samples.get(45).vy-.545)<.001);
assert(Math.abs(samples.get(46).vy-.489)<.001);
assert.equal(samples.get(55).vy,0);
assert(samples.get(125).collisions>0);
console.log("Board, exit, remount, turn, boost, brake, refused water exit and tree collision passed");

let loss;
await game.play(["--stap"],{readOnly:true,input(c,f){
    if(!f)return;
    if(f.tick===7)c.keys.add(69);else c.keys.delete(69);
    if(f.aboard && f.y<1600)c.keys.add(87);else c.keys.delete(87);
    if(f.outcome===5||f.tick>1300){loss=f;c.inputs.push([16,0,0]);}
}});
assert.equal(loss?.hp,0);
assert.equal(loss?.outcome,5);
console.log("Mounted death reached the failure menu at",loss.tick);

const islands=[[1,26],[8,40],[0,54],[-7,68],[-2,82],[4,96],[3,111],[5,124],[-5,138],[-1,153]];
async function cross(left,device="keyboard",delay=0,shock=false){
    let launched,previous=[],landed=false,peak=0,finish,island=0,choices;
    const choice=left?device==="pad"?2:1:0;
    const lines=[];
    try{
        await game.play(["--stap"],{files:shock?shockFiles(game):{},readOnly:true,lines,
            launch:args=>{launched=args;},
            trace:shock?"TPM_SHOCK_TRACE=1":undefined,
            frameMs:(c,ms)=>ms===10?33+Number(c.gameFrame.tick%3===0):ms,
            input(c,f){
                if(!f)return;
                if(f.tick<delay)return;
                const t=f.tick-delay;
                if(c.controls?.mode==="menu"){
                    if(!choices){
                        choices=Array.from(c.controls.rows,r=>r.label);
                        for(let i=0;i<choice;i++)c.inputs.push([256,40,0],[257,40,0]);
                        c.inputs.push([256,13,0],[257,13,0]);
                    }
                    return;
                }
                const x=f.x/128,y=f.y/128;
                if(f.phase||f.outcome||f.tick>(shock?720:1400)){
                    finish=f;c.inputs.push([16,0,0]);return;
                }
                if(island<islands.length&&y>islands[island][1]+3.2)island++;
                const target=island===islands.length?0:islands[island][0]+(left?-4.2:4.2);
                const dx=target-x-f.vx*2.2;
                if(f.aboard&&y>9)peak=Math.max(peak,f.vy);
                const board=!f.aboard&&y<7&&t>=6&&t%10===6;
                const leave=f.aboard&&y>=(shock?171.4:174)&&t%5===0;
                if(!f.aboard&&y>169)landed=true;
                const held=[f.aboard&&dx<-.32,f.aboard&&dx>.32,t<6||!!f.aboard||(landed&&y<(shock?172:180.6)),
                    !!f.aboard&&y<(shock?160:170)||shock&&landed,left&&(board||!!f.aboard&&y<160),board&&!left||leave];
                if(shock && landed){
                    if(t<=580)c.keys.add(88);else c.keys.delete(88);
                }
                if(device==="pad"){
                    c.onmessage({data:{type:"pad",state:[
                        (held[4]?4096:0)|(held[5]?8192:0),0,held[3]?255:0,
                        (Number(held[1])-Number(held[0]))*20000,held[2]?20000:0,0,0]}});
                }else [65,68,87,17,32,69].forEach((key,i)=>{
                    if(device==="touch"){
                        if(!!held[i]!==!!previous[i])c.onmessage({data:{type:"input",touch:true,
                            event:i===3?[held[i]?513:514,1,0]:[held[i]?256:257,key,0]}});
                        return;
                    }
                    if(held[i])c.keys.add(key);else c.keys.delete(key);
                    if(!!held[i]!==!!previous[i])c.inputs.push([held[i]?256:257,key,0]);
                });
                previous=held;
                finish=f;
            }
        });
    }finally{
        if(process.argv.includes("--sample") && finish)console.log(left?"L":"R",delay,finish.scouts,finish.kills,finish.rounds,finish.gunHits,finish.rounds-finish.gunHits,100-finish.hp);
        else console.log({device,left,landed,peak,tick:finish?.tick,hp:finish?.hp,kills:finish?.kills,
            shots:finish?.rounds??finish?.shots},lines.filter(s=>/Speech |reunion|Failed/.test(s)));
    }
    assert(landed);
    if(shock){
        assert.match(lines.join("\n"),/Shock \d+ slot \d+ pulse actor 1[67] hp [1-9]\d* state 15/);
        console.log("Swamp: live shore guard malfunctioned after energy ball contact");
        return;
    }
    assert(Math.abs(peak-(left?.545:.351))<.0001);
    {
        assert.deepEqual(choices,["Across the river","Start over","Main menu"]);
        assert.deepEqual(launched,[["--antitank"],["CHANNEL"],["--original","--title"]][choice]);
        assert.match(lines.join("\n"),/Speech 2615:[\s\S]*Speech 1273:[\s\S]*Speech 570:[\s\S]*Speech 569:[\s\S]*Swamp reunion/);
        assert(finish.scouts>=11 && finish.scouts<=14 && finish.rounds>0 && finish.rounds%2===0);
        assert(finish.gunHits>=2*finish.scouts && finish.gunHits<finish.rounds);
    }
}
if(process.argv.includes("--sample")){
    for(let delay=0;delay<24;delay+=3)for(const left of [false,true])await cross(left,"keyboard",delay);
}else{
    await cross(false,"keyboard",0,true);
    for(const left of [false,true])await cross(left);
    for(const device of ["touch","pad"])for(const left of [false,true])await cross(left,device);
}
