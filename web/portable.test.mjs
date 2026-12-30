// node web/portable.test.mjs [playwright-core module]
// Only the exporter, allowlist and page template are copied into the fixture.
import assert from "node:assert/strict";
import {execFileSync} from "node:child_process";
import {createHash} from "node:crypto";
import {copyFile, mkdir, mkdtemp, readFile, rm, writeFile} from "node:fs/promises";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";

const {chromium} = await import(process.argv[2] || "playwright-core");
const dir = await mkdtemp(join(tmpdir(), "portable-"));
const root = join(dir, "fixture");
const run = (...args) => execFileSync("python3", ["-IB", "web/portable.py", ...args],
    {cwd:root, stdio:"pipe"});
let browser;
try {
    const build = join(root, "native/build/web");
    for (const folder of ["web","native/build/web/pack","disc","modding/extracted","modding/movies"])
        await mkdir(join(root, folder), {recursive:true});
    for (const name of ["portable.py","portable.js","serve.py","index.html","records.py"])
        await copyFile(new URL(name, import.meta.url), join(root,"web",name));
    await writeFile(join(root,"web/level_names.py"),
        `CAMPAIGN=["FEDSHIP"]\nCUSTOM=BATTLE_VARIANTS=[]\n`);
    const template = await readFile(join(root,"web/index.html"), "utf8");
    for (const [,name] of template.matchAll(/(?:href|src)="([\w.-]+\.(?:css|js))"/g))
        await writeFile(join(root,"web",name), name.endsWith(".css") ? "body{color:red}" : 'void "</script>";');
    await writeFile(join(root,"web/main.js"), `
        tpmPortable.files(document.querySelector("#notice")).then(manifest => {
            const worker = tpmPortable.worker();
            worker.onmessage = e => window.result = e.data;
            worker.postMessage(manifest);
        });`);
    await writeFile(join(root,"web/gpu.js"), 'const marker = "</script>";');
    await writeFile(join(root,"web/worker.js"), `importScripts("gpu.js", "game.js");
        self.onmessage = ({data}) => {
            const [disc] = data["refs/EU.DAT"];
            const [level] = data["modding/extracted/FEDSHIP.LVL"];
            let bounded = false;
            try { tpmReadFile(level, 0, 1048576); } catch { bounded = true; }
            postMessage([marker, valid(), bounded, String(disc) !== String(level),
                ...tpmReadFile(disc,0,0), ...tpmReadFile(level,1048576,1048577)]);
        };`);
    let receipt = "";
    for (const [name, bytes] of [
        ["game.js", "function valid(){return WebAssembly.validate(self.tpmModuleOptions.wasmBinary)}"],
        ["game.wasm", Buffer.from("0061736d01000000","hex")]
    ]) {
        const path = "native/build/web/" + name;
        await writeFile(join(root,path), bytes);
        receipt += createHash("sha256").update(bytes).digest("hex") + "  " + path + "\n";
    }
    await writeFile(join(root,"native/build/web/program.sha256"), receipt);
    const html = join(dir,"player.html"), pack = join(dir,"private.tpm");
    const records = ["EU.DAT","FILE.000","FILE.001","FILE.002"].map((name,i) => [name,Buffer.from([65+i])]);
    const hashes = Object.fromEntries(records.map(([name,record]) =>
        [name,createHash("sha256").update(record).digest("hex")]));
    const recordPath = join(root,"web/records.py");
    await writeFile(recordPath, await readFile(recordPath,"utf8")+`\nRECORDS=${JSON.stringify(hashes)}\n`);
    run("program", html); // Works with no game data present.
    await writeFile(join(root,"disc/SLES_020.34"), "excluded");
    await writeFile(join(build,"pack/private.MIS"), "excluded");
    for (const [name,record] of records) await writeFile(join(build,name),record);
    for (const name of ["ETITLE.VRM","FRONT.VRM","TPAGE1.BTP","FEDSHIP.VRM","FEDSHIP.VRJ"])
        await writeFile(join(root,"modding/extracted",name), "art");
    await writeFile(join(build,"pack/FEDSHIP.MIS"), "excluded campaign script");
    await writeFile(join(build,"pack/FEDSHIP.LVL"), "excluded campaign overlay");
    await writeFile(join(build,"pack/unused.unit"), "excluded");
    await writeFile(join(root,"modding/extracted/FEDSHIP.LVL"), Buffer.alloc(1048578, 42));
    await writeFile(join(root,"modding/movies/movie00.fmv"), "optional");
    assert.throws(() => run("data", "bad.tpm"), /outside the repository/);
    run("data", pack);
    assert.throws(() => run("data", pack), /File exists/);
    const bytes = await readFile(pack);
    assert(!bytes.includes("optional") && !bytes.includes("excluded"));
    run("data", join(dir,"movies.tpm"), "--movies");
    assert((await readFile(join(dir,"movies.tpm"))).includes("optional"));

    browser = await chromium.launch();
    const page = await browser.newPage({viewport:{width:390,height:844}, isMobile:true, offline:true});
    const errors = [];
    page.on("pageerror", e => errors.push(e.message));
    page.on("console", m => { if (m.type() === "error") errors.push(m.text()); });
    page.on("request", r => { if (/^https?:/.test(r.url())) errors.push(r.url()); });
    await page.goto(pathToFileURL(html).href);
    assert.deepEqual(errors, []);
    const picker = page.locator('input[type="file"]');
    await picker.setInputFiles({name:"short.tpm",mimeType:"application/octet-stream",buffer:bytes.subarray(0,200)});
    await page.getByText(/complete .tpm/).waitFor();
    const old = Buffer.from(bytes);
    const start = 8 + old.readUInt32LE(4);
    let offset = start;
    for (const [name,size] of JSON.parse(old.subarray(8,start))) {
        if (name === "refs/EU.DAT") break;
        offset += size;
    }
    assert.equal(old[offset], 65);
    old[offset] = 0;
    await picker.setInputFiles({name:"old.tpm",mimeType:"application/octet-stream",buffer:old});
    await page.getByText(/Export your game data again/).waitFor();
    assert.equal(page.workers().length, 0);
    assert(await picker.isEnabled());
    await picker.setInputFiles(pack);
    await page.waitForFunction(() => window.result);
    assert.deepEqual(await page.evaluate(() => window.result), ["</script>",true,true,true,65,42,42]);
    assert.deepEqual(errors, []);
    console.log("Offline program, private pack, retry, worker Wasm and bounded reads passed.");
} finally {
    await browser?.close();
    await rm(dir, {recursive:true, force:true});
}
