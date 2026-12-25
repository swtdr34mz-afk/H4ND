// H4ND - what a hand shows, from its 21 points (MediaPipe's hand landmarks).
//
// The points come in the camera's picture (0..1, x to the right of the picture). H4ND shows the picture mirrored, like
// a mirror, so x is turned round here: x 1 = to the player's right. MediaPipe names the hands as if the picture were
// mirrored already; from a plain webcam its "Left" is the player's right hand (swap: the app's L/R switch).

const clamp01 = (v) => (v < 0 ? 0 : v > 1 ? 1 : v);
export const X0 = 0.12, XW = 0.76;

// what SET UP learns: how big the palm looks far away and near, where the player's hand is up and down (y in the picture, 0 on
// top), and how the hand leans by itself (rad, to the right)
export const CALIB = { far: 0.1, near: 0.32, high: 0.26, low: 0.88, turn: 0 };
export const calib = { ...CALIB };

// ---- fingers: out or folded. Learned from photos of 6300 real hands (webcams, 220 people, bright, dark, from the back,
// turned) whose fingers were counted by people: a weighted sum of what a finger looks like, in the picture (2D) and in
// the tracker's 3D points. Neither alone is right: the 3D is wrong about a finger the picture shows plainly in one hand
// of thirty, and the picture about one that points at the camera. Tested on a collection left out of the learning, a
// wrong count in 1.5 % of the webcam hands (3 % with fixed borders on the 3D, which missed every tenth thumb).
const sub = (a, b) => [a.x - b.x, a.y - b.y, (a.z || 0) - (b.z || 0)];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const len = (a) => Math.sqrt(dot(a, a));
const cos = (a, b) => dot(a, b) / (len(a) * len(b) + 1e-6);
const lim4 = (v) => (v < -4 ? -4 : v > 4 ? 4 : v);
// the longest way across the palm: hardly changes when the hand turns or closes
const across = (Q) => Math.max(len(sub(Q[9], Q[0])), len(sub(Q[5], Q[0])), 1.05 * len(sub(Q[17], Q[0])), 1.35 * len(sub(Q[5], Q[17]))) + 1e-6;
function fingerLooks(Q, f, L, out) {
  const w = Q[0], k = Q[1 + 4 * f], p = Q[2 + 4 * f], d = Q[3 + 4 * f], t = Q[4 + 4 * f];
  const up = sub(k, w), on = sub(t, k), kp = sub(p, k);
  out.push(len(sub(t, w)) / (len(sub(p, w)) + 1e-6),                                    // the tip's way to the wrist over the middle joint's
    len(on) / (len(kp) + len(sub(d, p)) + len(sub(t, d)) + 1e-6),                       // how straight
    cos(kp, sub(t, p)),                                                                 // the bend at the middle joint
    dot(on, up) / (len(up) * L + 1e-6));                                                  // how far the tip goes on past its knuckle
}
function thumbLooks(Q, L, out) {
  const t = Q[4];
  const ax = sub(Q[5], Q[17]);
  out.push(len(sub(t, Q[17])) / L, dot(sub(t, Q[5]), ax) / (dot(ax, ax) + 1e-6),         // past the index finger's knuckle, sideways
    len(sub(t, Q[5])) / L, len(sub(t, Q[6])) / L, cos(sub(Q[3], Q[2]), sub(t, Q[3])),
    cos(sub(t, Q[2]), sub(Q[5], Q[0])), len(sub(t, Q[13])) / L);
}
const FINGER = [-5.715, 3.267, -3.043, -0.4704, 6.781, 0.9587, 0.9957, 0.9026, 2.775];
const THUMB = [-24.53, 5.379, 1.54, -3.744, 11.22, 3.109, 7.898, -4.197, 3.321, -0.1113, -1.758, 3.095, 2.366, 2.913, -0.3323];
const weigh = (W, v) => v.reduce((a, x, i) => a + W[i + 1] * lim4(x), W[0]);

