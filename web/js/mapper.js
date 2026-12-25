// H4ND (SWTD AUDIO) - the mapper: what a hand does, as MIDI.
//
// The same rules run in the browser (hardware over WebMIDI) and in the H4ND LINK plugin (core/Mapper.h, a line by
// line port). test/fixture.json is made from this file and the plugin's tests check that the C++ port answers the same.
//
//   HEIGHT    -> a CC (cutoff, CC 74, to start with)
//   DISTANCE  -> a CC (volume, CC 7): the nearer the hand, the louder
//   SIDE (x)  -> the chord's root, on the scale, like a theremin's pitch
//   FINGERS   -> the chord: 1 finger one note, 2 a fifth, 3 a triad, 4 a seventh, 5 a ninth
//   FIST      -> FREEZE: notes and CCs stay as they are (HOLD: while the fist is closed, LATCH: a fist on, a fist off)
//   HAND 2    -> two more CCs (its height and its side)
//
// A frame: { hands: [ { side: 'L' | 'R', x, y, dist, fist, fingers } ] }, x / y / dist / fist 0..1 (y 1 = up,
// x 1 = right, dist 1 = near), fingers 0..5. Times in ms.

export const SCALES = [
  { name: 'MAJOR', steps: [0, 2, 4, 5, 7, 9, 11] },
  { name: 'MINOR', steps: [0, 2, 3, 5, 7, 8, 10] },
  { name: 'DORIAN', steps: [0, 2, 3, 5, 7, 9, 10] },
  { name: 'PHRYGIAN', steps: [0, 1, 3, 5, 7, 8, 10] },
  { name: 'LYDIAN', steps: [0, 2, 4, 6, 7, 9, 11] },
  { name: 'MIXOLYDIAN', steps: [0, 2, 4, 5, 7, 9, 10] },
  { name: 'HARM MINOR', steps: [0, 2, 3, 5, 7, 8, 11] },
  { name: 'PENTA MAJOR', steps: [0, 2, 4, 7, 9] },
  { name: 'PENTA MINOR', steps: [0, 3, 5, 7, 10] },
  { name: 'CHROMATIC', steps: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11] },
];

export const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
export const noteName = (n) => NOTE_NAMES[((n % 12) + 12) % 12] + (Math.floor(n / 12) - 1);

export const HANDS = ['ANY', 'LEFT', 'RIGHT'];
export const FREEZE_MODES = ['OFF', 'HOLD', 'LATCH'];
export const VEL_MODES = ['FIXED', 'DISTANCE'];

// the controls and their defaults (the plugin's parameters have the same ids and ranges)
export const DEFAULTS = {
  hand: 0,          // ANY / LEFT / RIGHT: which hand plays (the other is HAND 2)
  smooth: 20,       // ms, how softly the CCs follow
  channel: 1,       // 1..16
  hOn: 1, hCC: 74, hLo: 10, hHi: 120, hInv: 0,    // HEIGHT
  dOn: 1, dCC: 7, dLo: 30, dHi: 127, dInv: 0,     // DISTANCE
  tOn: 0, tCC: 71, tLo: 0, tHi: 127, tInv: 0,     // TURN (the hand leans left .. right)
  pOn: 0, pCC: 1, pLo: 0, pHi: 127, pInv: 0,      // PINCH (thumb and index finger open .. together)
  nOn: 1, scale: 8, root: 9, octave: 3, range: 2, // CHORD (A minor pentatonic: no chord sounds wrong)
  velMode: 1, vel: 100,
  freeze: 1,        // OFF / HOLD / LATCH (HOLD: frozen while the fist is closed)
  freezeBtn: 0,     // FREEZE by hand (a click in the app or the plugin)
  h2On: 1, h2yCC: 1, h2xCC: 71,                   // HAND 2
};

