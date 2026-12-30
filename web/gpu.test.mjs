// node web/gpu.test.mjs [absolute path to playwright-core/index.mjs]
// The page and classic worker are intercepted locally; no game or service needed.
import {readFile} from "node:fs/promises";
const {chromium} = await import(process.argv[2] || "playwright-core");

async function run() {
    const backend = new URL(location.href).searchParams.get("backend");
    const canvas = new OffscreenCanvas(16,16);
    let device, gl, gpu;
    if (backend === "WebGPU") {
        importScripts("/gpu.js");
        const request = GPUAdapter.prototype.requestDevice;
        GPUAdapter.prototype.requestDevice = async function(...args) {
            device = await request.apply(this,args);
            device.pushErrorScope("validation");
            return device;
        };
        gpu = await createTPMGPU(canvas);
    } else {
        importScripts("/gl.js");
        const getContext = canvas.getContext.bind(canvas);
        canvas.getContext = (type, ...args) => {
            if (backend === "WebGL 1" && type === "webgl2") return null;
            const context = getContext(type,...args);
            if (context && type.includes("webgl")) gl = context;
            return context;
        };
        gpu = createTPMWebGL(canvas);
        if (!gl || gpu.info.backend !== backend)
            throw Error(`Unexpected context: ${gpu.info.backend}`);
        checkGL("initialization");
    }
    function checkGL(stage) {
        if (!gl) return;
        const error = gl.getError();
        if (error !== gl.NO_ERROR) throw Error(`${stage}: gl.getError() = 0x${error.toString(16)}`);
    }
    const check = new OffscreenCanvas(16,16).getContext("2d", {willReadFrequently: true});
    const heap = new Uint8Array(16384);
    const dp = 512;
    const vertices = new Float32Array(heap.buffer,0,28);
    const white = [255,255,255,255], red = [255,0,0,255], blue = [0,0,255,255];
    const green = [0,255,0,255], black = [0,0,0,255];
    function vertex(i,x,y,color) {
        vertices.set([x,y,0,x+1,y+1,2],i*7);
        heap.set(color,i*28+24);
    }
    vertex(0,-1,-1,red);
    vertex(1,3,-1,red);
    vertex(2,-1,3,red);
    vertex(3,0,0,white);
    let length = 0;
    function packet(op=0, count=3, texture=0) {
        const at = dp + 280*length++;
        const u = new Uint32Array(heap.buffer,at,70);
        const f = new Float32Array(heap.buffer,at,70);
        u.fill(0);
        u.set([op,0,count,4,texture,texture ? 1 : 0,0x26002600,0x29012901,
            0,0,0,0x901,1,0,0,15,0,0,255,0x1e00,0,0,16,16,0,0,-1,0]);
        for (let j=0;j<16;j+=5) f[28+j] = f[44+j] = 1;
        f[63] = 1;
        f[66] = -1;
        f[67] = 1;
        return {u,f};
    }
    function submit() {
        gpu.submit(heap,0,4,dp,length);
        checkGL("submit");
        length = 0;
    }
    async function present() {
        submit();
        gpu.present();
        if (gl) {
            if (!gl.getContextAttributes().preserveDrawingBuffer)
                throw Error("Editor readback needs the presented drawing buffer");
            check.drawImage(canvas,0,0);
            checkGL("present and readback");
            return;
        }
        const error = await device.popErrorScope();
        if (error) throw Error(error.message);
        device.pushErrorScope("validation");
        await device.queue.onSubmittedWorkDone();
        const image = canvas.transferToImageBitmap();
        check.drawImage(image,0,0);
        image.close();
    }
    function expect(label,x,y,rgba) {
        const actual = check.getImageData(x,y,1,1).data;
        if (rgba.some((v,i)=>Math.abs(actual[i]-v)>1))
            throw new Error(`${label}: expected ${rgba}, got ${actual}`);
    }
    packet(1,7);
    const base = packet();
    base.u.set([0x201,1,0x405],8); // GL_LESS, depth write, back culling
    base.f[42] = -0.5;             // negative GL clip depth remains visible
    const behind = packet();
    behind.u[8] = 0x201;
    behind.f.set([0,0,1,1,-1,0],60);
    const rect = packet(1,7);
    rect.u.set([0,0,16,8],24);
    rect.f[62] = 1;
    await present();
    expect("depth / winding",2,1,red);
    expect("GL bottom-left scissor",2,14,blue);

    gpu.upload(heap,1,0,16,16,0);
    packet(2,0,1);
    packet(1,7);
    packet(0,3,1);
    const star = packet(0,1);
    star.u.set([3,1,0],1);
    star.f[67] = 4;
    await present();
    expect("projective copy top",1,1,red);
    expect("projective copy bottom",1,14,blue);
    expect("point size",9,9,white);
    gpu.remove(1);

    heap.set([0,255,0,128],128);
    gpu.upload(heap,2,0,1,1,128);
    packet(1,7);
    const alpha = packet(0,3,2);
    alpha.u.set([0x302,0x303,0x8006],12);
    alpha.u.set([0,0,8,16],20);
    submit();
    heap.set(blue,128);
    gpu.upload(heap,2,0,1,1,128);
    packet(0,3,2).u.set([8,0,8,16],20);
    submit();
    gpu.remove(2);
    await present();
    expect("blend before replacement",1,1,[0,128,0,255]);
    expect("upload before deletion",14,1,blue);

    packet(1,7);
    for (let i=0;i<2;i++) {
        const shadow = packet();
        shadow.u.set([0x202,0,255,0x1e02],16); // GL_EQUAL, GL_INCR
        shadow.f.set([0,1,0,1,-1,0],60);
        shadow.f[68] = -2;
        shadow.f[69] = -2;
        if (i) shadow.f[61] = 0;
    }
    await present();
    expect("fog and stencil",1,1,green);

    heap.fill(0,128,128+16);
    heap.set(blue,144);
    gpu.upload(heap,3,0,2,2,128);
    gpu.upload(heap,3,1,1,1,144);
    packet(1,7);
    const mip = packet(0,3,3);
    mip.u[6] = 0x26012703;
    mip.u.set([0,0,1,1],20);
    const cutoff = packet(0,3,3);
    cutoff.f[66] = 0;
    await present();
    expect("mip selection",0,15,blue);
    expect("discard transparent texel",8,8,black);
    gpu.remove(3);

    // Force a draw-buffer resize. Odd and even records must both address
    // the right matrix, color mask and fog constants after the change.
    packet(1,7);
    for (let i=0;i<32;i++) {
        const tile = packet();
        tile.u.set([i%16,Math.floor(i/16),1,1],20);
        tile.f.set([0,i%2,1,1,-1,1],60);
        tile.f[58] = -1;
    }
    const subtract = packet();
    subtract.u.set([1,1,0x800b,2],12);
    subtract.u.set([0,0,8,2],24);
    subtract.f.set([0,1,0,1,-1,0],60);
    await present();
    expect("reverse subtract and green mask",1,14,blue);
    expect("even tile",8,14,blue);
    expect("odd tile",9,14,[0,255,255,255]);
    if (gl) {
        gpu.dispose();
        checkGL("dispose");
    }
    return gpu.info;
}

