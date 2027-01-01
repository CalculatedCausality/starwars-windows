// node web/editor.test.mjs [playwright-core module] [snapshot folder] [base URL]
// TPM_FALLBACK=1 exercises page-side WebGL without transferable canvases.
// Use a fresh, disposable browser profile. All map saves stay in its IndexedDB.
import assert from "node:assert/strict";
import {spawn} from "node:child_process";
import {once} from "node:events";
import {mkdir} from "node:fs/promises";
import {join} from "node:path";
import {fileURLToPath} from "node:url";

const args = process.argv.slice(2);
let url = /^https?:\/\//.test(args.at(-1)) ? args.pop() : null;
const {chromium} = await import(args[0] || "playwright-core");
const out = args[1];
const fallback = process.env.TPM_FALLBACK==="1";
const workerGL = !fallback && process.env.TPM_EDITOR_GL==="1";
if (out) await mkdir(out,{recursive:true});
let server, browser, page;
async function snapshot(name) {
    if (out && page) await page.screenshot({path:join(out,`editor-${name}.png`)});
}

async function checkRenderer(worker,view) {
    const {backend,remote}=await worker.evaluate(()=>({
        backend:self.tpmGPU.info.backend,remote:!!self.tpmGPU.remote
    }));
    console.log(view,backend,remote?"page":"worker");
    assert.equal(remote,fallback);
    assert.match(backend,fallback || (workerGL && view==="3D editor")?/^WebGL [12]$/:/^WebGPU$/);
}

// Wait for native input processing and a rendered frame, including after pause.
function frame(worker,game=false) {
    return worker.evaluate(game => new Promise((resolve,reject) => {
        const target=self.frames+2, end=performance.now()+30000;
        function check() {
            if (!self.inputs.length && self.frames>=target && (!game || self.gameFrame))
                return resolve(self.gameFrame);
            if (performance.now()>end) return reject(Error(`Stalled at ${self.frames}`));
            requestAnimationFrame(check);
        }
        check();
    }),game);
}

