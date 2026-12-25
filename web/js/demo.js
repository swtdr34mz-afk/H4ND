// H4ND - a hand without a camera: DEMO plays a short choreography (21 s, then again) with a hand built from its bones,
// as the 21 points the tracker would give. For trying H4ND without a webcam, for the tests and for the film.

const clamp01 = (v) => (v < 0 ? 0 : v > 1 ? 1 : v);
const ease = (t) => t * t * (3 - 2 * t);

// a right hand, palm to the camera, wrist at 0,0, fingers up (-y); units: the palm's length
const BASE = {
  thumb: { root: [-0.32, -0.2], dir: -0.95, bones: [0.36, 0.3, 0.26] },
  fingers: [
    { root: [-0.31, -0.94], dir: -0.16, bones: [0.46, 0.27, 0.22], spread: -0.16 },
    { root: [-0.07, -1.0], dir: -0.03, bones: [0.51, 0.31, 0.24], spread: -0.03 },
    { root: [0.16, -0.95], dir: 0.08, bones: [0.47, 0.29, 0.22], spread: 0.12 },
    { root: [0.36, -0.82], dir: 0.2, bones: [0.37, 0.23, 0.2], spread: 0.3 },
  ],
};

// pose: { x, y (0..1 of the picture, y down), size (the palm's length, share of the picture's height), roll (rad),
//         ext: [thumb, index, middle, ring, pinky] 0 (curled) .. 1 (stretched), spread 0..1, left: a left hand,
//         pinch 0 .. 1: thumb and index finger meet }
export function handPoints(pose, aspect, t = 0) {
  const pts = new Array(21);
  pts[0] = [0, 0];
  // the four fingers: each bone bends towards the palm (into the picture); seen from the front, it gets shorter and
  // folds back over the palm
  BASE.fingers.forEach((f, i) => {
    const e = clamp01(pose.ext[i + 1]);
    const dir = f.dir + f.spread * (pose.spread - 0.5) * 1.6;
    const ux = Math.sin(dir), uy = -Math.cos(dir);
    const bends = [(1 - e) * 1.45, (1 - e) * 1.75, (1 - e) * 1.15];
    let ang = 0, px = f.root[0], py = f.root[1];
    const k = 5 + i * 4;
    pts[k] = [px, py];
    f.bones.forEach((L, b) => {
      ang += bends[b];
      const along = Math.cos(ang) * L;
      px += ux * along;
      py += uy * along;
      // (the curled part also drops a little towards the wrist, as a real fist does)
      py += Math.max(0, Math.sin(ang)) * L * 0.18;
      pts[k + 1 + b] = [px, py];
    });
  });
  // the thumb: stretched out to the side, or folded across the palm
  {
    const e = clamp01(pose.ext[0]);
    const th = BASE.thumb;
    let dir = th.dir * e + 0.55 * (1 - e);
    let px = th.root[0], py = th.root[1];
    pts[1] = [px, py];
    th.bones.forEach((L, b) => {
      dir += (1 - e) * (b === 0 ? 0.25 : 0.55);
      px += Math.sin(dir) * L * (b === 0 ? 1 : 0.85 + 0.15 * e);
      py += -Math.cos(dir) * L * (b === 0 ? 1 : 0.85 + 0.15 * e);
      pts[2 + b] = [px, py];
    });
  }
  // a pinch: both tips go to the place between them, the joints behind them part of the way
  if (pose.pinch) {
    const m = [-0.5, -1.2];
    for (const [tip, k] of [[4, 0.045], [8, -0.045]])
      for (const [back, part] of [[0, 1], [1, 0.62], [2, 0.22]]) {
        const p = pts[tip - back], w = part * pose.pinch;
        pts[tip - back] = [p[0] + (m[0] + k * 0.4 - p[0]) * w, p[1] + (m[1] + k - (tip === 4 ? -0.12 : 0.12) * back - p[1]) * w];
      }
  }
  // a hand is never still
  const tremble = (i, s) => Math.sin(t * 0.0071 * (1 + i * 0.13) + i * 1.7 + s) * 0.006;
  const c = Math.cos(pose.roll || 0), s = Math.sin(pose.roll || 0);
  const flip = pose.left ? -1 : 1;
  return pts.map(([hx, hy], i) => {
    hx *= flip;
    const rx = hx * c - hy * s, ry = hx * s + hy * c;
    return {
      x: pose.x + ((rx + tremble(i, 0)) * pose.size) / aspect,
      y: pose.y + (ry + tremble(i, 2)) * pose.size,
      z: 0,
    };
  });
}

