// H4ND - what the hand tracker gets to look at: not the camera's whole picture but a square cut out of it that goes
// along with the hand, like a camera man. Measured with photos and films of real hands (docs/tracking.md):
//  - the tracker looks for the hand where it was in the last picture. A quick hand is not there any more: its points
//    came out up to 17 % of a palm off, and it was lost now and then. The square moves on by the hand's own speed, so
//    in the square the hand stands nearly still: 5 %.
//  - the search for a hand looks at 192 x 192 points. In the whole picture of a hand further away that is not enough:
//    in the square it is two to four times bigger.
//  - a dark hand is lost in two pictures of three; made brighter and a little softer (the noise!) in one of thirty.
//  - the other hand, on the mouse or the keys, was mostly the one that played: the tracker keeps the first hand it
//    finds. Now a hand that lies low and still is left alone for a moment, for a look above it: a raised hand plays.
// The numbers: x, y and the square's side in units of the picture's height (y 0 .. 1, x 0 .. aspect).

export const SIDE = 448;             // the square's points a side, for the tracker (always the same: a new size is a wait for the graphics chip)
const ROOM = 4.4;                    // the square: this many palms wide
const AHEAD = 0.75;                  // how much of the hand's speed counts (all of it overshoots when the hand turns back)
const GLIDE = 0.12, ZOOM = 0.04;     // palms, and part of its size, the square drifts a picture to have the hand in the middle
const STILL = 0.6, OFF = 0.35;       // palms a second, palms: below these it does not move at all
const BACK_MS = 400;                 // a hand lost: look where it was, this long
// a hand that lies low and still may be the one on the mouse, not the one that plays: now and then a look above it
const LOW = 0.7, REST_MS = 900, PEEK_MS = 350, SURE = 3;
const DARK = 70, LIT = 95, GOAL = 105;   // the hand's brightness (0..255): below DARK it is made brighter, up to GOAL

export class View {
  constructor() { this.reset(); }
  reset() {
    this.hand = null;        // { x, y, size, vx, vy, at }: the last picture's hand
    this.sq = null;          // the last picture's square
    this.n = 0;              // pictures searched
    this.lost = null;        // where and when the last hand was lost
    this.rest = -1;          // since when the hand lies low and still
    this.peek = null;        // a look above it: { hand, sq, n }
    this.peeks = 0;
    this.peekAt = -1e9;
    this.light = 1;          // how much brighter it should be, by its brightness
    this.gain = 1;           // how much brighter it is made: what the hand was found with
    this.ref = 0;            // the hand's brightness then
    this.lum = 128;
  }

  // the square for the picture at now (ms): { x, y, side, gain, blur }, x and y its middle
  next(aspect, now) {
    let q;
    const h = this.hand;
    if (h && !this.peek && this.rest >= 0 && now - this.rest > REST_MS && now - this.peekAt > (this.peeks < 8 ? PEEK_MS : 2 * PEEK_MS) && h.y - 1.4 * h.size > 0.35)
      this.peek = { hand: h, sq: this.sq, n: 0, got: 0, floor: h.y - 1.4 * h.size };
    const k = this.peek;
    if (k && !k.got) q = { ...this.wide(aspect, k.n < 2 ? 0 : 2 * this.peeks++ + 1), gain: this.gain, floor: k.floor };
    else if (h) {
      const dt = Math.min(0.1, (now - h.at) / 1000), v = Math.hypot(h.vx, h.vy) / h.size, far = v * dt * AHEAD;
      // (a hand that stands still: so does the square, or its small steps would show in the points)
      const go = Math.max(0, Math.min(1, (v - STILL) / STILL)) * (far > 1.6 ? 1.6 / far : 1);
      const dx = h.vx * dt * AHEAD * go, dy = h.vy * dt * AHEAD * go;
      q = { x: this.sq.x + dx, y: this.sq.y + dy, side: this.sq.side };
      const wx = h.x + dx - q.x, wy = h.y + dy - q.y, w = Math.hypot(wx, wy);
      const by = w > OFF * h.size ? Math.min(1 - (OFF * h.size) / w, (GLIDE * h.size) / w) : 0;
      q.x += wx * by;
      q.y += wy * by;
      const side = Math.max(0.35, Math.min(Math.max(1, aspect) * 1.1, h.size * ROOM));
      const z = side / q.side;
      if (z < 0.86 || z > 1.16) q.side *= z < 1 ? 1 - ZOOM : 1 + ZOOM;
      q.gain = this.gain;
    } else {
      // the search: the whole picture and thirds of it in turn (first where the hand was lost), some made brighter
      const i = this.n++;
      if (this.lost && now - this.lost.at < BACK_MS && i % 2 === 0) q = { ...this.lost.sq };
      else q = this.wide(aspect, i);
      // (a raised hand before one that lies on the desk)
      if (this.lost ? now - this.lost.at < 2 * BACK_MS : i < 2) q.floor = Math.max(0.75, this.lost ? this.lost.sq.y + 2.2 * this.lost.size : 0);
      q.gain = this.tries(i);
    }
    q.blur = q.gain > 1.2 ? 1.2 : 0;
    this.sq = q;
    return q;
  }

