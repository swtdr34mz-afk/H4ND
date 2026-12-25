// H4ND (SWTD AUDIO) - the app: the camera (or the demo hand), the tracker, the mapper for the MIDI port here, the
// link to the H4ND LINK plugins, the show and the bars around it.
import { Mapper, DEFAULTS, SCALES, NOTE_NAMES, noteName, HANDS, FREEZE_MODES, VEL_MODES, cleanParams, toBytes } from './mapper.js';
import { HandTracks, calib, X0, XW } from './features.js';
import { demoHands, CHAPTERS, DEMO_LENGTH } from './demo.js';
import { Visuals } from './visuals.js';
import { Link } from './link.js';
import { Midi } from './midi.js';
import { Tracker } from './tracker.js';
import { Space } from './space.js';

const $ = (id) => document.getElementById(id);
const q = new URLSearchParams(location.search);
const fromD4WN = q.has('d4wn');     // opened by START in the DAW D4WN: it is what the hand plays, nothing to choose
const CC_NAMES = {
  0: 'BANK', 1: 'MOD', 2: 'BREATH', 4: 'FOOT', 5: 'GLIDE', 7: 'VOLUME', 8: 'BALANCE', 10: 'PAN', 11: 'EXPRESSION',
  64: 'SUSTAIN', 65: 'PORTAMENTO', 71: 'RESONANCE', 72: 'RELEASE', 73: 'ATTACK', 74: 'CUTOFF', 75: 'DECAY',
  76: 'VIB RATE', 77: 'VIB DEPTH', 91: 'REVERB', 93: 'CHORUS', 94: 'DETUNE', 95: 'PHASER',
};
export const ccName = (n) => CC_NAMES[n] || 'CC';

// ---------------------------------------------------------------- settings (kept in this browser)
const KEY = 'h4nd.v2';
const store = (() => {
  try {
    const v2 = JSON.parse(localStorage.getItem(KEY) || 'null');
    if (v2) return v2;
    // from version 1: everything but the smoothing (much quicker now) and the calibration (measured in another way)
    const v1 = JSON.parse(localStorage.getItem('h4nd.v1') || 'null') || {};
    if (v1.params) delete v1.params.smooth;
    delete v1.calib;
    return v1;
  } catch { return {}; }
})();
const save = () => {
  try {
    localStorage.setItem(KEY, JSON.stringify({ params: mapper.p, midiOut: midi.outId, camMode: vis.camMode, calib, swap, camId, two, ready }));
  } catch {}
};
// (one from before 2.3 knows far and near only: the rest stays as it was)
if (store.calib && store.calib.near > store.calib.far) Object.assign(calib, store.calib);
let swap = !!store.swap;
let camId = store.camId || '';
let two = !!store.two;       // two hands (one is quicker to track)
let ready = !!store.ready;   // SET UP was done once

// ---------------------------------------------------------------- the parts
const canvas = $('stage');
const video = $('cam');
const vis = new Visuals(canvas);
vis.camMode = Number.isInteger(store.camMode) ? store.camMode : 1;
const mapper = new Mapper({ ...DEFAULTS, ...(store.params || {}), freezeBtn: 0 });
const midi = new Midi();
midi.outId = store.midiOut || '';
const link = new Link();
const tracker = new Tracker();
const demoTracks = new HandTracks();
tracker.hands = two ? 2 : 1;
tracker.swap = swap;

let mode = 'off';          // 'off' | 'cam' | 'demo'
let demoStart = 0;
let camAspect = 16 / 9;
let lastHands = [];
let lastFrameAt = 0;
let wasFrozen = false;
let stream = null;

// ---------------------------------------------------------------- start
$('startCam').onclick = () => startCamera();
$('startDemo').onclick = () => startDemo();

// the camera at its quickest: a picture more a second is worth more to the hand than a sharper one (the tracker looks at
// 224 x 224 points of the hand, whatever the camera has)
async function openCamera(deviceId) {
  const v = { width: { ideal: 1280 }, height: { ideal: 720 }, frameRate: { ideal: 60 }, ...(deviceId ? { deviceId: { exact: deviceId } } : { facingMode: 'user' }) };
  let st;
  try {
    st = await navigator.mediaDevices.getUserMedia({ video: v, audio: false });
  } catch (e) {
    if (!deviceId || e.name === 'NotAllowedError') throw e;
    st = await navigator.mediaDevices.getUserMedia({ video: { ...v, deviceId: undefined }, audio: false });   // (the camera of last time is gone)
  }
  const tr = st.getVideoTracks()[0];
  const most = tr.getCapabilities?.().frameRate?.max || 0;
  if (most >= 50 && (tr.getSettings().frameRate || 0) < 50)
    for (const h of [720, 540, 480, 360])
      try { await tr.applyConstraints({ frameRate: { min: 50, ideal: 60 }, height: { ideal: h } }); break; } catch {}
  return st;
}

