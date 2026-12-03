// H4ND (SWTD AUDIO) - the app: the camera (or the demo hand), the tracker, the mapper for the MIDI port here, the
// link to the H4ND LINK plugins, the show and the bars around it.
import { Mapper, DEFAULTS, SCALES, NOTE_NAMES, noteName, HANDS, FREEZE_MODES, VEL_MODES, cleanParams, toBytes } from './mapper.js';
import { handFeatures, calib, EuroSmoother, FingerVote, X0, XW } from './features.js';
import { demoHands, CHAPTERS, DEMO_LENGTH } from './demo.js';
import { Visuals } from './visuals.js';
import { Link } from './link.js';
import { Midi } from './midi.js';
import { Tracker } from './tracker.js';

const $ = (id) => document.getElementById(id);
const CC_NAMES = {
  0: 'BANK', 1: 'MOD', 2: 'BREATH', 4: 'FOOT', 5: 'GLIDE', 7: 'VOLUME', 8: 'BALANCE', 10: 'PAN', 11: 'EXPRESSION',
  64: 'SUSTAIN', 65: 'PORTAMENTO', 71: 'RESONANCE', 72: 'RELEASE', 73: 'ATTACK', 74: 'CUTOFF', 75: 'DECAY',
  76: 'VIB RATE', 77: 'VIB DEPTH', 91: 'REVERB', 93: 'CHORUS', 94: 'DETUNE', 95: 'PHASER',
};
export const ccName = (n) => CC_NAMES[n] || 'CC';

// ---------------------------------------------------------------- settings (kept in this browser)
const KEY = 'h4nd.v1';
const store = (() => {
  try { return JSON.parse(localStorage.getItem(KEY) || '{}') || {}; } catch { return {}; }
})();
const save = () => {
  try {
    localStorage.setItem(KEY, JSON.stringify({ params: mapper.p, midiOut: midi.outId, camMode: vis.camMode, calib, swap, camId }));
  } catch {}
};
if (store.calib && store.calib.near > store.calib.far) Object.assign(calib, store.calib);
let swap = !!store.swap;
let camId = store.camId || '';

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
const smoother = new EuroSmoother();
const votes = new FingerVote();
let mainAt = null;   // where the playing hand's wrist was: with two hands, it stays the playing one

let mode = 'off';          // 'off' | 'cam' | 'demo'
let demoStart = 0;
let lastVideoTime = -1;
let lastHands = [];
let lastFrameAt = 0;
let wasFrozen = false;
let stream = null;

// ---------------------------------------------------------------- start
$('startCam').onclick = () => startCamera();
$('startDemo').onclick = () => startDemo();

async function startCamera(deviceId) {
  $('introErr').hidden = true;
  try {
    if (!navigator.mediaDevices?.getUserMedia) throw new Error('This browser gives no camera to web pages. Try Chrome or Edge.');
    stopStream();
    setSource('LOADING…', 'cy');
    stream = await navigator.mediaDevices.getUserMedia({
      video: { deviceId: deviceId ? { exact: deviceId } : undefined, width: { ideal: 1280 }, height: { ideal: 720 }, frameRate: { ideal: 60 }, facingMode: 'user' },
      audio: false,
    });
    video.srcObject = stream;
    await video.play();
    camId = stream.getVideoTracks()[0]?.getSettings().deviceId || deviceId || '';
    await listCameras();
    if (!tracker.landmarker) await tracker.load((t) => toast(t, 4000));
    mode = 'cam';
    lastVideoTime = -1;
    begin();
    toast(tracker.delegate === 'GPU' ? 'Show your hand' : 'Show your hand (tracking on the processor: it may be slower)', 2600);
  } catch (e) {
    const msg = e && e.name === 'NotAllowedError' ? 'The camera was not allowed. Allow it in the address bar (the camera icon) and try again.'
      : e && e.name === 'NotFoundError' ? 'No camera found. TRY THE DEMO works without one.'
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
  demoStart = performance.now();
  begin();
}

function begin() {
  $('intro').classList.add('gone');
  setTimeout(() => { $('intro').hidden = true; }, 600);
  setSource(mode === 'cam' ? 'CAMERA' : 'DEMO', mode === 'cam' ? 'ok' : 'cy');
  $('demoLine').hidden = mode !== 'demo';
  $('camSel').hidden = mode !== 'cam';
  link.start();
  midi.open().then(fillMidi);
  mapper.reset();
  save();
}

function stopStream() {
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
}
$('midiSel').onchange = (e) => {
  for (const ev of mapper.allOff()) midi.send(toBytes(ev, mapper.p.channel));
  midi.panic(mapper.p.channel);
  midi.outId = e.target.value;
  fillMidi();
  save();
};

// ---------------------------------------------------------------- the link to the plugins
link.onChange = () => {
  const n = link.linked.length;
  $('linkText').textContent = n ? `LINK: ${n} PLUGIN${n > 1 ? 'S' : ''}` : 'LINK: NONE';
  $('linkLamp').className = 'lamp ' + (n ? 'ok' : '');
  const list = $('linkList');
  list.innerHTML = n ? '' : '<p class="note dim">No H4ND LINK found yet. Open a project with H4ND LINK in your DAW: it shows up here by itself.</p>';
  for (const s of link.linked) {
    const d = document.createElement('div');
    d.className = 'lnk';
    const info = s.info || {};
    d.innerHTML = `<i class="lamp ok"></i><span></span><small></small>`;
    d.querySelector('span').textContent = `LINK ${s.port - 47860}` + (info.track ? ` · ${info.track}` : '');
    d.querySelector('small').textContent = info.summary || '';
    list.appendChild(d);
  }
};
link.onChange();
$('linkChip').onclick = () => toggleDrawer('links');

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
  for (const d of ['map', 'links']) if (d !== id) $(d).hidden = true;
  $(id).hidden = !$(id).hidden;
  $('mapBtn').classList.toggle('on', !$('map').hidden);
  $('linkChip').classList.toggle('on', !$('links').hidden);
}
document.querySelectorAll('[data-close]').forEach((b) => {
  b.onclick = () => {
    $(b.dataset.close).hidden = true;
    $('mapBtn').classList.toggle('on', !$('map').hidden);
    $('linkChip').classList.toggle('on', !$('links').hidden);
  };
});

