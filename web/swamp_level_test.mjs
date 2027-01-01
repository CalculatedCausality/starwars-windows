import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {resolve} from "node:path";
import {pathToFileURL} from "node:url";

const [runner,pages,archive]=process.argv.slice(2);
const {loadGame}=await import(pathToFileURL(resolve(runner)));
const game=loadGame(pages,"native/build/web");
const script="modding/built/CHANNEL.MIS";
const files={"refs/world.tpr":readFileSync(archive),[script]:readFileSync(script)};
const {log}=await game.play(["CHANNEL","--test-failure","5"],{
    files,readOnly:true,lines:[],setup(fs){fs.mkdirTree("/native/build");}
});
assert.match(log,/Restart point: Swamp STAP\n/);
assert.match(log,/Live failure: neutral frames, rating and entrance preserved/);
console.log(log.match(/Failure menu:.*/)[0]);
