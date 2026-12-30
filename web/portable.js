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

    async function index(file) {
        const prefix = new DataView(await file.slice(0, 8).arrayBuffer());
        if (prefix.getUint32(0) !== 0x54504d31) throw Error("Expected TPM1");
        const length = prefix.getUint32(4, true);
        if (length > block) throw Error("Invalid game file index");
        let offset = 8 + length;
        const entries = JSON.parse(await file.slice(8, offset).text());
        const manifest = Object.create(null);
        for (const [path, size] of entries) {
            if (typeof path !== "string" ||
                !/^(?:refs\/(?:EU\.DAT|FILE\.00[012])|modding\/(?:built|extracted|movies)\/[A-Za-z0-9_][A-Za-z0-9_.-]*)$/.test(path)
                || Object.hasOwn(manifest, path) || !Number.isSafeInteger(size) || size < 0
                || offset + size > file.size) throw Error("Invalid game file entry");
            // The offset also distinguishes the worker's stringified cache keys.
            manifest[path] = [[offset, file.slice(offset, offset + size)], size];
            offset += size;
        }
        if (offset !== file.size || !manifest["refs/EU.DAT"] || !manifest["refs/FILE.000"]
            || !manifest["refs/FILE.001"] || !manifest["refs/FILE.002"]
            || !manifest["modding/extracted/ETITLE.VRM"] || !manifest["modding/extracted/FEDSHIP.LVL"])
            throw Error("Incomplete game data");
        // Older exports have the same index and table size but lack effect data.
        const [[, tables]] = manifest["refs/EU.DAT"];
        if (tables.size > block) return null;
        const digest = await crypto.subtle.digest("SHA-256", await tables.arrayBuffer());
        const hex = Array.from(new Uint8Array(digest), byte => byte.toString(16).padStart(2, "0")).join("");
        if (hex !== "__EU_SHA256__") return null;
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
