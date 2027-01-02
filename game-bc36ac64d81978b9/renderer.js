// Classic script shared by the host and the dedicated game worker.
"use strict";

async function openTPMRenderer(canvas, replace) {
    if (navigator.gpu) {
        try {
            const gpu = await createTPMGPU(canvas);
            gpu.info.backend = "WebGPU";
            return gpu;
        } catch (error) {
            console.warn("Trying WebGL after WebGPU initialization failed", error);
            // A failed configure() may already have bound the context type.
            if (replace) canvas = replace();
        }
    }
    try {
        return createTPMWebGL(canvas);
    } catch (error) {
        if (!replace) throw error;
        // WebGL 2 can be exposed but fail during shader or framebuffer setup.
        console.warn("Retrying with WebGL 1", error);
        canvas = replace();
        return createTPMWebGL({
            width:canvas.width, height:canvas.height,
            getContext:(name, options) => name === "webgl" ? canvas.getContext(name, options) : null
        });
    }
}

// Keep a separate display for every suspended parent, child and editor.
function createTPMDisplay(worker) {
    let canvas, changed, transferred, device, closed;
    function replace() {
        const fresh = canvas.cloneNode(false);
        const focused = document.activeElement === canvas;
        canvas.replaceWith(fresh);
        canvas = fresh;
        changed(canvas);
        if (focused) canvas.focus({preventScroll:true});
        transferred = false;
        return canvas;
    }
    function attach(view, update, message) {
        canvas = view;
        changed = update;
        if (typeof OffscreenCanvas === "function" && canvas.transferControlToOffscreen) {
            try {
                const surface = canvas.transferControlToOffscreen();
                transferred = true;
                worker.postMessage({...message, canvas:surface}, [surface]);
                return;
            } catch (error) {
                console.warn("Using a page canvas", error);
                replace();
            }
        }
        worker.postMessage(message);
    }
    async function receive({op, port, packets, text, lossPort}) {
        try {
            if (op === "text") {
                const result = rasterTPMText(document.createElement("canvas"), text);
                port.postMessage(result, [result.pixels.buffer]);
            } else if (op === "open") {
                device = await openTPMRenderer(transferred ? replace() : canvas, replace);
                if (closed) return device.dispose?.();
                if (lossPort) device.lost.then(()=>{
                    if (!closed) lossPort.postMessage(null);
                    lossPort.close();
                });
                port.postMessage({info:device.info});
            } else {
                for (const [method, ...args] of packets) device[method](...args);
                if (op === "present") {
                    device.present();
                    port.postMessage({});
                }
            }
        } catch (error) {
            if (!port) throw error;
            port.postMessage({error:error.message || String(error)});
        } finally {
            port?.close();
        }
    }
    return {attach, receive, close() { closed = true; device?.dispose?.(); }};
}

function requestTPMDisplay(message, buffers = []) {
    return new Promise((resolve, reject) => {
        const {port1, port2} = new MessageChannel();
        port1.onmessage = ({data}) => {
            port1.close();
            if (data.error) reject(new Error(data.error));
            else resolve(data);
        };
        postMessage({type:"display", ...message, port:port2}, [...buffers, port2]);
    });
}

async function createTPMRenderer(canvas, watchLoss=false) {
    if (canvas) {
        try { return await openTPMRenderer(canvas); }
        catch (error) { console.warn("Trying the page canvas", error); }
    }
    const channel = watchLoss ? new MessageChannel() : null;
    const lost = channel && new Promise(resolve=>{
        channel.port1.onmessage=()=>{channel.port1.close();resolve();};
    });
    const {info} = await requestTPMDisplay({op:"open",lossPort:channel?.port2},
        channel ? [channel.port2] : []);
    // Copy only the ranges consumed by this call, before C reuses them.
    // Flush long texture loads in batches and wait at each frame boundary.
    let packets = [], buffers = [], bytes = 0;
    function enqueue(packet, data) {
        packets.push(packet);
        if (data) {
            bytes += data.byteLength;
            buffers.push(data.buffer);
        }
        if (bytes >= 8 * 1024 * 1024 || packets.length >= 512) {
            postMessage({type:"display", op:"batch", packets}, buffers);
            packets = []; buffers = []; bytes = 0;
        }
    }
    return {
        info, remote:true, lost,
        upload(heap, id, level, w, h, ptr) {
            // Both renderers reserve offset zero for an empty allocation.
            const data = new Uint8Array(ptr ? 4 + w*h*4 : 0);
            if (ptr) data.set(heap.subarray(ptr, ptr + w*h*4), 4);
            enqueue(["upload", data, id, level, w, h, ptr ? 4 : 0], data);
        },
        remove(id) { enqueue(["remove", id]); },
        submit(heap, vp, n, dp, count) {
            const size = n * 28;
            const data = new Uint8Array(size + count * 280);
            data.set(heap.subarray(vp, vp + size));
            data.set(heap.subarray(dp, dp + count * 280), size);
            enqueue(["submit", data, 0, n, size, count], data);
        },
        present() {
            const ready = requestTPMDisplay({op:"present", packets}, buffers);
            packets = []; buffers = []; bytes = 0;
            return ready;
        }
    };
}

function rasterTPMText(canvas, {cell, height, bold, lines}) {
    canvas.width = cell ? cell * 16 : 1280;
    canvas.height = cell ? cell * 16 : 720;
    const ctx = canvas.getContext("2d", {willReadFrequently:true});
    const advance = [];
    if (cell) {
        ctx.font = (bold ? "bold " : "") + height + "px Arial, sans-serif";
        ctx.fillStyle = "#fff";
        for (let i = 0; i < 256; i++) {
            const s = String.fromCharCode(i);
            ctx.fillText(s, (i%16)*cell, Math.floor(i/16)*cell + height);
            advance.push(Math.round(ctx.measureText(s).width));
        }
    } else {
        ctx.textBaseline = "top";
        for (const [x, y, align, face, color, s] of lines) {
            ctx.textAlign = align === 6 ? "center" : align === 2 ? "right" : "left";
            ctx.font = Math.floor(face/100)+" "+(face%100)+"px "+
                (face%100 === 38 ? "Georgia,serif" : '"Segoe UI",sans-serif');
            ctx.fillStyle = `rgb(${color&255},${(color>>8)&255},${(color>>16)&255})`;
            ctx.fillText(s, x, y);
        }
    }
    return {advance, pixels:ctx.getImageData(0, 0, canvas.width, canvas.height).data};
}

function drawTPMText(text) {
    if (self.tpmGPU && !self.tpmGPU.remote && typeof OffscreenCanvas === "function") {
        try { return rasterTPMText(new OffscreenCanvas(1, 1), text); }
        catch (error) { console.warn("Using page fonts", error); }
    }
    return requestTPMDisplay({op:"text", text});
}