async function startCamera(deviceId, thenSetup = false) {
  $('introErr').hidden = true;
  try {
    if (!navigator.mediaDevices?.getUserMedia) throw new Error('This browser gives no camera to web pages. Try Chrome or Edge.');
    stopStream();
    setSource('LOADING…', 'cy');
    stream = await openCamera(deviceId || camId);
    const tr = stream.getVideoTracks()[0];
    video.srcObject = stream;
    await video.play();
    camId = tr.getSettings().deviceId || deviceId || '';
    tr.onended = () => { if (mode === 'cam') { setSource('CAMERA GONE', 'err'); toast('The camera was unplugged or taken by another program', 6000); } };
    await listCameras();
    await tracker.start(tr, video, (t) => toast(t, 4000), { cpu: q.has('cpu') });
    mode = 'cam';
    camSince = performance.now();
    begin();
    if (thenSetup || !ready || q.has('setup')) setup(2);
    else toast('Show your hand', 2200);
    if (!tracker.thread) toast('This browser tracks only while its window is visible. Chrome and Edge go on behind your DAW.', 7000);
  } catch (e) {
    const msg = e && e.name === 'NotAllowedError' ? 'The camera was not allowed. Allow it in the address bar (the camera icon) and try again.'
      : e && e.name === 'NotFoundError' ? 'No camera found. TRY THE DEMO works without one.'
      : e && e.name === 'NotReadableError' ? 'Another program is using the camera (OBS, Teams, Zoom). Close it there and try again.'
      : (e && e.message) || String(e);
    stopStream();
    if (mode !== 'demo') setSource('OFF', '');
    if (!$('intro').classList.contains('gone')) { $('introErr').textContent = msg; $('introErr').hidden = false; }
    else toast(msg, 6000);
  }
}

function startDemo() {
  stopStream();
  mode = 'demo';
  demoTracks.reset();
  $('rate').hidden = true;
  demoStart = performance.now();
  begin();
}

function begin() {
  $('intro').classList.add('gone');
  setTimeout(() => { $('intro').hidden = true; }, 600);
  setSource(mode === 'cam' ? 'CAMERA' : 'DEMO', mode === 'cam' ? 'ok' : 'cy');
  $('demoLine').hidden = mode !== 'demo';
  $('camSel').hidden = mode !== 'cam';
  // (Chrome asks before the page may reach the plugins: the question comes with the CONNECT button, not out of the blue)
  link.permission().then((p) => { if (p === 'granted' || ready) link.start(); linkChanged(); });
  midi.open().then(fillMidi);
  mapper.reset();
  save();
}

function stopStream() {
  tracker.stop();
  if (stream) for (const t of stream.getTracks()) t.stop();
  stream = null;
  video.srcObject = null;
}

async function listCameras() {
  const devs = (await navigator.mediaDevices.enumerateDevices()).filter((d) => d.kind === 'videoinput');
  const sel = $('camSel');
  sel.innerHTML = '';
  devs.forEach((d, i) => {
    const o = document.createElement('option');
    o.value = d.deviceId;
    o.textContent = d.label || `Camera ${i + 1}`;
    if (d.deviceId === camId) o.selected = true;
    sel.appendChild(o);
  });
}
$('camSel').onchange = (e) => startCamera(e.target.value);

$('srcChip').onclick = () => {
  if (mode === 'cam') startDemo();
  else startCamera(camId);
};

function setSource(text, lamp) {
  $('srcText').textContent = text;
  $('srcLamp').className = 'lamp ' + (lamp || '');
}

