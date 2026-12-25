// H4ND - the show. Everything is drawn on one canvas, 60 times a second:
//  - the camera, mirrored, as a dark cyan ghost (or not at all: CAM)
//  - the field: the scale's notes as rails across the picture (the hand's side picks one), the filter line at the
//    hand's height, running across the whole width with its CC value
//  - smoke: a second, half-size canvas that keeps its last picture, fades it a little, lifts and widens it - every
//    fingertip and every spark leaves a trail in it
//  - the hand: neon bones, glowing tips, rings for the chord's notes, a shock wave for every new note
//  - two hands: a lightning arc between the palms
//  - FREEZE: time stops - the sparks hang in the air, the smoke stays, the hand's last shape stands as ice
// Colours: cyan when the filter is closed, through violet to hot pink when it is open; ice white when frozen.

import { TURN_WAY } from './features.js';

const BONES = [
  [0, 1], [1, 2], [2, 3], [3, 4],
  [0, 5], [5, 6], [6, 7], [7, 8],
  [5, 9], [9, 10], [10, 11], [11, 12],
  [9, 13], [13, 14], [14, 15], [15, 16],
  [13, 17], [0, 17], [17, 18], [18, 19], [19, 20],
];
const TIPS = [4, 8, 12, 16, 20];

const clamp01 = (v) => (v < 0 ? 0 : v > 1 ? 1 : v);
const lerp = (a, b, k) => a + (b - a) * k;
// the hue for a filter value 0..1: cyan -> violet -> pink
const hueFor = (v) => 186 + 140 * clamp01(v);

function glowSprite(hue, sat = 100, light = 62) {
  const c = document.createElement('canvas');
  c.width = c.height = 64;
  const g = c.getContext('2d');
  const r = g.createRadialGradient(32, 32, 0, 32, 32, 32);
  r.addColorStop(0, `hsla(${hue},${sat}%,${Math.min(96, light + 30)}%,1)`);
  r.addColorStop(0.18, `hsla(${hue},${sat}%,${light}%,0.85)`);
  r.addColorStop(0.5, `hsla(${hue},${sat}%,${light - 10}%,0.22)`);
  r.addColorStop(1, `hsla(${hue},${sat}%,${light - 20}%,0)`);
  g.fillStyle = r;
  g.fillRect(0, 0, 64, 64);
  return c;
}

export class Visuals {
  constructor(canvas) {
    this.c = canvas;
    this.g = canvas.getContext('2d', { alpha: false });
    this.trail = document.createElement('canvas');
    this.tg = this.trail.getContext('2d');
    this.sprites = new Map();
    this.ice = glowSprite(195, 60, 88);
    this.parts = [];
    this.waves = [];
    this.prevTips = new Map();
    this.frozenPose = null;
    this.freezeAt = -1;
    this.unfreezeAt = -1;
    this.chordAt = -1;
    this.chordShown = '';
    this.filterSm = 0.3;
    this.distSm = 0.5;
    this.camMode = 1;      // 0 off, 1 ghost, 2 clear
    this.w = this.h = 0;
    this.dpr = 1;
    this.seed = 1;
    this.tNow = 0;
  }

  sprite(hue) {
    const k = Math.round(hue / 6) * 6;
    let s = this.sprites.get(k);
    if (!s) this.sprites.set(k, (s = glowSprite(k)));
    return s;
  }

  rnd() {
    // (a small fast random, so the lightning does not need Math.random's quality)
    this.seed = (this.seed * 1664525 + 1013904223) >>> 0;
    return this.seed / 4294967296;
  }

  resize() {
    const dpr = Math.min(2, window.devicePixelRatio || 1);
    const w = Math.max(2, Math.round(this.c.clientWidth * dpr)), h = Math.max(2, Math.round(this.c.clientHeight * dpr));
    if (w === this.w && h === this.h) return;
    this.w = this.c.width = w;
    this.h = this.c.height = h;
    this.dpr = dpr;
    this.trail.width = Math.max(2, w >> 1);
    this.trail.height = Math.max(2, h >> 1);
  }

