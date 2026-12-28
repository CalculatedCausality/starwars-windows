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
  await page.locator('#rules').selectOption('0');
  if (await page.getByLabel(/^Objective after/).count()) {
    const objective = page.getByLabel(/^Objective after/).first();
    await objective.fill('Check the gate');
    await objective.press('Enter');
    assert((await exportText()).includes(' say Check the gate\n'));
    await click('Undo');
    assert.equal(await exportText(),original);
  }
  await click('Locate');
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
  await edit('Base Z',data.source.match(/^floor (-?\d+)/m)[1]-64);
  await place(`Place trigger to move ${name}`,.25,.45);
  await edit('Travel X',512);
  await edit('Delay (ticks)',18);
  await shot('trigger');
  await place('+ Switch',.75,.45);
  const switchName = (await page.locator('#object option:checked').innerText()).replace('Switch: ','');
  await page.getByLabel('Target solid').selectOption(name);
  await click('Move solid');
  const text = await exportText();
  assert(text.includes(`do 18 move ${name} 512 0 256 30`));
  assert(text.includes(`if press ${switchName}\ndo 0 move ${name} 0 0 256 30`));
  assert.deepEqual(text.match(/^do .*$/gm).slice(0,-2),original.match(/^do .*$/gm));
  const groups = [...original.matchAll(/^group\s+(\S+)/gm)].map(m=>m[1]);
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
    const zone=await page.locator('#object option').last().innerText();
    await page.locator('#object').selectOption({label:zone});
    await openGroups();
    await page.locator('#group').selectOption(b);
    await click(`Activate in ${zone}’s rule`);
    const linked=await download(true);
    assert(linked.replaceAll('\r\n','\n').endsWith(`do 0 wake ${a}\ndo 0 wake ${b}\nwhen\n${gate}`));
  }
  // Exercise byte preservation independently of textarea newline normalisation.
  const source='floor -1000\r\npit -256 256 -512 512 -2048\r\nfuture  untouched  \r\n'+
    'piece gate 0 64 0 64 -1000 -744 1 1 0 0 0\r\nwhen\r\nif start\r\ndo 0 checkpoint3 1 2 -1000 90\r\ndo 17 move gate 0 0 -256 30';
  const fixture=template.replace('/*MISSION*/',()=>JSON.stringify({name:data.name,source,faces:[],limit:null}).replaceAll('<','\\u003c'));
  await page.goto('about:blank');
  await page.setContent(fixture);
  assert.equal(await download(),source);
  await edit('Travel Z',-320);
  assert.equal(await download(),source.replace('-256 30','-320 30'));
  assert.deepEqual(errors,[]);
  await page.close();
  console.log(`${data.name} ${width}px: passed`);
}

(async () => {
  const browser = await chromium.launch({headless:true});
  try {
    for (const width of [1440,390]) await check(browser,width);
  } finally { await browser.close(); }
})().catch(error => { console.error(error); process.exitCode=1; });