try {
    if (!url) {
        server=spawn("python3",["-IB",fileURLToPath(new URL("serve.py",import.meta.url)),"--port","0"],
            {stdio:["ignore","pipe","inherit"]});
        url=await Promise.race([
            once(server.stdout,"data").then(([b])=>b.toString().match(/http:\/\/127\.0\.0\.1:\d+\//)[0]),
            once(server,"exit").then(([code])=>{throw Error(`Local server exited (${code})`);})
        ]);
    }
    browser=await chromium.launch({args:fallback?
        ["--disable-features=WebGPU","--use-angle=swiftshader","--enable-unsafe-swiftshader"]:
        ["--enable-unsafe-webgpu","--use-angle=vulkan",
        "--enable-features=Vulkan","--disable-vulkan-surface","--use-vulkan=swiftshader",
        "--enable-unsafe-swiftshader"]});
    page=await browser.newPage({viewport:{width:1280,height:720}});
    if (fallback) await page.addInitScript(()=>{
        Object.defineProperty(navigator,"gpu",{value:undefined});
        Object.defineProperty(window,"OffscreenCanvas",{value:undefined});
        Object.defineProperty(HTMLCanvasElement.prototype,"transferControlToOffscreen",{value:undefined});
    });
    const errors=[];
    page.on("pageerror",e=>errors.push(e.message));
    page.on("response",r=>{if(r.status()>=400) errors.push(`${r.status()} ${r.url()}`);});
    page.on("console",m=>{if(m.type()==="error") errors.push(m.text());});
    await page.addInitScript(()=>{
        // Exclude muted parent menu music from the preview measurement.
        const gains=new WeakMap(), proto=AudioBufferSourceNode.prototype;
        const connect=proto.connect, start=proto.start;
        proto.connect=function(to,...args) {
            gains.set(this,to);
            return connect.call(this,to,...args);
        };
        proto.start=function(...args) {
            const gain=gains.get(this);
            if (gain?.gain.value>0 && this.buffer.getChannelData(0).some(x=>Math.abs(x)>.0001))
                window.lastSound=this;
            return start.apply(this,args);
        };
    });
    const ed=id=>page.locator(`[data-ed="${id}"]`);
    const ready=()=>page.locator("#notice").waitFor({state:"hidden",timeout:60000});
    const starting=page.waitForEvent("worker");
    await page.goto(url);
    const title=await starting;
    await ready();
    await frame(title);
    await checkRenderer(title,"Title");
    await page.mouse.click(640,384); // Bonus Games
    await frame(title);
    title.on("console",m=>{if(m.type()==="error") console.error("Title worker:",m.text());});
    const opening=page.waitForEvent("worker");
    const editorY=await title.evaluate(()=>self.controls.rows.find(row=>row.label==="Map editor").y);
    await page.mouse.click(640,editorY);
    const editor=await opening;
    await ed("undo").waitFor();
    await page.waitForFunction(()=>{
        const c=document.querySelector(".ed-view canvas");
        const pixels=c.getContext("2d").getImageData(0,0,c.width,c.height).data;
        let filled=0;
        for(let i=3;i<pixels.length;i+=64) if(pixels[i]) filled++;
        return filled>pixels.length/640;
    });
    console.log(await ed("status").innerText(),await ed("title").innerText());
    assert.equal(await ed("edition").count(),0);
    assert.deepEqual(await ed("level").locator("optgroup").evaluateAll(groups=>
        groups.map(g=>[g.label,g.childElementCount])),[["Base",11],["Bonus",6]]);
    const levels=await ed("level").locator("option").allTextContents();
    assert.equal(levels.length,17);
    assert.deepEqual(levels.slice(11),["Gungan battle","Canyon assault","Relay defence",
        "BATTLE512","BATTLE1024","BATTLE2048"]);
    const rules=ed("actions").getByText("Mission rules",{exact:true});
    assert.equal(await ed("status").innerText(),`Base: ${levels[0]}`);
    assert.equal(await rules.isHidden(),true);
    await snapshot("map");
    const waitStatus=text=>page.waitForFunction(expected=>
        document.querySelector('[data-ed="status"]').textContent===expected,text);
    for(const args of [[0,0],[11,1],[0,2]]){
        await ed("level").selectOption("11");
        assert.equal(await ed("save").isDisabled(),true);
        await editor.evaluate(args=>{self.tpmMap.commands.push({op:"open",args});},args);
        await waitStatus("Choose a Base or Bonus map.");
        await ed("level").selectOption("0");
    }
    const sceneReady=()=>page.waitForFunction(()=>{
        const scene=document.querySelector(".ed-scene");
        if (!scene || scene.hidden) return false;
        const c=document.createElement("canvas"), ctx=c.getContext("2d");
        ctx.drawImage(scene,0,0,300,150);
        if (new Set(new Uint32Array(ctx.getImageData(0,0,300,150).data.buffer)).size<=100) return false;
        const image=c.toDataURL();
        if (image===window.lastScene) return false;
        window.lastScene=image;
        return true;
    });
    if(workerGL)await editor.evaluate(()=>Object.defineProperty(navigator,"gpu",{value:undefined}) && true);
    else if(!fallback)await editor.evaluate(()=>{
        const lost=Object.getOwnPropertyDescriptor(GPUDevice.prototype,"lost");
        const simulated=new Promise(resolve=>self.loseEditorDevice=()=>resolve({reason:"unknown",message:"test loss"}));
        Object.defineProperty(GPUDevice.prototype,"lost",{get(){
            return Promise.race([lost.get.call(this),simulated]);
        }});
    });
    await ed("mode").click();
    await sceneReady();
    await checkRenderer(editor,"3D editor");
    await snapshot("3d");
    // A plane below the whole map must hide models as well as terrain.
    await ed("z").fill("-65536");
    await ed("z").press("Enter");
    await page.waitForFunction(()=>{
        const ctx=document.createElement("canvas").getContext("2d");
        ctx.drawImage(document.querySelector(".ed-scene"),0,0,300,150);
        return new Set(new Uint32Array(ctx.getImageData(0,0,300,150).data.buffer)).size===1;
    },null,{timeout:5000});
    await ed("cut").uncheck();
    await ed("mode").click();
    const x=ed("fields").getByLabel("X",{exact:true});
    const original=Number(await x.inputValue()), edited=original+16;
    const checkX=async expected=>{
        await page.locator('[data-ed="tools"]:enabled').waitFor();
        assert.equal(Number(await x.inputValue()),expected);
    };
    await x.fill(String(edited));
    const dialogue=ed("actions").getByText("Dialogue",{exact:true});
    await dialogue.click();
    assert.equal(await ed("status").innerText(),"Apply or reset the property changes first.");
    assert.equal(await x.inputValue(),String(edited));
    await ed("form").getByText("Apply",{exact:true}).click();
    await checkX(edited);
    assert.equal(await ed("dirty").innerText(),"Unsaved changes");
    await ed("undo").click();
    await checkX(original);
    await ed("redo").click();
    await checkX(edited);
    console.log("Player X: apply, undo, redo",edited,original,edited);
    await dialogue.click();
    const dialog=page.getByRole("dialog",{name:"Dialogue"});
    await page.evaluate(()=>{window.lastSound=null;});
    await dialog.getByText("Play prompt",{exact:true}).click();
    await page.waitForFunction(()=>window.lastSound?.context.state==="running");
    console.log("Preview seconds",await page.evaluate(()=>window.lastSound.buffer.duration));
    await snapshot("dialogue");
    await dialog.getByText("Stop audio",{exact:true}).click();
    await dialog.getByText("Close",{exact:true}).click();
    const play=page.waitForEvent("worker");
    await ed("play").click();
    const worker=await play;
    await ready();
    if (!await worker.evaluate(()=>!!self.gameFrame)) await page.keyboard.press("Space");
    const first=await frame(worker,true);
    await checkRenderer(worker,"Playtest");
    console.log("Playtest",first);
    await snapshot("play");
    assert.equal(first.x,edited);
    await page.keyboard.press("Escape");
    await frame(worker);
    await snapshot("pause");
    const closed=worker.waitForEvent("close");
    await page.mouse.click(640,459); // End playtest
    await closed;
    await checkX(edited);
    assert.equal(await ed("dirty").innerText(),"Saved in this browser");
    await snapshot("return");
    await ed("undo").click();
    await checkX(original);
    await ed("mode").click();
    await ed("in").click();
    await sceneReady();
    await snapshot("after-undo");
    console.log("Passed: overhead and 3D, edit history, dialogue preview, playtest and return");
    await ed("redo").click();
    await checkX(edited);
    await ed("mode").click();
    await ed("level").selectOption("11");
    await ed("open").click();
    await waitStatus(`Bonus: ${levels[11]}`);
    assert.equal(await rules.isVisible(),true);
    await ed("save").click();
    await waitStatus("Copy saved in this browser.");
    const keys=await page.evaluate(()=>new Promise((resolve,reject)=>{
        const req=indexedDB.open("tpm-map-editor");
        req.onerror=()=>reject(req.error);
        req.onsuccess=()=>{
            const db=req.result,read=db.transaction("levels").objectStore("levels").getAllKeys();
            read.onsuccess=()=>resolve(read.result);
            read.onerror=()=>reject(read.error);
            db.close();
        };
    }));
    assert.deepEqual(keys.map(k=>k.split("/").slice(0,2).join("/")).sort(),
        ["base/FEDSHIP","expanded/BATTLE"]);
    await ed("level").selectOption("0");
    await ed("open").click();
    await waitStatus(`Base: ${levels[0]}`);
    await checkX(edited);
    assert.equal(await rules.isHidden(),true);
    {
        await x.fill(String(edited+5));
        await ed("form").getByText("Apply",{exact:true}).click();
        await checkX(edited+5);
        await ed("mode").click();
        await sceneReady();
        const loseGL=canvas=>{
            const gl=canvas.getContext("webgl2") || canvas.getContext("webgl");
            gl.getExtension("WEBGL_lose_context").loseContext();
        };
        if(fallback)await page.locator(".ed-scene").evaluate(loseGL);
        else if(workerGL)await editor.evaluate(loseGL,await editor.evaluateHandle(()=>self.tpmMap.canvas));
        else await editor.evaluate(()=>self.loseEditorDevice());
        await page.locator(".ed-scene").waitFor({state:"hidden",timeout:5000});
        await checkX(edited+5);
        assert.equal(await ed("dirty").innerText(),"Unsaved changes");
        assert.match(await ed("status").innerText(),/3D stopped.*reopen/i);
        await ed("undo").click();
        await checkX(edited);
    }
    await ed("exit").click();
    await frame(title);
    await snapshot("menu");
    const menu=await page.screenshot();
    await page.keyboard.press("Escape");
    for(let i=0;i<6 && menu.equals(await page.screenshot());i++) await frame(title);
    await snapshot("title");
    assert.ok(!menu.equals(await page.screenshot()),"Title stopped rendering after editor exit");
    assert.deepEqual(errors,[]);
} catch (error) {
    await snapshot("failure");
    throw error;
} finally {
    await browser?.close();
    server?.kill();
}