  // events from the app
  note(on) { if (on) this.waves.push({ t: this.tNow, x: this.palm?.x ?? 0.5, y: this.palm?.y ?? 0.5, hue: hueFor(this.filterSm) }); }
  freeze(on, hands) {
    if (on) {
      this.freezeAt = this.tNow;
      this.frozenPose = hands && hands.length ? hands.map((h) => h.pts.map((p) => ({ ...p }))) : this.frozenPose;
    } else {
      this.unfreezeAt = this.tNow;
      this.freezeAt = -1;
    }
  }

  // s: { hands: [{ pts, f, side, main }], video, frozen, chord, notes: [names], cc: { h, d } (0..127 or -1),
  //      ccNames: { h, d }, rails: [{ x0, x1, name, on }], fps }
  draw(s, now) {
    this.tNow = now;
    this.resize();
    const { g, tg, w, h } = this;
    const tw = this.trail.width, th = this.trail.height;
    const frozen = s.frozen;
    const main = s.hands.find((x) => x.main) || null;
    const filter = main ? clamp01(main.f.y) : this.filterSm;
    this.filterSm = lerp(this.filterSm, filter, 0.18);
    if (main) this.distSm = lerp(this.distSm, main.f.dist, 0.18);
    const hue = hueFor(this.filterSm);
    const P = (p) => ({ x: p.x * w, y: p.y * h });
    if (main) {
      const c = main.pts[9];
      this.palm = { x: (main.pts[0].x + c.x) / 2, y: (main.pts[0].y + c.y) / 2 };
    }

    // ---------------- the smoke (half size)
    tg.save();
    if (!frozen) {
      // lift, widen, fade
      tg.globalCompositeOperation = 'copy';
      tg.globalAlpha = 1;
      const z = 1.012;
      tg.drawImage(this.trail, (tw - tw * z) / 2, (th - th * z) / 2 - th * 0.004, tw * z, th * z);
      tg.globalCompositeOperation = 'source-over';
      tg.fillStyle = 'rgba(0,0,0,0.085)';
      tg.fillRect(0, 0, tw, th);
    }
    tg.globalCompositeOperation = 'lighter';
    // every fingertip of the playing hands sheds light into the smoke
    for (const hd of s.hands) {
      const hh = hd.main ? hue : 170;
      const spr = this.sprite(hh);
      TIPS.forEach((ti, i) => {
        const on = hd.f.ext ? hd.f.ext[i] : true;
        const p = hd.pts[ti];
        const r = (on ? 22 : 10) * (0.6 + this.distSm) * (tw / 900);
        tg.globalAlpha = frozen ? 0.0 : (on ? 0.62 : 0.2) * (hd.main ? 1 : 0.6);
        tg.drawImage(spr, p.x * tw - r, p.y * th - r, r * 2, r * 2);
      });
    }
    tg.restore();

    // ---------------- sparks
    if (!frozen) {
      for (const hd of s.hands) {
        const key = hd.side;
        const prev = this.prevTips.get(key);
        TIPS.forEach((ti, i) => {
          const on = hd.f.ext ? hd.f.ext[i] : true;
          if (!on) return;
          const p = hd.pts[ti];
          const vx = prev ? (p.x - prev[i].x) : 0, vy = prev ? (p.y - prev[i].y) : 0;
          const speed = Math.hypot(vx, vy);
          const n = Math.min(6, 1 + Math.floor(speed * 160) + (hd.main ? Math.round(this.distSm * 2) : 0));
          for (let k = 0; k < n && this.parts.length < 1800; k++) {
            this.parts.push({
              x: p.x + (this.rnd() - 0.5) * 0.004, y: p.y + (this.rnd() - 0.5) * 0.004,
              vx: vx * 0.35 + (this.rnd() - 0.5) * 0.0016, vy: vy * 0.35 + (this.rnd() - 0.5) * 0.0016 - 0.0006,
              life: 1, decay: 0.012 + this.rnd() * 0.02, hue: (hd.main ? hue : 170) + (this.rnd() - 0.5) * 30, size: 0.5 + this.rnd(),
            });
          }
        });
        this.prevTips.set(key, TIPS.map((ti) => ({ ...hd.pts[ti] })));
      }
    }
    if (!s.hands.length) this.prevTips.clear();

    // ---------------- the picture
    g.save();
    g.globalCompositeOperation = 'source-over';
    g.globalAlpha = 1;
    g.fillStyle = '#020406';
    g.fillRect(0, 0, w, h);

    // the camera, mirrored, as a ghost
    if (s.video && this.camMode > 0 && s.video.readyState >= 2) {
      const vw = s.video.videoWidth, vh = s.video.videoHeight;
      const k = Math.max(w / vw, h / vh);
      const dw = vw * k, dh = vh * k;
      g.save();
      g.translate(w, 0);
      g.scale(-1, 1);
      g.globalAlpha = this.camMode === 2 ? 0.85 : 0.3;
      g.filter = this.camMode === 2 ? 'contrast(1.1) brightness(0.7)' : 'grayscale(1) contrast(1.5) brightness(0.42)';
      g.drawImage(s.video, (w - dw) / 2, (h - dh) / 2, dw, dh);
      g.restore();
      g.filter = 'none';
      if (this.camMode === 1) {
        // tinted with the filter's colour
        g.globalCompositeOperation = 'color';
        g.globalAlpha = 0.9;
        g.fillStyle = frozen ? 'hsl(195,40%,50%)' : `hsl(${hue},90%,40%)`;
        g.fillRect(0, 0, w, h);
        g.globalCompositeOperation = 'source-over';
      }
    }

    // the field: the scale's rails, the floor grid
    const u = h / 1000;
    g.globalAlpha = 1;
    if (s.rails && s.rails.length) {
      const fontPx = Math.round(15 * u);
      g.font = `600 ${fontPx}px "Space Grotesk", system-ui, sans-serif`;
      g.textAlign = 'center';
      g.textBaseline = 'alphabetic';
      for (const r of s.rails) {
        const x0 = r.x0 * w, x1 = r.x1 * w;
        if (r.on) {
          const gr = g.createLinearGradient(0, 0, 0, h);
          gr.addColorStop(0, `hsla(${hue},100%,60%,0)`);
          gr.addColorStop(0.75, `hsla(${hue},100%,60%,${frozen ? 0.05 : 0.11})`);
          gr.addColorStop(1, `hsla(${hue},100%,60%,${frozen ? 0.1 : 0.22})`);
          g.fillStyle = gr;
          g.fillRect(x0, 0, x1 - x0, h);
        }
        g.fillStyle = r.on ? `hsla(${hue},100%,80%,0.95)` : 'rgba(150,210,230,0.32)';
        g.fillText(r.name, (x0 + x1) / 2, h - 12 * u);
        g.fillStyle = 'rgba(120,220,255,0.07)';
        g.fillRect(Math.round(x1), 0, Math.max(1, u), h);
      }
    }

    // the chord's name, big, when it changes - behind the hand, a backdrop
    if (s.chord !== this.chordShown) { this.chordShown = s.chord; this.chordAt = now; }
    if (this.chordShown) {
      const k = clamp01((now - this.chordAt) / 220);
      g.globalCompositeOperation = 'source-over';
      g.globalAlpha = (frozen ? 0.55 : 0.3) * (0.6 + 0.4 * k);
      g.textAlign = 'center';
      g.textBaseline = 'middle';
      const px = Math.round((230 + 50 * (1 - k)) * u);
      g.font = `700 ${px}px "Space Grotesk", system-ui, sans-serif`;
      g.shadowColor = frozen ? 'rgba(200,240,255,0.9)' : `hsla(${hue},100%,60%,0.9)`;
      g.shadowBlur = 30 * u;
      g.fillStyle = frozen ? '#f2fcff' : `hsl(${hue},100%,88%)`;
      g.fillText(this.chordShown, w / 2, h * 0.42);
      g.shadowBlur = 0;
      if (frozen) {
        g.font = `700 ${Math.round(22 * u)}px "JetBrains Mono", ui-monospace, monospace`;
        g.fillStyle = 'rgba(220,245,255,0.95)';
        g.fillText('F R O Z E N', w / 2, h * 0.42 + 160 * u);
      }
    }

    // the smoke over it
    g.globalCompositeOperation = 'lighter';
    g.globalAlpha = frozen ? 0.75 : 1;
    g.imageSmoothingEnabled = true;
    g.drawImage(this.trail, 0, 0, w, h);

    // sparks
    const spr0 = this.sprite(hue);
    for (let i = this.parts.length - 1; i >= 0; i--) {
      const q = this.parts[i];
      if (!frozen) {
        q.x += q.vx; q.y += q.vy;
        q.vx *= 0.97; q.vy = q.vy * 0.97 - 0.00004;
        q.life -= q.decay;
        if (q.life <= 0) { this.parts.splice(i, 1); continue; }
      }
      const tw2 = frozen ? 0.55 + 0.45 * Math.sin(now * 0.004 + i) : 1;
      const r = (3 + 9 * q.size * q.life) * u * (frozen ? 0.8 : 1);
      g.globalAlpha = Math.min(1, q.life * 1.3) * tw2;
      g.drawImage(frozen ? this.ice : (Math.abs(q.hue - hue) < 20 ? spr0 : this.sprite(q.hue)), q.x * w - r, q.y * h - r, r * 2, r * 2);
    }

    // the filter line at the hand's height, across the whole picture
    if (main && s.cc && s.cc.h >= 0) {
      const y = this.palm.y * h;
      const gr = g.createLinearGradient(0, 0, w, 0);
      gr.addColorStop(0, `hsla(${hue},100%,60%,0)`);
      gr.addColorStop(0.5, `hsla(${hue},100%,65%,0.55)`);
      gr.addColorStop(1, `hsla(${hue},100%,60%,0)`);
      g.globalAlpha = frozen ? 0.4 : 1;
      g.fillStyle = gr;
      g.fillRect(0, y - 1.5 * u, w, 3 * u);
      g.globalCompositeOperation = 'source-over';
      g.font = `700 ${Math.round(22 * u)}px "JetBrains Mono", ui-monospace, monospace`;
      g.textAlign = 'right';
      g.textBaseline = 'bottom';
      g.fillStyle = `hsla(${hue},100%,82%,0.95)`;
      g.fillText(`${s.ccNames?.h || 'CC'} ${String(s.cc.h).padStart(3, ' ')}`, w - 28 * u, y - 8 * u);
      g.globalCompositeOperation = 'lighter';
    }

    // lightning between two hands
    if (s.hands.length === 2 && !frozen) {
      const a = s.hands[0].pts[9], b = s.hands[1].pts[9];
      g.globalAlpha = 1;
      for (let pass = 0; pass < 2; pass++) {
        g.beginPath();
        const N = 18;
        for (let i = 0; i <= N; i++) {
          const k = i / N;
          const jx = i === 0 || i === N ? 0 : (this.rnd() - 0.5) * 0.05 * Math.sin(Math.PI * k);
          const jy = i === 0 || i === N ? 0 : (this.rnd() - 0.5) * 0.08 * Math.sin(Math.PI * k);
          const x = lerp(a.x, b.x, k) + jx, y = lerp(a.y, b.y, k) + jy - Math.sin(Math.PI * k) * 0.06;
          if (i === 0) g.moveTo(x * w, y * h); else g.lineTo(x * w, y * h);
        }
        g.strokeStyle = pass ? 'rgba(235,250,255,0.9)' : `hsla(${hue - 30},100%,60%,0.35)`;
        g.lineWidth = (pass ? 1.6 : 9) * u;
        g.stroke();
      }
    }

    // shock waves of new notes
    for (let i = this.waves.length - 1; i >= 0; i--) {
      const wv = this.waves[i];
      const k = (now - wv.t) / 900;
      if (k >= 1) { this.waves.splice(i, 1); continue; }
      g.globalAlpha = (1 - k) * 0.8;
      g.strokeStyle = `hsla(${wv.hue},100%,70%,1)`;
      g.lineWidth = (10 * (1 - k) + 1) * u;
      g.beginPath();
      g.arc(wv.x * w, wv.y * h, (40 + 520 * Math.pow(k, 0.6)) * u, 0, Math.PI * 2);
      g.stroke();
    }

    // the hands
    for (const hd of s.hands) this.hand(g, hd, hd.main ? hue : 170, u, frozen && hd.main ? 0.35 : 1);

    // the chord's rings around the palm
    if (main && s.notes && s.notes.length) {
      g.globalCompositeOperation = 'source-over';
      const cx = this.palm.x * w, cy = this.palm.y * h;
      const base = (150 + 120 * this.distSm) * u;
      s.notes.forEach((name, i) => {
        const r = base + i * 22 * u;
        const spin = now * 0.0004 * (i % 2 ? -1 : 1) * (frozen ? 0 : 1) + i;
        g.globalAlpha = frozen ? 0.5 : 0.85;
        g.strokeStyle = frozen ? 'rgba(220,245,255,0.9)' : `hsla(${hue + i * 12},100%,${66 + i * 4}%,1)`;
        g.lineWidth = 2 * u;
        g.setLineDash([18 * u, 10 * u + i * 4 * u]);
        g.lineDashOffset = spin * 60;
        g.beginPath();
        g.arc(cx, cy, r, 0, Math.PI * 2);
        g.stroke();
        g.setLineDash([]);
        const a = -Math.PI * 0.5 + spin;
        g.font = `700 ${Math.round(16 * u)}px "JetBrains Mono", ui-monospace, monospace`;
        g.textAlign = 'center';
        g.textBaseline = 'middle';
        g.fillStyle = frozen ? '#e8fbff' : `hsla(${hue + i * 12},100%,86%,1)`;
        g.fillText(name, cx + Math.cos(a) * r, cy + Math.sin(a) * r);
      });
    }

    // FREEZE: the hand's last shape, as ice; frost round the edges
    if (frozen && this.frozenPose) {
      const k = clamp01((now - this.freezeAt) / 400);
      g.globalCompositeOperation = 'lighter';
      for (const pts of this.frozenPose) this.hand(g, { pts, f: { ext: [1, 1, 1, 1, 1] } }, 195, u, 1, true);
      g.globalCompositeOperation = 'source-over';
      const vg = g.createRadialGradient(w / 2, h / 2, h * 0.35, w / 2, h / 2, h * 0.95);
      vg.addColorStop(0, 'rgba(180,230,255,0)');
      vg.addColorStop(1, `rgba(180,230,255,${0.22 * k})`);
      g.globalAlpha = 1;
      g.fillStyle = vg;
      g.fillRect(0, 0, w, h);
      // shards from the corners
      g.strokeStyle = `rgba(225,248,255,${0.35 * k})`;
      g.lineWidth = 1.2 * u;
      this.seed = 4242;
      for (let c = 0; c < 4; c++) {
        const ox = c % 2 ? w : 0, oy = c < 2 ? 0 : h;
        for (let i = 0; i < 9; i++) {
          let x = ox, y = oy;
          const ang = Math.atan2(h / 2 - oy, w / 2 - ox) + (this.rnd() - 0.5) * 1.4;
          const len = (90 + this.rnd() * 230) * u * k;
          g.beginPath();
          g.moveTo(x, y);
          for (let j = 0; j < 4; j++) {
            x += Math.cos(ang + (this.rnd() - 0.5) * 0.9) * len / 4;
            y += Math.sin(ang + (this.rnd() - 0.5) * 0.9) * len / 4;
            g.lineTo(x, y);
          }
          g.stroke();
        }
      }
    }
    // a flash as it freezes / thaws
    const flashK = Math.max(this.freezeAt > 0 ? 1 - (now - this.freezeAt) / 350 : 0, this.unfreezeAt > 0 ? 1 - (now - this.unfreezeAt) / 300 : 0);
    if (flashK > 0) {
      g.globalCompositeOperation = 'lighter';
      g.globalAlpha = flashK * 0.45;
      g.fillStyle = '#bfefff';
      g.fillRect(0, 0, w, h);
    }

    g.restore();
  }

