import {sha,levelBytes} from "./story_checks.mjs";
import {scenarios,cases,routeText,rows} from "./headless.mjs";
const {route,run,replay,edited,world,expect:assert}=scenarios(process.argv[2]);
const lines=name=>routeText(name).trim().split(/\r?\n/);
const text=a=>a.join("\n")+"\n";
const shift=b=>b.writeInt16LE(b.readInt16LE(44)+1,44);
const events=/^(Control|Mover|Deck|Passage) /;
async function play(name,end,from,ids,probes,{edit,record=false,input,extra=[]}={}) {
    const trace=[`TPM_MOVER_TRACE=${from}:${end||10000}:${ids}`,`TPM_SURFACE_TRACE=${probes}`];
    const args=["--original",...extra];
    if(edit) args.push("--play-edited");
    const files=name==="GUNGA"?{"refs/speech.tpa":null}:{};
    const copy=edit&&edited(name,edit);
    if(name==="GARDEN") {
        const source=levelBytes(world,name);
        const actor=source.readUInt32LE(source.readUInt32LE(336)+8);
        const model=source.readUInt32LE(source.readUInt32LE(28)+4*source[actor+65]);
        const scripts=source.readUInt32LE(36),start=source.readUInt32LE(scripts+16),stop=source.readUInt32LE(scripts+20);
        assert.equal(source.toString("ascii",model,source.indexOf(0,model)).slice(0,-4),"inviso");
        assert(source[actor+64]===4&&start<stop&&stop<=source.length,"GARDEN bridge controller");
        if(copy) assert(copy.data.equals(source),"editor changed GARDEN controller or script");
    }
    const {log,save}=await route(name,end,{args,input,trace,record,files,edit:copy});
    if(ids===41) ventCamera(log);
    const raw=rows(log,events);
    if(record) assert.deepEqual(rows((await replay(save,trace)).prefix,events),raw);
    // b0647d5, LF without trailing newline. Pin every sample including camera
    // rays, rider contact, passage probes, switch timing and final floors.
    const samples=rows(log,/^(Control|Mover|Deck|Passage|Speech|View|Ground|Route) /);
    return sha(samples.join("\n")).slice(0,32);
}
function ventCamera(log) {
    const drop=+log.match(/^Mover (\d+) 41 16384 /m)[1],ribs=new Set([4352,4738,5250,5506,5762]);
    let crossed=0,landed=false;
    for(const line of rows(log,/^View /)) {
        const [,tick,,x,y,z,h,,,,cam,ex,ey,ez,angle,pitch]=line.split(" ").map(Number);
        const ahead=(x-ex)*Math.sin(angle)+(y-ey)*Math.cos(angle);
        const aimed=Math.abs(pitch-Math.atan2(z+125-ez,ahead))<=.001;
        if(z===-22016&&y>=11776&&y<12032&&x>=4226&&x<6144) {
            assert(ez< -21760&&ahead>=200&&aimed,line);
            for(const rib of ribs) if(ex<=rib&&rib<=x) ribs.delete(rib);
        }
        if(tick===drop+140) landed=z===-23296&&cam===4;
        if(tick<=drop||tick>=drop+112) continue;
        // Intersect the unrestricted follow arm with the finite sloping roof.
        const yaw=-h/651.89865,dx=-Math.sin(yaw)*Math.cos(.44),dy=-Math.cos(yaw)*Math.cos(.44);
        const gap=y-33792-z-125,slope=Math.sin(.44)-dy;
        if(gap<=0||slope<=0) continue;
        const d=gap/slope,rx=x+dx*d,ry=y+dy*d;
        if(d>=480||rx<6400||rx>6912||ry<11008||ry>11520) continue;
        const top=z+218-ez,depth=ahead*Math.cos(pitch)+top*Math.sin(pitch);
        const up=top*Math.cos(pitch)-ahead*Math.sin(pitch);
        assert(cam===0&&ez<ey-33792&&ahead>=170&&depth>4&&up>0&&up<.59*depth&&
            Math.cos(angle-yaw)>=Math.cos(.001)&&aimed,line);
        crossed++;
    }
    assert(!ribs.size&&crossed>=20&&landed,`FEDSHIP vent: ${crossed} clear rays, landing ${landed}`);
}
async function bridge() {
    const garden=edit=>play("GARDEN",860,1,"1,2,4","-7520,-9500,-24148;-7520,-9350,-24148;-7520,-9120,-24148;-7370,-8660,-24148",{edit,record:!edit});
    for(const edit of [undefined,()=>{}]) assert.equal(await garden(edit),"9c608a33c7be3d532b09d20dc6984c5c","bridge support and fall");
    const {save}=await route("GARDEN",765,{input:text([...lines("GARDEN").slice(0,4),"0 0 0 360 -"]),record:true});
    assert.match((await run(["--test-waterfall"],{save,readOnly:true})).log,/Restored 765 ticks:[\s\S]*Waterfall: fall /);
}
async function vent() {
    const steps=[...lines("FEDSHIP").slice(0,32),"0 0 0 500 -"];
    const probes=[6272,6528,6784,7040].map(x=>`${x},11900,-21970`).join(";");
    const input=text(steps.map(s=>s.replace(/-$/,"")+"I"));
    for(const edit of [undefined,shift]) assert.equal(await play("FEDSHIP",2800,2300,41,probes,{edit,input,record:!edit}),
        edit?"4b9ed7696697da3bd9a23bf0b3502bef":"92a1903ba273850a5ad8a05646508573","vent collapse and camera");
}
async function ship() {
    const probe="1850,7150,-23000;1600,-3150,-22400;-384,-6272,-23800";
    assert.equal(await play("FEDSHIP",0,4500,"38,20,21",probe,{extra:["--require-defeat",29,14,1]}),"dbef886cbcc50835e261d9763d6b4de3");
    for(const [id,t,way,digest] of [[38,5140,74,"d2972d322df0fa9fc2f03358a91b099d"],
        [20,6560,85,"be7c07030e075afb2a18917cf9d992dc"],[20,7590,95,"c4177e9414cc995580c57cad9def2ec5"]]) {
        const l=lines("FEDSHIP").slice(0,way);
        l[way-1]=l.at(-1).replace(/\S+$/,s=>s.replace("E","")||"-");
        assert.equal(await play("FEDSHIP",t+140,t-10,id,probe,{input:text([...l,"0 0 0 300 -"])}),digest);
    }
}
const early="-7936,-3072,-19800;-7936,-3500,-20000,-7936,-3650,-20000;-7500,-3072,-20000,-7350,-3072,-20000;-7936,-3500,-21000,-7936,-3650,-21000;-7500,-3072,-21000,-7350,-3072,-21000;5120,-7168,-18300;4700,-7168,-20500,4500,-7168,-20500;5120,-6750,-20500,5120,-6600,-20500;4700,-7168,-18450,4500,-7168,-18450;5120,-6750,-18450,5120,-6600,-18450";
const late="3584,5632,-19500;3584,5320,-19450,3584,4920,-19450;3880,5632,-21500,4280,5632,-21500;6008,9100,-20700;9984,-7424,-21500;10280,-7424,-22000,10700,-7424,-22000;9984,-7220,-21500,9984,-6720,-21500;17408,-11008,-22000;17100,-11008,-22000,16700,-11008,-22000;17408,-10700,-22800,17408,-10300,-22800";
async function gunga() {
    // One uninterrupted ride covers both early bubbles; the last covers lift 9.
    for(const [from,end,ids,omit,edit,digest] of [
        [3750,7011,"1,18,7,19",0,false,"984ee0b77cb60c7636e2af3d8ad923e1"],
        [3750,4311,"1,18,9",13,false,"e8e1628303a711369893e4bdbdc50abf"],
        [3750,7061,"1,18,7,19",0,true,"3061623b42a9c0ce7630e17a2cbe21d4"],
        [3760,4321,"1,18,9",13,true,"488c88a6e7d5b022b117c284df55bde6"],
        [6410,7011,"7,19,9",32,false,"89c0b564d6757633b1c3583aca13c4d6"],
        [6460,7061,"7,19,9",32,true,"7f5793f3bb6f454815f051f47a2e56de"],
        [8470,9381,"8,22,9",0,false,"5f0e3ef54be7e13820ec4ac05fdffdbb"],
        [8470,9381,"8,22,9",44,false,"e8170014860164d8727ee43d5d2ea461"],
        [12090,12701,"27,10,9",0,false,"f2a9af0c541039891bf569f52f59d6e7"],
        [12090,12701,"27,10,9",74,false,"7a3d269f24e5e7b0b6737c45ce5f3d44"],
        [9900,16681,"11,23,24,9",0,false,"a5fcd7253fc13fe3afb447f0363d7be0"],
        [9900,10930,"9",52,false,"9976075cc277f1f0ac0a6dfa1f3bd94f"],
        [16220,16681,"11,23,24,9",108,false,"259d9505b5e39e3c2b4c7de96cad787a"]]) {
        const first=end<8000,l=lines("GUNGA").slice(0,first?33:omit||({9381:44,12701:74,16681:108})[end]);
        if(omit) l[omit-1]=l[omit-1].replace(/E$/,"-");
        l.splice(6,1);
        if(edit) l[14]="-5376 -8448 90 1050 RK";
        const input=text(first?l.map(s=>s+"ITQ"):[...l,"0 0 0 1100 -"]);
        assert.equal(await play("GUNGA",end,from,ids,first?early:late,{input,edit:edit?shift:undefined}),digest,`GUNGA ${end} omit ${omit}`);
    }
}
await cases({bridge,vent,ship,gunga});
