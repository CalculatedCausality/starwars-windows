// node web/touch.test.mjs http://127.0.0.1:8234/ [playwright-core module] [snapshot folder]
// TPM_GL1=1 also tests phones without WebGPU, WebGL 2 or transferable canvases.
import {strict as assert} from "node:assert";
import {mkdir} from "node:fs/promises";
import {join} from "node:path";

const url = new URL(process.argv[2]);
assert.ok(["127.0.0.1","localhost","[::1]"].includes(url.hostname));
const {chromium} = await import(process.argv[3] || "playwright-core");
const out = process.argv[4];
if (out) await mkdir(out,{recursive:true});
const gl1 = process.env.TPM_GL1==="1";
const browser = await chromium.launch({args:gl1 ?
    ["--disable-features=WebGPU","--use-angle=swiftshader","--enable-unsafe-swiftshader"] :
    ["--enable-unsafe-webgpu","--use-angle=vulkan",
    "--enable-features=Vulkan","--disable-vulkan-surface","--use-vulkan=swiftshader",
    "--enable-unsafe-swiftshader"]});
try {
    const portrait = {width:390,height:844}, landscape = {width:844,height:390};
    const page = await browser.newPage({viewport:portrait,isMobile:true,hasTouch:true});
    if (gl1) await page.addInitScript(() => {
        Object.defineProperty(navigator,"gpu",{value:undefined});
        Object.defineProperty(window,"OffscreenCanvas",{value:undefined});
        const canvas=HTMLCanvasElement.prototype, get=canvas.getContext;
        Object.defineProperty(canvas,"transferControlToOffscreen",{value:undefined});
        canvas.getContext=function(key,...opts){
            return key==="webgl2" ? null : get.call(this,key,...opts);
        };
    });
    await page.addInitScript(() => {
        const start=AudioBufferSourceNode.prototype.start;
        window.nonSilent=false;
        AudioBufferSourceNode.prototype.start=function(...args) {
            const result=start.apply(this,args);
            if (!window.nonSilent && this.buffer?.getChannelData(0).some(x=>Math.abs(x)>.0001))
                window.nonSilent=true;
            return result;
        };
    });
    const audio = () => page.waitForFunction(()=>window.nonSilent && context.state==="running");
    const cdp = await page.context().newCDPSession(page);
    const errors = [];
    let worker;
    page.on("worker", w => worker=w);
    page.on("pageerror", e => errors.push(e.message));
    page.on("console", m => { if (m.type()==="error") errors.push(m.text()); });
    page.on("response", r => { if (r.status()>=400) errors.push(`${r.status()} ${r.url()}`); });
    const shot = async name => {
        if (out) await page.screenshot({path:join(out,`phone-${name}.png`)});
    };
    const mode = name => page.locator(`#touch[data-mode="${name}"]`).waitFor();
    const button = name => page.locator("#touch").getByRole("button",{name,exact:true});
    const tap = name => button(name).tap();
    const title = async () => {
        await page.setViewportSize(portrait);
        await page.goto(url.href);
        await button("New Game").waitFor();
    };
    const start = async name => {
        const next = page.waitForEvent("worker");
        await tap(name);
        worker = await next;
        await page.locator('#touch:is([data-mode="movie"],[data-mode="walk"],[data-mode="scene"],[data-mode="hangar"],[data-mode="river"])').waitFor();
        if (await button("Skip").isVisible()) await tap("Skip");
    };
    // Await rendered worker frames, including the game's own input sampling.
    const frame = async (until="ready",origin) => {
        assert.deepEqual(errors,[]);
        return worker.evaluate(({until,origin}) => new Promise((resolve,reject) => {
            const first=self.frames, deadline=performance.now()+30000;
            function check() {
                const f=self.gameFrame;
                if (self.frames>=first+2 && !self.inputs.length &&
                    (until==="ready" || (until==="control" && f?.control) ||
                    (until==="flying" && f?.fighter===0) ||
                     (until==="riding" && f?.aboard && f.y>origin.y && (f.battle===9 ? f.rounds>=2 && f.vy>.4 : f.shots>=2 && f.cannon)) ||
                     (until==="blocking" && f?.block && f.y>250) ||
                    (until==="hit" && f?.gunHits>0) ||
                    (until==="attack" && f?.attack && f.strikes>origin.strikes && f.blade>0 &&
                        Math.hypot(f.x-origin.x,f.y-origin.y)>64)))
                    return resolve(f);
                if (performance.now()>deadline) return reject(Error(`${until}: ${JSON.stringify(f)}`));
                requestAnimationFrame(check);
            }
            check();
        }),{until,origin});
    };
    // Chromium dispatches real pointer capture and cancellation for each contact.
    const touch = (type,...touchPoints) => cdp.send("Input.dispatchTouchEvent",{type,touchPoints});
    const point = async (locator,id) => {
        const r=await locator.boundingBox();
        assert.ok(r && r.width>=44 && r.height>=44);
        return {id,x:r.x+r.width/2,y:r.y+r.height/2};
    };
    const released = async () => {
        const f=await frame();
        assert.equal(f.attack,0);
        assert.deepEqual(await worker.evaluate(()=>[...self.touchHeld]),[]);
        assert.equal(await page.locator("#touch .pressed").count(),0);
        return f;
    };

    await title();
    await shot("title");
    if (gl1) assert.deepEqual(await worker.evaluate(()=>[self.tpmGPU.info.backend,self.tpmGPU.remote]),
        ["WebGL 1",true]);
    if (await worker.evaluate(()=>!!self.movies[3])) {
        // Menu activation without a pointer or keyboard gesture must start
        // muted. Simulate the tab losing focus before the movie arrives.
        await button("Movies").evaluate(b=>b.click());
        await button("Opening").evaluate(b=>{
            // Blur after the click reaches C. A blur clears unprocessed
            // input, so blurring during the click can cancel the selection.
            const onmessage=current.worker.onmessage;
            current.worker.onmessage=function(e){
                if(e.data.type==="movie"){
                    this.onmessage=onmessage;
                    document.hasFocus=()=>false;
                    window.dispatchEvent(new Event("blur"));
                }
                onmessage.call(this,e);
            };
            b.click();
        });
        await page.locator("video").waitFor({state:"attached"});
        assert.ok(await page.locator("#notice").isVisible(),"Unfocused movie has no notice");
        await page.evaluate(()=>{
            delete document.hasFocus;
            window.dispatchEvent(new Event("focus"));
        });
        await page.waitForFunction(()=>document.querySelector("video")?.currentTime>.3);
        assert.ok(await page.locator("video").evaluate(v=>v.muted));
        assert.ok(await page.locator("#sound").isVisible(),"No way to unmute a movie");
        const checkMovie = async () => {
            const v=await page.locator("video").boundingBox();
            const c=await page.locator("#game > canvas").boundingBox();
            assert.ok(Math.abs(v.width-c.width*304/320*.75)<1);
            assert.ok(Math.abs(v.height-c.height*200/240)<1);
            assert.ok(Math.abs(v.x+v.width/2-c.x-c.width/2)<1);
            assert.ok(Math.abs(v.y+v.height/2-c.y-c.height/2)<1);
        };
        await checkMovie();
        await shot("movie");
        await page.locator("#sound").tap();
        await page.waitForFunction(()=>{
            const v=document.querySelector("video");
            return v && !v.paused && !v.muted && v.currentTime>.6;
        });
        await page.setViewportSize(landscape);
        await checkMovie();
        await shot("movie-landscape");
        await page.setViewportSize(portrait);
        await tap("Skip");
        await tap("Back");
        console.log("Passed: unfocused movie, tap for sound without skipping, skip and return");
    }
    await tap("Bonus Games");
    await button("Gungan battle").waitFor();
    assert.deepEqual(await page.locator("#touch .rows button").allTextContents(),[
        "Gungan battle","Canyon assault","Relay defence","Podrace","Space battle",
        "Tower defence","Hangar guns","Theed river run","Lost missions","Map editor","Back"
    ]);
    await shot("bonus");
    await tap("Lost missions");
    await button("Swamp STAP").waitFor();
    assert.deepEqual(await page.locator("#touch .rows button").allTextContents(),[
        "Swamp STAP","Across the river","Obi-Wan's AAT","Back"
    ]);
    await shot("lost-missions");
    await tap("Back");
    await page.locator("#touch .rows .selected").filter({hasText:"Lost missions"}).waitFor();
    await tap("Gungan battle");
    await button("Standard (271)").waitFor();
    await page.setViewportSize(landscape);
    await button("Select").waitFor();
    await shot("landscape");
    await start("Select");
    await mode("walk");
    const spawn=await frame("control");
    assert.equal(spawn.battle,1);
    assert.equal(spawn.fighter,4);
    await tap("Use");
    await mode("parked");
    await tap("Take off");
    await mode("flying");
    const brake=await point(button("Brake"),1);
    await touch("touchStart",brake);
    const flying=await frame("flying");
    assert.ok(flying.z>spawn.z+600);
    await touch("touchStart",brake,await point(button("Fire"),2));
    const hit=await frame("hit");
    assert.ok(hit.rounds>=2 && hit.tick>flying.tick);
    await touch("touchEnd");
    // Check release before a layout change can clear the contacts for us.
    assert.equal((await released()).fighter,0);
    // Stay clear of advancing troops during a slow screenshot and landing.
    await touch("touchStart",brake);
    await frame();
    assert.deepEqual(await worker.evaluate(()=>[...self.touchHeld]),[83]);
    await shot("fighter");
    await touch("touchStart",brake,await point(button("Land"),2));
    await touch("touchEnd");
    await mode("parked");
    assert.equal((await frame()).fighter,1);
    await tap("Exit");
    await mode("walk");
    const origin=await frame("control");
    assert.equal(origin.fighter,4);
    assert.ok(origin.z<flying.z-500);
    console.log("Passed: board, take off, hit the carrier, land and exit",origin.tick);
    const stick=await point(page.locator("#touch .stick"),1);
    const attack=await point(button("Attack"),2);
    const block=await button("Block").boundingBox(), strike=await button("Attack").boundingBox();
    assert.ok(block.width===strike.width && block.height===strike.height &&
        block.width>=2*block.height && block.x===strike.x && block.y+block.height<strike.y,
        "Block and Attack should have matching wide targets");
    for(const size of [{width:667,height:375},{width:1024,height:768},landscape]){
        await page.setViewportSize(size);
        const pad=await page.locator("#touch .stick").boundingBox();
        const picture=Math.min(size.height,size.width*9/16);
        assert.ok(pad.y+pad.height<(size.height-picture)/2+picture*185/240,"Stick obscures subtitles");
    }
    await touch("touchStart",stick);
    stick.y-=36;
    await touch("touchMove",stick);
    await touch("touchStart",stick,attack);
    const moved=await frame("attack",origin);
    console.log("Gungan strike",moved.tick,moved.strikes,"blade",moved.blade);
    // Keep attacking without walking into the enemy ranks during capture.
    await touch("touchMove",{...stick,y:stick.y+36},attack);
    await shot("battle");
    await touch("touchEnd");
    await released();
    await touch("touchStart",stick,attack);
    assert.ok((await frame()).attack);
    await touch("touchCancel");
    await released();
    await tap("Pause");
    await mode("menu");
    assert.deepEqual(await worker.evaluate(()=>self.controls.rows.map(r=>r.label)),
        ["Resume","Save Game","Load Game","Restart Level","Performance Test","Inventory","Main Menu"]);
    const stoppedBattle=await frame();
    assert.ok(stoppedBattle.hp>0 && stoppedBattle.tick>=moved.tick);
    await shot("pause");
    assert.equal((await frame()).tick,stoppedBattle.tick);
    await tap("Back");
    await mode("walk");
    const resumed=await frame("control");
    assert.ok(resumed.tick>stoppedBattle.tick);
    assert.ok(resumed.audible[0]>0,"Missing battle music");
    await audio();
    console.log("Passed: portrait, rotation, movement with attack, release, cancel, pause and resume");

    await tap("Pause");
    await mode("menu");
    await page.setViewportSize(portrait);
    await tap("Main Menu");
    await button("New Game").waitFor();
    await tap("Bonus Games");
    await start("Hangar guns");
    await mode("hangar");
    await page.setViewportSize(landscape);
    await shot("hangar");
    await tap("Mount");
    await mode("gun");
    assert.ok((await page.locator("#touch .top").boundingBox()).y>landscape.height*.07,
        "Gun controls obscure kill count");
    await tap("Swap gun");
    await touch("touchStart",await point(button("Fire"),1));
    await frame();
    await shot("gun");
    await touch("touchEnd");
    await tap("Leave");
    await mode("choices");
    await shot("gun-pause");
    console.log("Passed: hangar, mount, leave to choices");

    await title();
    await tap("Bonus Games");
    await start("Theed river run");
    await mode("river");
    const bank=await frame();
    assert.equal(bank.time,0);
    assert.equal(bank.pose,0);
    await shot("river");
    await page.setViewportSize(landscape);
    // Test focus on the starting bank. Once the first slab starts falling,
    // a slow screenshot can let the loss menu replace the pause menu.
    await tap("Pause");
    await mode("choices");
    const paused=await frame();
    assert.equal(paused.phase,0);
    assert.equal(paused.paused,1);
    assert.equal((await frame()).tick,paused.tick);
    assert.deepEqual(await worker.evaluate(()=>[...self.touchHeld]),[]);
    await tap("Select");
    await mode("river");
    assert.equal((await frame()).paused,0);
    await page.evaluate(()=>{
        document.hasFocus=()=>false;
        window.dispatchEvent(new Event("blur"));
    });
    await mode("choices");
    const blurred=await frame();
    assert.equal(blurred.phase,0);
    assert.equal(blurred.paused,1);
    await page.evaluate(()=>{
        delete document.hasFocus;
        window.dispatchEvent(new Event("focus"));
    });
    assert.deepEqual(await frame(),blurred);
    await tap("Select");
    await mode("river");
    const forward=await point(page.locator("#touch .stick"),1);
    const jump=await point(button("Jump"),2);
    forward.y-=36;
    // Observe the jump before sending input. A slow CDP round trip can
    // outlast the whole jump. Check both contacts on the same drawn frame.
    await worker.evaluate(()=>{
        const wait=self.waitForGameFrame;
        self.jumpSeen=new Promise(resolve=>{
            const timeout=setTimeout(()=>{self.waitForGameFrame=wait;resolve(null);},30000);
            self.waitForGameFrame=(...args)=>{
                const f=self.gameFrame;
                if(f.air>0 && f.y>0 && f.z>0 && self.touchHeld.size===2){
                    clearTimeout(timeout);
                    self.waitForGameFrame=wait;
                    resolve({frame:f,held:[...self.touchHeld].sort()});
                }
                return wait(...args);
            };
        });
    });
    await touch("touchStart",forward,jump);
    const seen=await worker.evaluate(()=>self.jumpSeen);
    assert.ok(seen,"No airborne frame with both contacts held");
    const jumping=seen.frame;
    assert.ok(jumping.y>bank.y && jumping.air>0 && jumping.z>0);
    assert.deepEqual(seen.held,[32,87]);
    await touch("touchEnd");
    await frame();
    await shot("river-landscape");
    assert.deepEqual(await worker.evaluate(()=>[...self.touchHeld]),[]);
    console.log("Passed: Theed river run, move and jump together, release, pause, resume and blur");

    const missions=["Swamp STAP","Across the river","Obi-Wan's AAT"];
    for (const [index,name] of missions.entries()) {
        await title();
        await tap("Bonus Games");
        await tap("Lost missions");
        await tap(name);
        const foot=index===2?"lostFoot":"walk";
        await mode(foot);
        const controls=page.locator("#touch");
        const buttons=controls.locator(".buttons button");
        assert.deepEqual(await buttons.allTextContents(),index===2?["Use","Jump","Block","Attack"]:
            ["Use","Push","Jump","Block","Attack"]);
        const startFrame=await frame();
        assert.equal(startFrame.battle??startFrame.mode,[9,8,3][index]);
        await point(button("Pause"),2);
        await page.setViewportSize(landscape);
        if (index!==1) {
            await tap("Use");
            await mode(index===0?"stap":"lostAAT");
            await tap("Exit");
            await mode(foot);
            await tap("Use");
            await mode(index===0?"stap":"lostAAT");
        }
        const before=await frame();
        const pad=controls.locator(".stick");
        const stickBox=await pad.boundingBox();
        assert.ok(stickBox.y+stickBox.height<landscape.height*.86,"Stick covers the health bar");
        const move=await point(pad,1);
        move.y-=36;
        await touch("touchStart",move);
        if (index===1) {
            await touch("touchStart",move,await point(button("Block"),2));
            await frame("blocking");
        } else {
            const special=index===0?"Boost":"Cannon";
            assert.deepEqual(await buttons.allTextContents(),["Exit",special,"Fire"]);
            const fire=await point(button("Fire"),2);
            await touch("touchStart",move,fire);
            await touch("touchStart",move,fire,await point(button(special),3));
            await frame("riding",before);
        }
        await shot(`lost-${index+1}`);
        await touch("touchEnd");
        await frame();
        assert.deepEqual(await worker.evaluate(()=>[...self.touchHeld]),[]);
        await page.evaluate(()=>{
            document.hasFocus=()=>false;
            window.dispatchEvent(new Event("blur"));
        });
        await mode(index===2?"choices":"menu");
        await page.evaluate(()=>{
            delete document.hasFocus;
            window.dispatchEvent(new Event("focus"));
        });
        const stopped=await frame();
        if(index===2)assert.equal(stopped.paused,1);
        else assert.equal(await worker.evaluate(()=>self.controls.rows.find(r=>r.label==="Save Game")?.disabled),true);
        assert.equal((await frame()).tick,stopped.tick);
        console.log("Passed:",name,"movement, combat, release and pause on blur");
    }

    await title();
    await tap("Campaign Levels");
    await start("The Trade Federation Ship");
    await page.setViewportSize(landscape);
    await mode("scene");
    let scene=await frame(), uses=0;
    const deadline=Date.now()+90000;
    while (!scene.control && Date.now()<deadline) {
        if (scene.speech && await page.locator('#touch[data-mode="scene"]').isVisible()) {
            if (!uses) await shot("dialogue");
            await tap("Use");
            uses++;
        }
        scene=await frame();
    }
    assert.ok(uses && scene.control && scene.speech>1,"Opening dialogue did not return control");
    assert.ok(scene.audible[1]>0,"Missing ship speech audio");
    await audio();
    console.log("Passed: ship dialogue and return to play",scene.speech,"speech starts");
    await shot("ship");

    // The west end of the starting street contains QUEEN spawn 250.
    // Steer with normal inputs, using the live heading after the scene.
    await title();
    await tap("Campaign Levels");
    await start("Escape from Theed");
    await page.setViewportSize(landscape);
    const end=Date.now()+150000;
    let queen=await frame(),held="";
    while (!queen?.outcome && Date.now()<end) {
        let key="";
        if (queen?.control) {
            const goal=Math.atan2(queen.x+11635,19571-queen.y)*4096/(2*Math.PI);
            const turn=(goal-queen.heading+6144)%4096-2048;
            key=Math.abs(turn)<340?"w":turn>0?"a":"d";
        } else if (queen?.speech && await button("Use").isVisible()) await tap("Use");
        if (held!==key) {
            if (held) await page.keyboard.up(held);
            if (key) await page.keyboard.down(key);
            held=key;
        }
        queen=await frame();
    }
    if (held) await page.keyboard.up(held);
    assert.equal(queen.outcome,9);
    await mode("choices");
    await tap("Next");
    await shot("queen-loss");
    const behind=await frame();
    assert.ok(behind.tick>queen.tick && behind.outcome===9 && !behind.control && !behind.actions);
    await page.setViewportSize(portrait);
    for (const label of ["Load Game","Restart Level","Quit"]) await button(label).waitFor();
    await tap("Quit");
    await button("New Game").waitFor();
    console.log("Passed: Queen escort loss, live level, neutral input, portrait choices and title");
    assert.deepEqual(errors,[]);
} finally {
    await browser.close();
}