// how sure each finger is out: thumb, index .. little finger; above 0 out, below 0 folded, +-3 is sure
export function sure(P, W) {
  const flat = P.map((p) => ({ x: p.x, y: p.y, z: 0 }));
  const v = [], LW = across(W), LP = across(flat);
  thumbLooks(W, LW, v);
  thumbLooks(flat, LP, v);
  const out = [lim4(weigh(THUMB, v))];
  for (let f = 1; f < 5; f++) {
    const u = [];
    fingerLooks(W, f, LW, u);
    fingerLooks(flat, f, LP, u);
    out.push(lim4(weigh(FINGER, u)));
  }
  return out;
}

// out or folded, with a gap between the two borders so a finger half way does not flicker
const GAP = 0.5;
export const stretched = (m, was = null) => m.map((v, i) => v > (was ? (was[i] ? -GAP : GAP) : 0));
// how much of a fist: the four fingers folded (half the average, half the least folded: one finger out is no fist)
export function fistOf(m) {
  const c = m.slice(1).map((v) => 1 / (1 + Math.exp(v)));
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
// stick out above the palm): 12 to 88 % of the width, and 88 % down to 26 % of the height until SET UP knows better, are
// the whole range
export const place = (C, S, aspect) => ({
  x: clamp01((C.x / aspect - X0) / XW), y: clamp01((calib.low - C.y) / Math.max(0.2, calib.low - calib.high)), dist: distOf(S), size: S, cx: C.x / aspect, cy: C.y,
});

// ---- TURN: how far the hand leans, like the needle of a meter: 0 left, 0.5 as it stands by itself (SET UP learns that:
// a forearm hardly ever comes straight up), 1 right. A few degrees in the middle do nothing, so a calm hand rests there.
// Works with a fist too. null: the hand points at the camera, there is nothing to measure
export const TURN_WAY = 0.68, TURN_REST = 0.06;   // rad
export function leanOf(P, S) {
  let x = -P[0].x, y = -P[0].y;
  for (const i of [5, 9, 13, 17]) { x += P[i].x / 4; y += P[i].y / 4; }
  return Math.hypot(x, y) < 0.45 * S ? null : Math.atan2(x, -y);
}
export function turnOf(lean) {
  let a = lean - calib.turn;
  if (a > Math.PI) a -= 2 * Math.PI; else if (a < -Math.PI) a += 2 * Math.PI;
  return clamp01(0.5 + (Math.sign(a) * Math.max(0, Math.abs(a) - TURN_REST)) / (2 * TURN_WAY));
}

// ---- PINCH: thumb and index finger together: 0 open, 1 touching. Between their tips in palms, the picture's way and
// the 3D's in the middle; on the real hands 0.12 .. 0.29 when they touch and 0.75 or more in an open hand
export function pinchOf(P, W) {
  const len3 = (Q, a, b) => Math.hypot(Q[a].x - Q[b].x, Q[a].y - Q[b].y, (Q[a].z || 0) - (Q[b].z || 0));
  const palm = Math.max(len3(W, 0, 9), len3(W, 0, 5), 1.05 * len3(W, 0, 17), 1.35 * len3(W, 5, 17)) / 1.08 + 1e-6;
  const d = (Math.hypot(P[4].x - P[8].x, P[4].y - P[8].y) / sizeOf(P) + len3(W, 4, 8) / palm) / 2;
  return clamp01((0.7 - d) / 0.44);
}
// the other three fingers show that it is meant: with them folded too it is a fist on its way
export const pinches = (ext) => ext[2] + ext[3] + ext[4] >= 2;

function spreadOf(P) {   // index to pinky, for the pictures
  const v1 = { x: P[8].x - P[5].x, y: P[8].y - P[5].y }, v2 = { x: P[20].x - P[17].x, y: P[20].y - P[17].y };
  return clamp01(Math.acos(Math.max(-1, Math.min(1, (v1.x * v2.x + v1.y * v2.y) / (Math.hypot(v1.x, v1.y) * Math.hypot(v2.x, v2.y) + 1e-6)))) / 1.1);
}

// one picture of one hand, on its own (the tests, the demo). pts: 21 {x, y}, mirrored (x 1 = right); world: 3D or null
export function handFeatures(pts, aspect, side, world = null) {
  const P = pts.map((p) => ({ x: p.x * aspect, y: p.y }));   // (distances in units of the picture's height)
  const m = sure(P, world || P);
  const ext = stretched(m), S = sizeOf(P), lean = leanOf(P, S);
  return { side, ...place(palmOf(P), S, aspect), fist: fistOf(m), fingers: countOf(ext), ext, spread: spreadOf(P),
    lean: lean || 0, turn: lean === null ? 0.5 : turnOf(lean), pinch: pinches(ext) ? pinchOf(P, world || P) : 0 };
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
const PINCH_BACK = 130;          // ms
const DOUBT = 0.02;              // s
const MOVING = 2.5;              // fingers folding or opening faster than this (a second): wait for where they stop
const MOVING_MS = 130;           // ... but not longer than this
export class HandTracks {
  constructor() { this.t = []; this.next = 1; this.at = -1e9; }
  reset() { this.t = []; }

  // raw: [{ pts, world, side, score }], now ms. Returns the hands, the longest seen first: [{ id, pts, side, f }]
  update(raw, aspect, now) {
    const keep = Math.max(KEEP_MS, 2.5 * Math.min(600, now - this.at));   // (a very slow computer: two pictures are a hand still)
    this.at = now;
    this.t = this.t.filter((k) => now - k.seen < keep);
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
        fx: new Euro(3.5, 22), fy: new Euro(3.5, 22), fs: new Euro(1.8, 12), ft: new Euro(2.5, 6), fp: new Euro(3, 8), lean: 0, turn: 0.5, pinch: 0, was: [], pts: Array.from({ length: 42 }, () => new Euro(3, 18)) };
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
    // (a picture or two are no hand yet: a face looks like one now and then)
    return out.filter((o) => o.frames >= 3 || (o.frames === 2 && o.age > 60)).sort((a, b) => a.id - b.id);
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
    // (a sure picture counts at once, a doubtful one needs a second that says the same)
    const m = sure(P, h.world || P), g = 1 - Math.exp(-dt / DOUBT);
    k.sure = k.sure ? k.sure.map((v, i) => v + (m[i] - v) * g) : m;
    k.ext = stretched(k.sure, k.ext);
    const fist = fistOf(k.sure), raw = countOf(k.ext);
    const curl = m.reduce((a, v, i) => a + (i ? 1 / (1 + Math.exp(v)) / 4 : 0), 0);
    const speed = k.curl < 0 ? 0 : Math.abs(curl - k.curl) / dt;
    k.curl = curl;
    if (k.count < 0) k.count = raw;
    if (raw !== k.raw) { k.raw = raw; k.rawAt = now; }
    const held = now - k.rawAt;
    if (raw !== k.count && held >= (raw === 0 ? ZERO_MS : speed > MOVING ? MOVING_MS : SETTLE_MS) - 4) k.count = raw;
    // where it is
    const c = { x: k.fx.run(C.x, dt), y: k.fy.run(C.y, dt) };
    const size = Math.exp(k.fs.run(Math.log(S), dt));
    // how it leans, and thumb and index finger
    const lean = leanOf(P, S);
    if (lean !== null) { k.lean = lean; k.turn = k.ft.run(turnOf(lean), dt); }
    k.pinch = this.pinch(k, pinchOf(P, h.world || P), fist, now);
    const pts = h.pts.map((p, i) => ({ x: k.pts[i * 2].run(p.x, dt), y: k.pts[i * 2 + 1].run(p.y, dt), z: 0 }));
    return { id: k.id, frames: k.frames, age: now - k.born, pts, side: k.side, f: { side: k.side, ...place(c, size, aspect), fist, fingers: k.count, ext: [...k.ext], spread: spreadOf(P), lean: k.lean, turn: k.turn, pinch: k.fp.run(k.pinch, dt) } };
  }

  // a closing hand brings thumb and index finger together as well: then the pinch stays what it was a moment before the
  // other fingers folded. (So a pinch can be frozen: pinch, then close the hand)
  pinch(k, v, fist, now) {
    if (pinches(k.ext)) {
      k.was.push([now, v]);
      while (k.was.length > 1 && now - k.was[0][0] > PINCH_BACK) k.was.shift();
      return v;
    }
    if (k.was.length) { k.pinch = k.was[0][1]; k.was = []; }
    return fist > 0.45 ? k.pinch : Math.min(v, k.pinch);
  }
}