// ---------------------------------------------------------------- MIDI
const chSel = $('chSel');
for (let c = 1; c <= 16; c++) chSel.add(new Option('CH ' + c, c));
chSel.value = mapper.p.channel;
chSel.onchange = () => { midi.panic(mapper.p.channel); setParam('channel', +chSel.value); };
midi.onChange = fillMidi;
function fillMidi() {
  const sel = $('midiSel');
  const keep = midi.outId;
  sel.innerHTML = '';
  sel.add(new Option(midi.supported ? '— off —' : 'no WebMIDI (Chrome / Edge)', ''));
  for (const o of midi.outputs) sel.add(new Option(o.name, o.id));
  sel.value = midi.outputs.some((o) => o.id === keep) ? keep : '';
  $('midiLamp').className = 'lamp ' + (midi.out ? 'ok' : '');
  const su = $('suPort');
  su.innerHTML = sel.innerHTML;
  su.value = sel.value;
  linkChanged();
}
$('suPort').onchange = (e) => { $('midiSel').value = e.target.value; $('midiSel').onchange(e); };
$('midiSel').onchange = (e) => {
  for (const ev of mapper.allOff()) midi.send(toBytes(ev, mapper.p.channel));
  midi.panic(mapper.p.channel);
  midi.outId = e.target.value;
  fillMidi();
  save();
};

// ---------------------------------------------------------------- the link to the plugins
link.onChange = linkChanged;
function linkChanged() {
  const all = link.linked, n = all.length, port = midi.out;
  const daw = all.some((s) => s.info?.product === 'D4WN'), more = n - (daw ? 1 : 0);
  const to = [daw ? 'D4WN' : '', more ? `${more} PLUGIN${more > 1 ? 'S' : ''}` : '', port ? port.name.toUpperCase().slice(0, 18) : ''].filter(Boolean);
  $('toText').textContent = to.length ? 'TO: ' + to.join(' + ') : 'WHERE TO?';
  $('toLamp').className = 'lamp ' + (to.length ? 'ok' : '');
  const list = $('linkList');
  list.innerHTML = '';
  for (const s of all) {
    const d = document.createElement('div');
    d.className = 'lnk';
    const info = s.info || {};
    d.innerHTML = '<i class="lamp ok"></i><span></span><small></small>';
    d.querySelector('span').textContent = (info.product || 'H4ND LINK') + (info.track && info.track !== info.product ? ` · ${info.track}` : '');
    d.querySelector('small').textContent = info.summary || '';
    list.appendChild(d);
  }
  setupState();
}
$('toChip').onclick = () => setup(3);
if (fromD4WN) {
  document.querySelector('.su-cards').hidden = true;
  $('suToTitle').textContent = 'YOUR HAND PLAYS IN D4WN';
}

// ---------------------------------------------------------------- MAP (the settings for the MIDI port here)
function setParam(k, v) {
  const p = { ...mapper.p, [k]: v };
  const notesOff = ['scale', 'root', 'octave', 'range', 'nOn', 'channel'].includes(k);
  if (notesOff) for (const ev of mapper.allOff()) midi.send(toBytes(ev, mapper.p.channel));
  mapper.setParams(p);
  save();
  updateNames();
}

