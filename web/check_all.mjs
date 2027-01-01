// Run gameplay families on a single verified snapshot per process.
import {spawn} from "node:child_process";
import {loadavg} from "node:os";
import {shareExport} from "./headless.mjs";
const [,script,pages,mode]=process.argv;
const groups=[["combat","play","encounters dispenser items"],
    ["movers","bonus","encounters dialogue spiders","flight","maps","lost"]];
const parallel=mode==="--parallel"&&loadavg()[0]<24;
const child=parallel?spawn(process.execPath,[...process.execArgv,script,pages,"--second"],{stdio:"inherit"}):null;
const status=child&&new Promise(resolve=>child.once("exit",(code,signal)=>{
    if(code!==0) console.error(`Failed group ${groups[1].join(", ")}: ${signal??`exit ${code}`}`);
    resolve(code??1);
}));
console.time("Gameplay");
try {
    shareExport(pages);
    for(const group of parallel?[groups[0]]:mode==="--second"?[groups[1]]:groups) {
        for(const spec of group) {
            const [file,...cases]=spec.split(" ");
            process.argv.splice(3,Infinity,...cases);
            try {await import(`./check_${file}.mjs?${cases.join(",")}`);}
            catch(error) {console.error(`Failed group: ${spec}`);throw error;}
        }
    }
} finally {
    if(status&&await status) process.exitCode=1;
    console.timeEnd("Gameplay");
}
