/* Classic script. Leave the game canvas alone until --editor actually starts. */
function createTPMEditor(host,worker,display){
    let root,ctx,canvas,observer,levels,count,state,timer,bitmap,request,needsRaster=false;
    let actions,gpu,mode3d=false,placing=false,frame,flight,paintId;
    let seq=0,w,h,busy=true,form,query=0,focusNext,rows=[],waitingList;
    const nodes=new Map();
    function $(id){
        if(!nodes.has(id))nodes.set(id,root.querySelector(`[data-ed="${id}"]`));
        return nodes.get(id);
    }
    const types=["Player start","Actors","Route points","Triggers","Cameras","Sound emitters",
                 "Movers","Terrain blocks","Mission events"];
    const colours=["#fff39b","#91e6ff","#fff4c9","#ff997a","#cbbafa","#84ffc6","#ffbd65","","#f9a2de"];
    const post=(op,args=[],source)=>worker.postMessage({type:"editor",op,args,source,token:state?.actions.token??0});
    const status=text=>$("status").textContent=text;
    const discard=()=>!form.discard || confirm(form.discard);
    function lock(value){
        busy=value;
        $("tools").disabled=value;
        $("inspector").disabled=value || !state;
        $("nav").disabled=value || !state;
        nav(12,[+value]);
        stopFlight();
    }
    function send(op,args){
        if(busy)return;
        if(op==="save" || op==="play")status("Saving copy…");
        lock(true);
        post(op,args);
    }
    function leave(op,args){
        if(busy)return;
        if(form?.leave && !confirm(form.leave))return;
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
            <button data-ed="help">Help (F1)</button>
            <dialog data-ed="guide" aria-label="Map editor help">
              <strong>Map editor help</strong><p data-ed="context"></p>
              <p>With the map focused, press F to focus the selection, T for overhead, or [ and ] to change the cut height by 256.</p>
              <p>Save copy keeps your changes in this browser. F5 saves and starts a playtest. Escape cancels placement.</p>
              <form method="dialog"><button>Close help</button></form>
            </dialog>
          </fieldset>
          <footer><span data-ed="status" role="status">Opening map…</span><span data-ed="dirty"></span></footer>`;
        host.append(root);
        actions=createEditorActions(root,worker,post,()=>form.blocked);
        canvas=root.querySelector("canvas");
        ctx=canvas.getContext("2d",{willReadFrequently:true});
        $("mode").onclick=()=>{actions.cancel();changeView(!mode3d);};
        $("help").onclick=()=>$("guide").showModal();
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
                if(form.blocked && (op==="save" || op==="play"))return status(form.blocked);
                if(discard())send(op);
            };
        }
        $("copy").onclick=()=>post("copy");
        $("type").add(new Option("All objects",-1));
        types.forEach((name,i)=>$("type").add(new Option(name,i)));
        $("type").onchange=()=>{$("search").value="";filter();refresh();};
        $("search").oninput=()=>{filter();if(!mode3d)refresh();};
        $("list").onchange=()=>{
            if($("list").value && discard()){focusNext=true;send("choose",[+$("list").value,query]);}
            else filter();
        };
        function draft(){
            const fields=Array.from($("fields").querySelectorAll("input,select"));
            if(state.inspector.mission)post("eventDraft",[fields.length],fields.map(f=>f.type==="checkbox"?String(+f.checked):f.value));
            else post("draft",fields.map(f=>f.valueAsNumber));
        }
        $("fields").oninput=()=>{dirty(1);draft();};
        $("form").onreset=()=>{dirty(0);post("draft");};
        $("form").onsubmit=e=>{
            e.preventDefault();
            draft();
            send("apply",[+$("whole").checked]);
        };
        $("focus").onclick=focus;
        $("in").onclick=()=>nav(2,[1]);
        $("out").onclick=()=>nav(2,[-1]);
        $("cut").onchange=refresh;
        $("z").onchange=()=>{$("cut").checked=true;refresh();};
        canvas.onwheel=e=>{
            e.preventDefault();
            nav(11,[e.deltaY,e.offsetX,e.offsetY]);
        };
        for(const [i,name] of ["pointerdown","pointermove","pointerup","pointercancel","lostpointercapture"].entries()){
            canvas.addEventListener(name,e=>{
                if(!state || busy)return;
                if(!i){
                    canvas.focus({preventScroll:true});
                    canvas.setPointerCapture(e.pointerId);
                }
                nav(Math.min(i+3,6),[e.pointerId,e.offsetX,e.offsetY,e.button,+(e.pointerType==="touch"),
                    +e.shiftKey,$("gesture").selectedIndex]);
            });
        }
        canvas.oncontextmenu=e=>e.preventDefault();
        canvas.onblur=blur;
        window.addEventListener("blur",blur);
        root.onkeydown=root.onkeyup=e=>{
            e.stopPropagation();
            if(e.type==="keyup"){
                nav(9,[+(e.target===canvas),+(e.ctrlKey||e.metaKey),+e.shiftKey,0,performance.now()],e.code+"\n"+e.key);
                return;
            }
            if(e.defaultPrevented || e.isComposing || $("guide").open || e.altKey)return;
            const map=e.target===canvas,mod=e.ctrlKey || e.metaKey,input=e.target.matches("input,textarea,select,[contenteditable]");
            if(input && /^F[15]$/.test(e.key))return;
            if(e.target.closest('[data-ed="actions"]'))return;
            if(e.type==="keydown" && !mod && !e.shiftKey && e.key==="Enter" && (e.target===$("z") || e.target===$("list"))){
                e.preventDefault();
                if(e.target===$("z"))$("z").onchange();else $("focus").click();
                return;
            }
            if(e.type==="keydown" && ((mod && (!map || !/^[szy]$/i.test(e.key))) ||
                (e.shiftKey && /^F[15]$/.test(e.key))))return;
            // Browser defaults must be suppressed synchronously, before the worker replies.
            if(/^F[15]$/.test(e.key) || (mod && map && /^[szy]$/i.test(e.key)) ||
               (map && (/^(Arrow|[+=-])/.test(e.key) || (mode3d && /^(Key[WASDQE]|Shift)/.test(e.code)))))
                e.preventDefault();
            nav(8,[+map,+mod,+e.shiftKey,+input,performance.now()],e.code+"\n"+e.key);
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
        blur();clearTimeout(timer);
        mode3d=on;
        $("mode").textContent=on?"Overhead":"3D view";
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
    function nav(op,args=[],source){
        if(state && w && h)post("nav",[op,w,h,+mode3d,+$("type").value,+$("through").checked,
            +$("grid").value,+$("whole").checked,$("cut").checked?+$("z").value:100000,...args],source);
    }
    function blur(){stopFlight();nav(7);}
    function stopFlight(){
        cancelAnimationFrame(flight);flight=null;
    }
    function fly(now){
        nav(10,[now]);
        flight=requestAnimationFrame(fly);
    }
    function dirty(index){
        form=state.forms[index];
        $("dirty").textContent=form.status;
    }
    function inspect(){
        const info=state.inspector;
        $("title").textContent=state.selected.title;
        $("fields").replaceChildren(...state.fields.map(([name,value,min,max,type="number",options])=>{
            const label=document.createElement("label"),input=document.createElement(type==="select"?"select":"input");
            label.textContent=name;
            if(options?.length){
                for(const [id,text] of options)input.add(new Option(`${text} (${id})`,id,id===+value,id===+value));
            }else{
                input.type=type;
                if(type==="checkbox")input.defaultChecked=value==="1";
                else input.defaultValue=value;
                if(type==="number"){input.required=true;input.min=min;input.max=max;}
            }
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
        dirty(0);
    }
    function filter(){
        $("list").disabled=true;
        worker.postMessage({type:"editor",op:"filter",token:state.actions.token,source:$("search").value.trim(),
            args:[+$("type").value,+mode3d,+matchMedia("(pointer:coarse)").matches,++query]});
    }
    function objects(data){
        if(data.token!==state.actions.token || data.request!==query)return;
        if(!mode3d && !bitmap){
            // Let the first terrain request reach the worker before laying out
            // thousands of options. Never leave search waiting on a failed image.
            waitingList=data;
            return;
        }
        showObjects(data);
    }
    function showObjects(data){
        if(data.token!==state.actions.token || data.request!==query)return;
        const list=$("list");
        if(rows.length!==data.rows.length || data.rows.some(([id,text],i)=>rows[i][0]!==id || rows[i][1]!==text)){
            rows=data.rows;
            list.replaceChildren(...rows.map(([i,label])=>new Option(label,i)));
        }
        list.selectedIndex=data.index;list.disabled=false;
        $("context").textContent=data.help;
        $("hint").textContent=data.hint;
    }
    function resize(){
        w=canvas.width=canvas.clientWidth;h=canvas.height=canvas.clientHeight;
        refresh();
    }
    function focus(){nav(1);}
    function refresh(){nav(0);}
    function paint(data){
        if(mode3d)return;
        frame=data;
        needsRaster=true;
        clearTimeout(timer);
        const raster=()=>{
            if(data.token!==state.actions.token)return;
            request={id:++seq,w:data.view[0],h:data.view[1],rect:data.rect,frame:data};
            post("view",[...data.view,seq]);
        };
        if(!bitmap){raster();return;}
        scheduleDraw();
        timer=setTimeout(raster,45);
    }
    function scheduleDraw(){
        if(!paintId)paintId=requestAnimationFrame(()=>{paintId=0;draw();});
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
    function receive(data){
        if(data.type!=="editor")return false;
        if(data.event==="start")start(data);
        else if(data.token!=null && data.token!==state?.actions.token)return true;
        else if(root && data.event==="frame")paint(data);
        else if(root && data.event==="flight"){
            stopFlight();
            if(data.on && !busy)flight=requestAnimationFrame(fly);
        }else if(root && data.event==="pick")actions.pick(data.x,data.y);
        else if(root && data.event==="button"){
            if(data.name==="top"){if(mode3d)$("mode").click();$("focus").click();}
            else if(data.name!=="escape")$(data.name).click();
            else if(!actions.cancel()){
                if(placing)setGun(false);
                panel(false);refresh();
            }
        }
        else if(root && data.event==="cut"){
            $("z").value=data.z;
            if(data.enable)$("z").onchange();
        }
        else if(root && data.event==="viewport" && gpu){
            gpu.style.width=data.w+"px";gpu.style.height=data.h+"px";
        }else if(root && data.event==="intent"){
            if(!busy && discard())send(data.op,data.args);else refresh();
        }
        else if(root && data.event==="actions")actions.receive(data);
        else if(root && data.event==="objects")objects(data);
        else if(root && data.event==="copy"){
            $("paste").disabled=false;
            status(`Copied block ${data.id}. Select a floor block to replace.`);
        }
        else if(root && data.event==="deviceLost"){
            actions.cancel();
            if(placing)setGun(false);
            $("mode").disabled=true;
            if(mode3d)changeView(false);
            status("3D stopped. Your edits are still here. Save a copy, then close and reopen the editor to restart 3D.");
        }
        else if(root && data.event==="overhead")changeView(false);
        else if(root && data.event==="image" && request?.id===data.id){
            if(request.frame===frame)needsRaster=false;
            const image=document.createElement("canvas");
            image.width=request.w;image.height=request.h;
            image.getContext("2d",{willReadFrequently:true}).putImageData(new ImageData(new Uint8ClampedArray(data.pixels.buffer),image.width,image.height),0,0);
            bitmap={...request,image};scheduleDraw();
            if(waitingList){
                const pending=waitingList;waitingList=null;
                requestAnimationFrame(()=>requestAnimationFrame(()=>{if(root)showObjects(pending);}));
            }
        }else if(root && data.event==="error"){
            if(waitingList){showObjects(waitingList);waitingList=null;}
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
                bitmap=request=waitingList=frame=undefined;
                panel(false);
                $("type").value="-1";$("search").value="";$("cut").checked=false;
                focusNext=true;
            }
            $("level").selectedIndex=data.index;
            if(data.inspect)inspect();
            else dirty(0);
            if(data.redraw || $("list").disabled)filter();
            actions.update(state);
            if(focusNext)focus();
            else if(data.redraw || (!mode3d && needsRaster))refresh();
            focusNext=false;
            status(data.saved?"Copy saved in this browser.":mapLabel(data.index));
        }
        return true;
    }
    function close(){
        cancelAnimationFrame(paintId);
        window.removeEventListener("blur",blur);
        stopFlight();actions?.close();
        clearTimeout(timer);observer?.disconnect();root?.remove();nodes.clear();
        root=state=bitmap=null;
    }
    return {receive,close};
}