function ccOptions() {
  const o = [];
  for (let c = 0; c < 128; c++) o.push([c, `${c}${CC_NAMES[c] ? '  ' + CC_NAMES[c] : ''}`]);
  return o;
}
const FORM = [
  { title: 'HAND', items: [
    { k: 'hand', label: 'PLAYS', type: 'sel', opts: HANDS.map((n, i) => [i, n === 'ANY' ? 'ANY (FIRST SEEN)' : n + ' HAND']) },
    { k: 'smooth', label: 'SMOOTH', type: 'range', min: 0, max: 500, unit: ' ms' },
  ] },
  { title: 'HEIGHT', on: 'hOn', items: [
    { k: 'hCC', label: 'CC', type: 'sel', opts: ccOptions() },
    { k: 'hLo', label: 'LOW', type: 'range', min: 0, max: 127 },
    { k: 'hHi', label: 'HIGH', type: 'range', min: 0, max: 127 },
    { k: 'hInv', label: 'INVERT', type: 'check' },
  ] },
  { title: 'DISTANCE', on: 'dOn', items: [
    { k: 'dCC', label: 'CC', type: 'sel', opts: ccOptions() },
    { k: 'dLo', label: 'FAR', type: 'range', min: 0, max: 127 },
    { k: 'dHi', label: 'NEAR', type: 'range', min: 0, max: 127 },
    { k: 'dInv', label: 'INVERT', type: 'check' },
  ] },
  { title: 'TURN', on: 'tOn', items: [
    { k: 'tCC', label: 'CC', type: 'sel', opts: ccOptions() },
    { k: 'tLo', label: 'LEFT', type: 'range', min: 0, max: 127 },
    { k: 'tHi', label: 'RIGHT', type: 'range', min: 0, max: 127 },
    { k: 'tInv', label: 'INVERT', type: 'check' },
  ] },
  { title: 'PINCH', on: 'pOn', items: [
    { k: 'pCC', label: 'CC', type: 'sel', opts: ccOptions() },
    { k: 'pLo', label: 'OPEN', type: 'range', min: 0, max: 127 },
    { k: 'pHi', label: 'PINCHED', type: 'range', min: 0, max: 127 },
    { k: 'pInv', label: 'INVERT', type: 'check' },
  ] },
  { title: 'CHORD', on: 'nOn', items: [
    { k: 'scale', label: 'SCALE', type: 'sel', opts: SCALES.map((s, i) => [i, s.name]) },
    { k: 'root', label: 'KEY', type: 'sel', opts: NOTE_NAMES.map((n, i) => [i, n]) },
    { k: 'octave', label: 'FROM', type: 'sel', opts: [...Array(8).keys()].map((o) => [o, 'OCTAVE ' + o]) },
    { k: 'range', label: 'RANGE', type: 'range', min: 1, max: 4, unit: ' oct' },
    { k: 'velMode', label: 'VELOCITY', type: 'sel', opts: VEL_MODES.map((n, i) => [i, i ? 'FROM DISTANCE' : 'FIXED']) },
    { k: 'vel', label: 'FIXED VEL', type: 'range', min: 1, max: 127 },
  ] },
  { title: 'FREEZE', items: [
    { k: 'freeze', label: 'FIST', type: 'sel', opts: FREEZE_MODES.map((n, i) => [i, ['OFF (A FIST IS SILENCE)', 'HOLD (WHILE CLOSED)', 'LATCH (ON / OFF)'][i]]) },
  ] },
  { title: 'HAND 2', on: 'h2On', items: [
    { k: 'h2yCC', label: 'HEIGHT CC', type: 'sel', opts: ccOptions() },
    { k: 'h2xCC', label: 'SIDE CC', type: 'sel', opts: ccOptions() },
  ] },
];

function buildForm() {
  const root = $('mapForm');
  root.innerHTML = '';
  for (const g of FORM) {
    const grp = document.createElement('div');
    grp.className = 'grp';
    const h = document.createElement('h4');
    h.textContent = g.title;
    if (g.on) {
      const l = document.createElement('label');
      const c = document.createElement('input');
      c.type = 'checkbox';
      c.checked = !!mapper.p[g.on];
      c.onchange = () => setParam(g.on, c.checked ? 1 : 0);
      l.append(c, 'ON');
      h.appendChild(l);
    }
    grp.appendChild(h);
    for (const it of g.items) {
      const row = document.createElement('div');
      row.className = 'fld';
      const lab = document.createElement('span');
      lab.textContent = it.label;
      row.appendChild(lab);
      if (it.type === 'sel') {
        const s = document.createElement('select');
        for (const [v, t] of it.opts) s.add(new Option(t, v));
        s.value = mapper.p[it.k];
        s.onchange = () => setParam(it.k, +s.value);
        row.appendChild(s);
      } else if (it.type === 'range') {
        const r = document.createElement('input');
        r.type = 'range';
        r.min = it.min; r.max = it.max; r.value = mapper.p[it.k];
        const out = document.createElement('output');
        const show = () => {
          out.textContent = r.value + (it.unit || '');
          r.style.setProperty('--p', ((r.value - it.min) / (it.max - it.min)) * 100 + '%');
        };
        r.oninput = () => { show(); setParam(it.k, +r.value); };
        show();
        row.append(r, out);
      } else if (it.type === 'check') {
        const c = document.createElement('input');
        c.type = 'checkbox';
        c.checked = !!mapper.p[it.k];
        c.onchange = () => setParam(it.k, c.checked ? 1 : 0);
        row.appendChild(c);
      }
      grp.appendChild(row);
    }
    root.appendChild(grp);
  }
}
buildForm();
$('mapBtn').onclick = () => toggleDrawer('map');
$('mapReset').onclick = () => {
  for (const ev of mapper.allOff()) midi.send(toBytes(ev, mapper.p.channel));
  mapper.setParams({ ...DEFAULTS, channel: mapper.p.channel });
  buildForm();
  updateNames();
  save();
};
$('panic').onclick = () => {
  for (const ev of mapper.allOff()) midi.send(toBytes(ev, mapper.p.channel));
  midi.panic(mapper.p.channel);
  toast('All notes off', 1500);
};