// the choreography: keys (time s, pose); poses in between are eased
const F = (n) => [n >= 5 ? 1 : 0, n >= 1 ? 1 : 0, n >= 2 ? 1 : 0, n >= 3 ? 1 : 0, n >= 4 ? 1 : 0];
const FIST = [0, 0, 0, 0, 0];
const K = [
  // 0-4 s: the height opens the filter
  [0.0, { x: 0.5, y: 0.845, size: 0.156, roll: -0.08, ext: F(3), spread: 0.5 }],
  [1.8, { x: 0.52, y: 0.44, size: 0.156, roll: 0.05, ext: F(3), spread: 0.55 }],
  [2.8, { x: 0.53, y: 0.515, size: 0.156, roll: 0.0, ext: F(3), spread: 0.5 }],
  [3.6, { x: 0.51, y: 0.425, size: 0.156, roll: -0.04, ext: F(3), spread: 0.5 }],
  // 4-8 s: nearer is louder, the side plays the chord's root
  [4.6, { x: 0.32, y: 0.58, size: 0.12, roll: -0.1, ext: F(3), spread: 0.5 }],
  [6.0, { x: 0.56, y: 0.66, size: 0.27, roll: 0.06, ext: F(3), spread: 0.55 }],
  [7.4, { x: 0.74, y: 0.74, size: 0.33, roll: 0.12, ext: F(3), spread: 0.6 }],
  // 8-11 s: the fingers make the chord
  [8.0, { x: 0.6, y: 0.575, size: 0.187, roll: 0.0, ext: F(1), spread: 0.4 }],
  [8.6, { x: 0.58, y: 0.575, size: 0.187, roll: 0.0, ext: F(1), spread: 0.4 }],
  [8.75, { x: 0.58, y: 0.568, size: 0.187, roll: 0.0, ext: F(2), spread: 0.45 }],
  [9.3, { x: 0.57, y: 0.568, size: 0.187, roll: 0.0, ext: F(2), spread: 0.45 }],
  [9.45, { x: 0.56, y: 0.56, size: 0.195, roll: 0.0, ext: F(3), spread: 0.55 }],
  [10.0, { x: 0.56, y: 0.56, size: 0.195, roll: 0.0, ext: F(3), spread: 0.55 }],
  [10.15, { x: 0.55, y: 0.552, size: 0.195, roll: 0.0, ext: F(4), spread: 0.7 }],
  [10.6, { x: 0.55, y: 0.552, size: 0.195, roll: 0.0, ext: F(4), spread: 0.7 }],
  [10.75, { x: 0.55, y: 0.545, size: 0.203, roll: 0.0, ext: F(5), spread: 1.0 }],
  [11.3, { x: 0.55, y: 0.545, size: 0.203, roll: 0.0, ext: F(5), spread: 1.0 }],
  // 11.5-14 s: a fist freezes it - the hand moves on, the chord stays while it is closed
  [11.55, { x: 0.55, y: 0.552, size: 0.195, roll: 0.05, ext: FIST, spread: 0.3 }],
  [12.0, { x: 0.56, y: 0.56, size: 0.195, roll: 0.05, ext: FIST, spread: 0.3 }],
  [12.5, { x: 0.3, y: 0.425, size: 0.156, roll: -0.1, ext: FIST, spread: 0.3 }],
  [13.3, { x: 0.78, y: 0.725, size: 0.234, roll: 0.15, ext: FIST, spread: 0.3 }],
  [14.0, { x: 0.5, y: 0.665, size: 0.179, roll: 0.0, ext: FIST, spread: 0.3 }],
  // 14-16 s: back, and the hand opens where it began: free again
  [14.4, { x: 0.46, y: 0.725, size: 0.172, roll: 0.0, ext: FIST, spread: 0.3 }],
  [15.1, { x: 0.47, y: 0.815, size: 0.156, roll: -0.06, ext: FIST, spread: 0.3 }],
  [15.5, { x: 0.49, y: 0.8, size: 0.17, roll: -0.05, ext: [0.3, 0.3, 0.3, 0.3, 0.3], spread: 0.4 }],
  // 16-18.4 s: the hand leans left and right
  [15.9, { x: 0.5, y: 0.62, size: 0.22, roll: 0.0, ext: F(5), spread: 0.6 }],
  [16.6, { x: 0.47, y: 0.6, size: 0.22, roll: -0.62, ext: F(5), spread: 0.6 }],
  [17.5, { x: 0.55, y: 0.6, size: 0.22, roll: 0.66, ext: F(5), spread: 0.6 }],
  [18.3, { x: 0.51, y: 0.59, size: 0.22, roll: 0.0, ext: F(5), spread: 0.6 }],
  // 18.4-20.6 s: thumb and index finger together
  [18.9, { x: 0.51, y: 0.59, size: 0.23, roll: 0.02, ext: F(5), spread: 0.6, pinch: 1 }],
  [19.2, { x: 0.51, y: 0.59, size: 0.23, roll: 0.02, ext: F(5), spread: 0.6, pinch: 1 }],
  [19.6, { x: 0.51, y: 0.59, size: 0.23, roll: 0.02, ext: F(5), spread: 0.6, pinch: 0.1 }],
  [20.0, { x: 0.51, y: 0.59, size: 0.23, roll: 0.02, ext: F(5), spread: 0.6, pinch: 1 }],
  [20.4, { x: 0.51, y: 0.62, size: 0.21, roll: 0.0, ext: F(5), spread: 0.6 }],
  [21.0, { x: 0.5, y: 0.845, size: 0.156, roll: -0.08, ext: F(3), spread: 0.5 }],
];
// the second hand: comes in on the left for a while (its height and side are two more CCs)
const K2 = [
  [0.0, null], [4.2, null],
  [4.3, { x: 0.12, y: 1.2, size: 0.133, roll: 0.2, ext: [1, 1, 1, 1, 1], spread: 0.8, left: true }],
  [5.2, { x: 0.16, y: 0.613, size: 0.133, roll: 0.1, ext: [1, 1, 1, 1, 1], spread: 0.8, left: true }],
  [6.6, { x: 0.22, y: 0.425, size: 0.14, roll: -0.05, ext: [1, 1, 1, 1, 1], spread: 0.9, left: true }],
  [7.6, { x: 0.12, y: 1.25, size: 0.133, roll: 0.2, ext: [1, 1, 1, 1, 1], spread: 0.8, left: true }],
  [7.7, null], [21.0, null],
];