// ranges for the UI and for checking what comes from a saved state: [min, max]
export const RANGES = {
  hand: [0, 2], smooth: [0, 500], channel: [1, 16],
  hOn: [0, 1], hCC: [0, 127], hLo: [0, 127], hHi: [0, 127], hInv: [0, 1],
  dOn: [0, 1], dCC: [0, 127], dLo: [0, 127], dHi: [0, 127], dInv: [0, 1],
  tOn: [0, 1], tCC: [0, 127], tLo: [0, 127], tHi: [0, 127], tInv: [0, 1],
  pOn: [0, 1], pCC: [0, 127], pLo: [0, 127], pHi: [0, 127], pInv: [0, 1],
  nOn: [0, 1], scale: [0, SCALES.length - 1], root: [0, 11], octave: [0, 7], range: [1, 4],
  velMode: [0, 1], vel: [1, 127],
  freeze: [0, 2], freezeBtn: [0, 1],
  h2On: [0, 1], h2yCC: [0, 127], h2xCC: [0, 127],
};

export function cleanParams(p) {
  const out = { ...DEFAULTS };
  for (const k of Object.keys(DEFAULTS)) {
    const v = Number(p && p[k]);
    if (Number.isFinite(v)) out[k] = Math.min(RANGES[k][1], Math.max(RANGES[k][0], Math.round(v)));
  }
  return out;
}

// which scale degrees (or, for CHROMATIC, which semitones) make the chord for 1..5 fingers
const CHORD_7 = [[0], [0, 4], [0, 2, 4], [0, 2, 4, 6], [0, 2, 4, 6, 8]];
const CHORD_5 = [[0], [0, 3], [0, 1, 3], [0, 1, 3, 4], [0, 1, 2, 3, 4]];
const CHORD_12 = [[0], [0, 7], [0, 4, 7], [0, 4, 7, 11], [0, 4, 7, 11, 14]];

// timings (ms)
export const LOST_MS = 300;        // a hand not seen this long is gone
export const FIST_ON_MS = 50;      // a fist held this long counts
export const FEWER_MS = 0;         // (the app settles the finger count itself: features.js, HandTracks)
export const FIST_ON = 0.7, FIST_OFF = 0.45;
export const PINCHED = 0.2;        // a pinch on its way
const MIN_GAP_MS = 4;              // a CC at most every 4 ms
const GAP_MS = 33;                 // from one picture to the next, until it is measured

const clamp01 = (v) => (v < 0 ? 0 : v > 1 ? 1 : v);

export function chordName(notes) {
  if (!notes.length) return '';
  const root = notes[0];
  const rn = NOTE_NAMES[((root % 12) + 12) % 12];
  if (notes.length === 1) return rn;
  const iv = new Set(notes.slice(1).map((n) => (n - root) % 12));
  if (notes.length === 2) return iv.has(7) ? rn + '5' : rn + '+' + ((notes[1] - root) % 12);
  let q = '';
  if (iv.has(4) && iv.has(8) && !iv.has(7)) q = 'aug';
  else if (iv.has(3) && iv.has(6) && !iv.has(7)) q = 'dim';
  else if (iv.has(3)) q = 'm';
  else if (iv.has(4)) q = '';
  else if (iv.has(2) || iv.has(5)) q = iv.has(2) ? 'sus2' : 'sus4';
  let ext = '';
  if (iv.has(11)) ext = q === 'm' ? '(maj7)' : 'maj7';
  else if (iv.has(10)) ext = q === 'dim' ? '7' : '7';
  else if (iv.has(9) && notes.length > 3) ext = '6';
  if (q === 'dim' && iv.has(10)) { q = 'm7b5'; ext = ''; }
  if (notes.length >= 5) {
    const top = (notes[4] - root) % 12;
    if (top === 2) ext = ext === '7' ? '9' : ext === 'maj7' ? 'maj9' : ext === '6' ? '6/9' : ext ? ext + 'add9' : 'add9';
    else if (top === 1) ext += 'b9';
    else if (top === 5) ext += '11';
    else if (top === 9 && iv.has(2) && (q === '' || q === 'sus2')) { q = ''; ext = '6/9'; }
  }
  if (q.startsWith('sus')) return rn + ext + q;
  return rn + q + ext;
}

export class Mapper {
  constructor(params) {
    this.p = cleanParams(params);
    this.reset();
  }

  setParams(params) {
    const old = this.p;
    this.p = cleanParams(params);
    // a different scale, key or range: the notes are found again on the next frame
    if (old.scale !== this.p.scale || old.root !== this.p.root || old.octave !== this.p.octave || old.range !== this.p.range) this.degree = -1;
  }