  // searching in the dark: brighter, as it is and half way in turn (what helps one camera spoils another's colours).
  // Never a bright picture made brighter still: a washed out face looks like a hand
  tries(i) {
    const turn = (i >> 1) % 3, l = this.light;
    if (l > 1) return turn === 0 ? l : turn === 1 ? 1 : Math.sqrt(l);
    return turn === 1 && this.lum < 110 ? Math.min(1.8, 170 / this.lum) : 1;
  }

  wide(aspect, i) {
    if (i % 2 === 0 || aspect < 1.1) return { x: aspect / 2, y: 0.5, side: Math.max(1, aspect) };
    return { x: [aspect / 2, 0.5, aspect - 0.5][(i >> 1) % 3], y: 0.5, side: 1 };
  }

  // what the tracker found in it: palm's middle and size (picture units), or null. Returns true while it only looks
  // elsewhere: this picture says nothing about the hand that plays
  saw(p, now) {
    const k = this.peek;
    if (k) {
      // (in the first picture the tracker still looks for the old hand; then for any, in the whole and in a third)
      if (++k.n === 1 || (!p && !k.got && k.n < 3)) return true;
      if (!p) {   // nothing there: back to the hand below
        this.peek = null;
        this.peekAt = now;
        this.hand = { ...k.hand, vx: 0, vy: 0, at: now };
        this.sq = k.sq;
        return true;
      }
      if (!k.got++) this.hand = null;
      if (k.got >= SURE) { this.peek = null; this.rest = -1; }
    }
    this.track(p, now);
    return !!this.peek;
  }
  track(p, now) {
    const h = this.hand;
    if (!p) {
      if (h) { this.lost = { at: now, size: h.size, sq: { x: h.x, y: h.y, side: Math.max(0.5, this.sq.side) } }; this.n = 0; }
      this.hand = null;
      return;
    }
    let vx = 0, vy = 0;
    if (h) {
      const dt = Math.max(0.004, (now - h.at) / 1000);
      vx = h.vx * 0.25 + ((p.x - h.x) / dt) * 0.75;
      vy = h.vy * 0.25 + ((p.y - h.y) / dt) * 0.75;
    }
    if (!h) { this.gain = this.sq.gain; this.ref = 0; }
    this.hand = { x: p.x, y: p.y, size: p.size, vx, vy, at: now };
    const lying = this.rest >= 0;   // (once it lies there, a tremble does not count)
    if (p.y > LOW - (lying ? 0.05 : 0) && Math.hypot(vx, vy) < STILL * p.size * (lying ? 2 : 1)) this.rest = this.rest < 0 ? now : this.rest;
    else { this.rest = -1; this.peeks = 0; }
  }

