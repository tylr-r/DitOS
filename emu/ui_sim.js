'use strict';

const $ = selector => document.querySelector(selector);
const paths = {
  rockerUp: 'M2 20L12 4L22 20Z', rockerDown: 'M2 4L12 20L22 4Z',
  lamp: 'M5 7h14l-4 6v8H9v-8zM9 13h6M12 1v3M5 2l2 2M19 2l-2 2M12 16v1',
  lock: 'M5 11h14v10H5zM8 11V7a4 4 0 0 1 8 0v4M12 15v2',
  scan: 'M2 8V3h5M17 3h5v5M22 16v5h-5M7 21H2v-5M5 12h14',
  spectrum: 'M3 19v-4M7 19V9M11 19V3M15 19v-7M19 19V7M23 19v-3',
  graph: 'M2 19h20M3 15l5-6 5 4 7-9',
  keyboard: 'M2 5H22V19H2ZM6 9h.1M10 9h.1M14 9h.1M18 9h.1M6 12h.1M10 12h.1M14 12h.1M18 12h.1M8 15h8',
  restart: 'M3 4v6h6M3 10a9 9 0 1 1 2 8',
  dial: 'M4 19a10 10 0 1 1 16 0ZM12 14l5-6M5 12h1M12 5v1M18 12h1',
  list: 'M4 5h.1M4 12h.1M4 19h.1M9 5h12M9 12h12M9 19h12',
  up: 'M6 15l6-6 6 6', down: 'M6 9l6 6 6-6', right: 'M9 6l6 6-6 6',
  minus: 'M5 12h14', plus: 'M5 12h14M12 5v14', check: 'M4 12l5 5L20 6',
  wave: 'M2 12h4l3-9 5 18 3-9h5', history: 'M3 4v6h6M3 10a9 9 0 1 1 2 8M12 7v5l3 2',
  home: 'M3 10l9-8 9 8v11h-6v-7H9v7H3Z', menu: 'M3 5h18M3 12h18M3 19h18',
  back: 'M10 5l-7 7 7 7M4 12h17', x: 'M6 6l12 12M6 18L18 6',
};
const icon = name => '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="' + paths[name] + '"/></svg>';
document.querySelectorAll('[data-icon]').forEach(el => el.innerHTML = icon(el.dataset.icon));

const keypad = [
  ['MENU', 5, 'Enter', 'Menu or select'], ['UP', 6, 'ArrowUp', 'Up / next channel'],
  ['DOWN', 7, 'ArrowDown', 'Down / previous channel'], ['EXIT', 8, 'Escape', 'Back / cancel'],
  ['AB', 3, 'a', 'A/B', 'A/B'], ['VM', 2, 'v', 'Switch channel / manual', 'V/M'],
  ['LAMP', 4, 'l', 'Cycle light'], ['EQ', 0, '=', 'Assigned action', '='],
  ...[...'123*4560789#'].map((k, i) => [k, 9 + i, k, k === '#' ? 'Function' : k]),
];
const navKeys = document.createElement('div');
navKeys.className = 'navkeys';
const numbers = document.createElement('div');
numbers.className = 'numbers';
$('#keys').append(navKeys, numbers);
const legends = ['! <', 'ABC', 'DEF', '', 'GHI', 'JKL', 'MNO', '␣', 'PQRS', 'TUV', 'WXYZ', '⬆'];
const keyboard = new Map([['Backspace', 'EXIT']]);
const keys = new Map();
for (const [name, code, shortcut, description, label] of keypad) {
  const b = document.createElement('button');
  b.dataset.key = name;
  if (code >= 9) b.className = 'num';
  if (name === 'LAMP') b.innerHTML = icon('lamp');
  else if (name === 'UP' || name === 'DOWN') b.innerHTML = icon(name === 'UP' ? 'rockerUp' : 'rockerDown');
  else b.textContent = label || name;
  if (code >= 9) {
    const legend = document.createElement('small');
    if (name === '*') legend.innerHTML = icon('lock');
    else legend.textContent = legends[code - 9];
    b.append(legend);
  }
  b.title = description === name ? name : description + ' (' + shortcut + ')';
  b.setAttribute('aria-label', description);
  if (name === 'EQ') $('.sidekeys').append(b);
  else (code >= 9 ? numbers : navKeys).append(b);
  keyboard.set(shortcut, name);
  keys.set(name, {b, code});
}
for (const [action, shortcut] of [
  ['Change channel or move in a menu', '↑  ↓'], ['Open menu or select', 'Enter'],
  ['Go back or cancel', 'Esc'], ['Switch between A and B', 'A'], ['Channel or manual tuning', 'V'],
  ['Cycle light', 'L'], ['Assigned action (Activity in demo)', '='], ['Push to talk on A', 'Hold Space'],
  ['Radio keypad', '0 to 9, * and #'],
]) {
  const row = document.createElement('div');
  row.className = 'row';
  const key = document.createElement('kbd');
  key.textContent = shortcut;
  row.append(action, key);
  $('#shortcuts').append(row);
}
const expand = document.createElement('button');
expand.textContent = 'Show keypad';
expand.onclick = () => {
  const open = $('.desk').classList.toggle('expanded');
  expand.textContent = open ? 'Hide keypad' : 'Show keypad';
  expand.setAttribute('aria-expanded', open);
};
$('.desk').append(expand);