  reset() {
    this.notes = [];           // the notes sounding now
    this.degree = -1;          // the root's place on the scale (-1: not found yet)
    this.shown = 0;            // fingers counted (fewer only once they stayed)
    this.fewerSince = -1;
    this.fistSince = -1;
    this.fist = false;
    this.latched = false;
    this.lastSeen = -1e9;
    this.lastSeen2 = -1e9;
    this.lastT = -1;
    this.gap = GAP_MS;         // ms from picture to picture, measured
    this.frameT = -1;
    this.cc = {};              // per output: { s: smoothed 0..1, r / v / left: on the way to v, sent: value or -1, at: ms }
    this.values = { h: -1, d: -1, h2y: -1, h2x: -1, t: -1, p: -1 };   // the last sent values (for the displays)
    this.main = null;
    this.second = null;
  }

  get frozen() {
    return this.p.freezeBtn === 1 || (this.p.freeze === 1 && this.fist) || (this.p.freeze === 2 && this.latched);
  }

  pick(frame) {
    const hands = (frame && frame.hands) || [];
    let a = null, b = null;
    if (this.p.hand === 0) { a = hands[0] || null; b = hands[1] || null; }
    else {
      const want = this.p.hand === 1 ? 'L' : 'R';
      for (const h of hands) { if (h.side === want && !a) a = h; else if (!b) b = h; }
    }
    return [a, b];
  }

  // one frame (or null: no frame this time, only the clock moves on). Returns the MIDI events, in order.
  update(frame, t) {
    const ev = [];
    const p = this.p;
    const dt = this.lastT < 0 ? 0 : Math.max(0, t - this.lastT);
    this.lastT = t;
    if (frame) {
      if (this.frameT >= 0 && t - this.frameT < 200) this.gap += (t - this.frameT - this.gap) * 0.2;
      this.frameT = t;
      const [a, b] = this.pick(frame);
      if (a) { this.main = a; this.lastSeen = t; }
      if (b) { this.second = b; this.lastSeen2 = t; }
    }
    const here = t - this.lastSeen < LOST_MS && this.main !== null;
    const here2 = t - this.lastSeen2 < LOST_MS && this.second !== null;
    const h = this.main;

    // ---- the fist (with its own little delay, so a passing fist does not count)
    if (here) {
      if (h.fist >= FIST_ON) { if (this.fistSince < 0) this.fistSince = t; }
      else if (h.fist < FIST_OFF) this.fistSince = -1;
      const now = this.fistSince >= 0 && t - this.fistSince >= FIST_ON_MS;
      if (now && !this.fist && p.freeze === 2) this.latched = !this.latched;
      this.fist = now ? true : this.fistSince < 0 ? false : this.fist;
    } else {
      this.fistSince = -1;
      this.fist = false;
      this.latched = false;   // the hand gone: a LATCHed chord lets go too
    }
    const frozen = this.frozen;

    // ---- the CCs. From one picture to the next in an even line (the plugin runs many times between two pictures: a
    // jump and a wait for each would be heard as steps), then softened: together as late as SMOOTH says
    const way = Math.min(this.gap, 2 * p.smooth), soft = Math.max(4, p.smooth - way / 2);
    const out = (key, on, cc, target, lo, hi, inv) => {
      if (!on) return;
      let c = this.cc[key];
      if (!c) c = this.cc[key] = { s: -1, r: 0, v: 0, left: 0, sent: -1, at: -1e9 };
      if (target !== null) {
        const v = clamp01(inv ? 1 - target : target);
        if (c.s < 0 || p.smooth <= 0) { c.s = c.r = c.v = v; c.left = 0; }
        else {
          if (v !== c.v) { c.v = v; c.left = way; }
          if (c.left <= dt) { c.r = c.v; c.left = 0; }
          else { c.r += (c.v - c.r) * (dt / c.left); c.left -= dt; }
          c.s += (c.r - c.s) * (1 - Math.exp(-dt / soft));
        }
      }
      if (c.s < 0 || frozen) return;
      const val = Math.round(lo + (hi - lo) * c.s);
      if (val !== c.sent && t - c.at >= MIN_GAP_MS) {
        c.sent = val; c.at = t;
        ev.push({ type: 'cc', cc, val });
        this.values[key] = val;
      }
    };
    out('h', p.hOn, p.hCC, here ? h.y : null, p.hLo, p.hHi, p.hInv);
    out('d', p.dOn, p.dCC, here ? h.dist : null, p.dLo, p.dHi, p.dInv);
    const s2 = this.second;
    out('h2y', p.h2On, p.h2yCC, here2 ? s2.y : null, 0, 127, 0);
    out('h2x', p.h2On, p.h2xCC, here2 ? s2.x : null, 0, 127, 0);
    out('t', p.tOn, p.tCC, here ? h.turn ?? 0.5 : null, p.tLo, p.tHi, p.tInv);
    out('p', p.pOn, p.pCC, here ? h.pinch ?? 0 : null, p.pLo, p.pHi, p.pInv);

    // ---- the notes
    if (frozen) return ev;              // a frozen chord keeps sounding, whatever the hand does
    let want = [];
    if (p.nOn && here && !this.fist && this.fistSince >= 0) want = this.notes;   // (a fist on its way: nothing is cut)
    else if (p.nOn && here && !this.fist) {
      // fingers: more at once, fewer only once they stayed (a hand closing to a fist passes 4, 3, 2, 1)
      // (a pinch folds two of them: while PINCH plays, it changes no chord)
      const raw = p.pOn && this.shown > 0 && (h.pinch ?? 0) > PINCHED ? this.shown : Math.max(0, Math.min(5, Math.round(h.fingers)));
      if (raw >= this.shown) { this.shown = raw; this.fewerSince = -1; }
      else {
        if (this.fewerSince < 0) this.fewerSince = t;
        if (t - this.fewerSince >= FEWER_MS) { this.shown = raw; this.fewerSince = -1; }
      }
      if (this.shown > 0) want = this.chord(h.x, this.shown);
    } else {
      if (!here) { this.shown = 0; this.fewerSince = -1; }
      if (this.fist) { this.shown = 0; this.fewerSince = -1; }
    }
    // what changed: the new notes first, then the offs (notes in both keep sounding). New before old is legato: a mono
    // synth (Repro-1, a Moog) glides on to the new note instead of falling back to an old one or starting again
    if (want.length) {
      const vel = p.velMode === 1 ? Math.max(1, Math.min(127, Math.round(40 + 87 * clamp01(h.dist)))) : p.vel;
      for (const n of want) if (!this.notes.includes(n)) ev.push({ type: 'on', note: n, vel });
    }
    for (const n of this.notes) if (!want.includes(n)) ev.push({ type: 'off', note: n });
    this.notes = want;
    return ev;
  }

