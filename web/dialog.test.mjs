// node web/dialog.test.mjs — exercise the page's own polling and dialog handlers.
import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import vm from "node:vm";

const source = readFileSync(new URL("main.js", import.meta.url), "utf8");
const messages = [], pad = {mapping:"standard"};
const noop = () => {};
let focused;
const form = {replaceChildren(...buttons) { this.elements = buttons; }};
const dialog = {
    querySelector: s => s==="form" ? form : s==="button:focus" ? focused : {},
    showModal() { this.open=true; form.elements.find(b=>b.autofocus).focus(); },
    close() { this.open=false; this.onclose(); }
};
const document = {
    currentScript:{}, addEventListener:noop, hasFocus:()=>true,
    querySelector: s => s==="dialog" ? dialog : {addEventListener:noop},
    createElement: () => ({
        focus() { focused=this; },
        click() { dialog.returnValue=this.value; dialog.close(); }
    })
};
const page = vm.createContext({
    document, window:{addEventListener:noop}, navigator:{getGamepads:()=>[pad]},
    requestAnimationFrame:noop, createTouchControls:()=>({cancel:noop,playing:()=>true}),
    level:{active:true,painted:true,worker:{postMessage:m=>messages.push(m)}}
});
vm.runInContext(source.slice(0,source.indexOf("start().catch"))+"current=level;",page);
function tick(key=-1, x=0) {
    pad.buttons=Array.from({length:16},(_,i)=>({pressed:i===key}));
    pad.axes=[x,0,0,0];
    page.pollPad();
}
for (const [flags,key,result] of [[260,0,6],[4,1,7],[5,1,2],[5,0,4],[0,0,1]]) {
    messages.length=0;
    page.ask(page.level,{title:"Test",text:"Continue?",flags});
    tick(0); tick(0);
    assert(dialog.open && !page.level.active);
    tick(); tick(15);
    assert.equal(focused,form.elements.at(-1));
    tick(); tick(-1,-1);
    assert.equal(focused,form.elements[0]);
    tick(); tick(key); tick(key); tick();
    assert(!dialog.open && page.level.active);
    assert.deepEqual(messages.map(m=>m.type),["focus","answer","focus"]);
    assert.equal(messages[1].value,result);
    tick(0);
    assert.equal(messages.at(-1).state[0],4096);
}
