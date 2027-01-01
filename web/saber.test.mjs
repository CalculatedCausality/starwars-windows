// node web/saber.test.mjs http://127.0.0.1:8234/ [playwright-core] [capture directory]
// Use the normal player start, camera, controls and live first squad in Canyon.
import assert from "node:assert/strict";
import {mkdir} from "node:fs/promises";
import {join} from "node:path";

const url = new URL(process.argv[2]);
assert.ok(["127.0.0.1","localhost","[::1]"].includes(url.hostname));
const {chromium} = await import(process.argv[3] || "playwright-core");
const out = process.argv[4];
if (out) await mkdir(out, {recursive:true});
const browser = await chromium.launch({args:["--use-angle=swiftshader","--enable-unsafe-swiftshader",
    "--disable-features=WebGPU"]});
try {
    const page = await browser.newPage({viewport:{width:1280,height:720}});
    const errors = [];
    page.on("pageerror", e => errors.push(e.message));
    page.on("console", m => { if (m.type()==="error") errors.push(m.text()); });
    page.on("response", r => { if (r.status()>=400) errors.push(`${r.status()} ${r.url()}`); });
    const shot = async name => {
        if (out) await page.screenshot({path:join(out,name+".png")});
    };
    const ready = () => page.locator("#notice").waitFor({state:"hidden",timeout:60000});
    const initial = page.waitForEvent("worker");
    await page.goto(url.href);
    const title = await initial;
    await ready();
    await page.mouse.click(640,384);
    const choice = await title.evaluate(() => new Promise((resolve,reject) => {
        const until=performance.now()+10000;
        function check() {
            const row=self.controls?.rows.find(r=>r.label==="Canyon assault");
            if (row) return resolve(row);
            if (performance.now()>until) return reject(Error("Canyon not in Bonus Games"));
            requestAnimationFrame(check);
        }
        check();
    }));
    const started = page.waitForEvent("worker");
    await page.mouse.click(640,choice.y);
    const worker = await started;
    await ready();
    const wait = async (field, value, budget=180) => {
        const state=await worker.evaluate(({field,value,budget})=>new Promise((resolve,reject)=>{
            const deadline=performance.now()+45000, end=(self.gameFrame?.tick||0)+budget;
            function check(){
                const f=self.gameFrame;
                if (f && !self.inputs.length && f[field]>=value) return resolve(f);
                if (performance.now()>deadline || f?.tick>=end)
                    return reject(Error(`Waiting for ${field} >= ${value}: ${JSON.stringify(f)}`));
                requestAnimationFrame(check);
            }
            check();
        }),{field,value,budget});
        console.log(field, "tick",state.tick,"at",state.x,state.y,"strikes",state.strikes,
            "blade hits",state.bladeHits,"deflections",state.deflections,"health",state.hp);
        return state;
    };
    const first = await wait("control",1);
    assert.equal(first.battle,2);
    console.log(await worker.evaluate(()=>self.tpmGPU.info));
    await page.mouse.click(640,360);
    await wait("strikes",1);
    await wait("blade",4096);
    // Get clear of the escorts, then take the commander's lane before
    // the escorts' covering fire wipes out the first squad.
    await page.keyboard.down("Shift");
    await page.keyboard.down("w");
    await wait("x",-3500);
    await page.keyboard.up("w");
    // The commander starts at Y=320. Walk the last part of the sidestep:
    // waiting for a running stride to overshoot 200 depends on frame timing.
    await page.keyboard.up("Shift");
    await page.keyboard.down("Alt");
    await page.keyboard.down("a");
    await wait("y",300,90);
    await page.keyboard.up("a");
    await page.keyboard.up("Alt");
    await page.keyboard.down("Shift");
    await page.keyboard.down("w");
    await page.mouse.down();
    await wait("strikes",3);
    await wait("bladeHits",1);
    await page.mouse.up();
    await page.keyboard.up("w");
    await page.keyboard.up("Shift");
    await shot("contact");
    await page.mouse.down({button:"right"});
    await wait("deflections",1);
    await shot("guard");
    await page.mouse.up({button:"right"});
    assert.deepEqual(errors,[]);
    console.log("Canyon: tap, blade extension, deflected bolt, held chain and blade damage passed");
} finally {
    await browser.close();
}