function toggleDrawer(id) {
  const el = $(id);
  if (el) el.hidden = !el.hidden;
  $('mapBtn').classList.toggle('on', !$('map').hidden);
  $('map').style.top = $('top').getBoundingClientRect().bottom + 8 + 'px';   // (the bar is higher with ADVANCED open)
}
document.querySelectorAll('[data-close]').forEach((b) => {
  b.onclick = () => {
    $(b.dataset.close).hidden = true;
    $('mapBtn').classList.toggle('on', !$('map').hidden);
    if (b.dataset.close === 'setup') setupClosed();
  };
});

// ---------------------------------------------------------------- the readouts
function updateNames() {
  const p = mapper.p;
  $('cHname').textContent = `${ccName(p.hCC)} · CC ${p.hCC}`;
  $('cDname').textContent = `${ccName(p.dCC)} · CC ${p.dCC}`;
  $('cTname').textContent = `${ccName(p.tCC)} · CC ${p.tCC}`;
  $('cPname').textContent = `${ccName(p.pCC)} · CC ${p.pCC}`;
  $('c2name').textContent = `${ccName(p.h2yCC)} · ${ccName(p.h2xCC)}`;
  $('cH').classList.toggle('off', !p.hOn);
  $('cD').classList.toggle('off', !p.dOn);
  $('c2').classList.toggle('off', !p.h2On);
  $('cC').classList.toggle('off', !p.nOn);
  $('cFtext').textContent = FREEZE_MODES[p.freeze];
  chSel.value = p.channel;
}
updateNames();

function readouts(frozen) {
  const v = mapper.values;
  const pct = (x) => (x < 0 ? 0 : (x / 127) * 100) + '%';
  $('cHbar').style.width = pct(v.h);
  $('cHval').textContent = v.h < 0 ? '–' : v.h;
  $('cDbar').style.width = pct(v.d);
  $('cDval').textContent = v.d < 0 ? '–' : v.d;
  // TURN and PINCH: there when they are on (and in the demo, which shows what a hand can do)
  const demo = mode === 'demo', f = lastHands.find((h) => h.main)?.f;
  for (const [id, on, val, raw] of [['cT', mapper.p.tOn, v.t, f?.turn], ['cP', mapper.p.pOn, v.p, f?.pinch]]) {
    const n = on ? val : demo && f ? Math.round(raw * 127) : -1;
    $(id).hidden = !on && !demo;
    $(id + 'bar').style.width = pct(n);
    $(id + 'val').textContent = n < 0 ? '–' : n;
  }
  $('c2bar').style.width = pct(v.h2y);
  $('c2val').textContent = v.h2y < 0 ? '–' : `${v.h2y} · ${v.h2x < 0 ? '–' : v.h2x}`;
  const notes = mapper.notes;
  $('cCname').textContent = mapper.chordName || '–';
  $('cCnotes').textContent = notes.length ? notes.map(noteName).join('  ') : mode === 'off' ? 'start the camera or the demo' : 'open your hand';
  $('cF').classList.toggle('frozen', frozen);
  $('cFstate').textContent = frozen ? 'FROZEN' : mapper.p.freeze === 0 ? 'off' : 'make a fist';
}

$('cF').onclick = () => setParam('freezeBtn', mapper.p.freezeBtn ? 0 : 1);

// ---------------------------------------------------------------- calibrate, camera view, stage, help
$('swapLR').checked = swap;
$('swapLR').onchange = (e) => { swap = e.target.checked; tracker.set({ swap }); save(); };
$('moreBtn').onclick = () => { $('more').hidden = !$('more').hidden; $('moreBtn').classList.toggle('on', !$('more').hidden); };
const showHands = () => { $('handsBtn').textContent = two ? 'TWO HANDS' : 'ONE HAND'; $('c2').hidden = !two; document.body.classList.toggle('two', two); };
showHands();
$('handsBtn').onclick = () => { two = !two; tracker.set({ hands: two ? 2 : 1 }); showHands(); save(); };