const lcd = $('#lcd').getContext('2d');
const bitmap = lcd.createImageData(128, 128);
let state = {}, radio = {}, frame = -1, logAt = 0, channels, selected, ready = false;
let message = '', error = '', activity = false;
const mhz = value => (value / 100000).toFixed(5);
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));

async function request(url, options) {
  const response = await fetch(url, options);
  if (!response.ok) throw new Error('Command rejected. Check the command and its values.');
  return response;
}
const send = body => request('/cmd', {method: 'POST', body});

async function draw() {
  const bytes = new Uint8Array(await (await request('/frame')).arrayBuffer());
  for (let j = 0; j < bytes.length; j += 2) {
    const c = bytes[j] << 8 | bytes[j + 1];
    bitmap.data[2*j] = (c >> 11) * 255 / 31;
    bitmap.data[2*j+1] = (c >> 5 & 63) * 255 / 63;
    bitmap.data[2*j+2] = (c & 31) * 255 / 31;
    bitmap.data[2*j+3] = 255;
  }
  lcd.putImageData(bitmap, 0, 0);
}

function showManual(manual) {
  $('#memTab').setAttribute('aria-pressed', !manual);
  $('#manualTab').setAttribute('aria-pressed', manual);
  $('#memories').hidden = manual;
  $('#manual').hidden = !manual;
  if (manual && radio.freq) $('#freq').value = mhz(radio.freq);
}
$('#memTab').onclick = () => showManual(false);
$('#manualTab').onclick = () => showManual(true);

function renderChannels(data) {
  channels = data;
  $('#list').replaceChildren();
  $('#source').replaceChildren();
  for (const ch of data) $('#source').add(new Option(ch.name || 'Channel ' + ch.id, ch.freq));
  $('#empty').hidden = !!channels.length;
  for (const {name, id, freq} of channels) {
    const b = document.createElement('button');
    b.className = 'memory';
    b.setAttribute('aria-pressed', false);
    b.innerHTML = '<span class="no"></span><span class="name"></span><span class="mhz"></span>' + icon('check');
    b.querySelector('.no').textContent = String(id).padStart(2, '0');
    b.querySelector('.name').textContent = name || 'Channel ' + id;
    b.querySelector('.mhz').innerHTML = mhz(freq) + ' <small>MHz</small>';
    b.onclick = () => run(() => tuneChannel(id), 'Tuning to ' + (name || 'channel ' + id) + '…');
    b.dataset.id = id;
    $('#list').append(b);
  }
  showManual(!channels.length);
}

