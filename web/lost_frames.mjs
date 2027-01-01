// Real CPU time through submission. The Node runner discards GPU commands.
import {readFileSync} from "node:fs";
import {resolve} from "node:path";
import {pathToFileURL} from "node:url";
import assert from "node:assert/strict";
const [runner,pages]=process.argv.slice(2);
const {loadGame}=await import(pathToFileURL(resolve(runner)));
const game=loadGame(pages,"native/build/web");
for(const name of ["GUNGA","SWAMP","CHANNEL"]){
    const custom=name==="CHANNEL";
    const script="modding/built/CHANNEL.MIS";
    const files=custom?{"refs/world.tpr":readFileSync("native/build/web/swamp.tpr"),[script]:readFileSync(script)}:{};
    const samples=[];
    let last,firstTick,island=0,kills=0;
    const bends=[[1,26],[8,40],[0,54],[-7,68],[-2,82],[4,96],[3,111],[5,124]];
    await game.play([name,...custom?[]:["--original"]],{files,readOnly:true,
        input(c,f){
            if(!f)return;
            const now=performance.now();
            if(last && f.tick>60){
                firstTick??=f.tick;
                samples.push(now-last);
            }
            last=now;
            if(custom){
                if(f.tick===6)c.keys.add(69);else c.keys.delete(69);
                if(f.aboard){
                    c.keys.add(87);c.keys.add(17);
                    if(island+1<bends.length && f.y/128>bends[island][1]+3.2)island++;
                    const dx=bends[island][0]+4.2-f.x/128-f.vx*2.2;
                    c.keys.delete(65);c.keys.delete(68);
                    if(Math.abs(dx)>.32)c.keys.add(dx<0?65:68);
                }
                kills=f.kills;
            }
            if(samples.length===180){
                console.log(name,"ticks",firstTick,f.tick,"kills",kills);
                c.inputs.push([16,0,0]);
            }
        }});
    assert(samples.length>=180);
    if(custom)assert(kills>0);
    samples.length=180;
    samples.sort((a,b)=>a-b);
    console.log(name,"ms/frame",samples.reduce((x,y)=>x+y)/180,"median",samples[90],"p95",samples[170]);
}
