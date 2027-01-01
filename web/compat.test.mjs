// node web/compat.test.mjs [path to Emscripten's acorn/dist/acorn.mjs]
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import vm from "node:vm";
const {parse}=await import(process.argv[2] || "acorn");
const read=name=>readFileSync(new URL(name,import.meta.url),"utf8");
const compat=read("compat.js"),main=read("main.js");
parse(compat,{ecmaVersion:5});
const scripts=Array.from(read("index.html").matchAll(/<script defer src="([^"]+)"/g),m=>m[1]);
assert.equal(scripts[0],"compat.js");
assert.equal(scripts.at(-1),"main.js");

for(const [wasm,hasOwn,ok] of [
    [undefined,true,false],[{validate:()=>false},true,false],
    [WebAssembly,false,false],[WebAssembly,true,true]
]){
    const noop=()=>{},requests=[],starts=[],status={textContent:"Loading"};
    const element={addEventListener:noop,prepend:noop,focus:noop,setAttribute:noop,
        querySelector:name=>name==="p"?status:{}};
    const page=vm.createContext({
        window:{WebAssembly:wasm,addEventListener:noop},URL,navigator:{},
        document:{currentScript:{src:"https://example.org/game/main.js"},hasFocus:()=>true,
            addEventListener:noop,querySelector:q=>q==="#notice p"?status:element,
            createElement:()=>({...element})},
        fetch:async url=>{requests.push(url.pathname);return {ok:true,json:async()=>({})};},
        Worker:class {
            constructor(url){requests.push(url.pathname);}
            postMessage(msg){if(msg.type==="start")starts.push([...msg.args]);}
        },
        createTPMEditor:()=>({}),createTouchControls:()=>({show:noop}),
        createTPMDisplay:w=>({attach:(canvas,replace,msg)=>w.postMessage(msg)})
    });
    if(!hasOwn)vm.runInContext("delete Object.hasOwn",page);
    vm.runInContext(compat,page);
    assert.equal(page.window.tpmCompatible,ok);
    if(!ok)assert.match(status.textContent,/Update your browser/);
    vm.runInContext(main,page);
    await new Promise(setImmediate);
    if(ok)page.launch(["--editor"]);
    assert.deepEqual(requests,ok?["/game/assets","/game/worker.js","/game/worker.js"]:[]);
    assert.deepEqual(starts,ok?[["--title","--original"],["--editor"]]:[]);
    if(!ok)assert.match(status.textContent,/Update your browser/);
}