const bandSteps = [500, 1250, 2500, 625, 1000];
const bandNames = ['Airband', '2 Meter', 'Marine', 'VHF', '70 cm', 'GMRS'];
let bandSession = '';
function renderBand(visible) {
  const b = radio.band;
  $('.panel > div.tuning').hidden = visible;
  $('#bandControls').hidden = !visible;
  if (!visible) { bandSession = ''; return; }
  const picker = b.edit === 3;
  $('#bandPlan').hidden = !b.plans || !!b.edit;
  $('#planEditor').hidden = !picker;
  $('#planProfiles').hidden = !b.profiles;
  $('#profileActions').hidden = b.edit !== 5;
  $('#startBands').textContent = b.mode ? 'Stop scan' : 'Scan bands';
  $('#bandControls .bounds').hidden = !!(b.plans && (b.mode || b.edit));
  $('#runBand').hidden = !!(b.plans && (b.mode || b.edit));
  $('#bandHistory').hidden = !!b.edit;
  if (picker) {
    write($('#planStep'), 'Step · ' + bandSteps[b.steps[b.choice]] / 100 + ' kHz');
    write($('#planMode'), b.adaptive ? 'Adaptive' : 'Full sweep');
    $('#planCustom').hidden = b.choice < 6;
  }
  const session = [state.generation, b.lo, b.hi, b.zoom, !!b.mode].join('/');
  if (session !== bandSession) {
    $('#fromMHz').value = mhz(b.lo);
    $('#toMHz').value = mhz(b.hi);
    $('#bandStep').value = b.zoom;
    const step = bandSteps[b.zoom];
    const middle = Math.floor((b.hi - b.lo) / (2 * step));
    $('#bandTarget').value = mhz(b.lo + middle * step);
    bandSession = session;
  }
  for (const el of document.querySelectorAll('.bounds input,.bounds select')) el.disabled = !!(b.mode || b.edit);
  $('#runBand').disabled = !!b.edit;
  write($('#runBand'), b.mode ? 'Stop range scan' : b.edit ? 'Entering limits…' : 'Scan range');
  const title = b.multi ? [...bandNames, ...b.custom][b.index] : '';
  write($('#bandStatus'), b.edit >= 5 ? ['Profiles', 'Profile name', 'Confirm deletion'][b.edit-5] :
    picker ? 'Choose bands' : b.edit === 4 ? 'Name the band' : b.edit ? 'Set limits' :
    b.mode ? [title, mhz(b.cursor)].filter(Boolean).join(' · ') : 'Manual view');
  write($('#bandMarks'), b.marks.length ? b.marks.map(mhz).join(' · ') : 'No signals yet');
}

function sweepInfo() {
  const b = radio.band;
  const t = radio.tracks.find(t => !t.channel && t.freq === Math.round(Number($('#bandTarget').value) * 100000));
  if (t?.cooldown) return `Noise filter active for ${Math.ceil(t.cooldown / 1000)}s. Clear skips to restore.`;
  if (b.listening) {
    if (t?.steady && t.freq === b.cursor) return `Likely static · ${t.steady} of 20 seconds before a pause.`;
    return 'Listening on ' + mhz(b.cursor) + ' MHz. Scan resumes after silence.';
  }
  return radio.frozen ? 'Scan paused. Select Resume to continue.' : 'Choose an in-range frequency to simulate a signal.';
}

$('#bandControls').onsubmit = event => {
  event.preventDefault();
  const b = radio.band;
  if (b.mode) return run(() => press('2'));
  const parse = id => {
    const s = $(id).value.trim();
    return /^\d{1,4}(\.\d{1,5})?$/.test(s) ? Math.round(Number(s) * 100000) : 0;
  };
  const lo = parse('#fromMHz'), hi = parse('#toMHz'), zoom = +$('#bandStep').value;
  if (hi <= lo || lo < 1800000 || hi > 130000000 || (lo < 84000000 && hi > 66000000)) {
    error = 'Choose increasing limits within 18–660 or 840–1300 MHz.';
    return;
  }
  const digits = f => String(f / 100000).replace('.', '*');
  run(async () => {
    for (let i = (zoom - b.zoom + 3) % 3; i; i--) await press('1');
    if (!b.plans && lo === b.lo && hi === b.hi) await press('2');
    else {
      await press(b.plans ? '4' : '3');
      if (radio.band.edit !== 1) throw new Error('Range entry unavailable. Check the radio screen.');
      await press(...digits(lo), 'MENU');
      if (radio.band.edit !== 2) throw new Error('Check the lower frequency.');
      await press(...digits(hi), 'MENU');
    }
    if (!radio.band.mode || radio.band.lo !== lo || radio.band.hi !== hi || radio.band.zoom !== zoom)
      throw new Error('Check the range and step on the radio.');
  }, 'Setting the scan range…');
};

