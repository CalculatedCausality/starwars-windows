// Run the five gameplay families on a single verified snapshot per process.
import {spawn} from "node:child_process";
import {loadavg} from "node:os";
import {shareExport} from "./headless.mjs";
const [,script,pages,mode]=process.argv;
const groups=[["combat earlyOrders battle fighter shocks weapons guard","play","encounters dispenser items spiders"],
    ["movers","bonus","encounters dialogue","flight"]];
const parallel=mode==="--parallel"&&loadavg()[0]<24;
const child=parallel?spawn(process.execPath,[...process.execArgv,script,pages,"--second"],{stdio:"inherit"}):null;
const status=child&&new Promise(resolve=>child.once("exit",code=>resolve(code??1)));
console.time("Gameplay");
try {
    shareExport(pages);
    for(const group of parallel?[groups[0]]:mode==="--second"?[groups[1]]:groups) {
        for(const spec of group) {
            const [file,...cases]=spec.split(" ");
            process.argv.splice(3,Infinity,...cases);
            await import(`./check_${file}.mjs?${cases.join(",")}`);
        }
    }
} finally {
    if(status&&await status) process.exitCode=1;
    console.timeEnd("Gameplay");
}