// ---------------------------------------------------------------- SET UP: 1 the camera, 2 your space, 3 where to
let su = null;                    // { step, space: the four places (space.js) }
let toWhat = fromD4WN ? 'd4wn' : '';
$('setupBtn').onclick = () => (mode === 'cam' ? setup(2) : startCamera(camId, true));
function setup(step) {
  $('setup').hidden = false;
  $('map').hidden = true;
  document.querySelectorAll('.su-steps li').forEach((li) => { li.className = +li.dataset.s < step ? 'done' : +li.dataset.s === step ? 'now' : ''; });
  $('suSpace').hidden = step !== 2;
  $('suTo').hidden = step !== 3;
  su = { step };
  if (step === 2) { su.space = new Space(); spacePart(); }
  if (step === 3) {
    if (toWhat) pickTo(toWhat); else $('suHow').hidden = true;
    linkChanged();
  }
}
function spacePart() {
  const { title, text, part } = su.space.now;
  $('suTitle').textContent = title;
  $('suText').textContent = text;
  $('suBar').style.width = '0';
  document.querySelectorAll('#suPlaces i').forEach((i, n) => { i.className = n < su.space.at ? 'done' : n === su.space.at ? 'now' : ''; });
  $('setup').dataset.part = part;
}
// every picture while step 2 is open: a hand kept still for a second is taken, nothing to click
function spaceHand(f, now) {
  const r = su.space.step(f, now);
  $('suBar').style.width = r.k * 100 + '%';
  if (r.say) $('suNow').textContent = r.say;
  if (r.calib) learned(r.calib);
  else if (r.taken) spacePart();
}
function learned(c) {
  tracker.set({ calib: c });   // (into calib too)
  Object.assign(calib, c);
  save();
  setup(3);
}
$('suSkip').onclick = () => learned(su?.space ? su.space.calib() : {});   // (what was taken already counts)
function setupClosed() { su = null; ready = true; save(); }

const HOW = {
  d4wn: ['Press CONNECT. The browser asks once: allow it. That is the way to D4WN on this computer.', 'Go back to D4WN and hold up your hand. This window can stay behind it.'],
  fx: ['In your DAW, add the effect <b>H4ND FX</b> to a track (FL Studio: a mixer slot, Cubase: an insert).', 'Press CONNECT here. Chrome asks once: allow it.', 'Move your hand. That is all.'],
  link: ['In your DAW, add the instrument <b>H4ND LINK</b>.', 'On its panel, <b>PLAYS TO</b>: your DAW or a MIDI port. The panel says what to click in FL Studio, Cubase and Live.', 'Press CONNECT here. Chrome asks once: allow it.'],
  midi: ['Connect the synth by USB or through a MIDI interface.', 'Pick its port here. The channel is under ADVANCED.'],
};
document.querySelectorAll('.su-card').forEach((c) => { c.onclick = () => pickTo(c.dataset.to); });
function pickTo(to) {
  toWhat = to;
  document.querySelectorAll('.su-card').forEach((c) => c.classList.toggle('on', c.dataset.to === to));
  $('suHow').hidden = false;
  $('suList').innerHTML = HOW[to].map((l) => `<li>${l}</li>`).join('');
  $('suMidi').hidden = to !== 'midi';
  setupState();
}
$('suConnect').onclick = () => { link.start(); link.scan(); setTimeout(setupState, 600); };
async function setupState() {
  if (!su || su.step !== 3 || !toWhat) return;
  const midiTo = toWhat === 'midi', n = link.linked.length;
  const perm = midiTo ? 'granted' : await link.permission();
  const ok = midiTo ? !!midi.out : n > 0;
  $('suLamp').className = 'lamp ' + (ok ? 'ok' : perm === 'denied' ? 'err' : '');
  $('suConnect').hidden = midiTo || ok || perm === 'denied';
  // (what to press next is the one that glows: CONNECT until it is connected, then DONE)
  const next = !$('suConnect').hidden;
  $('suConnect').className = 'btn ' + (next ? 'primary' : 'small');
  document.querySelector('#suHow [data-close=setup]').className = 'btn ' + (next ? 'small' : 'primary');
  $('suState').textContent = midiTo ? (midi.out ? 'Playing ' + midi.out.name : midi.supported ? (midi.outputs.length ? 'Pick a port' : 'No MIDI port found: connect the synth') : 'This browser has no MIDI: use Chrome or Edge')
    : ok ? (fromD4WN ? 'Connected: your hand is in D4WN' : 'Connected: your hand is in the DAW')
    : perm === 'denied' ? 'Blocked. Click the icon left of the address, allow "Apps on device" (local network), reload.'
    : link.timer ? (fromD4WN ? 'Looking for D4WN: is it open, with H4ND on a track?' : 'Looking for the plugin: is it loaded in your DAW?') : 'Not connected yet';
}