const [source, glSource] = await Promise.all(["gpu.js","gl.js"].map(file =>
    readFile(new URL(file,import.meta.url),"utf8")));
async function checkBackends(args,backends) {
    const browser = await chromium.launch({args});
    try {
        await checkWorkers(browser,backends);
    } finally {
        await browser.close();
    }
}
async function checkWorkers(browser,backends) {
    const page = await browser.newPage();
    const errors = [];
    page.on("console", msg => {
        if (["error","warning"].includes(msg.type())) {
            console.error(msg.text());
            if (/validation|invalid|WebGPU device lost/i.test(msg.text())) errors.push(msg.text());
        }
    });
    await page.route("**/*", route => {
        const path = new URL(route.request().url()).pathname;
        if (path === "/") return route.fulfill({contentType:"text/html",body:"<!doctype html>"});
        return route.fulfill({contentType:"text/javascript",body:path === "/gpu.js" ? source : path === "/gl.js" ? glSource :
            `(${run})().then(info=>postMessage({info}),e=>postMessage({error:String(e)}))`});
    });
    await page.goto("https://gpu.invalid/");
    for (const backend of backends) {
        const result = await page.evaluate(name => new Promise(resolve => {
            const worker = new Worker(`/test.js?backend=${encodeURIComponent(name)}`);
            const timer = setTimeout(() => finish({error:"worker timeout"}),15000);
            function finish(data) {
                clearTimeout(timer);
                worker.terminate();
                resolve(data);
            }
            worker.onmessage = e => finish(e.data);
            worker.onerror = e => finish({error:e.message});
        }),backend);
        if (result.error || errors.length)
            throw new Error(`${backend}: ${[result.error,...errors].filter(Boolean).join("\n")}`);
        console.log(`${backend} pixel checks passed`,result.info);
    }
}

// Forcing Vulkan for WebGPU can disable WebGL 2 in headless Chromium.
await checkBackends(["--enable-unsafe-webgpu", "--use-angle=vulkan",
    "--enable-features=Vulkan", "--disable-vulkan-surface", "--use-vulkan=swiftshader",
    "--enable-unsafe-swiftshader"],["WebGPU"]);
await checkBackends(["--use-angle=swiftshader","--enable-unsafe-swiftshader"],["WebGL 2","WebGL 1"]);