  // PINCH: thumb and index finger tied together, the closer the brighter. TURN: an arc at the wrist, from where the
  // hand rests to how far it leans. Both only while the hand does it
  moves(g, hd, hue, u, alpha) {
    const { w, h } = this, { pts, f } = hd, at = (i) => [pts[i].x * w, pts[i].y * h];
    if (f.pinch > 0.03) {
      const [ax, ay] = at(4), [bx, by] = at(8);
      for (const [wide, l, a] of [[14, 60, 0.25], [4, 82, 0.95]]) {
        g.strokeStyle = `hsla(${hue + 60},100%,${l}%,${a * f.pinch * alpha})`;
        g.lineWidth = wide * u * (0.5 + f.pinch);
        g.beginPath(); g.moveTo(ax, ay); g.lineTo(bx, by); g.stroke();
      }
    }
    const t = (f.turn - 0.5) * 2;
    if (Math.abs(t) > 0.03) {
      const [wx, wy] = at(0), [mx, my] = at(9), cx = (wx + mx) / 2, cy = (wy + my) / 2;
      const r = Math.hypot(mx - wx, my - wy) * 0.95, to = Math.atan2(wy - cy, wx - cx), from = to - t * TURN_WAY, a = Math.min(1, Math.abs(t) * 3) * alpha;
      for (const [wide, l, k] of [[10, 60, 0.2], [3, 80, 0.9]]) {
        g.strokeStyle = `hsla(${hue + 60},100%,${l}%,${k * a})`;
        g.lineWidth = wide * u;
        g.beginPath(); g.arc(cx, cy, r, from, to, t < 0); g.stroke();
      }
      g.lineWidth = 3 * u;
      g.beginPath();
      for (const [ang, k] of [[from, 0.16], [to, 0.1]]) { g.moveTo(cx + Math.cos(ang) * r * (1 - k), cy + Math.sin(ang) * r * (1 - k)); g.lineTo(cx + Math.cos(ang) * r * (1 + k), cy + Math.sin(ang) * r * (1 + k)); }
      g.stroke();
    }
  }

