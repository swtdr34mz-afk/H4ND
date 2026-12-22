// H4ND - what a hand shows, from its 21 points (MediaPipe's hand landmarks).
//
// The points come in the camera's picture (0..1, x to the right of the picture). H4ND shows the picture mirrored, like
// a mirror, so x is turned round here: x 1 = to the player's right. MediaPipe names the hands as if the picture were
// mirrored already; from a plain webcam its "Left" is the player's right hand (swap: the app's L/R switch).

const WRIST = 0;
const TIPS = [4, 8, 12, 16, 20];
const PIPS = [3, 6, 10, 14, 18];

const clamp01 = (v) => (v < 0 ? 0 : v > 1 ? 1 : v);
export const X0 = 0.12, XW = 0.76, Y0 = 0.88, YH = 0.62;

// calibration: how big the palm looks far away and near (as a share of the picture's height). CALIBRATE sets them.
export const calib = { far: 0.1, near: 0.32 };

// the 21 points in 3D when the tracker gives them (metres, round the hand); else the picture's, taken as flat
const H3 = (a, b) => Math.hypot(a.x - b.x, a.y - b.y, (a.z || 0) - (b.z || 0));

// What the shape of a hand says, before any yes or no. Measured on photos of real hands (test/real-hands.json):
//   reach  of a finger: its tip's way to the wrist over its middle joint's. Stretched 1.25 .. 1.45, folded 0.55 .. 1.09
//   thumb: its tip's way to the little finger's knuckle, over the palm's length, 3D and picture averaged. Out 1.1 and
//          more, folded over the palm (a V sign, a pointing finger) 0.4 .. 0.77. The thumb's own joints say nothing:
//          a folded thumb is nearly straight.
export function measure(P, W) {
  const palm3 = H3(W[9], W[0]) || 1e-6, palm2 = Math.hypot(P[9].x - P[0].x, P[9].y - P[0].y) || 1e-6;
  const reach = [];
  for (let f = 1; f < 5; f++) reach.push(H3(W[TIPS[f]], W[0]) / (H3(W[PIPS[f]], W[0]) || 1e-6));
  // (a hand seen from its edge or pointing at the camera has a short palm in the picture: then 3D alone)
  const flat = clamp01((palm2 / (S_OF(P) || 1e-6) - 0.55) / 0.3);
  const t3 = H3(W[4], W[17]) / palm3, t2 = Math.hypot(P[4].x - P[17].x, P[4].y - P[17].y) / palm2;
  return { reach, thumb: t3 + (t2 - t3) * 0.5 * flat };
}
const S_OF = (P) => Math.max(1e-4, (Math.hypot(P[0].x - P[9].x, P[0].y - P[9].y) + Math.hypot(P[5].x - P[17].x, P[5].y - P[17].y) * 1.35) / 2);

// out or folded, with a gap between the two borders so a finger half way does not flicker
export const REACH_ON = 1.22, REACH_OFF = 1.12, THUMB_ON = 1.0, THUMB_OFF = 0.88;
export function stretched(m, was = null) {
  const ext = [m.thumb > (was && was[0] ? THUMB_OFF : THUMB_ON)];
  for (let f = 0; f < 4; f++) ext.push(m.reach[f] > (was && was[f + 1] ? REACH_OFF : REACH_ON));
  return ext;
}
// how much of a fist: the four fingers folded (half the average, half the least folded: one finger out is no fist)
export function fistOf(m) {
  const c = m.reach.map((r) => clamp01((1.15 - r) / 0.2));
  return 0.5 * (c[0] + c[1] + c[2] + c[3]) / 4 + 0.5 * Math.min(...c);
}
// the fingers that count: with the four folded the hand is a fist wherever the thumb is (a thumb lies outside a fist)
export const countOf = (ext) => (ext[1] || ext[2] || ext[3] || ext[4] ? ext.reduce((n, e) => n + (e ? 1 : 0), 0) : 0);

// how near the hand is: the longest way across the palm in the picture. Turning or closing the hand shortens some of
// them, hardly ever all: on the real hands it moves by 3 % where the palm's average moved by 8 to 10 %, so a fist or a
// turned hand leaves the volume alone. (The 3D points do not help here: they shrink with a closed hand, by 15 %.)
export function sizeOf(P) {
  const d = (a, b) => Math.hypot(P[a].x - P[b].x, P[a].y - P[b].y);
  return Math.max(1e-4, Math.max(d(0, 9), d(0, 5), 1.05 * d(0, 17), 1.35 * d(5, 17)) / 1.08);
}
// 0 far .. 1 near, even along the way of the hand (the size grows with 1 / distance)
export const distOf = (S) => clamp01((1 / calib.far - 1 / S) / Math.max(0.05, 1 / calib.far - 1 / calib.near));

export function palmOf(P) {
  const C = { x: 0, y: 0 };
  for (const i of [0, 5, 9, 13, 17]) { C.x += P[i].x / 5; C.y += P[i].y / 5; }
  return C;
}
// the palm's centre and size as what plays. The edges of the picture are where tracking gets lost (and the fingers
// stick out above the palm): 12 to 88 % of the width, and 88 % down to 26 % of the height, are the whole range
export const place = (C, S, aspect) => ({
  x: clamp01((C.x / aspect - X0) / XW), y: clamp01((Y0 - C.y) / YH), dist: distOf(S), size: S, cx: C.x / aspect, cy: C.y,
});

function spreadOf(P) {   // index to pinky, for the pictures
  const v1 = { x: P[8].x - P[5].x, y: P[8].y - P[5].y }, v2 = { x: P[20].x - P[17].x, y: P[20].y - P[17].y };
  return clamp01(Math.acos(Math.max(-1, Math.min(1, (v1.x * v2.x + v1.y * v2.y) / (Math.hypot(v1.x, v1.y) * Math.hypot(v2.x, v2.y) + 1e-6)))) / 1.1);
}

