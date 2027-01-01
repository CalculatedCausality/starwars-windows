// Test-only loadout. Change Obi-Wan's starting weapon to four energy balls
// in an in-memory copy. Keep actors, scripts, weapon stats and saves intact.
import assert from "node:assert/strict";

export function shockFiles(game,files){
    const [parts,size]=game.manifest["refs/game.tpr"];
    const data=Buffer.concat(parts.map(game.asset));
    assert.equal(data.length,size);
    let i=12;
    while(i<size && data.toString("ascii",i,i+4)!=="PFST")i+=8+data.readUInt32LE(i+4);
    assert(i<size && data.readUInt32LE(i+4)===32 && data.readInt32LE(i+8)===1);
    data.writeInt32LE(6,i+8);
    data.writeInt32LE(4,i+12);
    let a=1,b=0;
    for(const byte of data.subarray(12)){
        a=(a+byte)%65521;
        b=(b+a)%65521;
    }
    data.writeUInt32LE(b*65536+a,8);
    return {...files,"refs/game.tpr":data};
}