function scanInfo() {
  const channel = channels[$('#source').selectedIndex];
  const t = radio.tracks?.find(t => t.freq === Number($('#source').value) && t.channel === channel?.id);
  if (t?.cooldown) return `Noise filter active for ${Math.ceil(t.cooldown / 1000)}s. Clear skips to listen now.`;
  if (radio.holding && radio.channel === channel?.id && radio.trx) {
    if (t?.varied) return 'Audio varies like speech. No noise pause.';
    if (t?.steady) return `Likely static · ${t.steady} of 20 seconds before a pause.`;
    return 'Receiving on the selected channel.';
  }
  if (t?.blips) return `Quick bursts · ${t.blips} of 3 before a pause.`;
  if (t?.reply) return `Checking for a reply · ${Math.ceil(t.reply / 1000)}s left`;
  if (t?.weight) return `Activity priority · ${t.weight} of 4`;
  return 'Try three quick bursts to test the noise filter.';
}

function hint() {
  if (radio.scanning) return radio.holding ? 'Keep stays here. Skip moves past this signal.' :
    radio.smart ? 'Busy channels get extra checks. Back cancels.' : 'Scanning frequencies. Back restores your starting frequency.';
  if (radio.screen === 3 && radio.quick === 3) {
    if (radio.band.edit === 3) return 'Up and Down choose a row. Toggle includes it. Step changes just that band. Adaptive rechecks recent signals. Full sweep checks each frequency once.';
    if (radio.band.edit === 5) return 'Up and Down choose a slot. Select loads a copy for review or names an empty slot. Save to slot copies the current bands.';
    if (radio.band.edit === 7) return 'Confirm deletes the saved copy. Back cancels. Your active bands stay the same.';
    if (radio.band.edit === 4 || radio.band.edit === 6) return 'Use the keypad letters. Star deletes, # switches to digits, and Confirm keeps the name.';
    if (radio.band.mode) return 'Gold marks show past signals. The cursor tracks progress through this band.';
    if (radio.band.edit) return 'Enter MHz with * for the decimal. Menu confirms each limit.';
    return 'Set a range to scan, or use Pan and Span to explore manually.';
  }
  if (radio.screen === 3 && radio.quick === 4) return 'The latest signal reading is on the right.';
  if (radio.screen === 1 && radio.quick === 7) return 'Up and Down preview channels. Tune selects one. Back cancels.';
  if (radio.screen === 1 && radio.quick === 8) return 'These are the current settings. Back returns to the radio.';
  if (radio.screen === 1 && radio.quick) return 'Use the rocker and Select, or press a numbered key.';
  if (radio.screen === 1) return 'Use Up and Down to move. Select opens the highlighted item.';
  if (radio.screen === 3 && activity) return 'Select tunes the radio to the highlighted call.';
  if (radio.screen) return 'Back leaves this screen. Home returns to the radio.';
  if (radio.entry) return 'Finish entering digits on the keypad or press Back to cancel.';
  if (radio.function) return 'Function key active. Press Back to cancel.';
  if (!$('#manual').hidden) return 'Enter a frequency and choose Tune. Step moves one increment.';
  return 'Pick a channel or use the radio arrows to change channels.';
}
function write(el, value) {
  if (el.textContent !== value) el.textContent = value;
}
function render(status) {
  ready = status === 'Running';
  write($('#status'), status);
  $('#status').className = 'status ' + (ready ? 'live' : status === 'Starting' ? '' : 'off');
  $('#boot').hidden = ready;
  if (!ready) {
    write($('#boot'), status === 'Starting' ? 'Starting radio…' : status);
    return;
  }
  if (selected !== radio.channel) {
    selected = radio.channel;
    const former = $('.memory[aria-pressed=true]');
    if (former) former.setAttribute('aria-pressed', false);
    const current = $('.memory[data-id="' + selected + '"]');
    if (current) {
      current.setAttribute('aria-pressed', true);
      const list = $('#list');
      if (current.offsetTop < list.offsetTop + list.scrollTop ||
          current.offsetTop + current.offsetHeight > list.offsetTop + list.scrollTop + list.clientHeight)
        list.scrollTop = current.offsetTop - list.offsetTop;
    }
  }
  const active = !!radio.signal;
  const band = radio.screen === 3 && radio.quick === 3;
  const graph = radio.screen === 3 && radio.quick === 4;
  const scanning = radio.scanning;
  const sweeping = band && !!radio.band.mode;
  renderBand(band);
  $('.instruments').hidden = !radio.instruments;
  $('#scan').setAttribute('aria-pressed', !!scanning);
  $('#spectrum').setAttribute('aria-pressed', band);
  $('#graph').setAttribute('aria-pressed', graph);
  write($('#scan span'), scanning ? 'Stop scan' : 'Smart scan');
  $('#sourceLabel').hidden = !sweeping && !(scanning && radio.memory && channels.length);
  $('#sourceLabel label').htmlFor = sweeping ? 'bandTarget' : 'source';
  $('#source').hidden = sweeping;
  $('#bandTarget').hidden = !sweeping;
  $('#bandTarget').disabled = active;
  $('#source').disabled = active;
  $('#kind').hidden = !radio.demoBand || !(radio.smart || sweeping);
  $('#kind').disabled = active;
  if (active && radio.kind) $('#kind').value = radio.kind;
  const signal = $('#signal');
  $('#duration').disabled = active;
  if (active && [...$('#duration').options].some(o => +o.value === radio.duration))
    $('#duration').value = radio.duration;
  signal.classList.toggle('stop', active);
  signal.style.setProperty('--progress', (radio.remaining ? Math.min(100, radio.remaining * 100 / radio.duration) : 0) + '%');
  write($('#signal span'), active ? 'Stop signal' : 'Simulate signal');
  write($('#rxInfo'), sweeping ? sweepInfo() : scanning && radio.smart && !$('#sourceLabel').hidden ? scanInfo() :
    band && radio.demoBand ? 'Demo stations surround the tuned frequency.' :
    graph ? 'Simulate a call to see the signal rise and fall.' :
    radio.trx && !radio.ptt ? 'Receiving a simulated signal.' :
    'Simulate a call, then check Activity for its duration.');
  $('.led').classList.toggle('active', (!!radio.trx || (sweeping && radio.band.listening)) && !radio.ptt);
  keys.get('LAMP').b.classList.toggle('lit', !!radio.lamp);
  const browsing = radio.screen === 1 && radio.quick === 7;
  const details = radio.screen === 1 && radio.quick === 8;
  $('#channelViews').hidden = !radio.browser || !!radio.screen || scanning || !!radio.entry || !!radio.function;
  $('#details').hidden = !radio.details || !radio.monitor;
  const ab = keys.get('AB').b;
  ab.title = radio.browser ? 'Browse channels (A)' + (radio.details ? ' · Hold for details (Shift+A)' : '') : 'Switch sides (A)';
  ab.setAttribute('aria-label', ab.title);
  write($('#menuLabel'), browsing ? 'Tune' : details ? 'Done' : band && radio.band.edit === 5 ? 'Select' : band && radio.band.edit === 3 ? 'Toggle' : band && radio.band.edit ? 'Confirm' : band || graph ? (radio.frozen ? 'Resume' : 'Hold') :
    scanning ? 'Keep' : radio.screen || radio.entry ? 'Select' : 'Menu');
  // In the picker the physical Exit key commits. The browser's Back button
  // should cancel, just like Discard edits.
  $('#back').dataset.key = band && radio.band.edit === 3 ? '*' : 'EXIT';
  if (radio.screen !== 3) activity = false;
  if (radio.screen === 3 && radio.quick === 1) activity = true;
  $('#navigation').hidden = details || (!radio.screen && !scanning);
  $('#settings').hidden = !(radio.screen === 1 && radio.quick && radio.quick <= 6);
  for (const key of ['UP', 'DOWN']) {
    const b = $('#navigation [data-key=' + key + ']');
    b.hidden = graph || sweeping;
    write(b.querySelector('span'), (band && !radio.band.edit ? 'Pan ' : '') + (key === 'UP' ? 'Up' : 'Down'));
  }
  $('#clearLog').hidden = (band && !!radio.band.edit) || !(activity || band || graph || scanning);
  $('#clearLog').disabled = sweeping ? !radio.band.listening : !!scanning && !radio.holding;
  write($('#clearLog'), scanning || sweeping ? 'Skip' : band ? 'Center' : graph ? 'Reset graph' : 'Clear log');
  $('#alternate').hidden = (band && !!radio.band.edit) || !(band || scanning);
  write($('#alternate'), band && !sweeping ? 'Span' : 'Clear skips');
  write($('#hint'), error || message || hint());
  $('#hint').classList.toggle('error', !!error);
}

