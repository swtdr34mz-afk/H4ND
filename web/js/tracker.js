// H4ND - the hand tracker: Google's MediaPipe hand landmarker, in the browser, on the graphics chip where it can.
// The picture never leaves the computer. Its files come with the page (vendor/, put there when the page is built);
// if they are missing (a copy of the page run from disk), from the jsDelivr CDN and Google's model storage.

import { HandTracks, calib } from './features.js';
import { Eye } from './view.js';

const MP_VERSION = '0.10.14';
const LOCAL = new URL('../vendor/', import.meta.url).href;
const CDN = `https://cdn.jsdelivr.net/npm/@mediapipe/tasks-vision@${MP_VERSION}`;
const MODEL_CDN = 'https://storage.googleapis.com/mediapipe-models/hand_landmarker/hand_landmarker/float16/1/hand_landmarker.task';

async function exists(url) {
  try {
    const r = await fetch(url, { method: 'HEAD' });
    return r.ok;
  } catch {
    return false;
  }
}

// (the borders 0.5: at 0.6 a quick hand was dropped again and again and had to be found anew)
export const landmarkerOptions = (model, delegate, numHands, canvas) => ({
  baseOptions: { modelAssetPath: model, delegate },
  runningMode: 'VIDEO',
  numHands,
  minHandDetectionConfidence: 0.5,
  minHandPresenceConfidence: 0.5,
  minTrackingConfidence: 0.5,
  ...(canvas ? { canvas } : {}),
});

// MediaPipe's answer as H4ND's hands: [{ pts (mirrored: x 1 = the player's right), world, side 'L' | 'R', score }]
// (it names the hands for a mirrored picture: a plain webcam's "Left" is the player's right)
export function toHands(r, swap) {
  const out = (r.landmarks || []).map((lm, i) => {
    const cat = r.handednesses?.[i]?.[0] || r.handedness?.[i]?.[0];
    const right = (cat && cat.categoryName === 'Left') !== !!swap;
    const w = r.worldLandmarks?.[i];
    return { pts: lm.map((p) => ({ x: 1 - p.x, y: p.y, z: p.z })), world: w ? w.map((p) => ({ x: -p.x, y: p.y, z: p.z })) : null, side: right ? 'R' : 'L', score: cat ? cat.score : 1 };
  });
  if (out.length === 2 && out[0].side === out[1].side) {   // two named the same: the one further right is the right one
    const [a, b] = out[0].pts[0].x > out[1].pts[0].x ? out : [out[1], out[0]];
    a.side = 'R';
    b.side = 'L';
  }
  return out;
}

// where the tracker's files are: next to the page, or on the CDN
export async function where() {
  const local = await exists(LOCAL + 'tasks-vision/vision_bundle.mjs');
  return { base: local ? LOCAL + 'tasks-vision' : CDN, model: local && (await exists(LOCAL + 'hand_landmarker.task')) ? LOCAL + 'hand_landmarker.task' : MODEL_CDN };
}

// The tracker. On its own thread where the browser can hand it the camera's pictures (Chrome, Edge); else on the page,
// picture by picture from the <video> (then it stops while the window is covered: this.thread says which).
// onHands({ hands, aspect, at, ms, fps }) for every picture of the camera.
export class Tracker {
  constructor() {
    this.onHands = () => {};
    this.onError = () => {};
    this.delegate = '';
    this.thread = false;
    this.worker = null;
    this.landmarker = null;
    this.hands = 1;
    this.swap = false;
    this.run = 0;
  }

  static canThread() { return typeof MediaStreamTrackProcessor !== 'undefined' && typeof OffscreenCanvas !== 'undefined' && typeof Worker !== 'undefined'; }

  set(o) {
    if (o.hands) this.hands = o.hands;
    if ('swap' in o) this.swap = o.swap;
    if (o.calib) Object.assign(calib, o.calib);
    if (this.worker) this.worker.postMessage({ type: 'set', hands: this.hands, swap: this.swap, calib: { ...calib } });
    else if (this.landmarker && o.hands) this.landmarker.setOptions({ numHands: this.hands });
  }

  async start(track, video, onStatus = () => {}, { cpu = false } = {}) {
    if (Tracker.canThread()) {
      try {
        return await this.startThread(track, onStatus, cpu);
      } catch (e) {
        console.warn('H4ND: tracking on the page,', e);
        this.worker?.terminate();
        this.worker = null;
      }
    }
    return this.startPage(video, onStatus, cpu);
  }

  async startThread(track, onStatus, cpu) {
    const { readable } = new MediaStreamTrackProcessor({ track, maxBufferSize: 1 });   // (1: always the newest picture)
    if (this.worker) {
      this.worker.postMessage({ type: 'stream', readable }, [readable]);
      return this;
    }
    onStatus('Loading the hand tracker…');
    const at = await where();
    const w = new Worker(new URL('./track-worker.js', import.meta.url));
    this.worker = w;
    await new Promise((ok, no) => {
      let up = false;
      w.onerror = (e) => (up ? this.onError(e.message) : no(new Error(e.message || 'worker')));
      w.onmessage = ({ data: m }) => {
        if (m.type === 'hands') this.onHands(m);
        else if (m.type === 'ready') { up = true; this.delegate = m.delegate; ok(); }
        else if (m.type === 'error') up ? this.onError(m.text) : no(new Error(m.text));
      };
      w.postMessage({ type: 'start', readable, ...at, cpu, hands: this.hands, swap: this.swap, calib: { ...calib } }, [readable]);
    });
    this.thread = true;
    return this;
  }

  async startPage(video, onStatus, cpu) {
    if (!this.landmarker) {
      onStatus('Loading the hand tracker…');
      const at = await where();
      const mp = await import(/* @vite-ignore */ at.base + '/vision_bundle.mjs');
      const files = await mp.FilesetResolver.forVisionTasks(at.base + '/wasm');
      const make = (d) => mp.HandLandmarker.createFromOptions(files, landmarkerOptions(at.model, d, this.hands));
      try {
        if (cpu) throw 0;
        this.landmarker = await make('GPU');
        this.delegate = 'GPU';
      } catch {
        this.landmarker = await make('CPU');
        this.delegate = 'CPU';
      }
    }
    this.thread = false;
    const me = ++this.run, tracks = new HandTracks(), eye = new Eye();
    let last = -1, lastAt = 0, fps = 0;
    const step = () => {
      if (me !== this.run) return;
      if (video.readyState >= 2 && video.currentTime !== last && video.videoWidth) {
        last = video.currentTime;
        const at = performance.now(), w = video.videoWidth, h = video.videoHeight, aspect = w / h;
        const seen = eye.look(video, w, h, at, (c) => this.landmarker.detectForVideo(c, at), this.hands > 1);
        const gap = at - lastAt;
        lastAt = at;
        if (gap > 0 && gap < 500) fps = fps ? fps * 0.92 + 0.08 * (1000 / gap) : 1000 / gap;
        if (!seen.away) {
          const hands = tracks.update(toHands(seen, this.swap), aspect, at);
          this.onHands({ hands, aspect, at: performance.timeOrigin + at, ms: performance.now() - at, fps, lum: eye.view.lum });
        }
      }
      requestAnimationFrame(step);
    };
    step();
    return this;
  }

  stop() { this.run++; }
  // the thread is broken: a new one with the next start
  drop() { this.worker?.terminate(); this.worker = null; this.landmarker = null; }
}