  // the chord at x for this many fingers
  chord(x, fingers) {
    const p = this.p;
    const sc = SCALES[p.scale].steps;
    const len = sc.length;
    const count = len * p.range + 1;   // every degree over RANGE octaves, and the top root
    const pos = clamp01(x) * count;
    // some hysteresis: the root moves on only when the hand is a third of a step past the border
    if (this.degree < 0 || pos < this.degree - 0.35 || pos > this.degree + 1.35) this.degree = Math.min(count - 1, Math.floor(pos));
    const base = 12 * (p.octave + 1) + p.root;
    const shape = (len === 12 ? CHORD_12 : len === 5 ? CHORD_5 : CHORD_7)[fingers - 1];
    const notes = [];
    for (const o of shape) {
      let n;
      if (len === 12) n = base + this.degree + o;
      else {
        const d = this.degree + o;
        n = base + 12 * Math.floor(d / len) + sc[d % len];
      }
      if (n >= 0 && n <= 127 && !notes.includes(n)) notes.push(n);
    }
    return notes;
  }

  // everything off (when stopping, a new scale, the plugin's bypass)
  allOff() {
    const ev = this.notes.map((n) => ({ type: 'off', note: n }));
    this.notes = [];
    this.shown = 0;
    return ev;
  }

  get chordName() { return chordName(this.notes); }
}

// MIDI bytes for an event on a channel (1..16)
export function toBytes(e, channel) {
  const ch = (Math.max(1, Math.min(16, channel)) - 1) & 15;
  if (e.type === 'cc') return [0xb0 | ch, e.cc & 127, e.val & 127];
  if (e.type === 'on') return [0x90 | ch, e.note & 127, e.vel & 127];
  return [0x80 | ch, e.note & 127, 0];
}
