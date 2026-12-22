// Drive the compiled radio image through the existing emulator's in-memory radio link.
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';

const [dir, isa, tools, demo] = process.argv.slice(2);
const longScan = process.argv.includes('--scan-check');
const proc = spawn('python3', ['emu/boot_chain.py', '--serve', ...(longScan ? ['--demo-band'] : []), ...(demo ? ['--lcd', '--ui-state', '--ext', demo] : ['--texts']),
  '--dir', dir, '--isa', isa, '--tools', tools], {stdio: ['pipe', 'pipe', 'inherit']});
const screen = [];
let ui;
async function snapshot() {
  ui = undefined;
  proc.stdin.write('LCD\n');
  await state();
  assert.ok(ui);
  return ui;
}
const link = new LineLink();
link.write = async bytes => proc.stdin.write(new TextDecoder().decode(bytes).trimEnd() + '\n\n');
proc.on('exit', () => {
  link.closed = true;
  if (link.waiting) {
    clearTimeout(link.waiting.t);
    link.waiting.rej(new Error('Emulator exited during command'));
  }
});
createInterface({input: proc.stdout}).on('line', line => {
  if (line.startsWith('#ui ')) ui = JSON.parse(line.slice(4));
  else if (line.startsWith('#text ')) screen.push(line.split(' ').slice(3).join(' ').trim());
  else if (line.startsWith('@')) link.gotText(line + '\n');
});

const state = async () => (await link.cmd('state', 30000))[0];
const now = async () => Number(/up_ms (\d+)/.exec(await state())[1]);
async function wait(ms) {
  const start = await now();
  while (await now() - start < ms) proc.stdin.write('\n'.repeat(24));
}
async function key(name, duration = 70) {
  await link.cmd('key ' + name + ' ' + duration);
  await wait(duration + 185);
}

