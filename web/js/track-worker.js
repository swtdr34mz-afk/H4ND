// H4ND - the tracking on its own thread. The camera's pictures come here straight from the browser (a stream, not the
// page's <video>), so the tracking neither waits for the show's drawing nor stops when another window (the DAW) covers
// the browser: a covered page draws nothing any more, but its threads and messages go on.
// A classic worker on purpose: MediaPipe loads its engine with importScripts, which module workers do not have.
//
// in:  { type: 'start', readable, base, model, hands } · { type: 'stream', readable } · { type: 'set', calib, swap, hands }
// out: { type: 'ready', delegate } · { type: 'hands', hands, aspect, at, ms, fps } · { type: 'error', text }
/* global self */
let lib = null, landmarker = null, tracks = null, reader = null, run = 0, last = -1;
let eye = null, clock = null;
let swap = false, fps = 0, lastAt = 0, wantHands = 1, haveHands = 0;

async function engine(m) {
  const [mp, feat, conv, view] = await Promise.all([import(m.base + '/vision_bundle.mjs'), import('./features.js'), import('./tracker.js'), import('./view.js')]);
  lib = { feat, conv, view };
  eye = new view.Eye();
  tracks = new feat.HandTracks();
  const files = await mp.FilesetResolver.forVisionTasks(m.base + '/wasm');
  const make = (delegate) => mp.HandLandmarker.createFromOptions(files, conv.landmarkerOptions(m.model, delegate, wantHands, new OffscreenCanvas(1, 1)));
  let delegate = 'GPU';
  try {
    if (m.cpu) throw 0;
    landmarker = await make('GPU');
  } catch {
    delegate = 'CPU';
    landmarker = await make('CPU');
  }
  haveHands = wantHands;
  return delegate;
}

async function pump(readable, delegate = '') {
  const me = ++run;
  if (reader) try { await reader.cancel(); } catch {}
  reader = readable.getReader();
  tracks.reset();
  eye.reset();
  clock = new lib.view.CamClock();
  lastAt = 0;
  const mine = reader;
  for (;;) {
    let r;
    try { r = await mine.read(); } catch { break; }
    if (r.done || me !== run) { r.value?.close?.(); break; }
    const pic = r.value;
    const came = performance.now(), at = clock.at(pic.timestamp, came);
    try {
      if (haveHands !== wantHands) {
        haveHands = wantHands;
        eye.reset();
        await landmarker.setOptions({ numHands: wantHands });
      }
      const w = pic.displayWidth, h = pic.displayHeight;
      const t = Math.max(last + 1, Math.round(at));
      last = t;
      const seen = eye.look(pic, w, h, at, (c) => landmarker.detectForVideo(c, t), haveHands > 1);
      // (ready only now: the first picture shows whether this computer's graphics really work on a thread)
      if (delegate) { self.postMessage({ type: 'ready', delegate }); delegate = ''; }
      const gap = at - lastAt;
      lastAt = at;
      if (gap > 0 && gap < 500) fps = fps ? fps * 0.92 + 0.08 * (1000 / gap) : 1000 / gap;
      if (seen.away) continue;   // (a look above a resting hand: this picture says nothing)
      const raw = lib.conv.toHands(seen, swap);
      const hands = tracks.update(raw, w / h, at);
      self.postMessage({ type: 'hands', hands, aspect: w / h, at: performance.timeOrigin + at, ms: performance.now() - came, fps, lum: eye.view.lum });
    } catch (e) {
      self.postMessage({ type: 'error', text: String((e && e.message) || e) });
      break;
    } finally {
      pic.close();
    }
  }
}

self.onmessage = async (ev) => {
  const m = ev.data;
  if (m.calib && lib) Object.assign(lib.feat.calib, m.calib);
  if ('swap' in m) swap = !!m.swap;
  if (m.hands) wantHands = m.hands;
  if (m.type === 'start') {
    try {
      const delegate = await engine(m);
      Object.assign(lib.feat.calib, m.calib || {});
      pump(m.readable, delegate);
    } catch (e) {
      self.postMessage({ type: 'error', text: String((e && e.message) || e) });
    }
  } else if (m.type === 'stream') pump(m.readable);
};