async function poll() {
  try {
    const next = await (await request('/state?log=' + logAt)).json();
    if (next.generation !== state.generation) {
      frame = -1;
      selected = undefined;
      $('#log').textContent = '';
      $('#battery').value = '';
      renderChannels(await (await request('/channels')).json());
    }
    if (next.log.length) {
      const log = $('#log');
      log.textContent = (log.textContent + next.log.join('\n') + '\n').split('\n').slice(-150).join('\n');
      log.scrollTop = log.scrollHeight;
    }
    logAt = next.logAt;
    if (frame !== next.frame) {
      await draw();
      frame = next.frame;
    }
    if (next.radio.freq && next.radio.freq !== radio.freq && document.activeElement !== $('#freq'))
      $('#freq').value = mhz(next.radio.freq);
    state = next;
    radio = next.radio;
    render(!state.running ? 'Stopped' : radio.freq && frame ? 'Running' : 'Starting');
  } catch {
    render('Disconnected');
  }
  setTimeout(poll, ready ? 55 : 250);
}
poll();

// Serialize actions so rapid clicks never interleave digits from different frequencies.
let queue = Promise.resolve();
function run(action, description = '') {
  const generation = state.generation;
  queue = queue.then(async () => {
    if (generation !== state.generation) return;
    message = description;
    error = '';
    try {
      if (!ready) throw new Error('Wait for the radio to start.');
      await action();
    } catch (e) {
      error = e.message;
    } finally {
      message = '';
    }
  });
}