// ---------------------------------------------------------------- the readouts
function updateNames() {
  const p = mapper.p;
  $('cHname').textContent = `${ccName(p.hCC)} · CC ${p.hCC}`;
  $('cDname').textContent = `${ccName(p.dCC)} · CC ${p.dCC}`;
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
$('calBtn').onclick = () => { $('cal').hidden = false; $('swapLR').checked = swap; };
$('calFar').onclick = () => {
  const m = lastHands.find((h) => h.main);
  if (!m) return toast('No hand in the picture', 1500);
  calib.far = m.f.size;
  if (calib.near < calib.far + 0.03) calib.near = calib.far + 0.12;
  save();
  toast('FAR set', 1200);
};
$('calNear').onclick = () => {
  const m = lastHands.find((h) => h.main);
  if (!m) return toast('No hand in the picture', 1500);
  calib.near = Math.max(m.f.size, calib.far + 0.03);
  save();
  toast('NEAR set', 1200);
};
$('calReset').onclick = () => { calib.far = 0.1; calib.near = 0.32; save(); };
$('swapLR').onchange = (e) => { swap = e.target.checked; save(); };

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
  else if (k === 'm') toggleDrawer('map');
  else if (k === 'escape') {
    if (document.body.classList.contains('stage')) stage(false);
    for (const id of ['map', 'links', 'cal', 'help']) $(id).hidden = true;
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

function frame(now) {
  const cm = coverMap();
  let raw = null;
  if (mode === 'cam') {
    if (video.currentTime !== lastVideoTime) {
      lastVideoTime = video.currentTime;
      raw = tracker.detect(video, now, swap);
    }
  } else if (mode === 'demo') {
    raw = demoHands(now - demoStart, cm.aspect);
    const s = ((now - demoStart) / 1000) % DEMO_LENGTH;
    let ch = CHAPTERS[0][1];
    for (const [t, name] of CHAPTERS) if (s >= t) ch = name;
    $('demoLine').textContent = (filmMode ? '' : 'DEMO · ') + ch.toUpperCase();
  }

  let events = [];
  if (raw) {
    smoother.forget(raw.map((h) => h.side));
    votes.forget(raw.map((h) => h.side));
    // two hands: the one nearest to where the playing hand was stays first (MediaPipe's order can swap)
    if (raw.length === 2 && mainAt) {
      const dd = (h) => Math.hypot(h.pts[0].x - mainAt.x, h.pts[0].y - mainAt.y);
      if (dd(raw[1]) < dd(raw[0])) raw.reverse();
    }
    const hands = raw.map((h) => {
      const pts = mode === 'cam' ? smoother.apply(h.side, h.pts, now) : h.pts;
      const f = handFeatures(pts, cm.aspect, h.side, h.world || null);
      if (mode === 'cam') f.fingers = votes.apply(h.side, f.fingers, now);
      return { pts, side: h.side, f };
    });
    const frame = { hands: hands.map((h) => h.f) };
    events = mapper.update(frame, now);
    const [a] = mapper.pick(frame);
    for (const h of hands) { h.main = h.f === a; if (h.main) mainAt = { x: h.pts[0].x, y: h.pts[0].y }; }
    lastHands = hands;
    lastFrameAt = now;
    link.send(hands, now, cm.aspect);
  } else {
    events = mapper.update(null, now);
    if (now - lastFrameAt > 300) lastHands = [];
  }
  for (const ev of events) midi.send(toBytes(ev, mapper.p.channel));
  if (events.some((e) => e.type === 'on')) vis.note(true);
  const frozen = mapper.frozen;
  if (frozen !== wasFrozen) {
    wasFrozen = frozen;
    vis.freeze(frozen, lastHands.filter((h) => h.main).map((h) => ({ pts: h.pts.map(cm.map) })));
  }

  // calibration's live value
  if (!$('cal').hidden) {
    const m = lastHands.find((h) => h.main);
    $('calNow').textContent = m ? `palm: ${(m.f.size * 100).toFixed(1)}  ·  distance ${(m.f.dist * 100).toFixed(0)} %` : 'palm: no hand';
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
if (!filmMode) requestAnimationFrame(tick);

// the page closes: notes off on the port
window.addEventListener('pagehide', () => {
  for (const ev of mapper.allOff()) midi.send(toBytes(ev, mapper.p.channel));
});

// for the tests and the film: ?demo starts the demo at once, ?stage hides the bars
const q = new URLSearchParams(location.search);
if (q.has('demo') || filmMode) startDemo();
if (q.has('stage')) document.body.classList.add('stage');
// ?film: the clock is the caller's - h4nd.film(ms) draws the picture at ms into the demo (for the homepage's film)
if (filmMode) {
  demoStart = 0;
  $('intro').hidden = true;
  link.stop();
}
window.h4nd = { mapper, vis, link, midi, startDemo, stage, film: (ms) => frame(ms) };
