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

let yieldPort;
self.waitForGameFrame = (started, original, idle) => new Promise(resolve => {
    if (idle || !self.active) return setTimeout(resolve, original);
    const remaining = 1000/60 - (performance.now() - started);
    if (remaining > 5) return setTimeout(resolve, Math.min(12, Math.ceil(remaining)));
    // Yield a task for input and audio without a nested timer's 4 ms floor.
    yieldPort ??= new MessageChannel();
    yieldPort.port1.onmessage = () => { yieldPort.port1.onmessage = null; resolve(); };
    yieldPort.port2.postMessage(0);
});

function finish(code, error) {
    if (finished) return;
    finished = true;
    self.stopStreams?.();
    if (error) console.error(error);
    postMessage({type:"exit", code, error:error?.message || (code === 1 && lastError)});
}

// Pages serves individual 1 MiB parts. The loopback server supports ranges
// and the offline player reads slices. Keep the same bounded cache for all.
function mount(FS, manifest) {
    const chunks = new Map(), block = 1024 * 1024;
    let used = 0;
    const streams = [];
    let level, networkAudio = false;
    function remember(key, bytes) {
        if (chunks.has(key)) return;
        chunks.set(key, bytes);
        used += bytes.length;
        while (used > 32 * block) {
            const oldest = chunks.keys().next().value;
            used -= chunks.get(oldest).length;
            chunks.delete(oldest);
        }
    }
    // Cache Storage cannot be cancelled. Ignore late results and let the
    // consumer proceed with the network or its next job.
    async function bounded(operation) {
        let timer;
        try {
            return await Promise.race([operation, new Promise((_,reject) => {
                timer = setTimeout(() => reject(new Error("Audio cache timeout")),1500);
            })]);
        } finally { clearTimeout(timer); }
    }
    async function validPart(bytes,length,hash) {
        if (bytes.length !== length) return false;
        if (!hash) return true;
        const digest = await self.crypto.subtle.digest("SHA-256",bytes);
        return Array.from(new Uint8Array(digest),b=>b.toString(16).padStart(2,"0")).join("") === hash;
    }
    // Only immutable Pages parts enter persistent storage. Each of two
    // consumers waits for its write, bounding temporary copies on phones.
    async function warm(state, job) {
        const {key, address, length, range} = job;
        const {signal} = state.controller;
        let cache;
        const hash = !range && /\/([a-f0-9]{64})\.dat$/.exec(address)?.[1];
        let reload = false;
        if (hash) try {
            cache = await bounded(self.caches.open("tpm-audio-1"));
            const hit = await bounded(cache.match(address));
            if (hit) {
                const bytes = new Uint8Array(await bounded(hit.arrayBuffer()));
                if (hit.ok && await validPart(bytes,length,hash)) {
                    if (!signal.aborted) remember(key, bytes);
                    return;
                }
                reload = true;
                await bounded(cache.delete(address));
            }
        } catch {} // insecure context, private browsing or storage denied
        for (let i = 0; i < 2; i++) {
            if (signal.aborted || job.deferred || chunks.has(key)) return;
            if (job.priority >= 2) {
                if (!self.active) { job.deferred = true; return; }
                if (!state.remaining || self.navigator?.connection?.saveData) return;
                state.remaining--;
            }
            let bytes;
            const request = new AbortController();
            const cancel = () => request.abort();
            job.cancel = cancel;
            signal.addEventListener("abort", cancel);
            const timeout = setTimeout(cancel, 12000);
            try {
                const response = await fetch(address, {signal:request.signal,
                    cache:reload || i ? "reload" : "default",
                    priority:job.priority < 2 ? "high" : "low",
                    headers:range ? {Range:range} : {}});
                if (response.status !== (range ? 206 : 200)) continue;
                bytes = new Uint8Array(await response.arrayBuffer());
                if (!await validPart(bytes,length,hash)) continue;
            } catch { continue; }
            finally {
                job.cancel = null;
                clearTimeout(timeout);
                signal.removeEventListener("abort", cancel);
            }
            if (signal.aborted || job.deferred) return;
            remember(key, bytes);
            if (cache) try {
                await bounded(cache.put(address, new Response(bytes)));
                const keys = await bounded(cache.keys());
                await bounded(Promise.all(keys.slice(0, -64).map(old=>cache.delete(old))));
            } catch {} // quota failure cannot affect playback
            return;
        }
        if (!job.deferred && job.priority < 2) state.failed.add(key);
    }
    async function consume(state) {
        state.busy++;
        while (level === state && state.queue.size) {
            let job;
            for (const item of state.queue.values()) {
                if (!self.active && item.priority >= 2) continue;
                if (!job || item.priority < job.priority) job = item;
            }
            if (!job) break;
            state.queue.delete(job.key);
            state.pending.set(job.key,job);
            if (!chunks.has(job.key)) await warm(state, job);
            state.pending.delete(job.key);
            if (job.deferred && level === state) {
                job.deferred = false;
                state.queue.set(job.key,job);
                continue;
            }
            job.resolve?.(level === state && chunks.has(job.key));
        }
        state.busy--;
    }
    function dispatch(job) {
        // Give a spoken line a slot immediately even on a congested link.
        if (job.priority === 0 && level.busy === 2 && level.queue.has(job.key)) {
            const slower = [...level.pending.values()].filter(item => item.priority && item.cancel);
            const last = slower.sort((a,b) => b.priority-a.priority)[0];
            if (last) {
                last.deferred = true;
                last.cancel();
            }
        }
        drain();
    }
    function drain() {
        while (level.busy < 2 && level.queue.size) {
            if (!self.active && ![...level.queue.values()].some(job=>job.priority<2)) break;
            consume(level);
        }
    }
    self.focusStreams = () => {
        if (!level) return;
        if (self.active) return drain();
        for (const job of level.pending.values()) if (job.priority >= 2 && job.cancel) {
            job.deferred = true;
            job.cancel();
        }
    };
    // 0/1: current speech/music; 2: upcoming lines; 3/4: later music.
    function requestPart(source, start, priority) {
        const {url, path, size} = source;
        const key = path + ":" + start;
        if (chunks.has(key)) return true;
        if (!level || level.failed.has(key)) return false;
        const existing = level.pending.get(key) || level.queue.get(key);
        if (existing) {
            if (priority < existing.priority) {
                existing.priority = priority;
                dispatch(existing);
            }
            return existing.done;
        }
        if (priority >= 2 && (self.navigator?.connection?.saveData ||
            level.hints.has(key) || level.hints.size >= 16)) return;
        if (priority >= 2) level.hints.add(key);
        const length = Math.min(block,size-start);
        const parts = Array.isArray(url);
        const address = new URL(parts ? url[start/block] : url, self.location.href).href;
        const range = parts ? null : `bytes=${start}-${start+length-1}`;
        const job = {key,address,length,range,priority};
        if (self.strictAudio) job.done = new Promise(resolve => {job.resolve = resolve;});
        level.queue.set(key,job);
        dispatch(job);
        return job.done;
    }
    self.waitStream = (stereo,pos) => requestPart(streams[stereo],pos-pos%block,stereo);
    self.streamFailed = (stereo,pos) =>
        level?.failed.has(streams[stereo].path + ":" + (pos-pos%block));
    self.stopStreams = () => {
        level?.controller.abort();
        if (level) for (const jobs of [level.queue,level.pending])
            for (const job of jobs.values()) job.resolve?.(false);
        level = null;
    };
    self.beginStreams = (args = []) => {
        self.stopStreams();
        // Automated captures yield via Asyncify on a miss. The standalone
        // editor has no play phase; portable reads local slices.
        networkAudio = !self.tpmReadFile && !args.includes("--editor") && !args.includes("--test-editor");
        self.strictAudio = networkAudio && args.some(arg =>
            /^--(test-|tour|benchmark|route|capture|fight|walk|require-defeat|record)/.test(arg));
        if (!streams.length || !networkAudio) return;
        level = {controller:new AbortController(), queue:new Map(), pending:new Map(),
            busy:0, remaining:16, hints:new Set(), failed:new Set()};
        // First music, first line and first transition on recorded campaign
        // routes. Start during save loading, before Wasm reads the level.
        const openings = {
            FEDSHIP:[102,27,89], SWAMP:[105,1275,106], GUNGA:[121,1239,122],
            GARDEN:[118,545,99], ESPA:[96,22,12], RACE:[138,828,21],
            BIGCITY:[0,838,83], QUEEN:[134,559,116], ASSAULT:[104,2274,103],
            MAUL:[21,1357,129], FINAL:[145,2274,153]
        };
        if (args.includes("--title")) self.hintStream(1,145,false);
        const opening = openings[args.find(name => Object.hasOwn(openings,name))];
        if (opening) {
            self.hintStream(0,opening[1],false);
            self.hintStream(1,opening[0],false);
            self.hintStream(1,opening[2],false);
        }
    };
    self.hintStream = (stereo, id, playing) => {
        const source = streams[stereo];
        if (!level || !source || id < 0 || id >= source.table.getUint32(8,true)) return;
        const {path, table} = source;
        const offset = table.getUint32(16 + id*12,true);
        const plane = table.getUint32(20 + id*12,true) / (1+stereo);
        // Both channel starts first; look farther ahead once selected.
        for (let n = 0; n < (playing ? plane+block : 1); n += block) {
            for (let ch = 0; ch <= stereo; ch++) {
                const first = offset + ch*plane;
                const part = Math.floor(first/block) + n/block;
                const start = part*block, key = path + ":" + start;
                if (start >= first + plane) continue;
                if (playing) level.failed.delete(key);
                requestPart(source,start,playing && !n ? stereo : !stereo ? 2 : playing ? 3 : 4);
            }
        }
    };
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
        if (bytes) {
            chunks.delete(key);
            chunks.set(key, bytes);
        }
        else {
            const end = Math.min(start + block, size) - 1;
            bytes = self.tpmReadFile ? self.tpmReadFile(url, start, end) : download(url, start, end);
            if (bytes?.byteLength !== end - start + 1)
                throw new Error(`Could not load ${path}. Reload the game to try again.`);
            remember(key, bytes);
        }
        return bytes;
    }
    for (const dir of ["refs","modding/built","modding/extracted","modding/movies",
                        "native/build","native/routes","PhantomMenaceNative"]) FS.mkdirTree("/" + dir);
    self.movies = [];
    for (const [path, [url, size, index]] of Object.entries(manifest)) {
        const movie = /^modding\/movies\/movie(0[0-9]|1[01])\.mp4$/.exec(path);
        if (movie) {
            self.movies[Number(movie[1])] = new URL(url, self.location.href).href;
            continue;
        }
        const directory = index && Uint8Array.from(atob(index), c => c.charCodeAt(0));
        const stereo = Number(path === "refs/music.tpa");
        const audio = stereo || path === "refs/speech.tpa";
        if (directory) streams[stereo] = {path, url, size, table:new DataView(directory.buffer)};
        const stream_ops = {read(stream, out, offset, length, pos) {
            if (directory && pos < directory.length) {
                const bytes = directory.subarray(pos, pos + length);
                out.set(bytes, offset);
                return bytes.length;
            }
            const count = Math.max(0, Math.min(length, size - pos));
            let n = 0;
            while (n < count) {
                const at = (pos + n) % block;
                const start = pos + n - at, key = path + ":" + start;
                // Never enter download() on a live audio miss. A short read
                // tells the mixer to try the next block on its normal clock.
                if (audio && networkAudio && !chunks.has(key)) {
                    if (directory) requestPart(streams[stereo],start,stereo);
                    break;
                }
                const chunk = get(path, url, start, size);
                const take = Math.min(count - n, chunk.length - at);
                out.set(chunk.subarray(at, at + take), offset + n);
                n += take;
            }
            return n;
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
    self.beginStreams(args);
    await readSlot(module.FS);
    module.callMain(args);
}
let padEdges = 0;
self.takePadEdges = () => {
    const edges = padEdges;
    padEdges = 0;
    return edges;
};
function padButtons(state) {
    if (!state) return 0;
    let bits = state[0] | (state[1]>30 ? 65536 : 0) | (state[2]>30 ? 131072 : 0);
    if (!(bits&12)) bits |= state[3]<-9216 ? 4 : state[3]>9216 ? 8 : 0;
    if (!(bits&3)) bits |= state[4]<-9216 ? 2 : state[4]>9216 ? 1 : 0;
    return bits;
}
function clearKeys() {
    padEdges = 0;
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
        self.focusStreams?.();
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
    case "pad":
        if (!self.active) break;
        if (!data.state) padEdges = 0;
        else padEdges |= padButtons(data.state) & ~padButtons(self.padState);
        self.padState = data.state;
        break;
    case "movieEnd": if (data.serial === self.movieSerial) self.movieResult = data.result; break;
    case "answer": clearKeys(); answering?.(data.value); answering = null; break;
    case "restored": self.child.ready = true; break;
    case "returned": clearKeys(); self.child.exit = data.code; break;
    }
};
self.addEventListener("unhandledrejection", e => finish(1,e.reason));