const CAM_VIEWS = ['OFF', 'GHOST', 'CLEAR'];
const showCamView = () => { $('camView').textContent = 'CAM: ' + CAM_VIEWS[vis.camMode]; };
showCamView();
$('camView').onclick = () => { vis.camMode = (vis.camMode + 1) % 3; showCamView(); save(); };

function stage(on = !document.body.classList.contains('stage')) {
  document.body.classList.toggle('stage', on);
  try {
    if (on && !document.fullscreenElement) document.documentElement.requestFullscreen?.().catch(() => {});
    if (!on && document.fullscreenElement) document.exitFullscreen?.().catch(() => {});
  } catch {}
  if (on) toast('F or Esc: back', 1800);
}
$('stageBtn').onclick = () => stage(true);
document.addEventListener('fullscreenchange', () => { if (!document.fullscreenElement) document.body.classList.remove('stage'); });
$('helpBtn').onclick = () => { $('help').hidden = false; };

window.addEventListener('keydown', (e) => {
  if (e.target.closest && e.target.closest('select, input, textarea')) return;
  const k = e.key.toLowerCase();
  if (k === 'f') stage();
  else if (k === 'c') $('camView').click();
  else if (k === ' ') { e.preventDefault(); $('cF').click(); }
  else if (k === 'd') startDemo();
  else if (k === 'm') { $('more').hidden = false; toggleDrawer('map'); }
  else if (k === 'escape') {
    if (document.body.classList.contains('stage')) stage(false);
    for (const id of ['map', 'help']) $(id).hidden = true;
    if (!$('setup').hidden) { $('setup').hidden = true; setupClosed(); }
    toggleDrawer('__none');
  }
});

let toastTimer = 0;
function toast(text, ms = 2500) {
  const t = $('toast');
  t.textContent = text;
  t.hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => { t.hidden = true; }, ms);
}

// ---------------------------------------------------------------- the loop
// where the video's picture lands on the canvas (it covers it, like the CSS object-fit: cover)
function coverMap() {
  const cw = canvas.clientWidth || 1, ch = canvas.clientHeight || 1;
  if (mode !== 'cam' || !video.videoWidth) return { aspect: cw / ch, map: (p) => p };
  const vw = video.videoWidth, vh = video.videoHeight;
  const k = Math.max(cw / vw, ch / vh);
  const dw = (vw * k) / cw, dh = (vh * k) / ch;
  const ox = (1 - dw) / 2, oy = (1 - dh) / 2;
  return { aspect: vw / vh, map: (p) => ({ x: ox + p.x * dw, y: oy + p.y * dh }), ox, dw };
}

function rails(cm) {
  const p = mapper.p;
  const sc = SCALES[p.scale].steps;
  const len = sc.length;
  const N = len * p.range + 1;
  const out = [];
  const on = mapper.notes.length ? mapper.degree : -1;
  const toX = (f) => {
    const vx = X0 + XW * f;
    return cm.dw ? cm.ox + vx * cm.dw : vx;
  };
  for (let i = 0; i < N; i++) {
    const n = len === 12 ? i : sc[i % len] + 12 * Math.floor(i / len);
    out.push({ x0: toX(i / N), x1: toX((i + 1) / N), name: NOTE_NAMES[(p.root + n) % 12], on: i === on });
  }
  return out;
}

const filmMode = new URLSearchParams(location.search).has('film');
function tick(now) {
  requestAnimationFrame(tick);
  frame(now);
}

