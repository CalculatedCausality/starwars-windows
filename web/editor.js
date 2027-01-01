/* Classic script. Leave the game canvas alone until --editor actually starts. */
function createTPMEditor(host,worker,display){
    let root,ctx,canvas,observer,levels,count,state,drag,timer,bitmap,request;
    let actions,gpu,mode3d=false,placing=false,frame,flight,previousTime;
    const keys=new Set(),touches=new Map();
    let seq=0,w,h,busy=true,pending=false,query=0,focusNext;
    const nodes=new Map();
    function $(id){
        if(!nodes.has(id))nodes.set(id,root.querySelector(`[data-ed="${id}"]`));
        return nodes.get(id);
    }
    const types=["Player start","Actors","Route points","Triggers","Cameras","Sound emitters",
                 "Movers","Terrain blocks","Mission events"];
    const colours=["#fff39b","#91e6ff","#fff4c9","#ff997a","#cbbafa","#84ffc6","#ffbd65","","#f9a2de"];
    const post=(op,args=[])=>worker.postMessage({type:"editor",op,args,token:state?.actions.token??0});
    const status=text=>$("status").textContent=text;
    const discard=()=>!pending || confirm("Discard the values you haven't applied?");
    function lock(value){
        busy=value;
        $("tools").disabled=value;
        $("inspector").disabled=value || !state;
        $("nav").disabled=value || !state;
        if(value)stopFlight();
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
    const mapLabel=index=>`${index<count?"Base":"Bonus"}: ${levels[index]}`;
    function start(data){
        root=document.createElement("section");
        root.className="tpm-editor";
        root.innerHTML=`
          <fieldset data-ed="tools">
            <strong>Map editor</strong>
            <select aria-label="Level" data-ed="level"></select><button data-ed="open">Open</button>
            <button data-ed="undo">Undo</button><button data-ed="redo">Redo</button>
            <button data-ed="save">Save copy</button><button data-ed="play" aria-label="Save &amp; playtest"><span>Save &amp; </span>playtest</button>
            <button data-ed="exit">Close</button>
          </fieldset>
          <div class="ed-view">
            <canvas tabindex="0" aria-label="Overhead map. Arrow keys pan, plus and minus zoom."></canvas>
            <fieldset class="ed-nav" data-ed="nav">
              <button data-ed="mode">3D view</button>
              <button data-ed="out" aria-label="Zoom out">−</button><button data-ed="in" aria-label="Zoom in">+</button>
              <button data-ed="focus">Focus</button>
              <label data-ed="cutLabel"><input data-ed="cut" type="checkbox"> Cut at Z</label>
              <input aria-label="Cut height" type="number" min="-65536" max="65536" data-ed="z" value="0">
              <select data-ed="gesture" aria-label="3D drag tool" hidden>
                <option value="orbit">Orbit</option><option value="pan">Pan</option>
                <option value="fly">Fly</option><option value="edit">Move</option><option value="snap">Snap to floor</option>
              </select>
              <label data-ed="throughLabel" hidden><input data-ed="through" type="checkbox"> Through walls</label>
              <label data-ed="gridLabel" hidden>Grid <select data-ed="grid"></select></label>
              <button data-ed="panel">Properties</button>
              <button data-ed="cancel" hidden>Cancel placement</button>
            </fieldset>
          </div>
          <fieldset data-ed="inspector">
            <button data-ed="map">Back to map</button>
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
            <button data-ed="gun" hidden>Place mounted gun</button>
            <div data-ed="actions"></div>
          </fieldset>
          <footer><span data-ed="status" role="status">Opening map…</span><span data-ed="dirty"></span></footer>`;
        host.append(root);
        actions=createEditorActions(root,worker,post);
        canvas=root.querySelector("canvas");
        ctx=canvas.getContext("2d");
        $("mode").onclick=()=>{actions.cancel();changeView(!mode3d);};
        $("panel").onclick=()=>{actions.cancel();panel(true);};
        $("map").onclick=()=>panel(false);
        $("cancel").onclick=()=>placing?setGun(false):actions.cancel();
        $("through").onchange=refresh;
        $("whole").onchange=()=>{if(mode3d)refresh();};
        $("gesture").value=matchMedia("(pointer:coarse)").matches?"orbit":"edit";
        for(const n of [1,8,16,32,64,128,256])$("grid").add(new Option(n,n));
        $("gun").onclick=()=>{
            actions.cancel();
            if(!placing && !discard())return;
            setGun(!placing);
            if(placing)panel(false);
        };
        levels=data.levels;count=data.count;
        for(const [label,first,end] of [["Base",0,count],["Bonus",count,levels.length]]){
            const group=document.createElement("optgroup");
            group.label=label;
            for(let i=first;i<end;i++)group.append(new Option(levels[i],i));
            $("level").append(group);
        }
        $("level").selectedIndex=Math.max(0,data.index);
        $("level").onchange=()=>{
            if(!state)return;
            const changed=+$("level").value!==state.index;
            $("play").disabled=$("save").disabled=changed;
            status(changed?`Select Open to switch maps. Still editing ${levels[state.index]}.`:
                mapLabel(state.index));
        };
        $("open").onclick=()=>{
            const index=+$("level").value;
            leave("open",[index,+(index<count)]);
        };
        $("exit").onclick=()=>leave("exit");
        for(const op of ["undo","redo","clone","point","save","play","paste","clear"]){
            $(op).onclick=()=>{
                if(pending && (op==="save" || op==="play")){
                    status("Apply or reset the property changes first.");
                    return;
                }
                if(discard())send(op);
            };
        }
        $("copy").onclick=()=>post("copy");
        $("type").add(new Option("All objects",-1));
        types.forEach((name,i)=>$("type").add(new Option(name,i)));
        $("type").onchange=()=>{$("search").value="";filter();if(mode3d)refresh();};
        $("search").oninput=filter;
        $("list").onchange=()=>{
            if($("list").value && discard()){focusNext=true;send("choose",[+$("list").value,query]);}
            else filter();
        };
        const draft=()=>post("draft",Array.from($("fields").querySelectorAll("input"),el=>el.valueAsNumber));
        $("fields").oninput=()=>{pending=true;dirty();draft();};
        $("form").onreset=()=>{pending=false;dirty();post("draft");};
        $("form").onsubmit=e=>{
            e.preventDefault();
            draft();
            send("apply",[+$("whole").checked]);
        };
        $("focus").onclick=focus;
        $("in").onclick=()=>zoom(1);
        $("out").onclick=()=>zoom(-1);
        $("cut").onchange=refresh;
        $("z").onchange=()=>{$("cut").checked=true;refresh();};
        canvas.onwheel=e=>{
            e.preventDefault();
            zoom(Math.exp(-Math.sign(e.deltaY)*.2),e.offsetX,e.offsetY);
        };
        canvas.onpointerdown=down;
        canvas.onpointermove=move;
        canvas.onpointerup=up;
        canvas.oncontextmenu=e=>e.preventDefault();
        canvas.onpointercancel=e=>{touches.delete(e.pointerId);drag=null;refresh();};
        canvas.onblur=stopFlight;
        canvas.onkeyup=e=>keys.delete(e.code);
        canvas.onkeydown=e=>{
            if(mode3d && /^(Key[WASDQE]|Arrow(Up|Down|Left|Right)|Shift(Left|Right))$/.test(e.code)){
                e.preventDefault();
                keys.add(e.code);
                if(!flight){
                    previousTime=performance.now();
                    flight=requestAnimationFrame(fly);
                }
                return;
            }
            const dir={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,1],ArrowDown:[0,-1]}[e.key];
            if(dir)nav(3,...dir);
            else if(e.key==="+" || e.key==="=")zoom(1);
            else if(e.key==="-")zoom(-1);
            else return;
            e.preventDefault();
        };
        root.onkeydown=e=>{
            e.stopPropagation();
            if(e.target.closest('[data-ed="actions"]'))return;
            if(e.key==="Escape"){
                if(actions.cancel()){e.preventDefault();return;}
                if(placing)setGun(false);
                drag=null;panel(false);refresh();
            }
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
    function panel(open){
        root.classList.toggle("ed-inspect",open);
        if(open)$("inspector").scrollTop=0;
        (open?$("type"):canvas).focus({preventScroll:true});
    }
    function setGun(on){
        post("place",[+on,0,0]);
        placing=on;
        $("gun").textContent=on?"Cancel placement":"Place mounted gun";
        $("cancel").hidden=!on;
        canvas.classList.toggle("ed-place",on);
        status(on?"Choose a floor for the mounted gun.":levels[state.index]);
    }
    function changeView(on){
        if(!state)return;
        stopFlight();drag=null;clearTimeout(timer);
        mode3d=on;
        $("mode").textContent=on?"Overhead":"3D view";
        $("cutLabel").hidden=$("z").hidden=on;
        $("gesture").hidden=$("throughLabel").hidden=$("gridLabel").hidden=!on;
        canvas.setAttribute("aria-label",on?"3D map. WASD to fly, Q and E to change height, arrow keys to orbit.":
            "Overhead map. Arrow keys pan, plus and minus zoom.");
        if(on && !gpu){
            gpu=document.createElement("canvas");
            gpu.className="ed-scene";gpu.width=1440;gpu.height=1024;
            gpu.setAttribute("aria-hidden","true");
            canvas.after(gpu);
            display.attach(gpu,view=>{gpu=view;},{type:"editor",op:"surface"});
        }
        if(gpu)gpu.hidden=!on;
        filter();resize();
        canvas.focus({preventScroll:true});
    }
    function nav(op,...args){
        if(state && w && h)post("nav",[op,w,h,+mode3d,+$("type").value,+$("through").checked,
            +$("grid").value,+$("whole").checked,$("cut").checked?+$("z").value:100000,...args]);
    }
    const scene=(op,x=0,y=0,z=0,u=0,v=0)=>nav(8,op,x,y,z,u,v);
    function stopFlight(){
        cancelAnimationFrame(flight);flight=null;keys.clear();
    }
    function fly(now){
        if(!keys.size || !mode3d || busy || drag || !root.isConnected)return stopFlight();
        const delta=(a,b)=>Number(keys.has(a))-Number(keys.has(b));
        nav(4,now-previousTime,+(keys.has("ShiftLeft") || keys.has("ShiftRight")),delta("KeyD","KeyA"),
            delta("KeyW","KeyS"),delta("KeyE","KeyQ"),delta("ArrowRight","ArrowLeft"),delta("ArrowUp","ArrowDown"));
        previousTime=now;
        flight=requestAnimationFrame(fly);
    }
    function dirty(){
        $("dirty").textContent=pending?"Unapplied values":state?.dirty?"Unsaved changes":
            state?.revision?"Saved in this browser":"Original map";
    }
    function inspect(){
        const info=state.inspector;
        $("title").textContent=state.selected.title;
        $("fields").replaceChildren(...state.fields.map(([name,value,min,max])=>{
            const label=document.createElement("label"),input=document.createElement("input");
            label.textContent=name;
            input.type="number";input.defaultValue=value;input.required=true;
            input.min=min;input.max=max;
            label.append(input);
            return label;
        }));
        $("route").hidden=!info.route;
        $("edits").hidden=!info.edits;
        $("clone").hidden=$("point").hidden=!info.actor;
        $("copy").hidden=$("paste").hidden=$("clear").hidden=!info.block;
        $("paste").disabled=!info.paste;
        $("gun").hidden=!state.actions.gun;
        $("focus").disabled=!info.focus;
        $("undo").disabled=!state.undo;$("redo").disabled=!state.redo;
        $("play").disabled=$("save").disabled=false;
        pending=false;dirty();
    }
    function filter(){
        $("list").disabled=true;
        worker.postMessage({type:"editor",op:"filter",token:state.actions.token,source:$("search").value.trim(),
            args:[+$("type").value,+mode3d,+matchMedia("(pointer:coarse)").matches,++query]});
    }
    function objects(data){
        if(data.token!==state.actions.token || data.request!==query)return;
        const list=$("list");
        list.replaceChildren(...data.rows.map(([i,label])=>new Option(label,i)));
        list.selectedIndex=data.index;list.disabled=false;
        list.hidden=$("search").hidden=!!data.hidden;
        $("hint").textContent=data.hint;
        if(!mode3d)refresh();
    }
    function resize(){
        w=canvas.width=canvas.clientWidth;h=canvas.height=canvas.clientHeight;
        refresh();
    }
    function focus(){nav(1);}
    function zoom(...args){nav(2,...args);}
    function refresh(){nav(0);}
    function paint(data){
        if(mode3d)return;
        frame=data;
        draw();
        clearTimeout(timer);
        timer=setTimeout(()=>{
            if(data.token!==state.actions.token)return;
            request={id:++seq,w:data.view[0],h:data.view[1],rect:data.rect};
            post("view",[...data.view,seq]);
        },45);
    }
    function draw(){
        if(!state || !frame)return;
        ctx.clearRect(0,0,w,h);
        if(mode3d)return;
        if(bitmap){
            const [scale,x,y]=frame.transform;
            ctx.setTransform(scale,0,0,scale,x,y);
            ctx.imageSmoothingEnabled=false;
            ctx.drawImage(bitmap.image,...bitmap.rect);
            ctx.resetTransform();
        }
        ctx.lineWidth=1.5;
        ctx.beginPath();
        for(const point of frame.route)ctx.lineTo(...point);
        ctx.strokeStyle="#fff4c9";ctx.stroke();
        for(const [x,y,type,r] of frame.markers){
            ctx.beginPath();ctx.arc(x,y,r,0,2*Math.PI);
            ctx.fillStyle=colours[type];ctx.fill();ctx.strokeStyle="#091317";ctx.stroke();
        }
        const s=state.selected;
        if(!frame.selected)return;
        const [x,y,block,radius]=frame.selected;
        ctx.strokeStyle="#ffe176";ctx.lineWidth=2;
        ctx.beginPath();
        if(block)ctx.rect(x-block,y-block,2*block,2*block);
        else ctx.arc(x,y,10,0,2*Math.PI);
        ctx.stroke();
        if(radius>0){ctx.beginPath();ctx.arc(x,y,radius,0,2*Math.PI);ctx.stroke();}
        ctx.font="bold 14px system-ui";
        ctx.strokeStyle="#091317";ctx.lineWidth=4;ctx.fillStyle="#fff1b6";
        if(x<0 || x>w || y<0 || y>h)return;
        const tx=Math.max(6,Math.min(x+13,w-ctx.measureText(s.title).width-6));
        const ty=y<30?y+30:y-17;
        ctx.strokeText(s.title,tx,ty,w-12);ctx.fillText(s.title,tx,ty,w-12);
    }
    function down(e){
        if(!state || busy || e.button>(mode3d?2:1))return;
        if(!e.button && actions.pick(e))return;
        if(e.pointerType==="touch"){
            canvas.setPointerCapture(e.pointerId);
            touches.set(e.pointerId,[e.offsetX,e.offsetY]);
            if(touches.size>1){
                drag=null;refresh();
                return;
            }
        }
        if(drag)return;
        canvas.focus({preventScroll:true});
        canvas.setPointerCapture(e.pointerId);
        const x=e.offsetX,y=e.offsetY;
        if(mode3d){
            const tool=e.button===2?"orbit":e.button===1?"pan":placing?"gun":e.shiftKey?"snap":$("gesture").value;
            drag={id:e.pointerId,x,y,tool,lastX:x,lastY:y,moved:false};
            return;
        }
        drag={id:e.pointerId,x,y};
        nav(5,x,y,e.button);
    }
    function move(e){
        if(touches.has(e.pointerId)){
            const old=touches.get(e.pointerId);
            touches.set(e.pointerId,[e.offsetX,e.offsetY]);
            if(touches.size===2){
                const [,other]=Array.from(touches).find(([id])=>id!==e.pointerId);
                const dist=([x,y])=>Math.hypot(x-other[0],y-other[1]);
                const before=dist(old),after=dist(touches.get(e.pointerId));
                if(before>8 && after>8)zoom(after/before,(old[0]+other[0])/2,(old[1]+other[1])/2);
                return;
            }
        }
        if(!drag || e.pointerId!==drag.id)return;
        if(mode3d){
            const d=drag,x=e.offsetX,y=e.offsetY;
            if(!d.moved && Math.hypot(x-d.x,y-d.y)<4)return;
            d.moved=true;
            if(d.tool==="orbit")scene(2,x-d.lastX,y-d.lastY);
            if(d.tool==="pan")scene(3,x-d.lastX,y-d.lastY);
            if(d.tool==="fly")scene(5,2*(x-d.lastX),2*(d.lastY-y),0,0,0);
            if(d.tool==="edit")scene(6,d.x,d.y,x,y);
            d.lastX=x;d.lastY=y;
            return;
        }
        nav(6,e.offsetX-drag.x,e.offsetY-drag.y);
    }
    function up(e){
        touches.delete(e.pointerId);
        if(!drag || e.pointerId!==drag.id)return;
        const d=drag;
        drag=null;
        if(mode3d){
            if(e.button!==0 || (d.moved && d.tool!=="edit"))return;
            scene(d.tool==="gun"?9:d.tool==="snap"?8:7,d.x,d.y,d.moved?e.offsetX:d.x,d.moved?e.offsetY:d.y);
        }else nav(7,d.x,d.y,e.button);
    }
    function receive(data){
        if(data.type!=="editor")return false;
        if(data.event==="start")start(data);
        else if(data.token!=null && data.token!==state?.actions.token)return true;
        else if(root && data.event==="frame")paint(data);
        else if(root && data.event==="cut")$("z").value=data.z;
        else if(root && data.event==="viewport" && gpu){
            gpu.style.width=data.w+"px";gpu.style.height=data.h+"px";
        }else if(root && data.event==="intent"){
            if(!busy && discard())send(data.op,data.args);else refresh();
        }
        else if(root && data.event==="actions")actions.receive(data);
        else if(root && data.event==="objects")objects(data);
        else if(root && data.event==="copy" && data.token===state.actions.token){
            $("paste").disabled=false;
            status(`Copied block ${data.id}. Select a floor block to replace.`);
        }
        else if(root && data.event==="overhead")changeView(false);
        else if(root && data.event==="image" && request?.id===data.id){
            const image=document.createElement("canvas");
            image.width=request.w;image.height=request.h;
            image.getContext("2d").putImageData(new ImageData(new Uint8ClampedArray(data.pixels.buffer),image.width,image.height),0,0);
            bitmap={...request,image};draw();
        }else if(root && data.event==="error"){
            if(!data.view){
                lock(false);focusNext=false;
                if(mode3d)refresh();
                if(!state)for(const k of ["undo","redo","save","play"])$(k).disabled=true;
            }
            status(data.message);
        }else if(root && data.event==="state"){
            state=data;lock(false);
            if(placing)setGun(false);
            if(data.opened){
                bitmap=request=undefined;
                panel(false);
                $("type").value="-1";$("search").value="";$("cut").checked=false;
                focusNext=true;
            }
            $("level").selectedIndex=data.index;
            inspect();filter();actions.update(state);
            if(focusNext)focus();
            else refresh();
            focusNext=false;
            status(data.saved?"Copy saved in this browser.":mapLabel(data.index));
        }
        return true;
    }
    function close(){
        stopFlight();actions?.close();
        clearTimeout(timer);observer?.disconnect();root?.remove();nodes.clear();
        root=state=bitmap=null;
    }
    return {receive,close};
}
