import assert from "node:assert/strict";
import {scenarios,cases,routeText,rows} from "./headless.mjs";
const {route,run,replay,edited}=scenarios(process.argv[2]);
const lines=name=>routeText(name).trim().split(/\r?\n/);
const text=a=>a.join("\n")+"\n";
const shift=b=>b.writeInt16LE(b.readInt16LE(44)+1,44);
const events=/^(Control|Mover|Deck|Passage) /;
async function play(name,end,from,ids,probes,{edit,record=false,input,extra=[]}={}) {
    const trace=[`TPM_MOVER_TRACE=${from}:${end||10000}:${ids}`,`TPM_SURFACE_TRACE=${probes}`];
    const args=["--original",...extra];
    if(edit) args.push("--play-edited");
    const files=name==="GUNGA"?{"refs/speech.tpa":null}:{};
    const {log,save}=await route(name,end,{args,input,trace,record,files,edit:edit&&edited(name,edit)});
    const raw=rows(log,events),data={};
    if(record) assert.deepEqual(rows((await replay(save,trace)).prefix,events),raw);
    for(const line of [...raw,...rows(log,/^View /)]) {
        const [key,...rest]=line.split(" "),[t,...fields]=rest.map(Number);
        const id=key==="Control"||key==="View"?0:fields.shift();
        (data[key+id]??=[])[t]=fields;
    }
    const get=k=>(t,i=0)=>data[k+i][t];
    return {log,raw,c:get("Control"),m:get("Mover"),d:get("Deck"),p:get("Passage"),v:get("View")};
}
async function bridge() {
    const garden=edit=>play("GARDEN",860,1,"1,2,4","-7520,-9500,-24148;-7520,-9350,-24148;-7520,-9120,-24148;-7370,-8660,-24148",{edit,record:!edit});
    const {c,d,m,raw,log}=await garden();
    assert.deepEqual(rows(log,/^Speech /).slice(0,5).map(s=>parseInt(s.slice(7))),[545,546,1261,547,1260]);
    assert(c(1)[1]<-15000 && c(614)[1]<-9500 && c(860)[1]>-7800);
    for(const [id,start,length,drawn,solid] of [[1,614,225,204,192],[2,669,120,28,23]]) {
        assert.equal(c(start).at(-1)-c(start+1).at(-1),drawn);
        for(let t=1;t<=860;t++) {
            const age=t-start,a=m(t,id);
            assert.equal(m(t,4)[0],0);
            assert.deepEqual(d(t),[-24576,0]);
            if(age>0&&age<length) assert(a[1]===age && a[5]<a[6] && (age>1||a[2]===drawn&&a[3]===solid));
            else assert.deepEqual(a.slice(0,4),[age<0?0:age===0?16384:length,-1,0,0]);
        }
    }
    for(const i of [1,2,3]) assert(d(860,i)[0]<d(1,i)[0]);
    assert.deepEqual((await garden(()=>{})).raw,raw);
    const {save}=await route("GARDEN",765,{input:text([...lines("GARDEN").slice(0,4),"0 0 0 360 -"]),record:true});
    assert.match((await run(["--test-waterfall"],{save,readOnly:true})).log,/Restored 765 ticks:[\s\S]*Waterfall: fall /);
}
async function vent() {
    const steps=[...lines("FEDSHIP").slice(0,32),"0 0 0 500 -"];
    const probes=[6272,6528,6784,7040].map(x=>`${x},11900,-21970`).join(";");
    let geometry;
    for(const edit of [undefined,shift]) {
        const input=text(steps.map(s=>s.replace(/-$/,"")+"I"));
        const {c,m,d,v,log}=await play("FEDSHIP",2800,2300,41,probes,{edit,input,record:!edit});
        const start=+log.match(/^Mover (\d+) 41 16384 /m)[1];
        assert(start>=2302&&start<=2650&&c(start-2)[0]<6144&&c(start)[0]<6400);
        assert.deepEqual(c(start).slice(2,7),[-22016,0,0,0,41]);
        const poses=[];
        for(let t=2300;t<=2800;t++) {
            const a=m(t,41),age=t-start;
            for(const i of [0,3]) assert.deepEqual(d(t,i),[-22016,0]);
            if(age>0&&age<112) {
                assert.deepEqual(a.slice(1,4),[age,8,8]);
                assert(a[5]<a[6]);
                poses.push(a.slice(0,4),a.slice(5));
            } else assert.deepEqual(a.slice(1,5),[-1,0,0,0]);
            for(const i of [1,2]) {
                if(age<=0||age>=72) assert.deepEqual(d(t,i),[age<=0?-22016:-22148,0]);
                if(age===10) assert(d(t,i)[1]);
            }
            if(t>=2780) assert(c(t)[2]===-23296&&c(t)[0]>=6400&&c(t)[0]<6912&&c(t)[1]>=10624&&c(t)[1]<11008);
        }
        if(edit) assert.deepEqual(poses,geometry);
        geometry=poses;
        assert(m(start+72,41)[4] && m(start+10,41)[4] && c(start+72)[2]<-22600);
        if(edit) continue;
        const ribs=new Set([4352,4738,5250,5506,5762]);
        let clear=0;
        for(let t=1;t<start+112;t++) {
            const [,x,y,z,,,,,camera,ex,ey,ez,yaw,pitch]=v(t);
            const duct=z===-22016&&y>=11776&&y<12032&&x>=4226&&x<6144;
            if(duct) for(const rib of ribs) if(ex<=rib&&rib<=x) ribs.delete(rib);
            const chute=t>start&&y>=11008&&y<=11520&&x>=6400&&x<=6912&&z+125<y-33792;
            if(!duct&&!chute) continue;
            const ahead=(x-ex)*Math.sin(yaw)+(y-ey)*Math.cos(yaw);
            assert(ahead>=(duct?200:170)&&Math.abs(pitch-Math.atan2(z+125-ez,ahead))<.001);
            if(duct) assert(ez< -21760);
            else if(camera===0 && ez<ey-33792) clear++;
        }
        assert(!ribs.size&&clear>=20&&v(start+140)[8]===4,`ribs ${ribs.size}, clear ${clear}`);
    }
}
async function ship() {
    const probe="1850,7150,-23000;1600,-3150,-22400;-384,-6272,-23800";
    const {c,m,d,log}=await play("FEDSHIP",0,4500,"38,20,21",probe,{extra:["--require-defeat",29,14,1]});
    assert.match(log,/Route won FEDSHIP/);
    for(const [id,t,i,n,dz,way] of [[38,5140,0,124,512,74],[20,6560,1,360,768,85],[20,7590,1,360,-768,95],[21,7987,2,360,2816]]) {
        assert.equal(c(t)[way?5:6],id);
        for(let j=1;j<=n;j++) {
            const [,pose,draw,solid,ride,low,high]=m(t+j,id);
            assert(pose===(dz<0?n-j:j)&&draw>=solid&&solid>0&&low<high&&d(t+j,i)[1]);
            if(j>=2&&j<(id===38?80:dz<0?210:0)) assert(ride&&Math.abs(c(t+j)[2]+768*i-d(t+j,i)[0])<=12);
        }
        assert.equal(d(t+n,i)[0]-d(t,i)[0],dz);
        if(!way) continue;
        const l=lines("FEDSHIP").slice(0,way);
        l[way-1]=l.at(-1).replace(/\S+$/,s=>s.replace("E","")||"-");
        const neg=await play("FEDSHIP",t+140,t-10,id,probe,{input:text([...l,"0 0 0 300 -"])});
        for(let j=t;j<=t+140;j++) assert(neg.c(j)[5]!==id&&neg.d(j,i)[0]===d(t,i)[0]);
    }
}
const early="-7936,-3072,-19800;-7936,-3500,-20000,-7936,-3650,-20000;-7500,-3072,-20000,-7350,-3072,-20000;-7936,-3500,-21000,-7936,-3650,-21000;-7500,-3072,-21000,-7350,-3072,-21000;5120,-7168,-18300;4700,-7168,-20500,4500,-7168,-20500;5120,-6750,-20500,5120,-6600,-20500;4700,-7168,-18450,4500,-7168,-18450;5120,-6750,-18450,5120,-6600,-18450";
const late="3584,5632,-19500;3584,5320,-19450,3584,4920,-19450;3880,5632,-21500,4280,5632,-21500;6008,9100,-20700;9984,-7424,-21500;10280,-7424,-22000,10700,-7424,-22000;9984,-7220,-21500,9984,-6720,-21500;17408,-11008,-22000;17100,-11008,-22000,16700,-11008,-22000;17408,-10700,-22800,17408,-10300,-22800";
async function gunga() {
    // The second bubble route already contains the complete first ride.
    const rides=new Map();
    for(const [way,t,id,button,i,z,finish,n] of [[13,3760,1,0x1201,0,-20096,-21120,550],[32,6420,7,0x1307,5,-20608,-18560,590],
        [44,8480,8,0x1608,0,-19584,-21632,900],[74,12100,10,0xa1b,4,-22144,-21632,600],[108,16230,11,0x18170b,7,-22144,-22912,450]]) {
        for(const edit of id<8?[undefined,shift]:[undefined]) for(const omit of [false,true]) {
            const start=t+(edit?id===1?10:50:0),stop=start+n+1;
            const l=lines("GUNGA").slice(0,id<8?33:way);
            if(omit) l[way-1]=l[way-1].replace(/E$/,"-");
            l.splice(6,1);
            if(edit) l[14]="-5376 -8448 90 1050 RK";
            const input=text(id<8?l.map(s=>s+"ITQ"):[...l,"0 0 0 1100 -"]);
            const ids=[button&255,button>>8&255,button>>16].filter(Boolean);
            if(id<8&&!omit&&!rides.has(edit)) rides.set(edit,await play("GUNGA",edit?7061:7011,
                3750,"1,18,7,19",early,{input,edit}));
            const {c,d,m,p}=id<8&&!omit?rides.get(edit):await play("GUNGA",stop,
                id===11&&!omit?9900:start-10,[...ids,9],id<8?early:late,{input,edit});
            assert.deepEqual(d(start,i),[z,0]);
            if(omit) {
                for(let j=start;j<=stop;j++) assert(c(j)[5]!==button&&d(j,i)[0]===z&&m(j,id)[0]===0);
                continue;
            }
            assert.deepEqual(c(start-9).slice(3,5),[1,1]);
            assert.equal(c(start)[5],button);
            for(const k of ids) {
                assert.equal(m(start,k)[0],16384);
                for(const age of [1,60,120]) assert.equal(m(start+age,k)[1],age);
            }
            for(const age of [n/2,n]) {
                const j=start+age;
                assert(m(j,id)[4]&&d(j,i)[1]&&Math.abs(c(j)[2]-d(j,i)[0])<=6);
                assert(Math.abs(c(j)[0]-c(start)[0])<=32&&Math.abs(c(j)[1]-c(start)[1])<=32);
            }
            assert.equal(d(stop-1,i)[0],finish);
            if(id<8) for(let j=start+1;j<stop;j++) {
                assert(m(j,id)[4]&&m(j,id)[1]===j-start&&Math.abs(c(j)[2]-d(j,i)[0])<=6);
                const age=j-start,closed=age>=21&&age<497;
                assert.deepEqual([1,2,3,4].map(k=>!!p(j,i+k)[0]),id===1?[age>=21,age<235,age>=439,age<497]:[closed,age<132,age>=440,closed]);
            }
            else assert.deepEqual([p(start+1,i+1),p(start+n/2,i+1),p(start+n/2,i+2),p(stop-1,i+2)],[[0],[1],[1],[0]]);
            if(id===11) {
                assert.deepEqual([9910,10130,10930].map(j=>d(j,3)),[[-21592,0],[-20824,1],[-21592,0]]);
                for(const j of [10036,10130]) assert(m(j,9)[4]&&Math.abs(c(j)[2]-d(j,3)[0])<=5);
                const a=lines("GUNGA").slice(0,52);
                a[51]=a[51].replace(/E$/,"-");a.splice(6,1);
                const no=await play("GUNGA",10930,9900,9,late,{input:text([...a,"0 0 0 1100 -"])});
                for(let j=9910;j<=10930;j++) assert.deepEqual(no.d(j,3),[-21592,0]);
            }
        }
    }
}
await cases({bridge,vent,ship,gunga});