export const DEMO_LENGTH = 21;

function poseAt(keys, s) {
  for (let i = 0; i < keys.length - 1; i++) {
    const [t0, a] = keys[i], [t1, b] = keys[i + 1];
    if (s >= t0 && s <= t1) {
      if (!a || !b) return a && s - t0 < 0.05 ? a : null;
      const k = ease((s - t0) / Math.max(1e-6, t1 - t0));
      const mix = (u, v) => u + (v - u) * k;
      return {
        x: mix(a.x, b.x), y: mix(a.y, b.y), size: mix(a.size, b.size), roll: mix(a.roll, b.roll),
        ext: a.ext.map((v, j) => mix(v, b.ext[j])), spread: mix(a.spread, b.spread), pinch: mix(a.pinch || 0, b.pinch || 0), left: a.left,
      };
    }
  }
  return null;
}

// the hands at time ms (a picture of this aspect): [{ pts, side }]
export function demoHands(ms, aspect) {
  const s = (ms / 1000) % DEMO_LENGTH;
  const out = [];
  const a = poseAt(K, s);
  if (a && a.y < 1.12) out.push({ pts: handPoints(a, aspect, ms), side: 'R' });
  const b = poseAt(K2, s);
  if (b && b.y < 1.12) out.push({ pts: handPoints(b, aspect, ms + 999), side: 'L' });
  return out;
}

// the chapters of the choreography (for the film's caption and the app's demo line)
export const CHAPTERS = [
  [0, 'Height = filter'],
  [4, 'Distance = volume'],
  [8, 'Fingers = chord'],
  [11.5, 'Fist = freeze'],
  [15.8, 'Turn = one more knob'],
  [18.4, 'Pinch = and another'],
];
