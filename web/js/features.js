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
// world: MediaPipe's 21 points in 3D (metres, round the hand), when there are: the fingers are judged by how their
// joints bend, which does not change when the hand turns, tilts or comes nearer (the picture's distances do)
export function handFeatures(pts, aspect, side, world = null) {
  const P = pts.map((p) => ({ x: p.x * aspect, y: p.y }));   // (distances in units of the picture's height)
  const d = (a, b) => Math.hypot(P[a].x - P[b].x, P[a].y - P[b].y);
  const dp = (a, c) => Math.hypot(P[a].x - c.x, P[a].y - c.y);
  const palmIdx = [0, 5, 9, 13, 17];
  const C = { x: 0, y: 0 };
  for (const i of palmIdx) { C.x += P[i].x / 5; C.y += P[i].y / 5; }
  const S = Math.max(1e-4, (d(WRIST, 9) + d(5, 17) * 1.35) / 2);   // the palm's size

  let ext, fist;
  if (world && world.length === 21) ({ ext, fist } = bends(world));
  else {
    // (no 3D points: the demo, the tests) from the picture: tips far from the wrist and the palm
    ext = [false, false, false, false, false];
    for (let f = 1; f < 5; f++) ext[f] = d(TIPS[f], WRIST) > d(PIPS[f], WRIST) * 1.12 && dp(TIPS[f], C) > S * 1.05;
    ext[0] = d(4, 5) > S * 0.62 && d(4, 17) > d(3, 17) * 1.02 && d(4, 9) > S * 0.85;
    // the fist: the four tips curled in to the palm (half the average, half the least curled one)
    let curl = 0, least = 1;
    for (let f = 1; f < 5; f++) {
      const c = clamp01((1.5 - dp(TIPS[f], C) / S) / 0.75);
      curl += c / 4;
      least = Math.min(least, c);
    }
    fist = 0.5 * curl + 0.5 * least;
  }
  const fingers = ext.reduce((n, e) => n + (e ? 1 : 0), 0);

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

// ---- the fingers from the bends of their joints (3D)
const CHAINS = [[1, 2, 3, 4], [5, 6, 7, 8], [9, 10, 11, 12], [13, 14, 15, 16], [17, 18, 19, 20]];
const sub = (a, b) => ({ x: a.x - b.x, y: a.y - b.y, z: (a.z || 0) - (b.z || 0) });
const len3 = (v) => Math.hypot(v.x, v.y, v.z);
function angle(a, b) {   // degrees between two directions
  const c = (a.x * b.x + a.y * b.y + a.z * b.z) / (len3(a) * len3(b) + 1e-9);
  return (Math.acos(Math.max(-1, Math.min(1, c))) * 180) / Math.PI;
}
export function bends(W) {
  const ext = [false, false, false, false, false];
  let curl = 0, least = 1;
  const palm = len3(sub(W[9], W[0])) || 0.08;
  for (let f = 0; f < 5; f++) {
    const [m, p, dd, t] = CHAINS[f];
    const base = sub(W[m], W[0]);
    const a0 = angle(base, sub(W[p], W[m]));          // knuckle
    const a1 = angle(sub(W[p], W[m]), sub(W[dd], W[p]));
    const a2 = angle(sub(W[dd], W[p]), sub(W[t], W[dd]));
    if (f === 0) {
      // the thumb: straight, and its tip away from the side of the hand (a thumb along the index is not out)
      ext[0] = a1 + a2 < 55 && len3(sub(W[4], W[5])) > palm * 0.55 && len3(sub(W[4], W[9])) > len3(sub(W[3], W[9]));
    } else {
      const bend = a0 + a1 + a2;
      ext[f] = a1 + a2 < 60 && a0 < 65;
      const c = clamp01((bend - 60) / 130);   // a real fist bends a finger 220-260 degrees in all
      curl += c / 4;
      least = Math.min(least, c);
    }
  }
  return { ext, fist: 0.5 * curl + 0.5 * least };
}

// ---- the finger count, by a vote over the last moments: a finger read wrong in a frame or two (a fast move, the
// hand turning) changes nothing; a new count wins when it held most of the last VOTE_MS
export const VOTE_MS = 140;
export class FingerVote {
  constructor() { this.h = new Map(); }
  apply(key, count, t) {
    let s = this.h.get(key);
    if (!s) this.h.set(key, (s = { list: [], stable: count }));
    s.list.push([t, count]);
    while (s.list.length > 1 && t - s.list[0][0] > VOTE_MS) s.list.shift();
    const span = Math.max(1, t - s.list[0][0]);
    const w = [0, 0, 0, 0, 0, 0];
    for (let i = 0; i < s.list.length; i++) {
      const until = i + 1 < s.list.length ? s.list[i + 1][0] : t + 16;
      w[s.list[i][1]] += Math.max(1, until - s.list[i][0]);
    }
    let best = s.stable;
    for (let c = 0; c <= 5; c++) if (w[c] > w[best]) best = c;
    const total = w.reduce((a, b) => a + b, 0);
    if (best !== s.stable && (w[best] / total >= 0.6 || span < 20)) s.stable = best;
    return s.stable;
  }
  forget(keep) { for (const k of [...this.h.keys()]) if (!keep.includes(k)) this.h.delete(k); }
}

// ---- the One Euro filter (Casiez, Roussel, Vogel): calm when the hand is still, quick when it moves
class Low { constructor() { this.y = null; } run(x, a) { this.y = this.y === null ? x : this.y + a * (x - this.y); return this.y; } }
const alpha = (cut, dt) => 1 / (1 + 1 / (2 * Math.PI * cut * dt));
class Euro {
  constructor(min = 1.4, beta = 9, dcut = 1.2) { this.min = min; this.beta = beta; this.dcut = dcut; this.x = new Low(); this.dx = new Low(); this.prev = null; }
  run(v, dt) {
    const d = this.prev === null ? 0 : (v - this.prev) / dt;
    this.prev = v;
    const ed = this.dx.run(d, alpha(this.dcut, dt));
    return this.x.run(v, alpha(this.min + this.beta * Math.abs(ed), dt));
  }
}
export class EuroSmoother {
  constructor() { this.f = new Map(); this.t = new Map(); }
  apply(key, pts, t) {
    let fs = this.f.get(key);
    if (!fs || fs.length !== pts.length * 3) this.f.set(key, (fs = pts.flatMap(() => [new Euro(), new Euro(), new Euro()])));
    const last = this.t.get(key);
    const dt = Math.max(0.004, Math.min(0.1, last === undefined ? 1 / 60 : (t - last) / 1000));
    this.t.set(key, t);
    return pts.map((p, i) => ({ x: fs[i * 3].run(p.x, dt), y: fs[i * 3 + 1].run(p.y, dt), z: fs[i * 3 + 2].run(p.z || 0, dt) }));
  }
  forget(keep) { for (const k of [...this.f.keys()]) if (!keep.includes(k)) { this.f.delete(k); this.t.delete(k); } }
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
