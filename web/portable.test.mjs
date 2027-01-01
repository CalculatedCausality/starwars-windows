// node web/portable.test.mjs [playwright-core module]
// Only the exporter, allowlist and page template are copied into the fixture.
import assert from "node:assert/strict";
import {execFileSync} from "node:child_process";
import {createHash} from "node:crypto";
import {copyFile, mkdir, mkdtemp, open, readFile, rm, writeFile} from "node:fs/promises";
import {tmpdir} from "node:os";
import {join} from "node:path";
import {pathToFileURL} from "node:url";

const {chromium} = await import(process.argv[2] || "playwright-core");
const dir = await mkdtemp(join(tmpdir(), "portable-"));
const root = join(dir, "fixture");
const run = (...args) => execFileSync("python3", ["-IB", "web/portable.py", ...args],
    {cwd:root, stdio:"pipe"});
let browser;
function prefix(entries) {
    const header = Buffer.from(JSON.stringify(entries));
    const bytes = Buffer.from("TPM1\0\0\0\0");
    bytes.writeUInt32LE(header.length, 4);
    return Buffer.concat([bytes, header]);
}

try {
    const build = join(root, "native/build/web");
    for (const folder of ["web","native/build/web/pack","disc","modding/extracted","modding/movies"])
        await mkdir(join(root, folder), {recursive:true});
    for (const name of ["portable.py","portable.js","serve.py","index.html","records.py"])
        await copyFile(new URL(name, import.meta.url), join(root,"web",name));
    await writeFile(join(root,"web/level_names.py"), `CUSTOM=["BATTLE","CANYON","RELAY"]\nFIXED=["RIVERBANK","CHANNEL"]\n`);
    const template = await readFile(join(root,"web/index.html"), "utf8");
    for (const [,name] of template.matchAll(/(?:href|src)="([\w.-]+\.(?:css|js))"/g))
        await writeFile(join(root,"web",name), name.endsWith(".css") ? "body{color:red}" : 'void "</script>";');
    await writeFile(join(root,"web/main.js"), `
        tpmPortable.files(document.querySelector("#notice")).then(manifest => {
            const worker = tpmPortable.worker();
            worker.onmessage = e => document.body.dataset.result = JSON.stringify(e.data);
            worker.postMessage(manifest);
        });`);
    await writeFile(join(root,"web/gpu.js"), 'const marker = "</script>";');
    await writeFile(join(root,"web/worker.js"), `importScripts("gpu.js", "game.js");
        self.onmessage = ({data}) => {
            const [game] = data["refs/game.tpr"];
            const [level] = data["modding/built/RELAY.MIS"];
            let bounded = false;
            try { tpmReadFile(level, 0, 1048576); } catch { bounded = true; }
            postMessage([marker, valid(), bounded, String(game) !== String(level),
                ...tpmReadFile(game,0,0), ...tpmReadFile(level,1048576,1048577), game[0]]);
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
    const records = ["game.tpr","world.tpr","speech.tpa","music.tpa","effects.tpa"]
        .map((name,i) => [name,Buffer.alloc(i === 3 ? 2097153 : 1,65+i)]);
    records[3][1][1048576] = 100; // Distinguish the two complete music blocks.
    const hashes = Object.fromEntries(records.map(([name,record]) =>
        [name,createHash("sha256").update(record).digest("hex")]));
    const checks = Object.fromEntries(records.map(([name,record]) => {
        const parts = createHash("sha256");
        for (let i=0; i<record.length; i+=1048576)
            parts.update(createHash("sha256").update(record.subarray(i,i+1048576)).digest());
        return [name,[record.length,parts.digest("hex")]];
    }));
    const recordPath = join(root,"web/records.py");
    const prior=Buffer.from("release three");
    const previous=[prior.length,createHash("sha256").update(createHash("sha256").update(prior).digest()).digest("hex")];
    await writeFile(recordPath, await readFile(recordPath,"utf8")+
        `\nRELEASE3_BROWSER=${JSON.stringify(previous)}\n`+
        `\nRECORDS=${JSON.stringify(hashes)}\nBROWSER_RECORDS=${JSON.stringify(checks)}\n`);
    run("program", html); // Works with no game data present.
    await writeFile(join(root,"disc/SLES_020.34"), "excluded");
    await writeFile(join(build,"pack/private.MIS"), "excluded");
    for (const [name,record] of records) await writeFile(join(build,name),record);
    await writeFile(join(root,"modding/extracted/FEDSHIP.LVL"), "excluded");
    await writeFile(join(build,"pack/FEDSHIP.MIS"), "excluded campaign script");
    await writeFile(join(build,"pack/FEDSHIP.LVL"), "excluded campaign overlay");
    await writeFile(join(build,"pack/unused.unit"), "excluded");
    // Keep the final two bytes beyond 1 MiB without one oversized mission line.
    const relayText = ("*".repeat(255)+"\n").repeat(4096)+"**";
    for (const name of ["BATTLE","CANYON","RELAY","RIVERBANK","CHANNEL"])
        await writeFile(join(build,`pack/${name}.MIS`), name === "RELAY" ? relayText : "*");
    const clip = Buffer.alloc(48);
    clip.write("FMV1");
    [4,2,1,4].forEach((v,i) => clip.writeUInt32LE(v, 4 + 4*i));
    clip.write("optional",20);
    await writeFile(join(root,"modding/movies/movie00.fmv"), clip);
    assert.throws(() => run("data", "bad.tpm"), /outside the repository/);
    run("data", pack);
    assert.throws(() => run("data", pack), /File exists/);
    const bytes = await readFile(pack);
    assert(!bytes.includes("optional") && !bytes.includes("excluded"));
    const movies = join(dir,"movies.tpm");
    run("data", movies, "--movies");
    assert((await readFile(movies)).includes(clip));
    const entries = JSON.parse(bytes.subarray(8,8 + bytes.readUInt32LE(4)));
    const names = [...records.map(([name]) => "refs/" + name),
        ...["BATTLE","CANYON","RELAY","RIVERBANK","CHANNEL"].map(name => `modding/built/${name}.MIS`)];
    assert.deepEqual(entries.map(([name]) => name).sort(), names.slice().sort());

    browser = await chromium.launch();
    const page = await browser.newPage({viewport:{width:390,height:844}, isMobile:true, offline:true});
    const errors = [];
    page.on("pageerror", e => errors.push(e.message));
    page.on("console", m => { if (m.type() === "error") errors.push(m.text()); });
    page.on("request", r => { if (/^https?:/.test(r.url())) errors.push(r.url()); });
    await page.goto(pathToFileURL(html).href);
    assert.deepEqual(errors, []);
    const picker = page.locator('input[type="file"]');
    async function reject(buffer, prompt = /complete .tpm/) {
        await picker.setInputFiles({name:"bad.tpm",mimeType:"application/octet-stream",buffer});
        await page.waitForFunction(() => {
            const input = document.querySelector('input[type="file"]');
            return input && !input.disabled && !input.value;
        });
        await page.getByText(prompt).waitFor();
        assert.equal(page.workers().length, 0);
        assert(await picker.isEnabled());
    }
    await reject(bytes.subarray(0,200));
    const tiny = names.map(name => [name,1]);
    const payload = Buffer.alloc(names.length,65);
    await reject(Buffer.concat([prefix(tiny),payload,Buffer.of(0)]));
    await reject(Buffer.concat([prefix(tiny.slice(0,-1)),payload.subarray(1)]));
    const again = /Export your game data again/;
    await reject(Buffer.concat([prefix([["refs/EU.DAT",1], ...tiny]),payload,Buffer.of(0)]), again);
    await reject(Buffer.concat([prefix(tiny),Buffer.alloc(names.length)]), again);
    let offset = 8 + bytes.readUInt32LE(4);
    for (const [name,size] of entries) {
        if (name.startsWith("refs/")) {
            for (const i of new Set([0, Math.floor(size/2), size-1])) {
                const changed = Buffer.from(bytes);
                changed[offset+i] ^= 1;
                await reject(changed, again);
            }
        }
        offset += size;
    }
    assert.equal(offset, bytes.length);
    const movie = "modding/movies/movie11.fmv";
    for (const name of ["../escape","modding/built/unused.MIS","modding/extracted/FEDSHIP.LVL",
        "modding/movies/movie12.fmv",movie.toUpperCase(),null,names[1]]) {
        await reject(Buffer.concat([prefix([...tiny,[name,clip.length]]),payload,clip]));
    }
    const relay = names.at(-1);
    for (const bad of [[relay],[relay,1,1],[relay,true],[relay,"1"],[relay,-1],[relay,0],[relay,1.5],[relay,2**31]]) {
        await reject(Buffer.concat([prefix([...tiny.slice(0,-1),bad]),bad[1] === 0 ? payload.subarray(1) : payload]));
    }
    const long = Buffer.alloc(20 + 60*24 + 4);
    clip.copy(long);
    long.writeUInt32LE(60,12);
    for (const bad of [Buffer.of(1), Buffer.alloc(48), clip.subarray(1), clip.subarray(0,47), long])
        await reject(Buffer.concat([prefix([...tiny,[movie,bad.length]]),payload,bad]));

    // Three sparse FMV1 movies put the verified records and worker reads
    // beyond 4 GiB without changing any of the five resources.
    const large = join(dir,"large.tpm");
    const frameCount = 3750, audioSize = 44100000;
    const movieSize = 20 + 320 * 400 * 3 * frameCount + audioSize;
    const movieHeader = Buffer.from(clip.subarray(0,20));
    [320,400,frameCount,audioSize].forEach((v,i) => movieHeader.writeUInt32LE(v, 4+4*i));
    const sizes = [0,1,2].map(i => [`modding/movies/movie0${i}.fmv`,movieSize]).concat(entries);
    const header = prefix(sizes);
    const sparse = await open(large,"wx");
    try {
        await sparse.write(header);
        let pos = header.length;
        for (let i=0; i<3; ++i) {
            await sparse.write(movieHeader,0,movieHeader.length,pos);
            pos += movieSize;
        }
        const data = bytes.subarray(8+bytes.readUInt32LE(4));
        await sparse.write(data,0,data.length,pos);
    } finally {
        await sparse.close();
    }
    const earlier=join(dir,"release-three.tpm");
    const oldEntries=entries.slice(0,-2).map(([name,n])=>[name,name==="refs/world.tpr"?prior.length:n]);
    const data=bytes.subarray(8+bytes.readUInt32LE(4),-2);
    await reject(Buffer.concat([prefix(entries.slice(0,-2)),data]));
    await writeFile(earlier,Buffer.concat([prefix(oldEntries),data.subarray(0,1),prior,data.subarray(2)]));
    for (const file of [pack,movies,large,earlier]) {
        if (file !== pack) await page.reload();
        await picker.setInputFiles(file);
        const result = JSON.parse(await page.locator("body[data-result]").getAttribute("data-result"));
        assert.equal(result.pop() > 2**32, file === large);
        assert.deepEqual(result, ["</script>",true,true,true,65,42,42]);
    }
    assert.deepEqual(errors, []);
    console.log("Offline program, private pack, retry, worker Wasm and bounded reads passed.");
} finally {
    await browser?.close();
    await rm(dir, {recursive:true, force:true});
}