  // one hand: neon bones (a wide soft stroke and a fine bright one), joints, the tips
  hand(g, hd, hue, u, alpha = 1, ice = false) {
    const { w, h } = this;
    const pts = hd.pts;
    g.save();
    g.globalAlpha = 1;   // (whatever was drawn before - a note's ring that fades - left its own behind: the hand faded with it)
    g.globalCompositeOperation = 'lighter';
    g.lineCap = 'round';
    g.lineJoin = 'round';
    const col = (l, a) => (ice ? `rgba(215,245,255,${a})` : `hsla(${hue},100%,${l}%,${a})`);
    for (const [wide, l, a] of [[16, 55, 0.12 * alpha], [6, 62, 0.35 * alpha], [2, 88, 0.95 * alpha]]) {
      g.strokeStyle = col(l, a);
      g.lineWidth = wide * u;
      g.beginPath();
      for (const [i, j] of BONES) {
        g.moveTo(pts[i].x * w, pts[i].y * h);
        g.lineTo(pts[j].x * w, pts[j].y * h);
      }
      g.stroke();
    }
    if (!ice && hd.main) this.moves(g, hd, hue, u, alpha);
    g.globalAlpha = alpha;
    g.fillStyle = col(90, 1);
    for (let i = 0; i < 21; i++) {
      g.beginPath();
      g.arc(pts[i].x * w, pts[i].y * h, (TIPS.includes(i) ? 5 : 3) * u, 0, Math.PI * 2);
      g.fill();
    }
    if (!ice) {
      const spr = this.sprite(hue);
      TIPS.forEach((ti, i) => {
        const on = hd.f.ext ? hd.f.ext[i] : true;
        const r = (on ? 34 : 14) * u;
        g.globalAlpha = (on ? 0.9 : 0.4) * alpha;
        g.drawImage(spr, pts[ti].x * w - r, pts[ti].y * h - r, r * 2, r * 2);
      });
    }
    g.restore();
  }
}
