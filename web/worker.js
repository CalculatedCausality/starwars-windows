/* A game instance has one Wasm heap, one GPU and one virtual filesystem. */
"use strict";
importScripts("gpu.js", "gl.js", "renderer.js", "game.js");

self.active = true;
self.hiddenMs = 0;
self.keys = new Set();
self.touchHeld = new Set();
self.touchTaps = new Set();
self.inputs = [];
self.frames = self.dx = self.dy = 0;
let answering, started, finished, lastError;

function finish(code, error) {
    if (finished) return;
    finished = true;
    if (error) console.error(error);
    postMessage({type:"exit", code, error:error?.message || (code === 1 && lastError)});
}

// Pages serves individual 1 MiB parts. The loopback server supports ranges
// and the offline player reads slices. Keep the same bounded cache for all.
function mount(FS, manifest) {
    const chunks = new Map(), block = 1024 * 1024;
    let used = 0;
    function download(url, start, end) {
        const parts = Array.isArray(url);
        const file = parts ? url[start / block] : url;
        const address = new URL(file, self.location.href).href;
        // A network change can interrupt a synchronous read mid-level.
        // Retry that GET once, keeping the same file and byte range.
        for (let attempt = 0; attempt < 2; attempt++) {
            const req = new XMLHttpRequest();
            req.open("GET", address, false); // Dedicated worker only.
            req.responseType = "arraybuffer";
            if (!parts) req.setRequestHeader("Range", `bytes=${start}-${end}`);
            try {
                req.send();
            } catch (error) {
                if (attempt === 0 && error.name === "NetworkError") continue;
                throw error;
            }
            if (req.status === (parts ? 200 : 206)) return new Uint8Array(req.response);
            return;
        }
    }
    function get(path, url, start, size) {
        const key = path + ":" + start;
        let bytes = chunks.get(key);
        if (bytes) chunks.delete(key);
        else {
            const end = Math.min(start + block, size) - 1;
            bytes = self.tpmReadFile ? self.tpmReadFile(url, start, end) : download(url, start, end);
            if (bytes?.byteLength !== end - start + 1)
                throw new Error(`Could not load ${path}. Reload the game to try again.`);
            used += bytes.length;
            while (used > 32 * block) {
                const oldest = chunks.keys().next().value;
                used -= chunks.get(oldest).length;
                chunks.delete(oldest);
            }
        }
        chunks.set(key, bytes);
        return bytes;
    }
    for (const dir of ["refs","modding/built","modding/extracted","modding/movies",
                        "native/build","native/routes","PhantomMenaceNative"]) FS.mkdirTree("/" + dir);
    self.movies = [];
    for (const [path, [url, size]] of Object.entries(manifest)) {
        const movie = /^modding\/movies\/movie(0[0-9]|1[01])\.mp4$/.exec(path);
        if (movie) {
            self.movies[Number(movie[1])] = new URL(url, self.location.href).href;
            continue;
        }
        const stream_ops = {read(stream, out, offset, length, pos) {
            const count = Math.max(0, Math.min(length, size - pos));
            for (let n = 0; n < count;) {
                const at = (pos + n) % block;
                const chunk = get(path, url, pos + n - at, size);
                const take = Math.min(count - n, chunk.length - at);
                out.set(chunk.subarray(at, at + take), offset + n);
                n += take;
            }
            return count;
        }};
        const node = FS.create("/" + path, 0o444);
        node.usedBytes = size;
        node.stream_ops = {...node.stream_ops, ...stream_ops};
    }
}