// Wait for the firmware's own key queue and debounce gap, even when the CPU runs slowly.
async function settle(ms, completed = () => true) {
  const until = state.ms + ms;
  const generation = state.generation;
  const deadline = Date.now() + 10000;
  while (state.ms < until || radio.busy || !completed()) {
    if (!ready || state.generation !== generation || Date.now() > deadline)
      throw new Error('Radio stopped responding. Try Restart.');
    await delay(25);
  }
}
// Send one long press through the same firmware debounce path as the keypad.
async function holdAB() {
  if (!radio.monitor) return press('AB');
  const before = radio.keysDone;
  await send('!key AB 650');
  await settle(0, () => radio.keysDone !== before);
}
let abPressed;
const abKey = keys.get('AB').b;
abKey.addEventListener('pointerdown', () => { abPressed = performance.now(); });
abKey.addEventListener('pointercancel', () => { abPressed = undefined; });
abKey.addEventListener('contextmenu', e => e.preventDefault());

async function press(...names) {
  while (names.length) {
    const group = names.splice(0, radio.monitor ? 5 : 1);
    const before = radio.keysDone;
    for (const name of group) {
      const {b, code} = keys.get(name);
      b.classList.add('pressed');
      setTimeout(() => b.classList.remove('pressed'), 120);
      await send(radio.monitor ? '!key ' + name + ' 70' : 'KEY ' + code);
    }
    if (radio.monitor) await settle(0, () => ((radio.keysDone - before) & 255) >= group.length);
    else await settle(450);
  }
}
async function home() {
  for (let i = 0; i < 8; i++) {
    if (!radio.screen && !radio.entry && !radio.function && !radio.scanning) return;
    await press(radio.screen === 3 && radio.quick === 3 && radio.band.edit === 3 ? '*' : 'EXIT');
  }
  throw new Error('Close the current screen with Back or restart the simulator.');
}
async function mode(memory) {
  await home();
  if (radio.memory !== memory) await press('VM');
  if (radio.memory !== memory) throw new Error('Could not switch modes. Check the radio display.');
}
async function tuneChannel(id) {
  await mode(true);
  if (radio.channel !== id) await press(...String(id).padStart(3, '0'));
  if (radio.channel !== id) throw new Error('Channel unavailable. Check the selected zone or key lock.');
}
$('#manual').onsubmit = event => {
  event.preventDefault();
  const raw = $('#freq').value.trim();
  const value = Math.round(Number(raw) * 100000);
  const range = $('#range');
  if (!/^\d{1,4}(\.\d{0,5})?$/.test(raw) || value < 1800000 || value > 130000000 ||
      (value > 66000000 && value < 84000000) || (value >= 100000000 && value % 10)) {
    range.classList.add('error');
    range.textContent = value >= 100000000 && value <= 130000000 && value % 10 ?
      'Use up to four decimal places at 1000 MHz or higher.' : 'Enter 18 to 660 or 840 to 1300 MHz, up to five decimals.';
    return;
  }
  range.classList.remove('error');
  range.textContent = '18 to 660 MHz or 840 to 1300 MHz';
  $('#freq').blur();
  run(async () => {
    await mode(false);
    const digits = String(value).padStart(8, '0');
    const entry = digits.length === 9 ? digits.slice(0, 4) + '*' + digits.slice(4, 8) : digits;
    await press(...entry);
    if (radio.freq !== value) throw new Error('Could not tune that frequency. Check the radio display.');
    $('#freq').value = mhz(radio.freq);
  }, 'Tuning to ' + mhz(value) + ' MHz…');
};
document.querySelectorAll('[data-step]').forEach(b => b.onclick = () => run(async () => {
  await mode(false);
  await press(b.dataset.step);
}));
$('#home').onclick = () => run(home, 'Returning home…');
async function quick(number) {
  await home();
  await press('MENU');
  if (!radio.quick) throw new Error('Quick Menu unavailable. Check the radio display.');
  await press(number);
}
$('#scan').onclick = () => run(async () => {
  if (radio.scanning) return press('EXIT');
  if (radio.channel) $('#source').value = String(radio.freq);
  await quick('2');
});
$('#spectrum').onclick = () => run(() => quick('3'), 'Opening spectrum…');
$('#graph').onclick = () => run(() => quick('4'), 'Opening signal graph…');
$('#history').onclick = () => run(async () => {
  if (radio.instruments) return quick('1');
  await home();
  if (!radio.historyKey) throw new Error('Open Menu → Apps → Heard. Map “= Press” to Heard for one-click access.');
  await press('EQ');
  if (radio.screen !== 3) await settle(420);
  if (radio.screen !== 3) throw new Error('Could not open Activity. Try Menu → Apps → Heard.');
  activity = true;
}, 'Opening Activity…');
$('#signal').onclick = () => {
  let target = !$('#sourceLabel').hidden ? $('#source').value :
    radio.demoBand && !radio.scanning ? radio.freq : 1;
  if (!radio.signal && !$('#bandTarget').hidden) {
    const b = radio.band;
    target = Math.round(Number($('#bandTarget').value) * 100000);
    const step = bandSteps[b.zoom];
    if (!Number.isFinite(target) || target < b.lo || target > b.hi) {
      error = 'Choose a frequency inside the scan range.';
      return;
    }
    if (target !== b.hi) target = Math.min(b.hi, b.lo + Math.round((target - b.lo) / step) * step);
    $('#bandTarget').value = mhz(target);
  }
  const kind = !$('#sourceLabel').hidden && !$('#kind').hidden ? ' ' + $('#kind').value : '';
  const command = radio.signal ? 'RX 0' : 'RX ' + target + ' ' + $('#duration').value + kind;
  run(async () => {
    await send(command);
    await settle(0, () => !!radio.signal === (command !== 'RX 0'));
  });
};

