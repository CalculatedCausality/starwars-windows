/* The modal owns drafts only. Native readers populate each tool on demand.
   Only the worker applies edits, using the document's regular undo history. */
function createEditorActions(root,worker){
    const get=name=>root.querySelector(`[data-ed="${name}"]`);
    const tools=get("actions");
    const titles=["Links","Script","Dialogue","Switches","Mission rules","Items","Platforms"];
    let state,panel,tool,pending,reply,dirty=false,playing=false,focusTarget,placement;
    const el=(tag,text="")=>Object.assign(document.createElement(tag),{textContent:text});
    const note=text=>el("p",text);
    const button=(label,onclick)=>Object.assign(el("button",label),{type:"button",onclick});
    function field(name,control){
        const label=el("label",name);
        label.append(control);
        return label;
    }
    function fill(select,rows,id){
        select.replaceChildren(...rows.map(([value,label])=>new Option(label,value)));
        if(id!=null && rows.some(r=>r[0]===id))select.value=id;
        select.disabled=!rows.length;
        return select;
    }
    function list(rows=[],id,size=1){
        return fill(Object.assign(el("select"),{size}),rows,id);
    }
    function number(value,min=-32768,max=32767){
        return Object.assign(el("input"),{type:"number",value,min,max,required:true});
    }
    const search=()=>Object.assign(el("input"),{type:"search"});
    const group=(...children)=>{
        const row=el("div");
        row.className="ed-action-row";
        row.append(...children);
        return row;
    };
    const columns=(...children)=>{
        const row=group(...children);
        row.className="ed-action-columns";
        return row;
    };
    const dialog=el("dialog"),title=el("h2"),body=el("fieldset"),status=el("p");
    dialog.className="ed-actions";
    title.id="ed-action-title";
    dialog.setAttribute("aria-labelledby",title.id);
    status.setAttribute("role","status");
    const cancel=button("Close",dismiss);
    dialog.append(group(title,cancel),status,body);
    root.append(dialog);
    function report(message){
        status.textContent=message;
        if(message)dialog.scrollTop=0;
    }
    function send(command,values=[],source){
        if(pending)return;
        if(!["inspect","play","stop"].includes(command)){
            for(const input of body.querySelectorAll("input:enabled")){
                if(!input.closest("[hidden]") && !input.reportValidity())return;
            }
        }
        pending=command;
        cancel.disabled=body.disabled=true;
        report(command==="inspect"?"Reading level…":"");
        worker.postMessage({type:"editor",op:"actions",args:[],token:state.actions.token,
            command,values,source});
    }
    function dismiss(){
        if(pending || (dirty && !confirm("Discard the changes you haven’t applied?")))return;
        if(playing)send("stop");
        dialog.close();
        dirty=false;
    }
    dialog.oncancel=e=>{e.preventDefault();dismiss();};
    dialog.onkeydown=e=>{
        e.stopPropagation();
        if(e.key==="F5" || ((e.ctrlKey || e.metaKey) && e.key.toLowerCase()==="s"))e.preventDefault();
        if(tool===2 && e.altKey && ["p","l"].includes(e.key.toLowerCase())){
            e.preventDefault();
            const preview=body.querySelector(`[data-preview="${e.key.toLowerCase()}"]`);
            if(preview && !preview.closest("[hidden]"))preview.click();
        }
    };
    function open(i){
        if(pending)return;
        if(placement)endPlacement();
        const fields=get("fields");
        if(fields && Array.from(fields.querySelectorAll("input")).some(x=>x.value!==x.defaultValue)){
            get("status").textContent="Apply or reset the property changes first.";
            return;
        }
        tool=i;dirty=false;
        title.textContent=titles[i];
        body.replaceChildren();
        dialog.showModal();
        send("inspect",[i]);
    }
    function receive(data){
        if(!pending || data.command!==pending)return;
        if(data.error){
            pending=null;
            cancel.disabled=body.disabled=false;
            report(data.error);
            if(dialog.open && tool===4){
                const line=/line\s+(\d+)/i.exec(data.error);
                if(line)selectLine(body.querySelector("textarea"),+line[1]);
            }
            return;
        }
        reply=data;
    }
    function update(next){
        state=next;
        if(!next.actions)return;
        if(placement)endPlacement();
        if(!tools.childElementCount){
            titles.forEach((name,i)=>tools.append(button(name,()=>open(i))));
        }
        Array.from(tools.children).forEach((control,i)=>{
            control.hidden=(i<2 && next.actions.actor<0) || (i>=4 && !!next.original);
        });
        if(focusTarget){
            if(next.selected.type===focusTarget.type && next.selected.id===focusTarget.id)
                get("focus").click();
            focusTarget=null;
        }
        if(!reply)return;
        const {command,panel:data}=reply;
        pending=reply=null;
        body.disabled=cancel.disabled=false;
        playing=command==="play";
        report("");
        if(command==="inspect"){
            panel=data;
            [links,script,dialogue,switches,rules,items,motion][tool]();
            dialog.scrollTop=0;
            if(!body.contains(document.activeElement))body.querySelector("input,select,textarea")?.focus();
        }else if(command!=="play" && command!=="stop"){
            dirty=false;dialog.close();
        }
    }
    function go(type,id,point=0){
        focusTarget={type,id};
        dialog.close();
        get("map")?.click();
        worker.postMessage({type:"editor",op:"select",args:[type,id,point],token:state.actions.token});
    }
    function movers(){
        const byId=new Map(state.items.filter(i=>i.type===6).map(i=>[i.id,i.title]));
        return Array.from({length:state.actions.movers},(_,i)=>[i,byId.get(i)||`Signal ${i+1}`]);
    }
    function links(){
        const kind=list(panel.links.map((k,i)=>[i,k.name])),slot=list(),target=list();
        const current=note(""),goTo=button("Go to target",()=>{});
        const apply=button("Change link",()=>send("link",[+kind.value,+slot.value,+target.value]));
        function show(){
            const k=+kind.value,id=panel.links[k].slots[+slot.value],type=[1,2,3,5,1,6][k];
            const objects=state.items.filter(i=>i.type===type && (k!==3 || i.id!==0));
            const value=i=>k===1?i.point:k===2?i.id+1:i.id;
            const rows=k===5?movers().map(([i,name])=>[i,`State ${i}: ${name}`]):
                objects.filter(i=>k===4?i.id!==state.actions.actor:value(i)<=255).map(i=>[value(i),i.title]);
            if(k===2 || k===3)rows.unshift([0,"Unused"]);
            if(k===4)rows.unshift([-1,"No link"]);
            fill(target,rows,id);
            const match=objects.find(i=>value(i)===id || (k===1 && id===objects.length && i.point===0));
            current.textContent=`Current: ${rows.find(r=>r[0]===id)?.[1]??match?.title??`Unknown target ${id}`}`;
            if(k===0)current.textContent+=". Choose the same model and starting state.";
            goTo.disabled=!match?.located;
            goTo.onclick=()=>go(match.type,match.id,match.point);
            target.onchange=()=>{apply.disabled=!rows.length || +target.value===id;};
            target.onchange();
        }
        kind.onchange=()=>{
            fill(slot,panel.links[+kind.value].slots.map((id,i)=>[i,`${i}: ${id===-1?"Free":id}`]));
            show();
        };
        slot.onchange=show;
        body.append(note(`Actor ${state.actions.actor}`),columns(field("Link type",kind),field("Slot",slot)),
            current,field("New target",target),group(apply,goTo));
        kind.onchange();
    }
    function scope(id){
        const actors=panel.actors.flatMap((script,i)=>script===id?[i]:[]);
        const names=actors.length?`Starting actors: ${actors.slice(0,12).join(", ")}${actors.length>12?"…":""}.`:
            "No starting actors.";
        return `${names} Changes affect every actor using script ${id}.`;
    }
    function line(id){return `#${id} ${panel.lines[id]?.text||""}`;}
    function describe(s,i){
        const args=s.fields.map(f=>f.value);
        const branch=s.question?` (else ${s.target<0?"stop":`step ${s.target}`})`:
            s.target>=0?` → ${s.target}`:"";
        const index={56:2,57:0,59:1}[s.op];
        return `${i}: ${s.name} ${args.join(" ")}${branch}${index==null?"":` ${line(args[index])}`}`;
    }
    function inventory(s){
        if(s.op===54 && s.fields[0].value===18 && s.fields[1].edit)return 1;
        return [60,61,72,73].includes(s.op) && s.fields[0].edit?0:-1;
    }
    function itemRows(source,low=0,high=65535){
        return source.filter(([id])=>id>=low && id<=high).map(([id,name])=>[id,`${name} (${id})`]);
    }
    function script(){
        const home=state.actions.home;
        const scripts=list(panel.scripts.map((s,i)=>[i,`Script ${i}${i===home?" (selected actor)":""}`]),home);
        const find=search(),steps=list([],null,9),details=el("div"),users=note("");
        function show(){
            details.replaceChildren();
            dirty=false;
            steps.disabled=!steps.options.length;
            find.disabled=scripts.disabled=false;
            if(!steps.value){details.append(note("No matching steps."));return;}
            const id=+scripts.value,i=+steps.value,s=panel.scripts[id][i],arg=inventory(s);
            details.append(note(describe(s,i)));
            const fields=s.fields.map((f,j)=>{
                const control=arg===j?list(itemRows(arg?panel.messages:panel.items,f.low,f.high),f.value):
                    s.op===60 && j===1 && arg===0?list([[0,"Take"],[1,"Give"]],f.value):
                    number(f.value,f.low,f.high);
                control.disabled=!f.edit || id!==home;
                details.append(field(j===arg?(arg?"Message only":"Inventory item"):f.name,control));
                return control;
            });
            if(!s.fields.some(f=>f.edit) || id!==home)
                details.append(note(id!==home?"Select an actor using this script to edit it.":"This step is read-only."));
            else details.append(button("Apply step",()=>{
                if(confirm(`Change step ${i} in script ${id}?\n${users.textContent}`))
                    send("step",[id,i,...fields.map(f=>+f.value)]);
            }));
        }
        details.oninput=()=>{
            dirty=true;
            steps.disabled=find.disabled=scripts.disabled=true;
            if(!details.querySelector("button[data-reset]")){
                const reset=button("Reset",show);
                reset.dataset.reset="";
                details.append(reset);
            }
        };
        function filter(){
            const id=+scripts.value;
            users.textContent=scope(id);
            const rows=panel.scripts[id].map((s,i)=>{
                let text=describe(s,i);
                const j=inventory(s);
                if(j>=0){
                    const name=(j?panel.messages:panel.items).find(([v])=>v===s.fields[j].value)?.[1];
                    const action=j?"Message only":s.op===61?"Check":s.op===72 || (s.op===60 && s.fields[1].value)?"Give":"Take";
                    text+=` ${j?"":"Inventory "}${action}: ${name}`;
                }
                return [i,text];
            }).filter(([,text])=>text.toLowerCase().includes(find.value.trim().toLowerCase()));
            fill(steps,rows,rows[0]?.[0]);show();
        }
        steps.onchange=show;scripts.onchange=find.oninput=filter;
        body.append(columns(field("Script",scripts),field("Find a step or item",find)),users,
            field("Steps",steps),details);
        filter();
    }
    // Follow only a SET/END returning to the same CHOOSE, as in conversations.h.
    function follow(t,dest){
        const steps=panel.scripts[t.script];
        if(steps[dest]?.op!==12 || steps[dest+1]?.op!==10)return -1;
        const [variable,value]=steps[dest].fields.map(f=>f.value);
        if(variable<0 || variable>=5)return -1;
        for(let i=t.step-2;i>0 && steps[i].op!==1;i--){
            if(steps[i].op!==16 || steps[i].fields[0].value!==variable)continue;
            let hit=false,match=-1;
            for(let j=i+1;steps[j]?.op===17;j=steps[j].target){
                if(j+1===t.step)hit=true;
                if(match<0 && steps[j].fields[0].value===value)match=j+1;
            }
            if(hit)return panel.talks.findIndex(x=>x.script===t.script && x.step===match);
        }
        return -1;
    }
    function dialogue(){
        const {talks,lines}=panel;
        if(!talks.length){body.append(note("This level has no scripted conversations."));return;}
        const find=search(),prompts=list(),slots=list(),lookup=search(),library=list([],null,5);
        const detail=note(""),preview=note(""),users=note(""),draft=el("div");
        const play=button("Play prompt",()=>send("play",[ids[+slots.value]]));
        const hear=button("Play line",()=>send("play",[+library.value]));
        play.dataset.preview="p";hear.dataset.preview="l";
        const jump=button("Follow reply",()=>{find.value="";filter(next);});
        const apply=button("Apply dialogue",()=>send("talk",[talk.script,talk.step,...ids]));
        const reset=button("Reset",load);
        const assign=button("Use as prompt",()=>{
            const slot=+slots.value,id=+library.value,other=ids.indexOf(id);
            if(other>0)ids[other]=ids[slot];
            ids[slot]=id;
            show(slot);
        });
        let talk,ids,next;
        function choose(){
            const slot=+slots.value,id=+library.value,other=ids.indexOf(id);
            preview.textContent=library.value?`Recording ${lines[id].speech}: ${line(id)}`:"No matching lines.";
            hear.disabled=!library.value;
            assign.disabled=!library.value || other===slot || other===0 || (!slot && other>0);
            assign.textContent=!slot?"Use as prompt":other>0 && other!==slot?"Swap replies":"Use as reply";
        }
        function searchLines(){
            const rows=[];
            lines.forEach(({text},i)=>{
                if(text && line(i).toLowerCase().includes(lookup.value.trim().toLowerCase()))rows.push([i,line(i)]);
            });
            const current=ids[+slots.value];
            fill(library,rows,rows.some(([id])=>id===current)?current:rows[0]?.[0]);choose();
        }
        function describeSlot(){
            const slot=+slots.value,id=ids[slot],dest=talk.dest[slot],steps=panel.scripts[talk.script];
            const path=[];
            for(let i=dest;steps[i] && i<dest+8;i++){
                const step=steps[i];
                path.push(describe(step,i));
                if(step.question || step.op===9 || step.op===10)break;
            }
            next=slot?follow(talk,dest):-1;
            jump.disabled=dirty || next<0;
            detail.textContent=`Recording ${lines[id].speech}: ${line(id)}\n`+
                (slot?"On choosing this reply: ":"If the conversation cannot start: ")+
                (path.join(" / ")||"Stop this frame.")+
                (next<0?"":`\nMatching prompt: ${line(talks[next].ids[0])}`);
            play.textContent=slot?"Play reply":"Play prompt";
            searchLines();
        }
        function show(slot){
            dirty=ids.some((id,i)=>id!==talk.ids[i]);
            find.disabled=prompts.disabled=dirty;
            reset.disabled=apply.disabled=!dirty;
            fill(slots,ids.map((id,i)=>[i,`${id!==talk.ids[i]?"* ":""}${i?`Reply ${i}`:"Prompt"}: ${line(id)}`]),slot);
            describeSlot();
        }
        function load(){
            draft.hidden=!prompts.value;
            if(draft.hidden){users.textContent="No matching conversations.";return;}
            talk=talks[+prompts.value];ids=talk.ids.slice();
            users.textContent=scope(talk.script)+" Each reply keeps its script steps.";
            show(0);
        }
        function filter(wanted){
            const query=find.value.trim().toLowerCase();
            const rows=talks.flatMap((t,i)=>{
                const label=`${t.script}:${t.step} ${line(t.ids[0])}`;
                return label.toLowerCase().includes(query) || t.ids.some(id=>line(id).toLowerCase().includes(query))?
                    [[i,label]]:[];
            });
            fill(prompts,rows,wanted);
            load();
        }
        find.oninput=()=>filter(+prompts.value);prompts.onchange=load;slots.onchange=describeSlot;
        lookup.oninput=searchLines;library.onchange=choose;
        body.append(field("Find a prompt or reply",find),field("Script : step and prompt",prompts),users,draft);
        draft.append(field("Prompt and replies",slots),detail,group(play,jump,button("Stop audio",()=>send("stop"))),
            field("Find a recorded line",lookup),field("Line library",library),preview,group(hear,assign),
            group(apply,reset));
        filter(talks.findIndex(t=>t.script===state.actions.home));
    }
    function switches(){
        const rows=panel.switches;
        if(!rows.length){body.append(note("This level has no linked switches."));return;}
        const source=list(rows.map((r,i)=>[i,`${r.use?"Button":r.floor?"Floor plate":"Signal"} on block ${r.block}, material ${r.kind}, output ${r.index+1} → ${r.target}`]),
            rows.findIndex(r=>r.selected)),target=list(),details=note("");
        const current=()=>rows[+source.value];
        const block=button("Go to block",()=>go(7,current().block));
        const mover=button("Go to current mover",()=>go(6,current().mover-1));
        const apply=button("Change link",()=>send("switch",[current().row,current().index,+target.value]));
        target.onchange=()=>{apply.disabled=target.disabled || +target.value===current().target;};
        source.onchange=()=>{
            const r=current();
            details.textContent=`Position: ${r.xyz.join(", ")}. Current target: ${r.target}. `+
                (r.shared?"Several blocks share this material. You can inspect this link only.":"");
            fill(target,movers().map(([i,name])=>[i+1,name]),r.target);
            if(r.shared)target.disabled=true;
            mover.disabled=!r.mover;
            target.onchange();
        };
        body.append(field("Switch and output",source),details,group(block,mover),field("New target",target),apply);
        source.onchange();
    }
    function selectLine(text,line){
        if(!text)return;
        const start=text.value.split("\n").slice(0,line-1).reduce((n,t)=>n+t.length+1,0);
        const end=text.value.indexOf("\n",start);
        text.focus();text.setSelectionRange(start,end<0?text.value.length:end);
        text.scrollTop=Math.max(0,(line-4)*parseFloat(getComputedStyle(text).lineHeight));
    }
    function rules(){
        const text=Object.assign(el("textarea"),{wrap:"off",spellcheck:false,value:panel.mission});
        const original=text.value,position=note("");
        function locate(){
            position.textContent=`Line ${text.value.slice(0,text.selectionStart).split("\n").length}`;
        }
        const apply=button("Apply mission rules",()=>{
            const nl=panel.mission.match(/\r?\n/g)||[];
            const before=original.replace(/\n$/,"").split("\n"),rows=text.value.replace(/\n$/,"").split("\n");
            let tail=0;
            while(tail<Math.min(rows.length,before.length) && rows.at(-tail-1)===before.at(-tail-1))tail++;
            const source=rows.map((row,i)=>{
                if(i===rows.length-1 && !original.endsWith("\n"))return row;
                const j=i>=rows.length-tail?i+before.length-rows.length:i;
                return row+(nl[j]||nl.at(-1)||"\n");
            }).join("");
            send("rules",[],source);
        });
        text.oninput=()=>{dirty=text.value!==original;apply.disabled=!dirty;locate();};
        text.onkeyup=text.onclick=text.onselect=locate;
        body.append(field("Bonus mission",text),group(position,apply));
        selectLine(text,panel.line||1);text.oninput();
    }
    function endPlacement(){
        placement?.abort();placement=null;
        root.querySelector(".ed-view canvas")?.classList.remove("ed-place");
        if(get("cancel"))get("cancel").hidden=true;
    }
    function items(){
        const flag=list(itemRows(panel.items)),lock=list([[-1,"No lock"],...panel.buttons]);
        const s=state.selected,x=number(s.x),y=number(s.y),z=number(s.located?Math.min(32767,s.z+128):32767);
        const values=()=>[+flag.value,+lock.value];
        const only=button("Lock only",()=>send("item",[...values(),0,0,0,0]));
        const apply=button("Place on floor",()=>send("item",[...values(),1,+x.value,+y.value,+z.value]));
        const canvas=root.querySelector(".ed-view canvas");
        const pick=button("Choose floor in 3D",()=>{
            dialog.close();
            get("map")?.click();
            if(get("gesture").hidden)get("mode").click();
            placement=new AbortController();
            const options={capture:true,signal:placement.signal};
            get("status").textContent="Click a floor to place the item. Esc cancels.";
            get("cancel").hidden=false;
            canvas.classList.add("ed-place");
            canvas.focus();
            root.addEventListener("click",e=>{
                if(e.target.closest('[data-ed="cancel"],[data-ed="mode"],[data-ed="panel"],[data-ed="gun"]')){
                    endPlacement();
                    get("status").textContent="Item placement cancelled.";
                }
            },options);
            root.addEventListener("keydown",e=>{
                if(e.key==="Escape"){
                    e.preventDefault();e.stopPropagation();endPlacement();
                    get("status").textContent="Item placement cancelled.";
                }
            },options);
            canvas.addEventListener("pointerdown",e=>{
                if(e.button!==0)return;
                if(get("gesture").hidden){endPlacement();return;}
                e.preventDefault();e.stopImmediatePropagation();endPlacement();
                const unit=(p,size)=>Math.max(0,Math.min(65535,Math.floor(p*65536/size)));
                dialog.showModal();
                send("item",[...values(),2,unit(e.offsetX,canvas.clientWidth),unit(e.offsetY,canvas.clientHeight),0]);
            },options);
        });
        pick.hidden=!canvas;
        const hint=note("");
        flag.onchange=lock.onchange=()=>{
            const placed=panel.items[flag.selectedIndex][2];
            only.disabled=+lock.value<0;
            pick.disabled=apply.disabled=!!placed;
            hint.textContent=placed?"Already placed. Move the item from the object list.":
                "Place at the highest floor below the maximum Z, or lock a button without placing another item.";
        };
        body.append(field("Item and flag",flag),field("Mission button",lock),hint,
            columns(field("X",x),field("Y",y),field("Maximum Z",z)),group(pick,apply,only));
        flag.onchange();
    }
    function motion(){
        if(!panel.platforms.length){body.append(note("This mission has no visible stationary platforms."));return;}
        const s=state.selected;
        const platform=list(panel.platforms,s.type===8?s.id:null);
        const kind=list([[0,"Shuttle"],[1,"Move once"],[2,"Fall on approach"],[3,"Fall when stepped on"]]);
        const trigger=list([...panel.buttons,[-1,"New button"]]);
        const coords=[number(s.x),number(s.y),number(s.z)];
        const travel=[number(0),number(0),number(256)],period=number(90,1),pause=number(0,0);
        const delay=number(15,0),margin=number(64,0);
        const axes=(fields,prefix)=>columns(...fields.map((n,i)=>field(prefix+"XYZ"[i],n)));
        const location=axes(coords,"Button "),move=el("div"),fall=el("div"),approach=field("Approach margin",margin);
        move.append(field("Mission button",trigger),location,axes(travel,"Travel "),
            columns(field("Travel time",period),field("Pause",pause)));
        fall.append(field("Fall delay",delay),approach);
        kind.onchange=trigger.onchange=()=>{
            move.hidden=+kind.value>=2;fall.hidden=!move.hidden;
            location.hidden=+trigger.value!==-1;approach.hidden=+kind.value!==2;
        };
        body.append(columns(field("Stationary piece",platform),field("Motion",kind)),
            note("Enter times in ticks. 30 ticks make one second."),move,fall,
            button("Apply motion",()=>send("motion",[kind,platform,trigger,...coords,...travel,period,pause,delay,margin].map(f=>+f.value))));
        kind.onchange();
    }
    function close(){endPlacement();dialog.remove();}
    return {update,receive,close};
}