// ---- the hands of one picture: they play at once, whether the page is drawn or not (behind the DAW it is not)
let camSince = 0, rateAt = 0, slowSince = 0, slowSaid = false, darkSince = 0, darkSaid = false, drawnAt = 0, struck = false;
function play(hands, aspect, now) {
  const frame = { hands: hands.map((h) => h.f) };
  const events = mapper.update(frame, now);
  const [a] = mapper.pick(frame);
  for (const h of hands) h.main = h.f === a;
  lastHands = hands;
  lastFrameAt = now;
  link.send(hands, now, aspect, !!mapper.p.freezeBtn);
  sendAll(events);
}
function sendAll(events) {
  for (const ev of events) midi.send(toBytes(ev, mapper.p.channel));
  if (events.some((e) => e.type === 'on')) struck = true;
}
tracker.onHands = (m) => {
  if (mode !== 'cam') return;
  const now = performance.now();
  camAspect = m.aspect;
  play(m.hands, m.aspect, now);
  if (su && su.step === 2) spaceHand(m.hands[0]?.f, now);
  if (now - rateAt > 500) {
    rateAt = now;
    $('rate').hidden = false;
    $('rate').textContent = `${Math.round(m.fps)} FPS · ${Math.max(1, Math.round(m.ms))} MS`;
    const slow = m.fps < 24 && now - camSince > 4000;
    $('rate').classList.toggle('slow', slow);
    slowSince = slow ? slowSince || now : 0;
    if (slow && !slowSaid && now - slowSince > 2500) {
      slowSaid = true;
      toast(m.ms > 30 ? 'Tracking is slow on this computer: close other tabs' + (two ? ', or use ONE HAND (ADVANCED)' : '')
        : 'Your camera sends only ' + Math.round(m.fps) + ' pictures a second: more light on your hand makes it quicker', 7000);
    }
    const dark = m.hands.length > 0 && m.lum >= 0 && m.lum < 32;
    darkSince = dark ? darkSince || now : 0;
    if (dark && !darkSaid && now - darkSince > 3000) {
      darkSaid = true;
      toast('Your hand is very dark. It plays, but a lamp in front of you makes it quicker and more exact.', 7000);
    }
  }
};
let triedAt = -1e9;
tracker.onError = (t) => {
  console.warn('H4ND: the tracker stopped,', t);
  tracker.drop();
  if (mode === 'cam' && performance.now() - triedAt > 30000) {   // (the graphics driver was reset, say: start it anew, once)
    triedAt = performance.now();
    startCamera(camId);
    return;
  }
  setSource('TRACKER STOPPED', 'err');
  toast('The hand tracker stopped (' + t + '). Reload the page.', 9000);
};
// (no picture for a while - the camera stopped: the clock goes on, a lost hand lets go of its notes)
setInterval(() => { if (mode === 'cam' && performance.now() - lastFrameAt > 100) sendAll(mapper.update(null, performance.now())); }, 100);

// ---- the show
function frame(now) {
  const cm = coverMap();
  drawnAt = now;
  if (mode === 'demo') {
    const raw = demoHands(now - demoStart, cm.aspect).map((h) => ({ ...h, world: null, score: 1 }));
    const s = ((now - demoStart) / 1000) % DEMO_LENGTH;
    let ch = CHAPTERS[0][1];
    for (const [t, name] of CHAPTERS) if (s >= t) ch = name;
    $('demoLine').textContent = (filmMode ? '' : 'DEMO · ') + ch.toUpperCase();
    play(demoTracks.update(raw, cm.aspect, now), cm.aspect, now);
  } else if (now - lastFrameAt > 300) lastHands = [];
  if (struck) { vis.note(true); struck = false; }
  const frozen = mapper.frozen;
  if (frozen !== wasFrozen) {
    wasFrozen = frozen;
    vis.freeze(frozen, lastHands.filter((h) => h.main).map((h) => ({ pts: h.pts.map(cm.map) })));
  }

  vis.draw({
    hands: lastHands.map((h) => ({ ...h, pts: h.pts.map(cm.map) })),
    video: mode === 'cam' ? video : null,
    frozen,
    chord: mapper.chordName,
    notes: mapper.notes.map(noteName),
    cc: mapper.values,
    ccNames: { h: ccName(mapper.p.hCC), d: ccName(mapper.p.dCC) },
    rails: mode === 'off' ? [] : rails(cm),
  }, now);
  readouts(frozen);
}

// the page closes: notes off on the port
window.addEventListener('pagehide', () => {
  for (const ev of mapper.allOff()) midi.send(toBytes(ev, mapper.p.channel));
});

// for the tests and the film: ?demo starts the demo at once, ?stage hides the bars
if (q.has('demo') || filmMode) startDemo();
// (from the plugin's OPEN H4ND: ?to=fx or ?to=link says where the hand goes)
if (HOW[q.get('to')]) toWhat = q.get('to');
if (q.has('stage')) document.body.classList.add('stage');
// ?film: the clock is the caller's - h4nd.film(ms) draws the picture at ms into the demo (for the homepage's film)
if (filmMode) {
  demoStart = 0;
  $('intro').hidden = true;
  link.stop();
}
if (!filmMode) requestAnimationFrame(tick);
window.h4nd = { tracker, get hands() { return lastHands; }, get drawnAt() { return drawnAt; }, mapper, vis, link, midi, startDemo, stage, film: (ms) => frame(ms) };