document.addEventListener('click', event => {
  const b = event.target.closest('button');
  if (!b) return;
  if (b.dataset.open) document.getElementById(b.dataset.open).showModal();
  if (b.hasAttribute('data-close')) b.closest('dialog').close();
  if (b.dataset.key) {
    b.closest('dialog')?.close();
    const longAB = b.hasAttribute('data-hold') ||
      (b === abKey && event.detail && performance.now() - abPressed >= 500);
    abPressed = undefined;
    run(longAB ? holdAB : () => press(b.dataset.key));
  }
  if (event.detail && document.activeElement === b) b.blur();
});
$('#restart').onclick = async () => {
  $('#reset').close();
  render('Starting');
  error = message = '';
  try {
    await request('/restart', {method: 'POST'});
    showManual(!channels?.length);
    $('#duration').value = '3000';
    $('#kind').value = 'voice';
    logAt = 0;
  } catch {
    render('Disconnected');
  }
};
$('#save').onclick = () => {
  const a = document.createElement('a');
  a.download = 'uv5r-display.png';
  a.href = $('#lcd').toDataURL();
  a.click();
};
$('#battery').onchange = () => run(() => send('BATT ' + $('#battery').value));
$('#tones').onsubmit = event => {
  event.preventDefault();
  const tones = $('#digits').value.toUpperCase();
  $('#tools').close();
  run(async () => {
    if (!radio.signal) {
      await send('RX 1 3000');
      await settle(200);
    }
    await send('DTMF ' + tones);
  });
};
$('#console').onsubmit = async event => {
  event.preventDefault();
  const input = $('#line');
  if (!input.value.trim()) return;
  try {
    await send(input.value.trim());
    input.value = '';
  } catch (e) {
    input.setCustomValidity(e.message);
    input.reportValidity();
  }
};
$('#line').oninput = event => event.target.setCustomValidity('');

