// H4ND - what a hand shows, from its 21 points (MediaPipe's hand landmarks).
//
// The points come in the camera's picture (0..1, x to the right of the picture). H4ND shows the picture mirrored, like
// a mirror, so x is turned round here: x 1 = to the player's right. MediaPipe names the hands as if the picture were
// mirrored already; from a plain webcam its "Left" is the player's right hand (swap: the app's L/R switch).

const WRIST = 0;
const TIPS = [4, 8, 12, 16, 20];
const PIPS = [3, 6, 10, 14, 18];
const MCPS = [2, 5, 9, 13, 17];

const clamp01 = (v) => (v < 0 ? 0 : v > 1 ? 1 : v);
export const X0 = 0.12, XW = 0.76, Y0 = 0.88, YH = 0.62;

// calibration: how big the palm looks far away and near (as a share of the picture's height). CALIBRATE sets them.
export const calib = { far: 0.1, near: 0.32 };

// pts: 21 {x, y} already mirrored (x 1 = right), aspect: the picture's width / height
export function handFeatures(pts, aspect, side) {
  const P = pts.map((p) => ({ x: p.x * aspect, y: p.y }));   // (distances in units of the picture's height)
  const d = (a, b) => Math.hypot(P[a].x - P[b].x, P[a].y - P[b].y);
  const dp = (a, c) => Math.hypot(P[a].x - c.x, P[a].y - c.y);
  const palmIdx = [0, 5, 9, 13, 17];
  const C = { x: 0, y: 0 };
  for (const i of palmIdx) { C.x += P[i].x / 5; C.y += P[i].y / 5; }
  const S = Math.max(1e-4, (d(WRIST, 9) + d(5, 17) * 1.35) / 2);   // the palm's size

  // the fingers that are stretched out
  const ext = [false, false, false, false, false];
  for (let f = 1; f < 5; f++) ext[f] = d(TIPS[f], WRIST) > d(PIPS[f], WRIST) * 1.12 && dp(TIPS[f], C) > S * 1.05;
  ext[0] = d(4, 5) > S * 0.62 && d(4, 17) > d(3, 17) * 1.02 && d(4, 9) > S * 0.85;
  const fingers = ext.reduce((n, e) => n + (e ? 1 : 0), 0);

  // the fist: the four fingers' tips curled in to the palm
  // (half the average, half the least curled one: one finger still out is no fist)
  let curl = 0, least = 1;
  for (let f = 1; f < 5; f++) {
    const c = clamp01((1.5 - dp(TIPS[f], C) / S) / 0.75);
    curl += c / 4;
    least = Math.min(least, c);
  }
  const fist = 0.5 * curl + 0.5 * least;

  // how far the fingers are spread (index to pinky), for the pictures
  const v1 = { x: P[8].x - P[5].x, y: P[8].y - P[5].y }, v2 = { x: P[20].x - P[17].x, y: P[20].y - P[17].y };
  const ang = Math.acos(Math.max(-1, Math.min(1, (v1.x * v2.x + v1.y * v2.y) / (Math.hypot(v1.x, v1.y) * Math.hypot(v2.x, v2.y) + 1e-6))));
  const spread = clamp01(ang / 1.1);

  const cx = C.x / aspect;
  return {
    side,
    // the edges of the picture are where tracking gets lost (and the fingers stick out above the palm): the palm's
    // centre from 12 to 88 % of the width, and from 88 % down to 26 % of the height, is the whole range
    x: clamp01((cx - X0) / XW),
    y: clamp01((Y0 - C.y) / YH),
    dist: clamp01((S - calib.far) / Math.max(0.01, calib.near - calib.far)),
    fist,
    fingers,
    ext,
    spread,
    size: S,
    cx, cy: C.y,
  };
}

// a light smoothing of the points (they jitter a little from frame to frame), per hand
export class PointSmoother {
  constructor() { this.prev = new Map(); }
  apply(key, pts, k = 0.55) {
    const prev = this.prev.get(key);
    let out = pts;
    if (prev && prev.length === pts.length) {
      // fast moves follow at once, small jitter is calmed
      const move = Math.hypot(pts[0].x - prev[0].x, pts[0].y - prev[0].y);
      const a = move > 0.03 ? 0.9 : k;
      out = pts.map((p, i) => ({ x: prev[i].x + (p.x - prev[i].x) * a, y: prev[i].y + (p.y - prev[i].y) * a, z: p.z || 0 }));
    }
    this.prev.set(key, out);
    return out;
  }
  forget(keep) { for (const k of [...this.prev.keys()]) if (!keep.includes(k)) this.prev.delete(k); }
}
