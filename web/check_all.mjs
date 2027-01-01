// Run gameplay families on a single verified snapshot per process.
import {spawn} from "node:child_process";
import {loadavg} from "node:os";
import {shareExport} from "./headless.mjs";
import {SAVE_VERSION} from "./story_checks.mjs";
const [,script,pages,mode,option,reference]=process.argv;
if(option!==undefined&&(option!=="--review"||!reference)) throw Error("Expected --review OLD_PAGES");
if(reference&&mode!=="--parallel"&&mode!=="--second") throw Error("Expected PAGES --parallel --review OLD_PAGES");
if((reference||SAVE_VERSION>=0x504d0003)&&mode!=="--second") {
    // Release 3's production codec, retry thresholds, destroyer damage and
    // tank cannon (all scatter bins, both axes, reload and shot ownership).
    await import("../modding/tools/check_original_rules.mjs");
}
const groups=[["combat","play","encounters dispenser items"],
    ["movers","bonus","encounters dialogue spiders","flight","maps","lost"]];
const parallel=mode==="--parallel"&&loadavg()[0]<24;
const child=parallel?spawn(process.execPath,[...process.execArgv,script,pages,"--second",...reference?[option,reference]:[]],{stdio:"inherit"}):null;
const status=child&&new Promise(resolve=>child.once("exit",(code,signal)=>{
    if(code!==0) console.error(`Failed group ${groups[1].join(", ")}: ${signal??`exit ${code}`}`);
    resolve(code??1);
}));
console.time("Gameplay");
try {
    const review=reference?await (await import("./review_release3.mjs")).prepare(reference,pages):null;
    if(!review) shareExport(pages);
    for(const group of parallel?[groups[0]]:mode==="--second"?[groups[1]]:groups) {
        for(const spec of group) {
            const [file,...cases]=spec.split(" ");
            process.argv.splice(3,Infinity,...cases);
            try {
                if(review) await review(file,cases);
                else await import(`./check_${file}.mjs?${cases.join(",")}`);
            } catch(error) {
                console.error(`Failed group: ${spec}`);
                if(!review) throw error;
                console.error(error);
                process.exitCode=1;
            }
        }
    }
} finally {
    if(status&&await status) process.exitCode=1;
    console.timeEnd("Gameplay");
}