const held = new Set();
let renew;
function talk(side, down) {
  if (held.has(side) === down) return;
  if (down) held.add(side);
  else held.delete(side);
  $('[data-ptt=' + side + ']').classList.toggle('pressed', down);
  clearInterval(renew);
  const command = held.size ? 'PTT ' + [...held].sort().join('') + ' 1200' : 'PTT -';
  const update = () => send(command).catch(() => clearInterval(renew));
  update();
  if (held.size) renew = setInterval(update, 450);
}
for (const b of document.querySelectorAll('[data-ptt]')) {
  b.title = b.getAttribute('aria-label');
  b.onpointerdown = e => {
    b.setPointerCapture(e.pointerId);
    talk(b.dataset.ptt, true);
  };
  b.onlostpointercapture = b.onpointercancel = () => talk(b.dataset.ptt, false);
  b.onkeydown = e => {
    if (e.key === ' ' || e.key === 'Enter') talk(b.dataset.ptt, true);
  };
  b.onkeyup = b.onblur = () => talk(b.dataset.ptt, false);
}
window.addEventListener('blur', () => {
  for (const side of held) talk(side, false);
});
document.addEventListener('keydown', e => {
  if (e.altKey || e.metaKey || e.ctrlKey || $('dialog[open]') || e.target.matches('input,select,textarea')) return;
  if (e.target.closest('button') && (e.key === 'Enter' || e.key === ' ')) return;
  const name = keyboard.get(e.key.length === 1 ? e.key.toLowerCase() : e.key);
  if (!name && e.key !== ' ') return;
  e.preventDefault();
  if (e.repeat) return;
  if (name === 'AB' && e.shiftKey) run(holdAB);
  else if (name) run(() => press(name));
  else talk('a', true);
});
document.addEventListener('keyup', e => { if (e.key === ' ') talk('a', false); });