// The replay and its optional rating must commit together. Refuse to
// overwrite a newer game saved by another tab since this level was opened.
const slot = "/PhantomMenaceNative/game.sav";
let db, version = 0, previous;
function transaction(next) {
    return new Promise((resolve, reject) => {
        const tx = db.transaction("games", next ? "readwrite" : "readonly");
        const store = tx.objectStore("games");
        const req = store.get("slot");
        tx.onabort = () => reject(tx.error || new Error("Another tab has saved a newer game."));
        req.onsuccess = () => {
            if (!next) return;
            if ((req.result?.version || 0) !== version) return tx.abort();
            store.put(next, "slot");
        };
        tx.oncomplete = () => resolve(next || req.result);
    });
}
function restoreFiles(FS, record) {
    for (const [suffix, data] of [["", record?.replay], [".rating", record?.rating]]) {
        if (data) FS.writeFile(slot + suffix, data);
        else if (FS.analyzePath(slot + suffix).exists) FS.unlink(slot + suffix);
    }
}
async function readSlot(FS) {
    try {
        db = await new Promise((resolve, reject) => {
            const open = indexedDB.open("tpm-campaign", 1);
            let blocked = false;
            open.onupgradeneeded = () => open.result.createObjectStore("games");
            open.onerror = () => reject(open.error);
            open.onblocked = () => {
                blocked = true;
                reject(new Error("Close the other game tab and reload to enable saves."));
            };
            open.onsuccess = () => {
                const connection = open.result;
                if (blocked) return connection.close();
                connection.onversionchange = () => connection.close();
                resolve(connection);
            };
        });
        previous = await transaction();
        version = previous?.version || 0;
        restoreFiles(FS, previous);
    } catch (error) {
        db?.close();
        db = null;
        console.warn("Browser saves unavailable", error);
    }
}
self.storeSlot = async FS => {
    try {
        const replay = FS.readFile(slot);
        const rating = FS.analyzePath(slot + ".rating").exists ? FS.readFile(slot + ".rating") : null;
        previous = await transaction({replay, rating, version:version+1});
        version++;
        return 1;
    } catch (error) {
        console.warn("Save failed", error);
        restoreFiles(FS, previous);
        return 0;
    }
};
self.ask = (text, title, flags) => new Promise(resolve => {
    answering = resolve;
    postMessage({type:"ask", text, title, flags});
});

async function start({canvas, args, manifest}) {
    const gpu = args.includes("--editor") ? null : createTPMRenderer(canvas);
    const [module, device] = await Promise.all([createTPM({
        ...self.tpmModuleOptions,
        noInitialRun:true,
        onExit:code => finish(code),
        onAbort:reason => finish(1, new Error(String(reason || "The game stopped."))),
        print:line => console.log(line),
        printErr:line => { lastError = line; console.error(line); }
    }), gpu]);
    self.tpmGPU = device;
    if (device) postMessage({type:"gpu", info:device.info});
    mount(module.FS, manifest);
    await readSlot(module.FS);
    module.callMain(args);
}
function clearKeys() {
    self.keys.clear();
    self.touchHeld.clear();
    self.touchTaps.clear();
    self.inputs.length = 0;
    self.padState = null;
    self.dx = self.dy = 0;
}
self.onmessage = ({data}) => {
    switch (data.type) {
    case "start":
        if (started) return;
        started = true;
        self.loadingPictures = data.loadingPictures;
        start(data).catch(e => finish(1,e));
        break;
    case "focus":
        if (self.active && !data.active) self.inactiveSince = performance.now();
        if (!self.active && data.active) self.hiddenMs += performance.now() - self.inactiveSince;
        self.active = data.active;
        if (!data.active) {
            clearKeys();
            self.inputs.push([8,0,0]); // WM_KILLFOCUS
            if (data.pause) self.inputs.push([256,27,0],[257,27,0]);
        }
        break;
    case "input": {
        const [msg,key] = data.event;
        if (msg===256 || msg===513 || msg===516 || msg===522 || (msg===512 && (data.dx || data.dy)))
            self.lastTouch=!!data.touch;
        const held = data.touch ? self.touchHeld : self.keys;
        if (msg === 256) {
            held.add(key);
            // Campaign buttons are sampled at 30 Hz. A quick tap can begin
            // and end between two ticks, especially on a slower phone.
            if (data.latch) self.touchTaps.add(key);
        }
        if (msg === 257) held.delete(key);
        if (msg === 512) {
            self.dx += data.dx;
            self.dy += data.dy;
            if (self.inputs.at(-1)?.[0] === msg) self.inputs.pop();
        }
        if (self.inputs.length >= 512) {
            clearKeys();
            self.inputs.push([8,0,0]);
        }
        self.inputs.push(data.event);
        break;
    }
    case "pad": self.padState = data.state; break;
    case "movieEnd": if (data.serial === self.movieSerial) self.movieResult = data.result; break;
    case "answer": clearKeys(); answering?.(data.value); answering = null; break;
    case "restored": self.child.ready = true; break;
    case "returned": clearKeys(); self.child.exit = data.code; break;
    }
};
self.addEventListener("unhandledrejection", e => finish(1,e.reason));
