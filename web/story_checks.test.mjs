import assert from "node:assert/strict";
import test from "node:test";
import {checkReason,checkFailureReason} from "./story_checks.mjs";

test("FEDSHIP rejects copied SWAMP and previously used reasons",()=>{
    const used=new Set(["FEDSHIP: earlier change"]);
    assert.throws(()=>checkReason("FEDSHIP","SWAMP: different change",used),/start the review reason/);
    assert.throws(()=>checkReason("FEDSHIP","FEDSHIP: earlier change",used),/new reason/);
});

test("SWAMP rejects a zeroed failure reason",()=>{
    assert.throws(()=>checkFailureReason(["Failure menu: outcome 12 tick 31 reason 0000"]),/disc label 28/);
});
