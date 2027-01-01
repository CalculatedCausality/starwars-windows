// node web/worker.test.mjs [playwright-core module]
// Exercise the dedicated worker's synchronous reads without disc files or a server.
import assert from "node:assert/strict";
import {readFile} from "node:fs/promises";
const {chromium} = await import(process.argv[2] || "playwright-core");
const source = await readFile(new URL("worker.js", import.meta.url), "utf8");

function exercise() {
    const files = {};
    const block = 1024 * 1024;
    mount({mkdirTree() {}, create(path) { return files[path] = {}; }}, {
        parts: [["unused", "part"], block + 2],
        local: ["range", block + 2],
        down: [["down"], 2],
        missing: [["missing"], 2],
        short: [["short"], 2],
        wrongStatus: ["whole", 2],
        "refs/game.tpr": [["private"], 2]
    });
    function read(file, pos = 0) {
        const bytes = new Uint8Array(2);
        const {stream_ops} = files["/" + file];
        try {
            const count = stream_ops.read(null, bytes, 0, bytes.length, pos);
            return [count, ...bytes];
        } catch (error) {
            return error.name;
        }
    }
    const results = [read("parts", block), read("parts", block), read("local", block),
        read("down"), read("missing"), read("short"), read("wrongStatus")];
    self.tpmReadFile = () => new Uint8Array([23, 24]);
    postMessage([...results, read("refs/game.tpr")]);
}

const browser = await chromium.launch();
try {
    const context = await browser.newContext();
    const requests = [];
    await context.route("**/*", route => {
        const request = route.request();
        const {pathname} = new URL(request.url());
        if (pathname === "/") return route.fulfill({contentType:"text/html", body:"<!doctype html>"});
        if (pathname.endsWith(".js")) return route.fulfill({contentType:"text/javascript",
            body: pathname === "/worker.js" ? `${source}\n(${exercise})();` : ""});
        const first = !requests.some(([path]) => path === pathname);
        requests.push([pathname, request.headers().range]);
        if (pathname === "/down" || (first && ["/part", "/range"].includes(pathname)))
            return route.abort("failed");
        const range = pathname === "/range";
        return route.fulfill({
            status: range ? 206 : pathname === "/missing" ? 404 : 200,
            headers: range ? {"Content-Range": "bytes 1048576-1048577/1048578"} : {},
            body: Buffer.from(pathname === "/short" ? [1] : [7, 8])
        });
    });
    const page = await context.newPage();
    await page.goto("http://127.0.0.1/");
    const results = await page.evaluate(() => new Promise((resolve, reject) => {
        const worker = new Worker("/worker.js");
        worker.onmessage = event => resolve(event.data);
        worker.onerror = event => reject(new Error(event.message));
    }));
    assert.deepEqual(results, [[2, 7, 8], [2, 7, 8], [2, 7, 8],
        "NetworkError", "Error", "Error", "Error", [2, 23, 24]]);
    const range = "bytes=1048576-1048577";
    assert.deepEqual(requests, [
        ["/part", undefined], ["/part", undefined], ["/range", range], ["/range", range],
        ["/down", undefined], ["/down", undefined], ["/missing", undefined],
        ["/short", undefined], ["/whole", "bytes=0-1"]
    ]);
    console.log("Worker: interrupted part and range, cache, retry limit, validation and offline reads passed");
} finally {
    await browser.close();
}
