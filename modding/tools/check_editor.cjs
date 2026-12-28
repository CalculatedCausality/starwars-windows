// PLAYWRIGHT_CORE=/path/to/playwright-core node check_editor.cjs FILE.html [screenshot-dir] [--template]
// --template reuses an earlier export's embedded data with the current UI.
const { chromium } = require(process.env.PLAYWRIGHT_CORE || 'playwright-core');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { pathToFileURL } = require('node:url');
const [file, output] = process.argv.slice(2).filter(arg => arg !== '--template');
const payload = fs.readFileSync(file, 'utf8').match(/^const data = (.*);$/m)[1];
const data = JSON.parse(payload);
const template = fs.readFileSync(path.join(__dirname, 'mission_editor.html'), 'utf8');
const updated = template.replace('/*MISSION*/', () => payload);

async function check(browser, width) {
  const phone = width === 390;
  const page = await browser.newPage({
    viewport: {width, height: phone ? 844 : 900}, offline: true, hasTouch: phone,
  });
  page.setDefaultTimeout(4000);
  const disablePicker = () => Object.defineProperty(window,'showSaveFilePicker',{value:undefined,configurable:true});
  await page.addInitScript(disablePicker);
  await page.evaluate(disablePicker);
  const errors = [];
  page.on('pageerror', e => errors.push(e.message));
  await page.route(/^https?:/, route => {
    errors.push(route.request().url());
    return route.abort();
  });
  if (process.argv.includes('--template')) await page.setContent(updated);
  else await page.goto(pathToFileURL(file).href);
  const button = name => page.getByRole('button', { name, exact:true });
  const click = name => button(name).click();
  const shot = async name => {
    assert.equal(await page.evaluate(() => document.body.scrollWidth <= innerWidth &&
      [...document.querySelectorAll('aside,nav,header')].every(e => e.scrollWidth <= e.clientWidth)), true);
    if (output) await page.screenshot({path:path.join(output, `${name}-${width}.png`)});
  };
  const exportText = async () => {
    await click('Export MIS');
    const text = await page.locator('textarea').inputValue();
    await click('Close');
    return text;
  };
  const download = async (capture=false) => {
    await click('Export MIS');
    assert(await page.locator('#save').isHidden());
    if (capture) await shot('download');
    const pending = page.waitForEvent('download');
    await click('Download MIS');
    const file = await pending;
    assert.equal(file.suggestedFilename(),data.name.slice(0,-4)+'-edited.MIS');
    const chunks = [];
    for await (const chunk of await file.createReadStream()) chunks.push(chunk);
    await file.delete();
    await click('Close');
    return Buffer.concat(chunks).toString('utf8');
  };
  const edit = async (name,value) => {
    const el = page.getByLabel(name, {exact:true}).first();
    await el.fill(String(value));
    await el.press('Enter');
  };
  const map = page.locator('canvas');
  const point = async (x,y) => {
    const rect = await map.boundingBox();
    return [rect.x+rect.width*x,rect.y+rect.height*y];
  };
  const place = async (name,x,y) => {
    await click(name);
    const xy = await point(x,y);
    if (phone) await page.touchscreen.tap(...xy);
    else await page.mouse.click(...xy);
  };
  const drag = async (from,to) => {
    await page.mouse.move(...from);
    await page.mouse.down();
    await page.mouse.move(...to,{steps:5});
    await page.mouse.up();
  };
  const original = data.source.replaceAll('\r\n','\n');
  await page.waitForFunction(() => document.querySelector('#view').textContent==='100%');
  assert.equal(await exportText(),original);
  await shot('map');
  const activate=async name=>phone?button(name).tap():button(name).press('Enter');
  const tapMap=async(x,y)=>{
    const xy=await point(x,y);
    if(phone) await page.touchscreen.tap(...xy);
    else await page.mouse.click(...xy);
  };
  const camera=original.match(/^do (\d+) camera (.*)$/m);
  if(camera) {
    const index=original.slice(0,camera.index).match(/^when$/gm).length-1;
    await page.locator('#rules').selectOption(String(index));
    await activate('Locate eye and target');
    assert(await page.evaluate(()=>cameraPoints(model.rules[ruleIndex].cameras[0])
      .every(([a,b])=>X(a)>0 && X(a)<w && Y(b)>0 && Y(b)<h)));
    assert.equal(await download(),data.source);
    const ticks=camera[2].split(' ').at(-1)==='55'?75:55;
    await edit('Shot length (ticks)',ticks);
    await edit('Camera delay (ticks)',12);
    const revised=data.source.replace(camera[0],camera[0].replace(/^do \d+/,'do 12').replace(/\d+$/,ticks));
    assert.equal(await download(),revised);
    await activate('Locate eye and target');
    await shot('camera');
    for(const [field,value] of [['Shot length (ticks)',0],['Shot length (ticks)',32768],
        ['Eye Z',-32769],['Target X',32768],['Target Y',1.5],['Camera delay (ticks)',-1]]) {
      await edit(field,value);
      assert.match(await page.locator('#status').innerText(),/whole numbers/);
    }
    assert.equal(await download(),revised);
    await place('Move target',.6,.35);
    await place('Move eye',.35,.6);
    const moved=await download();
    assert.notEqual(moved,revised);
    const [,,z,,,tz]=camera[2].split(' ');
    assert.equal(await page.getByLabel('Eye Z',{exact:true}).inputValue(),z);
    assert.equal(await page.getByLabel('Target Z',{exact:true}).inputValue(),tz);
    for(let i=0;i<4;i++) await activate('Undo');
    assert.equal(await download(),data.source);
    await page.locator('#rules').selectOption('0');
    const before=await page.evaluate(()=>model.rules[0].actions.at(-1));
    await activate('Add camera');
    await tapMap(.25,.4);
    await tapMap(.75,.6);
    const inserted=await download();
    const records=inserted.split(/(?<=\n)/);
    const delay=Math.max(0,...records.slice(0,before+1).filter(s=>/^do \d+ camera /.test(s))
      .map(s=>Number(s.split(' ')[1])+Number(s.trim().split(' ').at(-1))));
    assert.match(records.splice(before+1,1)[0],new RegExp(`^do ${delay} camera (?:-?\\d+ ){6}60\\r?\\n$`));
    assert.equal(records.join(''),data.source);
    await activate('Undo');
    assert.equal(await download(),data.source);
    await click('Fit map');
  }
  const checkOrder=async (first,second)=>{
    const labels=await page.evaluate(()=>{
      const text=[],paint=ctx.fillText;
      ctx.fillText=(label,x,y,...args)=>{
        if(/^[12]\. /.test(label)) {
          const width=ctx.measureText(label).width;
          for(const id of positions()) {
            const [u,v]=data.spawns[id];
            if(X(u)>x-12 && X(u)<x+width+12 && Y(v)>y-22 && Y(v)<y+12)
              throw Error(`Spawn ${id} overlaps ${label}`);
          }
        }
        text.push(label);paint.call(ctx,label,x,y,...args);
      };
      try {draw()} finally {ctx.fillText=paint}
      return text;
    });
    assert(labels.includes(`1. ${first}`) && labels.includes(`2. ${second}`),JSON.stringify(labels));
  };
  if(data.name==='QUEEN.MIS' && original) {
    const condition='if sequence east north 150';
    assert(original.includes(condition));
    await page.locator('#object').selectOption({label:'Switch: north'});
    const rules=page.locator('#rules');
    await rules.selectOption({label:'1. east then north'});
    await activate('Locate both switches');
    assert(await page.evaluate(()=>{
      const [a,b]=sequencePieces(model.rules[0].conditions[0]);
      return a.name==="east" && b.name==="north" && layer===a.low &&
        [a,b].every(o=>X(o.l)>0 && X(o.r)<w && Y(o.h)>0 && Y(o.b)<h) &&
        Math.hypot(X(a.l)-X(b.l),Y(a.b)-Y(b.b))>48;
    }));
    await checkOrder('east','north');
    assert(await button('Undo').isDisabled());
    await rules.evaluate(el=>el.scrollIntoView({block:'start'}));
    await shot('queen-original');
    await activate('Swap switches');
    await checkOrder('north','east');
    await edit('Limit (ticks)',90);
    const revised=data.source.replace(condition,'if sequence north east 90');
    assert.equal(await download(),revised);
    await shot('queen-edited');
    await edit('Limit (ticks)','2.5');
    assert.match(await page.locator('#status').innerText(),/whole numbers from 1 to 32767/);
    assert.equal(await download(),revised);
    await activate('Undo');
    assert.equal(await download(),data.source.replace(condition,'if sequence north east 150'));
    await activate('Undo');
    assert.equal(await download(),data.source);
    // Touching 128-unit switches fit less than 48 px apart after Locate.
    // Their numbers still identify the sequence without an arrow.
    assert(await page.evaluate(()=>commit(next=>{
      const [east,north]=sequencePieces(model.rules[0].conditions[0]);
      translate(next,north,east.r-north.l,east.b-north.b);
    })));
    await activate('Locate both switches');
    assert(await page.evaluate(()=>128*scale<48));
    await checkOrder('east','north');
    await shot('queen-adjacent');
    await activate('Undo');
    assert.equal(await download(),data.source);
    await page.locator('#object').selectOption({index:0});
  }
  if(data.name==='GEONOSIS.MIS') {
    const selectSwitch=id=>page.locator('#object').selectOption({label:`Switch: ${id}`});
    const second=page.getByRole('combobox',{name:'Second switch',exact:true});
    const limit=page.getByLabel('Time limit (ticks)',{exact:true});
    const target=page.getByLabel('Target solid');
    const align=()=>page.getByText('When pressed',{exact:true}).evaluate(e=>e.scrollIntoView({block:'start'}));
    await selectSwitch('power-north');
    await target.selectOption('gate1');
    assert(await limit.isDisabled());
    assert(!(await second.locator('option').allTextContents()).includes('power-north'));
    await align();
    await shot('after');
    await second.selectOption('power-south');
    await limit.fill('0');
    await activate('Move solid');
    assert.match(await page.locator('#status').innerText(),/32767/);
    assert.equal(await download(),data.source);
    await limit.fill('120');
    await activate('Move solid');
    const moved=await download();
    const condition='if sequence power-north power-south 120';
    assert(moved.replaceAll('\r\n','\n').endsWith(`when\n${condition}\ndo 0 move gate1 0 0 256 30\n`));
    await activate('Locate both switches');
    await checkOrder('power-north','power-south');
    await shot('sequence-rule');
    await activate('Swap switches');
    await checkOrder('power-south','power-north');
    await shot('sequence-swapped');
    const reversed=moved.replace(/if sequence power-north power-south 120(?=\r?\ndo 0 move gate1 0 0 256 30\r?\n$)/,
      'if sequence power-south power-north 120');
    assert.equal(await download(),reversed);
    await click('Undo');
    assert.equal(await download(),moved);
    await click('Redo');
    assert.equal(await download(),reversed);
    await page.getByRole('combobox',{name:'Press first'}).selectOption('bridge-power');
    await page.getByRole('combobox',{name:'Press second'}).selectOption('ferry-power');
    await edit('Limit (ticks)',32767);
    const changed=await download();
    assert(changed.replaceAll('\r\n','\n').endsWith('if sequence bridge-power ferry-power 32767\ndo 0 move gate1 0 0 256 30\n'));
    await edit('Limit (ticks)',32768);
    assert.match(await page.locator('#status').innerText(),/whole numbers from 1 to 32767/);
    assert.equal(await download(),changed);
    await page.evaluate(()=>{
      const i=model.rules.at(-1).conditions[0];
      parse(lines.toSpliced(i,1,'if sequence power-north power-south 1\n'));
      for(const args of ['power-north power-south','power-north power-south 1 extra',
          'power-north power-north 1','Power-north power-south 1','power-north gate1 1',
          'power-north power-south 0','power-north power-south 1.5','power-north power-south 32768']) {
        try {parse(lines.toSpliced(i,1,`if sequence ${args}\n`))}
        catch {continue}
        throw Error(`Accepted sequence: ${args}`);
      }
    });
    for(let i=0;i<5;i++) await click('Undo');
    assert.equal(await download(),data.source);
    await target.selectOption('gate1');
    await second.selectOption('power-south');
    await align();
    await shot('sequence-create');
    await activate('Hide solid');
    assert((await exportText()).endsWith('if sequence power-north power-south 150\ndo 0 hide gate1\n'));
    await click('Undo');
    assert.equal(await download(),data.source);
    await second.selectOption('power-south');
    await page.getByLabel('Waiting shuttle').selectOption('ferry');
    await activate('Start shuttle');
    assert((await exportText()).endsWith('if sequence power-north power-south 150\ndo 0 run ferry\n'));
    await click('Undo');
    assert.equal(await download(),data.source);
    await page.locator('#object').selectOption({index:0});
  }
  if(data.entry) {
    if(!original) await click('Entry');
    else await page.evaluate(()=>focusPoints([data.entry]));
    const [x,y]=await page.evaluate(()=>[X(data.entry[0]+256)/w,Y(data.entry[1]-64)/h]);
    await place('+ Solid',x,y);
    const id=await page.locator('#object option:checked').innerText();
    const solid=await download();
    const open=async()=>{
      const summary=page.getByText('Make a lift or ferry');
      if(phone) await summary.tap(); else await summary.press('Enter');
      await summary.evaluate(e=>e.scrollIntoView({block:'start'}));
    };
    await open();
    await shot('create');
    if(phone) await button('Lift +256 Z').tap(); else await button('Lift +256 Z').press('Enter');
    const lift=await download();
    assert(lift.includes(`shuttle ${id} 0 0 256 60 15 0`));
    assert(lift.replaceAll('\r\n','\n').endsWith(`when\nif stand ${id}\ndo 0 run ${id}\n`));
    assert(lift.indexOf(`shuttle ${id}`)<lift.indexOf('when'));
    assert.equal(+await page.getByLabel('Top Z').inputValue()-await page.getByLabel('Base Z').inputValue(),16);
    assert.equal(await page.getByText('Make a lift or ferry').count(),0);
    if(output && !phone) fs.writeFileSync(path.join(output,data.name.slice(0,-4)+'-lift.MIS'),lift);
    await shot('lift');
    const rejected=await page.evaluate(id=>{
      const at=model.pieces.get(id).shuttle;
      return [lines.toSpliced(at,0,lines[at]),lines.toSpliced(at,0,`button ${id}\n`),
        [...lines,`do 0 fall ${id} 10\n`],[...lines,`do 0 move ${id} 0 0 64 30\n`],
        lines.toSpliced(at,1,replaceToken(lines[at],4,0))].map(candidate=>{
          try {parse(candidate);return false} catch(e) {return e.message}
        });
    },id);
    assert(rejected.every(Boolean),JSON.stringify(rejected));
    // Move each pair of bounds right up to the signed limit, then one past it.
    await page.evaluate(id=>{
      const {i,shuttle}=model.pieces.get(id);
      for(let axis=0;axis<3;axis++) for(const sign of [-1,1]) {
        const next=lines.slice(), k=2+axis*2;
        next[i]=replaceToken(replaceToken(next[i],k,-100),k+1,100);
        for(const extra of [0,1]) {
          const delta=[0,0,0];
          delta[axis]=(sign===1?32767:-32768)+sign*(extra-100);
          next[shuttle]=`shuttle ${id} ${delta.join(' ')} 60 15 0\n`;
          try {parse(next)} catch(error) {
            if(extra && error.message.includes(`destination of ${id} within -32768 to 32767 on ${"XYZ"[axis]}`)) continue;
            throw error;
          }
          if(extra) throw Error(`Accepted out-of-range destination: ${delta}`);
        }
      }
    },id);
    await edit('Top Z',32767);
    assert.match(await page.locator('#status').innerText(),/destination .* on Z/);
    assert.equal(await download(),lift);
    await click('Undo');
    assert.equal(await download(),solid);
    await click('Redo');
    assert.equal(await download(),lift);
    await click('Undo');
    const base=Number(await page.getByLabel('Base Z').inputValue())+64;
    await edit('Base Z',base);
    await open();
    await click('Lift +256 Z');
    assert.equal(Number(await page.getByLabel('Top Z').inputValue()),base+16);
    await click('Undo');
    await click('Undo');
    assert.equal(await download(),solid);
    await open();
    await page.getByLabel('Start moving').selectOption('auto');
    await page.getByLabel('Set deck 16 units above base').uncheck();
    await click('Ferry +512 X');
    const automatic=await download();
    assert.equal(automatic.replace(`shuttle ${id} 512 0 0 60 15 1`+(data.source.match(/\r?\n/)?.[0]||'\n'),''),solid);
    await click('Undo');
    await place('+ Switch',.4,.5);
    const lever=await page.evaluate(()=>current().name);
    await page.locator('#object').selectOption({label:id});
    await open();
    await page.getByLabel('Start moving').selectOption(`press ${lever}`);
    await click('Lift +256 Z');
    assert((await exportText()).endsWith(`if press ${lever}\ndo 0 run ${id}\n`));
    await click('Undo');
    await click('Undo');
    await open();
    await page.getByLabel('Start moving').selectOption('wait');
    await click('Ferry +512 X');
    await edit('Travel X',-384);
    await shot('ferry');
    await place('+ Switch',.4,.5);
    const sw=await page.evaluate(()=>current().name);
    await page.getByLabel('Waiting shuttle').selectOption(id);
    await click('Start shuttle');
    const linked=await exportText();
    assert(linked.includes(`shuttle ${id} -384 0 0 60 15 0`));
    assert(linked.endsWith(`if press ${sw}\ndo 0 run ${id}\n`));
    for(let i=0;i<5;i++) await click('Undo');
    assert.equal(await download(),data.source);
    await click('Fit map');
  }
  if (!original && data.entry) {
    assert(await button('Locate').isDisabled());
    assert.equal(await page.locator('#rules option').count(),0);
    await click('Entry');
    await place('+ Solid',.5,.5);
    const first=await download();
    assert.match(first.trim(),/^piece solid1 (?:-?\d+ ){10}0$/);
    assert.equal(await page.locator('#object option:checked').innerText(),'solid1');
    await shot('first-solid');
    await click('Undo');
    assert.equal(await download(),'');
    await click('Redo');
    assert.equal(await download(),first);
    if(output && !phone) fs.writeFileSync(path.join(output,data.name.slice(0,-4)+'-edited.MIS'),first);
    assert.deepEqual(errors,[]);
    await page.close();
    console.log(`${data.name} ${width}px: blank map, lift, ferry, switch, export and undo passed`);
    return;
  }
  const groups = [...original.matchAll(/^group\s+(\S+)/gm)].map(m=>m[1]);
  const shuttle = original.match(/^shuttle\s+(\S+)/m)?.[1];
  if (shuttle) {
    await page.locator('#object').selectOption({label:shuttle});
    assert.equal(await button(`Place trigger to move ${shuttle}`).count(),0);
    assert(await page.locator('#link').isHidden());
    assert.match(await page.locator('#fields').innerText(),/Travel is measured/);
    const invalid=await page.evaluate(name=>{
      try { parse([...lines,'when\n','if start\n',`do 0 move ${name} 0 0 64 30\n`]); }
      catch(e) {return e.message}
    },shuttle);
    assert.match(invalid,/shuttle path/);
    await page.locator('#object').selectOption({index:0});
    if (original.includes(`run ${shuttle}`)) {
      const rule=original.split(/^when\s*$/m).findIndex(s=>s.includes(`run ${shuttle}`))-1;
      await page.locator('#rules').selectOption(String(rule));
      const runTargets=await page.getByRole('combobox',{name:/run after/}).first().locator('option').allTextContents();
      assert.deepEqual(runTargets.sort(),[...original.matchAll(/^shuttle\s+(\S+)/gm)].map(m=>m[1]).sort());
      const rejected=await page.evaluate(()=>{
        const plain=Array.from(model.pieces.values()).find(p=>p.shuttle==null);
        const trip=Array.from(model.pieces.values()).find(p=>p.shuttle!=null).shuttle;
        return [[...lines,`do 0 run ${plain.name}\n`],
          lines.map((line,i)=>i===trip?replaceToken(line,5,0):line)].map(candidate=>{
            try {parse(candidate);return false} catch(e) {return e.message}
          });
      });
      assert.match(rejected[0],/Choose a shuttle/);
      assert.match(rejected[1],/whole numbers from 1/);
    }
  }
  if (data.entry && !/^floor\s/m.test(original)) {
    await click('Entry');
    const [x,y,z]=data.entry;
    assert.equal(await page.evaluate(([x,y])=>placement(x,y).z,[x,y]),z);
    assert.equal(await page.evaluate(([x,y])=>placement(x,y).fallback ?? false,[x,y]),false);
    await place('+ Solid',.5,.5);
    assert.equal(+await page.getByLabel('Base Z').inputValue(),z);
    assert(!/^floor\s/m.test(await exportText()));
    await click('Undo');
    if (data.name==='FEDSHIP.MIS') {
      // Three superimposed surfaces in the original campaign room.
      await page.evaluate(()=>focusPoints([[640,12416,-23504]]));
      await place('+ Switch',.5,.5);
      assert.equal(+await page.getByLabel('Base Z').inputValue(),-23504);
      await page.locator('#surface').selectOption('-21888');
      assert.equal(+await page.getByLabel('Base Z').inputValue(),-21888);
      assert.equal(+await page.getByLabel('Top Z').inputValue(),-21728);
      await shot('layers');
      await click('Undo'); await click('Undo');
    }
    await page.evaluate(()=>focusPoints([[30000,30000]]));
    await place('+ Solid',.5,.5);
    assert.match(await page.locator('#status').innerText(),/entry Z/);
    assert.equal(+await page.getByLabel('Base Z').inputValue(),z);
    await click('Undo');
    assert.equal(await exportText(),original);
    if (await button('Locate').isEnabled()) {
      await click('Locate');
      const start=+await page.getByLabel('Min X').inputValue();
      await map.focus();
      await page.keyboard.press('ArrowRight');
      assert.equal(+await page.getByLabel('Min X').inputValue(),start+64);
      await click('Undo');
      assert.equal(await exportText(),original);
    }
    await click('Fit mission');
  }
  if (groups.length && Object.keys(data.spawns||{}).length) {
    await page.locator('#groups summary').click();
    await page.locator('#group').selectOption(groups[0]);
    await click('Locate group');
    const first=page.locator('#members button').first();
    const id=(await first.innerText()).match(/#(\d+)/)[1];
    const [x,y,z]=data.spawns[id];
    assert.equal(await first.textContent(),`#${id}  X ${x}  Y ${y}  Z ${z}`);
    await shot('group');
    await first.click();
    assert.deepEqual(await page.evaluate(()=>[cx,cy]),[x,y]);
    await page.locator('#group').selectOption('');
    await page.locator('#groups summary').click();
  }
  if(await page.locator('#rules option').count()) await page.locator('#rules').selectOption('0');
  if (await page.getByLabel(/^Objective after/).count()) {
    const objective = page.getByLabel(/^Objective after/).first();
    const revised=(await objective.inputValue()).slice(0,-1);
    await objective.fill(revised);
    await objective.press('Enter');
    assert((await exportText()).includes(` say ${revised}\n`));
    await click('Undo');
    assert.equal(await exportText(),original);
  }
  if(await button('Locate').isEnabled()) await click('Locate');
  await click('Zoom in');
  await click('Zoom in');
  await shot('zoom');
  await click('Pan');
  const coords = await page.locator('#coords').innerText();
  await drag(await point(.5,.5),await point(.7,.55));
  assert.notEqual(await page.locator('#coords').innerText(),coords);
  assert.equal(await exportText(),original);
  await click('Fit map');
  assert.equal(await page.locator('#view').innerText(),'100%');
  await place('+ Solid',.17,.48);
  const name = await page.locator('#object option:checked').innerText();
  await click('Locate');
  const minX = page.getByLabel('Min X',{exact:true});
  const start = Number(await minX.inputValue());
  await drag(await point(.5,.5),await point(.6,.5));
  const moved = Number(await minX.inputValue());
  assert(moved>start && (moved-start)%64===0);
  await click('Undo');
  assert.equal(Number(await minX.inputValue()),start);
  await click('Redo');
  assert.equal(Number(await minX.inputValue()),moved);
  await edit('Top material',0);
  assert.match(await page.locator('#status').innerText(),/cancelled/);
  await edit('Base Z',Number(await page.getByLabel('Base Z').inputValue())-64);
  await place(`Place trigger to move ${name}`,.25,.45);
  await edit('Travel X',512);
  await edit('Delay (ticks)',18);
  await shot('trigger');
  await place('+ Switch',.75,.45);
  const switchName = (await page.locator('#object option:checked').innerText()).replace('Switch: ','');
  if(shuttle) assert(!(await page.getByLabel('Target solid').locator('option').allTextContents()).includes(shuttle));
  await page.getByLabel('Target solid').selectOption(name);
  await click('Move solid');
  if(shuttle) {
    const moveTargets=await page.getByRole('combobox',{name:'Move solid'}).locator('option').allTextContents();
    assert(moveTargets.includes(name) && !moveTargets.includes(shuttle));
  }
  const text = await exportText();
  assert(text.includes(`do 18 move ${name} 512 0 256 30`));
  assert(text.includes(`if press ${switchName}\ndo 0 move ${name} 0 0 256 30`));
  assert.deepEqual(text.match(/^do .*$/gm).slice(0,-2),original.match(/^do .*$/gm)||[]);
  if (groups.length>=2) {
    const [a,b]=groups;
    const openGroups = async () => {
      await page.locator('#groups summary').click();
      await page.locator('#group').selectOption(a);
    };
    await openGroups();
    await click(`Activate when ${switchName} is pressed`);
    await page.getByRole('combobox',{name:'Activate group'}).selectOption(b);
    await edit('Activation delay (ticks)',12);
    assert((await exportText()).endsWith(`if press ${switchName}\ndo 12 wake ${b}\n`));
    await openGroups();
    await place('Place a new activation trigger',.4,.65);
    assert((await exportText()).endsWith(`do 0 wake ${a}\n`));
    await shot('activation');
    await page.locator('#object').selectOption({label:name});
    await openGroups();
    await click(`Lower ${name} after group defeat`);
    await page.getByLabel('Defeated group').selectOption(b);
    await edit('Travel Z',-448);
    await edit('Duration (ticks)',45);
    await shot('gate');
    const gate = `if dead ${b}\ndo 0 move ${name} 0 0 -448 45\n`;
    assert((await exportText()).endsWith(gate));
    const zone=await page.locator('#object option').filter({hasText:/^Trigger /}).last().innerText();
    await page.locator('#object').selectOption({label:zone});
    await openGroups();
    await page.locator('#group').selectOption(b);
    await click(`Activate in ${zone}’s rule`);
    const linked=await download(true);
    assert(linked.replaceAll('\r\n','\n').endsWith(`do 0 wake ${a}\ndo 0 wake ${b}\nwhen\n${gate}`));
  }
  const beforePlate=await download();
  await page.locator('#object').selectOption({label:name});
  await click('Locate');
  await page.getByText('Use as a pressure plate').click();
  await click('Collapse and restore on return');
  await edit('Action delay (ticks)',3);
  await edit('Wait before falling (ticks)',21);
  const restore=page.getByLabel('Restore on return',{exact:true});
  assert(await restore.isChecked());
  await restore.uncheck();
  assert(!await page.getByLabel('Restores',{exact:true}).isChecked());
  await restore.check();
  await page.locator('#rules').evaluate(el=>el.scrollIntoView({block:'start'}));
  await shot('plate');
  await place('Mark return point',.72,.32);
  await edit('Return Z',-25344);
  await edit('Angle',3072);
  const x=+await page.getByLabel('Return X').inputValue();
  await map.focus();await page.keyboard.press('ArrowLeft');
  assert.equal(+await page.getByLabel('Return X').inputValue(),x-64);
  await shot('return');
  await place('+ Pit',.5,.5);
  await edit('Pit floor Z',-25344);
  await click('Locate');
  await shot('pit');
  const authored=await download();
  assert(authored.replaceAll('\r\n','\n').endsWith(`if stand ${name}\ndo 3 fall ${name} 21\ndo 0 checkpoint3 ${x-64} ${await page.evaluate(()=>model.returns.at(-1).b)} -25344 3072\n`));
  assert(authored.match(/^pit .* -25344\r?$/m));
  if(output && !phone) fs.writeFileSync(path.join(output,'plate-edited.MIS'),authored);
  await page.evaluate(()=>{while(past.length && model.rules.at(-1)?.plate) $('undo').click()});
  assert.equal(await download(),beforePlate);
  if(shuttle) {
    await page.getByText('Use as a pressure plate').click();
    await page.getByLabel('Move or start').selectOption(shuttle);
    await click('Start shuttle');
    assert((await exportText()).endsWith(`if stand ${name}\ndo 0 run ${shuttle}\n`));
    await page.getByLabel('Hidden',{exact:true}).click();
    assert.match(await page.locator('#status').innerText(),/Show .* in another rule/);
    await click('Undo');
  }
  if(/^do \d+ checkpoint /m.test(original)) {
    const point=await page.evaluate(()=>model.returns.find(p=>p.z===null));
    await page.locator('#object').selectOption({label:point.name});
    await click('Set a fixed Z');
    await edit('Return Z',-25344);
    assert.equal(await download(),beforePlate.replace(/checkpoint (-?\d+) (-?\d+) /, 'checkpoint3 $1 $2 -25344 '));
  }
  // Exercise byte preservation independently of textarea newline normalisation.
  const source='floor -1000\r\npit -256 256 -512 512 -2048\r\nfuture  untouched  \r\n'+
    'piece gate 0 64 0 64 -1000 -744 1 1 0 0 0\r\nwhen\r\nif start\r\ndo 0 checkpoint3 1 2 -1000 90\r\ndo 17 move gate 0 0 -256 30';
  const fixture=template.replace('/*MISSION*/',()=>JSON.stringify({name:data.name,source,faces:[],limit:null}).replaceAll('<','\\u003c'));
  await page.goto('about:blank');
  await page.setContent(fixture);
  assert.deepEqual(await page.evaluate(()=>[placement(0,0).z,placement(256,0).z]),[-2048,-1000]);
  assert.equal(await download(),source);
  await activate('Add camera');
  await tapMap(.25,.4);
  await activate('Cancel camera');
  assert(await button('Undo').isDisabled());
  assert.equal(await download(),source);
  await activate('Add camera');
  await tapMap(.25,.4);
  await tapMap(.25,.4);
  assert.match(await page.locator('#status').innerText(),/different X or Y/);
  assert.equal(await download(),source);
  await activate('Add camera');
  await tapMap(.25,.4);
  await tapMap(.75,.6);
  const added=await download();
  assert(added.startsWith(source));
  assert.match(added.slice(source.length),/^\r\ndo 0 camera (?:-?\d+ ){6}60\r\n$/);
  await activate('Undo');
  assert.equal(await download(),source);
  await activate('Redo');
  assert.equal(await download(),added);
  await edit('Camera delay (ticks)',15);
  await edit('Shot length (ticks)',1);
  await activate('Add camera');
  await tapMap(.3,.4);
  await tapMap(.6,.7);
  assert.match(await download(),/\r\ndo 16 camera (?:-?\d+ ){6}60\r\n$/);
  for(let i=0;i<3;i++) await activate('Undo');
  assert.equal(await download(),added);
  await activate('Undo');
  await edit('Travel Z',-320);
  assert.equal(await download(),source.replace('-256 30','-320 30'));
  const legacy='piece deck 0 64 0 64 -1000 -984 1 1 0 0 0\r\nshuttle deck 0 0 0 60 15 0\r\n'+
    'when\r\nif stand deck\r\ndo 0 fall deck 12\r\ndo 9 camera 0.5 0 10 1 0 0 90\r\n';
  await page.goto('about:blank');
  await page.setContent(template.replace('/*MISSION*/',()=>JSON.stringify({name:data.name,source:legacy,faces:[]})));
  assert.equal(await download(),legacy);
  assert.equal(await page.getByLabel('Eye X',{exact:true}).count(),0);
  await activate('Add camera');
  await tapMap(.25,.4);
  await tapMap(.75,.6);
  const sequenced=await download();
  assert(sequenced.startsWith(legacy));
  assert.match(sequenced.slice(legacy.length),/^do 99 camera (?:-?\d+ ){6}60\r\n$/);
  await activate('Undo');
  assert.equal(await download(),legacy);
  assert.equal(await page.getByLabel('Falling piece').inputValue(),'deck');
  await edit('Trip (ticks)',75);
  assert.equal(await download(),legacy.replace('60 15','75 15'));
  await click('Undo');
  assert.equal(await download(),legacy);
  const slope={name:data.name,source:'future  untouched\r\n',limit:4,entry:[0,0,-1800],
    faces:[[-1400,2,[-128,-128,-1600],[128,-128,-1400],[128,128,-1400],[-128,128,-1600]]]};
  await page.goto('about:blank');
  await page.setContent(template.replace('/*MISSION*/',()=>JSON.stringify(slope)));
  await click('Entry');
  await place('+ Solid',.5,.5);
  assert.equal(+await page.getByLabel('Base Z').inputValue(),-1500);
  assert((await download()).startsWith('future  untouched\r\npiece solid1 -128 128 -128 128 -1500 -1244 2 2'));
  assert.deepEqual(errors,[]);
  await page.close();
  console.log(`${data.name} ${width}px: passed`);
}

(async () => {
  const browser = await chromium.launch({headless:true,executablePath:process.env.CHROMIUM_PATH});
  try {
    for (const width of [1440,390]) await check(browser,width);
  } finally { await browser.close(); }
})().catch(error => { console.error(error); process.exitCode=1; });