// one picture of one hand, on its own (the tests, the demo). pts: 21 {x, y}, mirrored (x 1 = right); world: 3D or null
export function handFeatures(pts, aspect, side, world = null) {
  const P = pts.map((p) => ({ x: p.x * aspect, y: p.y }));   // (distances in units of the picture's height)
  const m = measure(P, world || P);
  const ext = stretched(m);
  return { side, ...place(palmOf(P), sizeOf(P), aspect), fist: fistOf(m), fingers: countOf(ext), ext, spread: spreadOf(P) };
}

// ---- the One Euro filter (Casiez, Roussel, Vogel): calm when the hand is still, quick when it moves
const alpha = (cut, dt) => 1 / (1 + 1 / (2 * Math.PI * cut * dt));
export class Euro {
  constructor(min, beta, dcut = 1.5) { this.min = min; this.beta = beta; this.dcut = dcut; this.y = null; this.d = 0; }
  run(v, dt) {
    if (this.y === null) return (this.y = v);
    this.d += alpha(this.dcut, dt) * ((v - this.y) / dt - this.d);
    this.y += alpha(this.min + this.beta * Math.abs(this.d), dt) * (v - this.y);
    return this.y;
  }
}

// ---- the hands from picture to picture. A hand is known by WHERE it is, not by its name: the tracker calls the same
// hand left and right now and then, and the order of two hands changes. Its name is a vote over the last half second.
export const KEEP_MS = 300;      // a hand not seen this long is a new one when it comes back
export const SETTLE_MS = 50;     // a finger count held this long counts ...
export const ZERO_MS = 130;      // ... no finger at all: longer, a fist gets there first (it freezes the chord)
const MOVING = 2.5;              // fingers folding or opening faster than this (a second): wait for where they stop
const MOVING_MS = 130;           // ... but not longer than this
export class HandTracks {
  constructor() { this.t = []; this.next = 1; }
  reset() { this.t = []; }

  // raw: [{ pts, world, side, score }], now ms. Returns the hands, the longest seen first: [{ id, pts, side, f }]
  update(raw, aspect, now) {
    this.t = this.t.filter((k) => now - k.seen < KEEP_MS);
    const seen = raw.map((h) => {
      const P = h.pts.map((p) => ({ x: p.x * aspect, y: p.y }));
      return { h, P, C: palmOf(P), S: sizeOf(P) };
    });
    // the nearest pairs first; a hand cannot jump further than two and a half palms (a palm in the first moment)
    const pairs = [];
    for (const k of this.t) for (const s of seen) {
      const d = Math.hypot(k.C.x - s.C.x, k.C.y - s.C.y);
      if (d < Math.max(k.S, s.S) * 2.5) pairs.push({ k, s, d });
    }
    pairs.sort((a, b) => a.d - b.d);
    for (const p of pairs) if (!p.k.now && !p.s.k) { p.k.now = p.s; p.s.k = p.k; }
    for (const s of seen) if (!s.k) {
      const k = { id: this.next++, born: now, frames: 0, vote: 0, seen: now - 16, side: s.h.side, ext: null, count: -1, raw: -1, rawAt: now, curl: -1, now: s,
        fx: new Euro(2.2, 14), fy: new Euro(2.2, 14), fs: new Euro(1.4, 9), pts: Array.from({ length: 42 }, () => new Euro(3, 18)) };
      s.k = k;
      this.t.push(k);
    }
    const out = [];
    for (const k of this.t) {
      const s = k.now;
      k.now = null;
      if (!s) continue;
      out.push(this.step(k, s, aspect, now));
    }
    return out.filter((o) => o.frames >= 2).sort((a, b) => a.id - b.id);   // (one single picture is no hand yet)
  }

  step(k, { h, P, C, S }, aspect, now) {
    const dt = Math.max(0.004, Math.min(0.1, (now - k.seen) / 1000));
    k.seen = now;
    k.frames++;
    k.C = C; k.S = S;
    // its name
    k.vote = k.vote * Math.exp(-dt / 0.5) + (h.side === 'R' ? 1 : -1) * (h.score || 0.5) * dt;
    if (k.vote > 0.03) k.side = 'R'; else if (k.vote < -0.03) k.side = 'L';
    // its fingers
    const m = measure(P, h.world || P);
    k.ext = stretched(m, k.ext);
    const fist = fistOf(m), raw = countOf(k.ext);
    const curl = m.reach.reduce((a, r) => a + clamp01((1.4 - r) / 0.6) / 4, 0);
    const speed = k.curl < 0 ? 0 : Math.abs(curl - k.curl) / dt;
    k.curl = curl;
    if (k.count < 0) k.count = raw;
    if (raw !== k.raw) { k.raw = raw; k.rawAt = now; }
    const held = now - k.rawAt;
    if (raw !== k.count && held >= (raw === 0 ? ZERO_MS : speed > MOVING ? MOVING_MS : SETTLE_MS) - 4) k.count = raw;
    // where it is
    const c = { x: k.fx.run(C.x, dt), y: k.fy.run(C.y, dt) };
    const size = Math.exp(k.fs.run(Math.log(S), dt));
    const pts = h.pts.map((p, i) => ({ x: k.pts[i * 2].run(p.x, dt), y: k.pts[i * 2 + 1].run(p.y, dt), z: 0 }));
    return { id: k.id, frames: k.frames, pts, side: k.side, f: { side: k.side, ...place(c, size, aspect), fist, fingers: k.count, ext: [...k.ext], spread: spreadOf(P) } };
  }
}
