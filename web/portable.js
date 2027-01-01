// Included by portable.py in both the page and its dedicated worker.
(() => {
    "use strict";
    const block = 1024 * 1024;
    if (typeof document === "undefined") {
        const binary = atob(self.tpmWasm);
        const wasmBinary = new Uint8Array(binary.length);
        for (let i = 0; i < binary.length; ++i) wasmBinary[i] = binary.charCodeAt(i);
        self.tpmModuleOptions = {wasmBinary};
        delete self.tpmWasm;
        const reader = new FileReaderSync();
        self.tpmReadFile = ([, file], start, end) => {
            const length = end - start + 1;
            if (start < 0 || length < 1 || length > block) throw Error("Invalid game file range.");
            const bytes = reader.readAsArrayBuffer(file.slice(start, end + 1));
            if (bytes.byteLength !== length) throw Error("Could not read the selected game data.");
            return new Uint8Array(bytes);
        };
        return;
    }

    const {required, optional, checks, fixed, release3} = __TPM_INVENTORY__;
    const allowed = new Set([...required, ...optional]);

    // Match records.check_browser_record. Keep just one input block and the
    // ordered digests in memory, including when checking a long music bank.
    async function matches(blob, size, expected) {
        if (blob.size !== size) return false;
        const parts = new Uint8Array(32 * Math.ceil(size / block));
        for (let i = 0; i < size; i += block) {
            const bytes = await blob.slice(i, i + block).arrayBuffer();
            if (bytes.byteLength !== Math.min(block, size - i)) return false;
            const hash = await crypto.subtle.digest("SHA-256", bytes);
            parts.set(new Uint8Array(hash), 32 * (i / block));
        }
        const hash = await crypto.subtle.digest("SHA-256", parts);
        return Array.from(new Uint8Array(hash), b => b.toString(16).padStart(2, "0")).join("") === expected;
    }

    // Keep in sync with portable.py's check_movie and native/movies.h.
    async function checkMovie(movie) {
        const header = new DataView(await movie.slice(0, 20).arrayBuffer());
        const [w, h, frames, audio] = [4, 8, 12, 16].map(i => header.getUint32(i, true));
        if (header.getUint32(0) !== 0x464d5631 || !w || w > 320 || w % 4 || !h || h > 400
            || !frames || frames > 4000 || !audio || audio > 48 * block || audio % 4
            || Math.abs(Math.ceil(frames * 1000 / 15) - Math.ceil(audio * 1000 / 176400)) > 3000
            || movie.size !== 20 + w * h * 3 * frames + audio) throw Error("Invalid FMV1 movie");
    }

    async function index(file) {
        const prefix = new DataView(await file.slice(0, 8).arrayBuffer());
        if (prefix.getUint32(0) !== 0x54504d31) throw Error("Expected TPM1");
        const length = prefix.getUint32(4, true);
        if (!length || length > block) throw Error("Invalid game file index");
        let offset = 8 + length;
        const entries = JSON.parse(new TextDecoder("utf-8", {fatal:true}).decode(
            await file.slice(8, offset).arrayBuffer()));
        if (!Array.isArray(entries)) throw Error("Invalid game file index");
        // Previous exports contain the old disc tables and a much longer index.
        if (entries.some(entry => Array.isArray(entry) && entry[0] === "refs/EU.DAT")) return null;
        if (entries.length > allowed.size) throw Error("Invalid game file index");
        const manifest = Object.create(null);
        for (const entry of entries) {
            if (!Array.isArray(entry) || entry.length !== 2) throw Error("Invalid game file entry");
            const [path, size] = entry;
            if (!allowed.has(path) || Object.hasOwn(manifest, path)
                || !Number.isSafeInteger(size) || size < 1 || size > 0x7fffffff
                || offset + size > file.size) throw Error("Invalid game file entry");
            // The offset also distinguishes the worker's stringified cache keys.
            manifest[path] = [[offset, file.slice(offset, offset + size)], size];
            offset += size;
        }
        const earlier = fixed.every(path=>!manifest[path]);
        if (offset !== file.size || required.some(path => !manifest[path] && !(earlier && fixed.includes(path))))
            throw Error("Incomplete game data");
        for (const path of optional) {
            if (manifest[path]) await checkMovie(manifest[path][0][1]);
        }
        for (const [path, check] of Object.entries(checks)) {
            const blob = manifest[path][0][1];
            if (await matches(blob, ...check)) {
                if (earlier && path==="refs/world.tpr") throw Error("Missing Lost mission scripts");
                continue;
            }
            // Earlier packs retain the supplied levels, with or without loading pictures.
            if (path !== "refs/world.tpr") return null;
            if (await matches(blob, ...release3)) continue;
            if (await matches(blob, 20420724,
                "c578e6872b918854f2857d4e0e978e3ef9da885fb2b36d2e2864137f936c1caa")) continue;
            if (!await matches(blob, 16330044,
                "acc7fa5843a43e082b832796e359bbaf1a5560fbab468c604627236e1b828cf1")) return null;
        }
        return manifest;
    }

    const source = document.getElementById("worker-source");
    const url = URL.createObjectURL(new Blob([JSON.parse(source.textContent)], {type:"text/javascript"}));
    source.remove();
    self.tpmPortable = {
        worker: () => new Worker(url),
        files(notice) {
            const message = notice.querySelector("p");
            const input = document.createElement("input");
            input.type = "file";
            input.setAttribute("aria-label", "Choose game data");
            message.textContent = "Choose your .tpm game data file. It stays on this device.";
            notice.append(input);
            return new Promise(resolve => {
                input.onchange = async () => {
                    const file = input.files[0];
                    if (!file) return;
                    input.disabled = true;
                    try {
                        const manifest = await index(file);
                        if (manifest) {
                            input.remove();
                            resolve(manifest);
                            return;
                        }
                        message.textContent = "This file doesn’t match this player. Export your game data again, then choose the new .tpm file.";
                    } catch {
                        message.textContent = "Couldn’t read that file. Choose a complete .tpm game data file.";
                    }
                    input.value = "";
                    input.disabled = false;
                };
            });
        }
    };
})();
