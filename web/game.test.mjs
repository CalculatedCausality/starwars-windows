// Usage: node web/game.test.mjs [playwright-core module] [snapshot folder] [base URL]
// Launch a private origin and a fresh browser context. No Windows game,
// user browser profile or original save is opened by this check.
import {strict as assert} from "node:assert";
import {spawn} from "node:child_process";
import {once} from "node:events";
import {mkdir} from "node:fs/promises";
import {fileURLToPath} from "node:url";
import {join} from "node:path";
const {chromium} = await import(process.argv[2] || "playwright-core");
const out = process.argv[3];
if (out) await mkdir(out, {recursive:true});
const target = process.argv[4];
const server = target ? null : spawn("python3", ["-IB", fileURLToPath(new URL("serve.py",import.meta.url)), "--port","0"],
    {stdio:["ignore","pipe","inherit"]});
let browser;
try {
    const line = target || await Promise.race([
        once(server.stdout,"data").then(([b]) => b.toString()),
        once(server,"exit").then(([code]) => { throw Error(`Local server exited (${code})`); })
    ]);
    const url = target || line.match(/http:\/\/127\.0\.0\.1:\d+\//)[0];
    browser = await chromium.launch({args:["--enable-unsafe-webgpu","--use-angle=vulkan",
        "--enable-features=Vulkan","--disable-vulkan-surface","--use-vulkan=swiftshader",
        "--enable-unsafe-swiftshader"]});
    const page = await browser.newPage({viewport:{width:1280,height:720}});
    const errors = [];
    let worker;
    page.on("worker", w => {
        worker = w;
        w.on("console", msg => {
            if (msg.type()==="error") console.log("worker error:", msg.text());
        });
    });
    page.on("pageerror", err => { console.error(err); errors.push(err.message); });
    page.on("console", msg => {
        if (msg.type()==="error") errors.push(msg.text());
        if (msg.type()!=="debug" && !msg.text().startsWith("tick ")) console.log(msg.text());
    });
    page.on("response", r => { if (r.status()>=400) errors.push(`${r.status()} ${r.url()}`); });
    await page.addInitScript(() => {
        // Observe real output sent to Web Audio without changing its timing.
        const start = AudioBufferSourceNode.prototype.start;
        window.samplesPlayed = 0;
        AudioBufferSourceNode.prototype.start = function(...args) {
            if (this.buffer?.getChannelData(0).some(x => Math.abs(x)>.0001)) window.samplesPlayed++;
            return start.apply(this,args);
        };
    });
    const screenshot = async name => {
        if (out) await page.screenshot({path:join(out,name+".png")});
    };
    const ready = async () => {
        await page.waitForFunction(() => document.querySelector("#notice").hidden ||
            !document.querySelector("#notice nav").hidden);
        assert.equal(await page.locator("#notice").isVisible(),false,
            await page.locator("#notice p").textContent());
    };
    // Wait for C to consume the browser input and actually render a frame.
    const frame = async (delta=2,game=false) => {
        assert.deepEqual(errors,[]);
        return worker.evaluate(({delta,game}) => new Promise((resolve,reject) => {
            const end=performance.now()+30000, n=self.frames;
            function check() {
                if (!self.inputs.length && self.frames>=n+delta && (!game || self.gameFrame))
                    return resolve(self.gameFrame);
                if (performance.now()>end) return reject(Error(`Stalled at frame ${self.frames} (${n})`));
                requestAnimationFrame(check);
            }
            check();
        }), {delta,game});
    };
    const click = async y => { await page.mouse.click(640,y); await frame(); };
    const key = async k => { await page.keyboard.press(k); await frame(); };
    await page.goto(url);
    await ready();
    await frame();
    console.log("Adapter", await worker.evaluate(() => self.tpmGPU.info));
    await screenshot("title");
    if (await worker.evaluate(() => !!self.movies[3])) {
        await click(471); // Movies
        await page.mouse.click(640,232); // Opening
        await page.waitForFunction(() => document.querySelector("video")?.currentTime > .3);
        const video = await page.locator("video").evaluate(v =>
            [v.videoWidth, v.videoHeight, v.clientWidth, v.clientHeight, v.muted]);
        console.log("Movie",video);
        assert.deepEqual(video,[304,400,912,600,false]);
        await screenshot("movie");
        await page.keyboard.press("Space");
        await page.locator("video").waitFor({state:"detached"});
        await frame();
        await key("Escape");
    }
    // The ship opens with a scripted conversation that blocks mouse attacks.
    // Use the original Gungan battle menu to exercise immediate combat.
    await click(384); // Bonus Games
    await click(213); // Gungan battle
    const nextBattle=page.waitForEvent("worker");
    await page.mouse.click(640,310); // Standard (271) starts a new worker.
    worker=await nextBattle;
    await ready();
    if (!await worker.evaluate(() => !!self.gameFrame)) await page.keyboard.press("Space");
    const first = await frame(2,true);
    assert.equal(first.battle,1);
    console.log("Battle",first);
    await worker.evaluate(() => new Promise((resolve,reject) => {
        const end=performance.now()+45000;
        function check(){
            if (self.gameFrame.control) return resolve();
            if (performance.now()>end) return reject(Error("Battle did not return control"));
            requestAnimationFrame(check);
        }
        check();
    }));
    const position=await worker.evaluate(()=>self.gameFrame);
    await page.keyboard.down("w");
    const walked=await worker.evaluate(({x,y,tick}) => new Promise((resolve,reject) => {
        function check() {
            const f=self.gameFrame;
            if (Math.hypot(f.x-x,f.y-y)>64) return resolve(f);
            if (f.tick>=tick+180) return reject(Error("Could not move"));
            requestAnimationFrame(check);
        }
        check();
    }),position);
    console.log("Movement",walked);
    await page.mouse.move(640,360);
    await page.mouse.down();
    const attacking = await frame(3);
    await page.mouse.up();
    await page.keyboard.up("w");
    await page.mouse.down({button:"right"});
    const blocking = await frame();
    await page.mouse.up({button:"right"});
    console.log("Input",attacking,blocking);
    assert.ok(attacking.attack && blocking.block && blocking.tick>first.tick);
    await page.waitForFunction(() => window.samplesPlayed>0 && context.state==="running");
    assert.ok(blocking.audible[0]>0,"No non-silent music in battle");
    await screenshot("battle");
    await key("Escape");
    assert.deepEqual(await worker.evaluate(()=>self.controls.rows.map(r=>r.label)),
        ["Resume","Save Game","Load Game","Restart Level","Performance Test","Inventory","Main Menu"]);
    await screenshot("pause");
    await click(330); // Save
    let bytes=0;
    for(let attempt=0;attempt<30 && !bytes;attempt++){
        bytes=await worker.evaluate(() => new Promise((resolve,reject) => {
            const req=indexedDB.open("tpm-campaign");
            req.onerror=() => reject(req.error);
            req.onsuccess=() => {
                const r=req.result.transaction("games").objectStore("games").get("slot");
                r.onsuccess=() => { req.result.close(); resolve(r.result?.replay?.length || 0); };
            };
        }));
        if(!bytes)await page.waitForTimeout(100);
    }
    assert.ok(bytes>0);
    const next=page.waitForEvent("worker");
    await page.mouse.click(640,382); // Load
    await next;
    await ready();
    const restored=await frame(2,true);
    console.log("Restored",bytes,"bytes",restored);
    assert.ok(restored.tick>=blocking.tick && restored.battle===1);
    await key("Escape");
    await click(486); // Performance Test
    await click(284); // 128
    await click(327); // Across level
    await click(499); // Mixed squads
    await screenshot("performance");
    await click(585); // Resume
    const added=await frame(4,true);
    assert.ok(added.droids===128 && added.actors>restored.actors);
    assert.ok(added.audible[2]>0,"No non-silent effects in battle");
    console.log("Droids",added);
    await screenshot("squads");
    await key("Escape");
    await click(486);
    await click(542); // Clear
    await click(585);
    assert.equal((await frame(2,true)).droids,0);
    await key("Escape");
    const titleWorker=page.waitForEvent("worker");
    await page.mouse.click(640,590); // Main Menu
    await titleWorker;
    await frame();
    assert.deepEqual(await worker.evaluate(()=>self.controls.rows.slice(0,3).map(r=>r.label)),
        ["New Game","Campaign Levels","Bonus Games"]);
    assert.deepEqual(errors,[]);
    console.log("Passed: battle, audio, mouse, save, restore, add and clear");
} finally {
    await browser?.close();
    server?.kill();
}