  // the brightness measured in the hand (or, searching, in the middle of the picture), 0..255
  lit(lum) {
    this.lum = lum = Math.max(1, lum);
    this.light = lum < DARK || (this.light > 1 && lum < LIT) ? Math.min(3, GOAL / lum) : 1;
    if (!this.hand) return;
    // (a hand that is seen well keeps what it was found with, until its light has really changed)
    if (!this.ref) this.ref = lum;
    else if (lum > this.ref * 1.7 || lum < this.ref / 1.7) { this.gain = this.light; this.ref = lum; }
  }
  // where to measure it: { x, y, side }
  meter(aspect) {
    const h = this.hand;
    return h ? { x: h.x, y: h.y, side: h.size * 0.9 } : { x: aspect / 2, y: 0.5, side: 0.8 };
  }
}

// ---- the square, cut out of the camera's picture (a VideoFrame or the <video>) on a canvas for the tracker
const METER_MS = 300, DOTS = 12;
const even = (v) => Math.round(v / 2) * 2;
export class Eye {
  constructor() {
    this.view = new View();
    const make = (n, o) => {
      const c = typeof OffscreenCanvas !== 'undefined' ? new OffscreenCanvas(n, n) : Object.assign(document.createElement('canvas'), { width: n, height: n });
      const g = c.getContext('2d', o);
      g.imageSmoothingEnabled = true;
      g.imageSmoothingQuality = 'medium';
      return { c, g };
    };
    this.big = make(SIDE, { alpha: false });
    this.dots = make(DOTS, { alpha: false, willReadFrequently: true });
    this.metered = -1e9;
    this.noRead = false;       // this camera's pictures cannot be read directly
  }
  reset() { this.view.reset(); }
  size(n) {
    const { c, g } = this.big;
    if (c.width === n) return;
    c.width = c.height = n;
    g.imageSmoothingEnabled = true;
    g.imageSmoothingQuality = 'medium';
  }

  cut({ c, g }, pic, w, h, q, filter) {
    const n = c.width, k = n / (q.side * h);
    g.filter = 'none';
    g.fillStyle = '#000';
    g.fillRect(0, 0, n, n);
    if (filter) g.filter = filter;
    // only what is in the picture (a source outside of it is an error in some browsers)
    const x0 = Math.max(0, (q.x - q.side / 2) * h), y0 = Math.max(0, (q.y - q.side / 2) * h);
    const x1 = Math.min(w, (q.x + q.side / 2) * h), y1 = Math.min(h, (q.y + q.side / 2) * h, (q.floor || 1) * h);
    if (x1 - x0 > 1 && y1 - y0 > 1) g.drawImage(pic, x0, y0, x1 - x0, y1 - y0, n / 2 + (x0 - q.x * h) * k, n / 2 + (y0 - q.y * h) * k, (x1 - x0) * k, (y1 - y0) * k);
  }

