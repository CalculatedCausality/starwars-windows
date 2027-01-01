// Only input lives here. Menus, hit targets, movement and combat belong to C.
function createTouchControls(host, root, activeWorker) {
    const phone = matchMedia("(pointer: coarse)");
    const portrait = matchMedia("(orientation: portrait)");
    let enabled = phone.matches, screen, stick, tray;
    const touches = new Map(), held = new Map();
    const arrows = [37,39,38,40], walk = [65,68,87,83];
    // These modes get an extra Escape on blur. The river and lost missions
    // pause on WM_KILLFOCUS itself, so a second toggle would resume play.
    const live = ["walk","scene","reply","parked","flying","stap","flight","boarding","race","gun","build","wave"];
    const play = () => enabled && live.includes(screen?.mode);
    const pointing = ["menu","choices","build","wave","hangar","inventory","log","movie","continue"];
    const pause = ["Pause",27,"Ⅱ"], back = ["Back",27,"↶"], ok = ["Select",13,"Select"];
    const prev = ["Previous",38,"▲"], next = ["Next",40,"▼"];
    const left = ["Left",37,"◀"], right = ["Right",39,"▶"];
    const use = ["Use",69], fire = ["Fire",1], jump = ["Jump",32], boost = ["Boost",32];
    const guns = ["Swap gun",9], mount = ["Mount",69];
    const stap = {stick:walk, top:[pause], buttons:[["Exit",69],boost,fire]};
    const layouts = {
        walk:     {stick:walk, top:[pause,["Items",73],["Weapon",88]], buttons:[use,["Push",81],jump,["Block",2],["Attack",1]]},
        scene:    {top:[pause], buttons:[use]},
        reply:    {top:[pause], buttons:[prev,next,["Reply",13]]},
        race:     {stick:walk, top:[pause], buttons:[["Brake",83],boost,["Gas",87]]},
        river:    {stick:walk, top:[pause], buttons:[jump]},
        lostFoot: {stick:walk, top:[pause], buttons:[use,jump,["Block",2],["Attack",1]]},
        lostRocket:{stick:walk, top:[pause], buttons:[use,jump,fire]},
        stap, lostSTAP: stap,
        lostAAT:  {stick:walk, top:[pause], buttons:[["Exit",69],["Cannon",32],fire]},
        parked:   {top:[pause], buttons:[["Exit",69],["Take off",87]]},
        flying:   {stick:arrows, top:[pause], buttons:[["Land",69],["Brake",83],["Faster",87],boost,fire]},
        flight:   {stick:arrows, top:[pause,["Scores",9]], buttons:[use,["Brake",83],["Launch",87],boost,["Missile",2],fire]},
        boarding: {stick:walk, top:[pause,["Scores",9]], buttons:[left,right,use,fire]},
        gun:      {stick:arrows, top:[pause,guns], buttons:[["Leave",69],["Zoom",2],fire]},
        hangar:   {top:[back], buttons:[guns,mount]},
        build:    {top:[pause], buttons:[["Bridge",82],["Refund",46],mount,["Wave",32]]},
        wave:     {top:[pause], buttons:[mount]},
        menu:     {directions:[prev,next], buttons:[back,ok]},
        choices:  {directions:[prev,next], buttons:[back,ok]},
        inventory:{directions:[prev,next,left,right], buttons:[["Log",9],back]},
        log:      {directions:[prev,next], buttons:[back]},
        movie:    {buttons:[["Skip",32]]},
        continue: {buttons:[["Continue",13]]}
    };
    function send(worker, msg, key, pos=0, dx=0, dy=0, latch=false) {
        worker.postMessage({type:"input",event:[msg,key,pos],dx,dy,touch:true,latch});
    }
    function change(t, keys) {
        for (const key of t.keys) if (!keys.includes(key)) {
            const n = held.get(key)-1;
            if (n) held.set(key,n);
            else {
                held.delete(key);
                if (key===1 || key===2) send(t.worker,key===1?514:517,0);
                else send(t.worker,257,key);
            }
        }
        for (const key of keys) if (!t.keys.includes(key)) {
            const n = held.get(key) || 0;
            held.set(key,n+1);
            if (!n) {
                if (key===1 || key===2) send(t.worker,key===1?513:516,key);
                else send(t.worker,256,key,0,0,0,
                    ["walk","reply","scene","parked","flying","stap"].includes(screen.mode) && ![27,73].includes(key));
            }
        }
        t.keys=keys;
    }
    function finish(id) {
        const t=touches.get(id);
        if (!t) return;
        change(t,[]);
        if (t.drag) send(t.worker,514,0,t.pos);
        if (t.element===stick) stick.firstChild.style.transform="";
        if (t.element!==host) t.element.classList.remove("pressed");
        touches.delete(id);
    }
    function cancel() {
        for (const id of touches.keys()) finish(id);
    }
    function start(e,element) {
        const worker=activeWorker();
        if (!worker || e.button!==0) return;
        e.preventDefault();
        element.setPointerCapture(e.pointerId);
        const t={element,worker,keys:[],x:e.clientX,y:e.clientY};
        touches.set(e.pointerId,t);
        if (element!==host) element.classList.add("pressed");
        return t;
    }
    function axis(t,e) {
        const r=stick.getBoundingClientRect(), radius=r.width/2;
        const x=e.clientX-r.left-radius,y=e.clientY-r.top-radius;
        const dist=Math.hypot(x,y), scale=Math.min(1,.59*radius/(dist||1));
        stick.firstChild.style.transform=`translate(${x*scale}px,${y*scale}px)`;
        const dir=layouts[screen.mode].stick, keys=[];
        if (dist>.18*radius) {
            if (Math.abs(x)>dist*.39) keys.push(dir[x<0?0:1]);
            if (Math.abs(y)>dist*.39) keys.push(dir[y<0?2:3]);
            if (screen.mode==="walk" && y<-.7*radius) keys.push(16);
        }
        change(t,keys);
    }
    function position(e) {
        const r=host.querySelector("canvas").getBoundingClientRect();
        return (Math.floor((e.clientX-r.left)*1280/r.width)&65535) |
               (Math.floor((e.clientY-r.top)*720/r.height)<<16);
    }
    host.addEventListener("pointerdown",e=>{
        if (e.pointerType!=="touch" || e.target!==host.firstElementChild || !screen) return;
        if (!enabled) {enabled=true; render();}
        const t=start(e,host);
        if (!t) return;
        if (pointing.includes(screen.mode)) {
            t.pos=position(e);
            send(t.worker,513,1,t.pos);
            t.drag=true;
        }
    });
    window.addEventListener("pointermove",e=>{
        const t=touches.get(e.pointerId);
        if (!t) return;
        if (t.element===stick) return axis(t,e);
        if (t.element!==host) return;
        const r=host.querySelector("canvas").getBoundingClientRect();
        if (["flight","flying","boarding","gun"].includes(screen.mode)) {
            send(t.worker,512,0,0,(e.clientX-t.x)*1280/r.width,(e.clientY-t.y)*720/r.height);
            t.x=e.clientX;t.y=e.clientY;
        }
        if (screen.mode==="walk") {
            const dx=e.clientX-t.x,dy=e.clientY-t.y;
            change(t,[Math.abs(dx)>12 && (dx<0?65:68),Math.abs(dy)>12 && (dy<0?38:40)].filter(Boolean));
        }
    });
    for (const event of ["pointerup","pointercancel","lostpointercapture"])
        window.addEventListener(event,e=>finish(e.pointerId));
    window.addEventListener("resize",cancel);
    function element(parent,tag,cls) {
        const node=document.createElement(tag);
        node.className=cls;
        parent.append(node);
        return node;
    }
    function button(group,[name,key,mark]) {
        const node=element(group,"button",key===1?"primary":"");
        node.type="button";
        node.setAttribute("aria-label",name);
        node.textContent=mark || name;
        node.onpointerdown=e=>{
            const t=start(e,node);
            if (t) change(t,[key]);
        };
        // Screen readers and keyboard activation have no pointer sequence.
        node.onclick=e=>{
            const worker=activeWorker();
            if (e.detail || !worker) return;
            const t={worker,keys:[]};
            change(t,[key]);change(t,[]);
        };
        return node;
    }
    function menuRows() {
        // Keep the native viewport intact. In portrait there is space below
        // it for finger-sized targets with exactly the game's own labels.
        if (!tray) return;
        const scroll=tray.scrollTop;
        tray.replaceChildren();
        if (screen.note) element(tray,"div","note").textContent=screen.note;
        screen.rows.forEach(({label,y,disabled},i)=>{
            const b=element(tray,"button",i===screen.row?"selected":"");
            b.textContent=label;b.disabled=disabled;
            b.onclick=()=>{
                const w=activeWorker();
                if (!w) return;
                send(w,513,1,640|(y<<16));send(w,514,0,640|(y<<16));
            };
        });
        tray.scrollTop=scroll;
    }
    function render() {
        cancel();root.replaceChildren();stick=tray=null;
        const mode=screen?.mode, layout=layouts[mode];
        root.hidden=!enabled || !layout;
        host.classList.toggle("phone",!root.hidden);
        root.dataset.mode=mode || "";
        if (root.hidden) return;
        const top=element(root,"div","top");
        if (document.fullscreenEnabled) {
            const full=element(top,"button","full");
            full.textContent="⛶";full.setAttribute("aria-label","Toggle fullscreen");
            full.onclick=()=>{
                const change=document.fullscreenElement?document.exitFullscreen():document.documentElement.requestFullscreen();
                change?.catch(console.warn);
            };
        }
        for (const spec of layout.top || []) button(top,spec);
        if ((mode==="menu" || (mode==="choices" && screen.rows.length)) && portrait.matches) {
            tray=element(root,"nav","rows");
            tray.setAttribute("aria-label","Game menu");
            menuRows();
            return;
        }
        if (layout.stick) {
            stick=element(root,"div","stick");
            stick.setAttribute("aria-label","Move");
            element(stick,"span","thumb");
            stick.onpointerdown=e=>{
                if (stick.classList.contains("pressed"))return;
                const t=start(e,stick);
                if (t) axis(t,e);
            };
        }
        if (layout.directions) {
            const directions=element(root,"div","directions");
            for (const spec of layout.directions) button(directions,spec);
        }
        const group=element(root,"div","buttons");
        for (const spec of layout.buttons) if (spec!==back || !screen.title) button(group,spec);
    }
    portrait.addEventListener("change",render);
    phone.addEventListener("change",()=>{enabled=phone.matches;render();});
    return {cancel,playing:play,show(next){
        const same=next && screen?.mode===next.mode && screen.page===next.page && screen.title===next.title;
        screen=next;
        if (same) menuRows();
        else render();
    }};
}
