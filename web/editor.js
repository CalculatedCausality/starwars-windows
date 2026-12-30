/* Classic script. Leave the game canvas alone until --editor actually starts. */
function createTPMEditor(host,worker){
    let root,ctx,canvas,observer,levels,count,state,drag,timer,bitmap,request;
    let cx=0,cy=0,scale=.22,seq=0,w,h,busy=true,pending=false,donor,focusNext;
    const nodes=new Map();
    function $(id){
        if(!nodes.has(id))nodes.set(id,root.querySelector(`[data-ed="${id}"]`));
        return nodes.get(id);
    }
    const types=["Player start","Actors","Route points","Triggers","Cameras","Sound emitters",
                 "Movers","Terrain blocks","Mission events"];
    const colours=["#fff39b","#91e6ff","#fff4c9","#ff997a","#cbbafa","#84ffc6","#ffbd65","","#f9a2de"];
    const same=(a,b)=>a.type===b.type && a.id===b.id && a.point===b.point;
    const ceiling=()=>$("cut").checked?Number($("z").value):100000;
    const post=(op,args=[])=>worker.postMessage({type:"editor",op,args});
    const status=text=>$("status").textContent=text;
    const discard=()=>!pending || confirm("Discard the values you haven't applied?");
    function lock(value){
        busy=value;
        $("tools").disabled=value;
        $("inspector").disabled=value || !state;
    }
    function send(op,args){
        if(busy)return;
        if(op==="save" || op==="play")status("Saving copy…");
        lock(true);
        post(op,args);
    }
    function leave(op,args){
        if(busy)return;
        if((pending || state?.dirty) && !confirm("Leave this map and discard unsaved changes?"))return;
        status(op==="open"?"Opening map…":"Closing editor…");
        send(op,args);
    }
    function options(original,index){
        $("edition").value=String(+original);
        $("level").replaceChildren(...levels.slice(0,original?count:levels.length).map((s,i)=>new Option(s,i)));
        $("level").selectedIndex=index<$("level").length?index:0;
    }
    function start(data){
        root=document.createElement("section");
        root.className="tpm-editor";
        root.innerHTML=`
          <fieldset data-ed="tools">
            <strong>Map editor</strong>
            <select aria-label="Edition" data-ed="edition"><option value="1">Base</option><option value="0">Expanded</option></select>
            <select aria-label="Level" data-ed="level"></select><button data-ed="open">Open</button>
            <button data-ed="undo">Undo</button><button data-ed="redo">Redo</button>
            <button data-ed="save">Save copy</button><button data-ed="play">Save &amp; playtest</button>
            <button data-ed="exit">Close</button>
          </fieldset>
          <div class="ed-view">
            <canvas tabindex="0" aria-label="Overhead map. Arrow keys pan, plus and minus zoom."></canvas>
            <div class="ed-nav">
              <button data-ed="out" aria-label="Zoom out">−</button><button data-ed="in" aria-label="Zoom in">+</button>
              <button data-ed="focus">Focus</button>
              <label><input data-ed="cut" type="checkbox"> Cut at Z</label>
              <input aria-label="Cut height" type="number" min="-65536" max="65536" data-ed="z" value="0">
            </div>
          </div>
          <fieldset data-ed="inspector">
            <select aria-label="Object type" data-ed="type"></select>
            <input data-ed="search" placeholder="Find an object" aria-label="Find an object" type="search">
            <select data-ed="list" aria-label="Objects" size="6"></select>
            <div data-ed="hint"></div>
            <strong data-ed="title"></strong>
            <form data-ed="form">
              <div data-ed="fields"></div>
              <label data-ed="route"><input type="checkbox" checked data-ed="whole"> Move the whole route</label>
              <div data-ed="edits"><button>Apply</button><button type="reset">Reset</button></div>
            </form>
            <button data-ed="clone">Duplicate actor</button><button data-ed="point">Add point</button>
            <button data-ed="copy">Copy block</button><button data-ed="paste">Paste block</button>
            <button data-ed="clear">Clear block</button>
          </fieldset>
          <footer><span data-ed="status" role="status">Opening map…</span><span data-ed="dirty"></span></footer>`;
        host.append(root);
        canvas=root.querySelector("canvas");
        ctx=canvas.getContext("2d");
        levels=data.levels;count=data.count;
        options(data.original,data.index);
        function stageLevel(){
            if(!state)return;
            const changed=+$("edition").value!==state.original || +$("level").value!==state.index;
            $("play").disabled=$("save").disabled=changed;
            status(changed?`Select Open to switch maps. Still editing ${levels[state.index]}.`:
                `${state.original?"Base":"Expanded"}: ${levels[state.index]}`);
        }
        $("level").onchange=stageLevel;
        $("edition").onchange=()=>{
            options(+$("edition").value,+$("level").value);
            stageLevel();
        };
        $("open").onclick=()=>leave("open",[+$("level").value,+$("edition").value]);
        $("exit").onclick=()=>leave("exit");
        for(const op of ["undo","redo","clone","point","save","play","paste","clear"]){
            $(op).onclick=()=>{
                if(pending && (op==="save" || op==="play")){
                    status("Apply or reset the property changes first.");
                    return;
                }
                if(discard())send(op,[donor]);
            };
        }
        $("copy").onclick=()=>{
            donor=state.selected.id;
            $("paste").disabled=false;
            status(`Copied block ${donor}. Select a floor block to replace.`);
        };
        $("type").add(new Option("All objects",-1));
        types.forEach((name,i)=>$("type").add(new Option(name,i)));
        $("type").onchange=()=>{$("search").value="";filter();};
        $("search").oninput=filter;
        $("list").onchange=()=>{
            const item=state.items[+$("list").value];
            if(item && discard()){focusNext=true;select(item);}
            else filter();
        };
        $("fields").oninput=()=>{pending=true;dirty();};
        $("form").onreset=()=>{pending=false;dirty();};
        $("form").onsubmit=e=>{
            e.preventDefault();
            const values=Array.from($("fields").querySelectorAll("input"),el=>el.valueAsNumber);
            if(state.selected.type===8)send("move",[...values,0]);
            else send("apply",[+$("whole").checked,...values]);
        };
        $("focus").onclick=focus;
        $("in").onclick=()=>zoom(1.4);
        $("out").onclick=()=>zoom(1/1.4);
        $("cut").onchange=refresh;
        $("z").onchange=()=>{$("cut").checked=true;refresh();};
        canvas.onwheel=e=>{
            e.preventDefault();
            zoom(Math.exp(-Math.sign(e.deltaY)*.2),e.offsetX,e.offsetY);
        };
        canvas.onpointerdown=down;
        canvas.onpointermove=move;
        canvas.onpointerup=up;
        canvas.onpointercancel=()=>{drag=null;draw();};
        canvas.onkeydown=e=>{
            const dir={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,1],ArrowDown:[0,-1]}[e.key];
            if(dir){cx+=dir[0]*80/scale;cy+=dir[1]*80/scale;refresh();}
            else if(e.key==="+" || e.key==="=")zoom(1.4);
            else if(e.key==="-")zoom(1/1.4);
            else return;
            e.preventDefault();
        };
        root.onkeydown=e=>{
            e.stopPropagation();
            if(e.key==="F5"){e.preventDefault();$("play").click();}
            if((e.ctrlKey || e.metaKey) && e.target.tagName!=="INPUT"){
                const op={s:"save",z:e.shiftKey?"redo":"undo",y:"redo"}[e.key.toLowerCase()];
                if(op){e.preventDefault();$(op).click();}
            }
        };
        observer=new ResizeObserver(resize);
        observer.observe(canvas);
        lock(true);resize();
    }
    function dirty(){
        $("dirty").textContent=pending?"Unapplied values":state?.dirty?"Unsaved changes":
            state?.revision?"Saved in this browser":"Original map";
    }
    function inspect(){
        const s=state.selected,actor=s.type===1 || s.type===2,block=s.type===7;
        $("title").textContent=s.title;
        const fields=s.type===8 && s.movable?
            ["X","Y","Z"].map(k=>[k,s[k.toLowerCase()],-32768,32767]):state.fields;
        $("fields").replaceChildren(...fields.map(([name,value,min,max])=>{
            const label=document.createElement("label"),input=document.createElement("input");
            label.textContent=name;
            input.type="number";input.defaultValue=value;input.required=true;
            // Native scenery may retain zero health until the user edits it.
            input.min=Math.min(min,value);input.max=Math.max(max,value);
            label.append(input);
            return label;
        }));
        $("route").hidden=s.type!==1;
        $("edits").hidden=!fields.length;
        $("clone").hidden=$("point").hidden=!actor;
        $("copy").hidden=$("paste").hidden=$("clear").hidden=!block;
        $("paste").disabled=donor===undefined;
        $("focus").disabled=!s.located;
        $("undo").disabled=!state.undo;$("redo").disabled=!state.redo;
        $("play").disabled=$("save").disabled=false;
        pending=false;dirty();
    }
    function visible(item){
        const type=+$("type").value;
        if(type!==-1 && item.type!==type)return false;
        return item.title.toLowerCase().includes($("search").value.trim().toLowerCase());
    }
    function filter(){
        const list=$("list"),type=+$("type").value;
        const options=[];
        let index=-1;
        state.items.forEach((item,i)=>{
            if(!visible(item))return;
            if(same(item,state.selected))index=options.length;
            options.push(new Option((item.type===1?"Actor ":"")+item.title,i));
        });
        list.replaceChildren(...options);list.selectedIndex=index;
        list.hidden=type===7;
        $("search").hidden=type===7;
        $("hint").textContent=type===7?"Select a floor block on the map.":
            !options.length?(type===2?"Select an actor to see its route.":"No matches"):
            `${options.length} shown. Drag the selected marker to move it.`;
        draw();
    }
    function select(item){send("select",[item.type,item.id,item.point]);}
    function resize(){
        w=canvas.width=canvas.clientWidth;h=canvas.height=canvas.clientHeight;
        refresh();
    }
    function focus(){
        const s=state?.selected;
        if(!s?.located)return;
        cx=s.x;cy=s.y;
        if($("cut").checked)$("z").value=s.z+128;
        refresh();
    }
    function zoom(by,x=w/2,y=h/2){
        const next=Math.max(.008,Math.min(3,scale*by));
        cx+=(x-w/2)*(1/scale-1/next);cy-=(y-h/2)*(1/scale-1/next);
        scale=next;refresh();
    }
    function refresh(){
        if(!state || !w || !h)return;
        draw();
        clearTimeout(timer);
        timer=setTimeout(()=>{
            const ratio=Math.min(1,4096/w,4096/h,Math.sqrt(5000000/(w*h)));
            request={id:++seq,x:Math.round(cx),y:Math.round(cy),scale:scale*ratio,
                     w:Math.floor(w*ratio),h:Math.floor(h*ratio)};
            post("view",[request.w,request.h,request.x,request.y,Math.round(request.scale*1e6),ceiling(),seq]);
        },45);
    }
    const sx=x=>w/2+(x-cx)*scale,sy=y=>h/2-(y-cy)*scale;
    function marker(item){
        return item.located && item.z<=ceiling() && visible(item);
    }
    function draw(){
        if(!state)return;
        ctx.clearRect(0,0,w,h);
        if(bitmap){
            const bw=bitmap.w*scale/bitmap.scale,bh=bitmap.h*scale/bitmap.scale;
            ctx.imageSmoothingEnabled=false;
            ctx.drawImage(bitmap.image,sx(bitmap.x)-bw/2,sy(bitmap.y)-bh/2,bw,bh);
        }
        ctx.lineWidth=1.5;
        ctx.beginPath();
        for(const item of state.items)if(item.type===2 && item.located)ctx.lineTo(sx(item.x),sy(item.y));
        ctx.strokeStyle="#fff4c9";ctx.stroke();
        for(const item of state.items){
            if(!marker(item))continue;
            const x=sx(item.x),y=sy(item.y);
            if(x< -8 || x>w+8 || y< -8 || y>h+8)continue;
            ctx.beginPath();ctx.arc(x,y,item.type===0?6:4,0,2*Math.PI);
            ctx.fillStyle=colours[item.type];ctx.fill();ctx.strokeStyle="#091317";ctx.stroke();
        }
        const s=state.selected;
        if(!s.located)return;
        const x=sx(s.x)+(drag?.move?drag.dx:0),y=sy(s.y)+(drag?.move?drag.dy:0);
        ctx.strokeStyle="#ffe176";ctx.lineWidth=2;
        ctx.beginPath();
        if(s.type===7)ctx.rect(x-128*scale,y-128*scale,256*scale,256*scale);
        else ctx.arc(x,y,10,0,2*Math.PI);
        ctx.stroke();
        if(s.radius>0){ctx.beginPath();ctx.arc(x,y,s.radius*scale,0,2*Math.PI);ctx.stroke();}
        ctx.font="bold 14px system-ui";
        ctx.strokeStyle="#091317";ctx.lineWidth=4;ctx.fillStyle="#fff1b6";
        ctx.strokeText(s.title,x+13,y-10);ctx.fillText(s.title,x+13,y-10);
    }
    function down(e){
        if(!state || busy || drag || e.button>1)return;
        canvas.setPointerCapture(e.pointerId);
        const x=e.offsetX,y=e.offsetY,s=state.selected;
        drag={id:e.pointerId,x,y,cx,cy,dx:0,dy:0,move:e.button===0 && s.movable &&
              +$("type").value!==7 && Math.hypot(x-sx(s.x),y-sy(s.y))<=12};
    }
    function move(e){
        if(!drag || e.pointerId!==drag.id)return;
        drag.dx=e.offsetX-drag.x;drag.dy=e.offsetY-drag.y;
        if(drag.move)draw();
        else{cx=drag.cx-drag.dx/scale;cy=drag.cy+drag.dy/scale;refresh();}
    }
    function up(e){
        if(!drag || e.pointerId!==drag.id)return;
        const d=drag,s=state.selected;
        drag=null;draw();
        if(Math.hypot(d.dx,d.dy)>4){
            if(d.move && discard())send("move",[s.x+Math.round(d.dx/scale),s.y-Math.round(d.dy/scale),s.z,+$("whole").checked]);
            return;
        }
        if(e.button!==0 || !discard())return;
        if(+$("type").value===7){
            send("block",[Math.round(cx+(d.x-w/2)/scale),Math.round(cy-(d.y-h/2)/scale),ceiling()]);
            return;
        }
        let best=13,hit;
        for(const item of state.items){
            if(!marker(item))continue;
            const distance=Math.hypot(d.x-sx(item.x),d.y-sy(item.y));
            if(distance<best){best=distance;hit=item;}
        }
        if(hit)select(hit);
    }
    function receive(data){
        if(data.type!=="editor")return false;
        if(data.event==="start")start(data);
        else if(root && data.event==="image" && request?.id===data.id){
            const image=document.createElement("canvas");
            image.width=request.w;image.height=request.h;
            image.getContext("2d").putImageData(new ImageData(new Uint8ClampedArray(data.pixels.buffer),image.width,image.height),0,0);
            bitmap={...request,image};draw();
        }else if(root && data.event==="error"){
            if(!data.view){
                lock(false);focusNext=false;
                if(!state)for(const k of ["undo","redo","save","play"])$(k).disabled=true;
            }
            status(data.message);
        }else if(root && data.event==="state"){
            state=data;lock(false);
            if(data.opened){
                bitmap=request=donor=undefined;
                $("type").value="-1";$("search").value="";$("cut").checked=false;
                scale=.22;focusNext=true;
            }
            if(+$("edition").value!==data.original || +$("level").value!==data.index)
                options(data.original,data.index);
            inspect();filter();
            if(focusNext)focus();
            else if(!data.saved)refresh();
            focusNext=false;
            status(data.saved?"Copy saved in this browser.":`${data.original?"Base":"Expanded"}: ${levels[data.index]}`);
        }
        return true;
    }
    function close(){
        clearTimeout(timer);observer?.disconnect();root?.remove();nodes.clear();
        root=state=bitmap=null;
    }
    return {receive,close};
}