  // one picture: finds the hand in it. detect(picture) is the tracker; its answer comes back in the whole picture's
  // points (0..1). Two hands go two ways: then the whole picture, only made brighter when they are dark.
  look(pic, w, h, now, detect, two = false) {
    const aspect = w / h, v = this.view;
    const q = two ? { x: aspect / 2, y: 0.5, side: Math.max(1, aspect), gain: v.light > 1 ? v.tries(v.n) : 1, blur: 1 } : v.next(aspect, now);
    let r, landmarks;
    if (two && q.gain < 1.02) {
      r = detect(pic);
      landmarks = r.landmarks || [];
    } else {
      this.size(two ? 768 : SIDE);
      this.cut(this.big, pic, w, h, q, q.gain > 1.02 ? `blur(${q.blur}px) brightness(${q.gain.toFixed(2)})` : '');
      r = detect(this.big.c);
      landmarks = (r.landmarks || []).map((lm) => lm.map((p) => ({ x: (q.x + (p.x - 0.5) * q.side) / aspect, y: q.y + (p.y - 0.5) * q.side, z: (p.z * q.side) / aspect })));
    }
    const L = landmarks[0];
    let away = false;   // (this picture was a look somewhere else)
    if (two) { v.hand = null; if (!L) v.n++; }   // (seen: it stays with this brightness)
    else if (L) {
      const C = { x: 0, y: 0 };
      for (const i of [0, 5, 9, 13, 17]) { C.x += (L[i].x * aspect) / 5; C.y += L[i].y / 5; }
      const d = (a, b) => Math.hypot((L[a].x - L[b].x) * aspect, L[a].y - L[b].y);
      away = v.saw({ ...C, size: Math.max(0.02, d(0, 9), d(0, 5), 1.35 * d(5, 17)) }, now);
    } else away = v.saw(null, now);
    if (now - this.metered > METER_MS) {
      this.metered = now;
      this.meter(pic, w, h, v.meter(aspect));
    }
    return { ...r, landmarks, away };
  }

  // how bright it is there: the middle one of the points. Read from the picture's own memory, on the
  // side: asking the graphics chip for it would wait for all that the show has it draw
  meter(pic, w, h, m) {
    const say = (l) => { if (l.length) this.view.lit(l.sort((a, b) => a - b)[l.length >> 1]); };
    const f = pic.format || '';
    if (!this.noRead && typeof pic.clone === 'function' && /^(I4|NV12|RGB|BGR)/.test(f) && !pic.rotation && pic.visibleRect?.width === w) {
      const s = Math.max(16, Math.min(even(m.side * h), w & ~1, h & ~1));
      const x = pic.visibleRect.x + Math.max(0, Math.min((w - s) & ~1, even((m.x - m.side / 2) * h))), y = pic.visibleRect.y + Math.max(0, Math.min((h - s) & ~1, even((m.y - m.side / 2) * h)));
      const rect = { x, y, width: s, height: s }, c = pic.clone();
      const rgb = f[0] !== 'I' && f[0] !== 'N', by = Math.max(1, Math.floor(s / DOTS));
      let buf;
      try { buf = new Uint8Array(c.allocationSize({ rect })); } catch { c.close(); this.noRead = true; return; }
      c.copyTo(buf, { rect }).then(([p]) => {
        const l = [];
        for (let j = by >> 1; j < s; j += by) for (let i = by >> 1; i < s; i += by) {
          const o = p.offset + j * p.stride + i * (rgb ? 4 : 1);
          l.push(rgb ? (buf[o] + 2 * buf[o + 1] + buf[o + 2]) / 4 : (buf[o] - 16) * 1.16);
        }
        say(l);
      }, () => { this.noRead = true; }).finally(() => c.close());
      return;
    }
    this.cut(this.dots, pic, w, h, m, '');
    const px = this.dots.g.getImageData(0, 0, DOTS, DOTS).data, l = [];
    for (let i = 0; i < px.length; i += 4) l.push((px[i] + 2 * px[i + 1] + px[i + 2]) / 4);
    say(l);
  }
}

// ---- when a picture was taken: the camera's own clock is even, its arrival is not (a busy moment makes two pictures
// come close together, and the hand seems to jump). Fitted to the page's clock by the quickest arrivals.
export class CamClock {
  constructor() { this.off = null; this.last = -1; }
  // stamp: the picture's time in microseconds (or null), now: its arrival, ms. Returns ms on the page's clock.
  at(stamp, now) {
    if (!(stamp > 0)) return this.go(now);
    const t = stamp / 1000, off = now - t;
    if (this.off === null || Math.abs(off - this.off) > 250) this.off = off;       // (a new camera, or the clocks jumped)
    else this.off = off < this.off ? off : this.off + (off - this.off) * 0.002;
    return this.go(t + this.off);
  }
  go(t) { return (this.last = t > this.last ? t : this.last + 0.5); }
}
