// H4ND - the hand tracker: Google's MediaPipe hand landmarker, in the browser, on the graphics chip where it can.
// The picture never leaves the computer. Its files come with the page (vendor/, put there when the page is built);
// if they are missing (a copy of the page run from disk), from the jsDelivr CDN and Google's model storage.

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

export class Tracker {
  constructor() {
    this.landmarker = null;
    this.lastTime = -1;
  }

  // onStatus(text): what it is doing (it loads ~10 MB the first time)
  async load(onStatus = () => {}) {
    const local = await exists(LOCAL + 'tasks-vision/vision_bundle.mjs');
    const base = local ? LOCAL + 'tasks-vision' : CDN;
    onStatus('Loading the hand tracker…');
    const mp = await import(/* @vite-ignore */ base + '/vision_bundle.mjs');
    const files = await mp.FilesetResolver.forVisionTasks(base + '/wasm');
    const model = local && (await exists(LOCAL + 'hand_landmarker.task')) ? LOCAL + 'hand_landmarker.task' : MODEL_CDN;
    const options = (delegate) => ({
      baseOptions: { modelAssetPath: model, delegate },
      runningMode: 'VIDEO',
      numHands: 2,
      minHandDetectionConfidence: 0.6,
      minHandPresenceConfidence: 0.6,
      minTrackingConfidence: 0.6,
    });
    try {
      this.landmarker = await mp.HandLandmarker.createFromOptions(files, options('GPU'));
      this.delegate = 'GPU';
    } catch {
      onStatus('No graphics chip for it: tracking on the processor…');
      this.landmarker = await mp.HandLandmarker.createFromOptions(files, options('CPU'));
      this.delegate = 'CPU';
    }
    return this;
  }

  // the hands in the video's current picture: [{ pts (mirrored: x 1 = the player's right), side 'L' | 'R', score }]
  detect(video, now, swap = false) {
    if (!this.landmarker || video.readyState < 2) return null;
    if (now <= this.lastTime) now = this.lastTime + 1;
    this.lastTime = now;
    const r = this.landmarker.detectForVideo(video, now);
    const out = [];
    (r.landmarks || []).forEach((lm, i) => {
      const cat = r.handednesses?.[i]?.[0] || r.handedness?.[i]?.[0];
      // (MediaPipe names the hands for a mirrored picture: a plain webcam's "Left" is the player's right)
      let side = cat && cat.categoryName === 'Left' ? 'R' : 'L';
      if (swap) side = side === 'R' ? 'L' : 'R';
      const w = r.worldLandmarks?.[i];
      out.push({ pts: lm.map((p) => ({ x: 1 - p.x, y: p.y, z: p.z })), world: w ? w.map((p) => ({ x: -p.x, y: p.y, z: p.z })) : null, side, score: cat ? cat.score : 1 });
    });
    // two hands named the same: the one further right is the right one
    if (out.length === 2 && out[0].side === out[1].side) {
      const [a, b] = out[0].pts[0].x > out[1].pts[0].x ? [out[0], out[1]] : [out[1], out[0]];
      a.side = 'R';
      b.side = 'L';
    }
    return out;
  }
}