try {
  await link.cmd('ping', 60000);
  const checkCpu = async () => {
    const reply = await state();
    assert.match(reply, / up_ms -?\d+ cpu (100|[1-9]?\d) tick \d+$/, reply);
  };
  await checkCpu();
  proc.stdin.write('BATT 680\n');
  await wait(1400);
  const battery = (await link.cmd('battery'))[0];
  assert.equal(battery, 'battery 1CE3 55 0');
  console.log('Read-only battery reply:',battery);
  const {sections} = await readConf(link);
  const flags = readFileSync(dir + '/flags.txt', 'utf8');
  if (demo && flags.includes('-DDITOS_DAC_ONLY')) {
    const settings = [];
    for (const section of sections) settings.push(...await readSection(link, section.id));
    assert.ok(!settings.some(row => row.name.startsWith('FM RADIO')), 'broadcast settings removed');
    const side = settings.find(row => row.name === '= PRESS');
    assert.ok(!(await readOptions(link, side)).includes('FM RADIO'), 'broadcast shortcut removed');
    if (flags.includes('-DBT_LE_ENABLE=1')) assert.ok(sections.some(s => s.name === 'BLUETOOTH'));
    console.log('Audio-only SDK profile and button map passed.');
  }
  let watch;
  for (const s of sections) {
    watch = (await readSection(link, s.id)).find(r => r.name === 'WATCH MODE');
    if (watch) break;
  }
  assert.equal(watch?.value, 'SINGLE VFO');
  const system = sections.find(s => s.name === 'SYSTEM');
  const menuExit = (await readSection(link, system.id)).find(r => r.name === 'MENU EXIT');
  assert.equal(menuExit?.value, '60S');
  console.log('Menu exit:', menuExit.value);
  if (longScan) {
    const scan = sections.find(s => s.name === 'SCAN');
    const mode = (await readSection(link, scan.id)).find(s => s.name === 'SCAN MODE');
    const carrier = (await readOptions(link, mode)).indexOf('CARRIER');
    assert.equal((await putSetting(link, mode.id, carrier)).value, 'CARRIER');
    await key('MENU');
    await key('2');
    const pine = view => view.tracks.find(t => t.freq === 14652000);
    proc.stdin.write('RX 14652000 0 voice\n');
    await wait(30500);
    const voice = await snapshot();
    assert.ok(voice.smart && voice.holding && voice.freq === 14652000 && pine(voice)?.varied, JSON.stringify(voice));
    assert.equal(pine(voice).cooldown, 0);
    proc.stdin.write('RX 0\n');
    await wait(2800);
    const called = pine(await snapshot());
    assert.ok(called.reply > 0 && called.weight === 1, JSON.stringify(called));
    console.log('30-second variable FM signal kept, reply priority active.');
    proc.stdin.write('RX 14652000 0 static\n');
    await wait(17000);
    const early = pine(await snapshot());
    assert.ok(early.steady > 0 && !early.cooldown, JSON.stringify(early));
    await wait(7500);
    const skipped = pine(await snapshot());
    assert.ok(skipped.cooldown > 0 && skipped.cooldown <= 60000, JSON.stringify(skipped));
    proc.stdin.write('RX 0\n');
    await key('1');
    assert.equal(pine(await snapshot()).cooldown, 0);
    console.log('Persistent static temporarily skipped, manual restore passed.');
    await key('EXIT');
  } else if (demo) {
    const text = async () => (await link.cmd('screen')).join('|').replaceAll(' ', '');
    const home = async (name, frequency) => {
      const current = await text();
      assert.ok(current.includes(name) && current.includes(frequency), current);
      console.log(name, frequency);
    };
    await home('PINERIDGE', '146.52000');
    await key('UP');
    await home('NORTHSUMMIT', '462.56250');
    await wait(4100); // allow the separate LOAD startup notice to expire
    await key('DOWN');
    assert.equal((await snapshot()).noteMs, 0, 'routine channel change should save silently');
    await home('PINERIDGE', '146.52000');
    await key('AB');
    const browser = await text();
    assert.ok(browser.includes('CHANNELS') && browser.includes('PINERIDGE') && browser.includes('446.00625'), browser);
    await key('UP');
    assert.equal((await snapshot()).freq, 14652000, 'browsing must not retune');
    await key('DOWN');
    await key('DOWN');
    assert.ok((await text()).includes('462.56250'));
    await key('EXIT');
    await home('PINERIDGE', '146.52000');
    await key('AB');
    await key('DOWN');
    await key('MENU');
    await home('NORTHSUMMIT', '462.56250');
    await key('AB', 650);
    const details = await text();
    assert.ok(['RXONLY','462.56250','SCANLIST','SQUELCH'].every(x => details.includes(x)), details);
    await key('EXIT');
    await key('VM');
    const manual = await snapshot();
    assert.ok(!manual.memory);
    await key('AB', 650);
    assert.ok((await text()).includes('STEP'));
    await key('EXIT');
    await key('AB');
    await key('MENU');
    await home('PINERIDGE', '146.52000');
    await key('VM');
    assert.equal((await snapshot()).freq, manual.freq, 'VFO frequency restored');
    await key('VM');
    await home('PINERIDGE', '146.52000');
    console.log('Channel browsing, cancel, tune, details and VFO restore passed.');
    proc.stdin.write('RX 1 1200\n');
    await wait(2000);
    await key('EQ');
    assert.match(await state(), /screen APP app HEARD/);
    const activity = await text();
    assert.ok(activity.includes('CH001') && activity.includes('1S'), activity);
    await key('EXIT');
    console.log('Timed signal and demo Activity shortcut passed.');
    assert.equal((await putSetting(link, watch.id, 2)).value, 'DUAL WATCH');
    await wait(300);
    assert.ok(!(await text()).includes('MHZ'));
    const side = (await snapshot()).side;
    await key('AB');
    assert.notEqual((await snapshot()).side, side);
    await key('AB');
    assert.equal((await snapshot()).side, side);
    assert.equal((await putSetting(link, watch.id, 0)).value, 'SINGLE VFO');
    await wait(300);
    await home('PINERIDGE', '146.52000');
    console.log('Channel changes, A/B and dual watch passed.');
    await key('MENU');
    const quick = await text();
    assert.ok(quick.includes('QUICKMENU') && quick.includes('06') && !/RECENTCALLS|EXITBACK|MENUOK/.test(quick),quick);
    await key('DOWN');
    await key('3');
    assert.match(await state(), /screen APP app SPECTRUM/);
    await key('1');
    await key('UP');
    await key('0');
    await key('2');
    const sweeping = (await snapshot()).band;
    assert.ok(sweeping.mode && sweeping.cursor >= sweeping.lo && sweeping.cursor <= sweeping.hi);
    proc.stdin.write('RX 14652000 0 voice\n');
    await wait(1800);
    const found = (await snapshot()).band;
    assert.ok(found.listening && found.cursor === 14652000);
    assert.deepEqual(found.marks, [14652000]);
    proc.stdin.write('RX 0\n');
    await wait(900);
    const resumed = (await snapshot()).band;
    assert.ok(resumed.mode && !resumed.listening);
    assert.deepEqual(resumed.marks, found.marks);
    await key('EXIT');
    const restored = await snapshot();
    assert.ok(!restored.band.mode && !restored.band.listening && restored.freq === 14652000);
    console.log('Spectrum scan, probe audio, resume, marker and restore passed.');
    await key('4');
    assert.match(await state(), /screen APP app SIGNAL/);
    await checkCpu();
  proc.stdin.write('BATT 680\n');
  await wait(1400);
  const battery = (await link.cmd('battery'))[0];
  assert.equal(battery, 'battery 1CE3 55 0');
    await key('MENU');
    await key('0');
    await key('EXIT');
    await key('6');
    assert.ok((await text()).includes('SYSTEM'));
    await key('EXIT');
    await home('PINERIDGE', '146.52000');
    console.log('Quick menu, spectrum, signal graph, settings and return passed.');

    const map = sections.find(s => s.name === 'BUTTON MAP');
    const buttons = async () => (await readSection(link, map.id)).slice(0, 3);
    const [tap, twice, hold] = await buttons();
    assert.deepEqual([tap.name, twice.name, hold.name], ['= PRESS', '= DOUBLE', '= HOLD']);
    assert.equal(tap.value, 'HEARD'); // existing app ID from the demo still resolves
    async function assign(row, label) {
      const options = await readOptions(link, row);
      const index = options.indexOf(label);
      assert.ok(index >= 0, label);
      assert.equal((await putSetting(link, row.id, index)).value, label);
    }
    await assign(tap, 'SMART SCAN');
    await assign(twice, 'SPECTRUM SCAN');
    assert.deepEqual((await buttons()).map(r => r.value), ['SMART SCAN', 'SPECTRUM SCAN', 'MONITOR']);
    async function pressSide(count) {
      for (let i = 0; i < count; i++) await link.cmd('key EQ 70');
      await wait(600);
      return snapshot();
    }
    const first = await pressSide(1);
    assert.ok(first.scanning && first.smart && !first.band.mode, 'tap starts Smart Scan');
    const search = await text();
    assert.match(search, /CH00[1-4].*SCAN/);
    assert.ok(search.includes('MHZ') && !search.includes('SCANNING'), search);
    proc.stdin.write('RX 14652000 0 voice\n');
    await wait(1900);
    const receive = await text();
    assert.match(receive, /CH001.*RX.*PINERIDGE.*146[.]52000.*SQ3/);
    proc.stdin.write('RX 0\n');
    await wait(450);
    assert.match(await text(), /CH001.*HOLD.*PINERIDGE.*146[.]52000/);
    await wait(2300);
    assert.match(await text(), /CH00[1-4].*SCAN/);
    console.log('Single-view Smart Scan search, RX, hold and resume passed.');
    assert.ok(!(await pressSide(1)).scanning, 'tap stops Smart Scan');
    const start = (await snapshot()).freq;
    const sweep = await pressSide(2);
    assert.ok(sweep.band.mode && !sweep.scanning, 'double tap goes directly into Spectrum Scan');
    await key('EXIT');
    const back = await snapshot();
    assert.ok(!back.band.mode && back.freq === start, 'Exit restores original tuning');
    await assign(tap, 'SCAN');
    const regular = await pressSide(1);
    assert.ok(regular.scanning && !regular.smart, 'regular scan is still separate');
    await key('EXIT');
    console.log('Button map, Smart Scan toggle, Spectrum Scan double tap, restore and regular scan passed.');
  } else {
    const map = sections.find(s => s.name === 'BUTTON MAP');
    await key('AB');
    assert.ok(screen.includes('NO CHANNELS'), screen.slice(-15).join('|'));
    await key('EXIT');
    assert.match(await state(), /screen MAIN/);
    const eq = (await readSection(link, map.id)).find(r => r.name === '= PRESS');
    const index = (await readOptions(link, eq)).indexOf('HEARD');
    assert.ok(index >= 0);
    assert.equal((await putSetting(link, eq.id, index)).value, 'HEARD');
    proc.stdin.write('RX 1\n');
    await wait(1600);
    proc.stdin.write('RX 0\n');
    await wait(500);
    await key('EQ');
    assert.match(await state(), /screen APP app HEARD/);
    assert.ok(screen.includes('ACTIVITY'), screen.slice(-20).join('|'));
    const row = screen.find(s => /^[AB] +(?:\d+\.\d{5}|CH \d+) +\d+S +\d+S$/.test(s));
    assert.ok(row, screen.slice(-20).join('|'));
    console.log('Emulated reception:', row);
    await key('0');
    assert.ok(screen.includes('NO RECEPTIONS YET'));
    await key('EXIT');
    assert.match(await state(), /screen MAIN/);
    console.log('HEARD opened, rendered, cleared and exited.');
  }
} finally {
  proc.kill();
}
