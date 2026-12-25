// H4ND - SET UP, step 2: the app learns the player's own space. Four places, each is taken by keeping the hand still for a
// second (there is no hand free for a mouse): far, near, up, down. From far and near it also learns how the hand leans by
// itself, so TURN rests where the hand rests.
export const HOLD_MS = 1100;          // a hand kept still this long is taken
export const FAR_NEAR = 1.35;         // near: the hand at least this much bigger than far
export const UP_DOWN = 0.25;          // down: at least this much of the picture below up
export const UP_LEAST = 0.55;         // up: the palm at least this high in the picture (0 is the top), so down is never out of it
const LEAN_MOST = 0.6;                // rad: a hand that leans more was held up like that by chance

export const PARTS = [
  { part: 'far', title: 'HOLD YOUR HAND FAR AWAY', text: 'Open hand to the camera, as far away as you want to play. That is quiet. Keep it still.' },
  { part: 'near', title: 'NOW HOLD IT NEAR', text: 'The same hand, as near as you want to play. That is loud. Keep it still.' },
  { part: 'up', title: 'NOW HOLD IT UP HIGH', text: 'Go back to the middle, then as high as you want to play: that opens the filter. Fingertips still in the picture. Keep it still.' },
  { part: 'down', title: 'AND DOWN LOW', text: 'As low as you want to play: that closes the filter. Rest your elbow on the desk if you like. Keep it still.' },
];
const mid = (v) => { const s = [...v].sort((a, b) => a - b); return s[s.length >> 1]; };

export class Space {
  constructor() { this.at = 0; this.got = {}; this.leans = []; this.begin(); }
  get now() { return PARTS[this.at]; }
  begin() { this.seen = []; }

  // f: the hand's features in a new picture, or null. -> { k: 0..1 how long it was kept still, say, taken: a place was
  // taken, calib: all four are known }
  step(f, now) {
    if (!f) { this.begin(); return { k: 0, say: 'I cannot see a hand yet' }; }
    const { part } = this.now, g = this.got, upDown = part === 'up' || part === 'down';
    let say = '';
    if (!upDown && f.fingers < 4) say = 'Open your hand';
    else if (part === 'near' && f.size < g.far.size * FAR_NEAR) say = 'Nearer';
    // (the hand is still where it was near: it has to go up first, if there is room - and high enough to have room below)
    else if (part === 'up' && f.cy > Math.min(UP_LEAST, Math.max(0.3, g.near.y - 0.08))) say = 'Higher';
    else if (part === 'down' && f.cy < g.up.y + UP_DOWN) say = 'Lower';
    if (say) { this.begin(); return { k: 0, say }; }
    this.seen.push({ t: now, size: f.size, y: f.cy, lean: f.lean });
    // how long it has been still, back from now: whatever was before the hand came to rest does not count
    let i = this.seen.length, lo = Infinity, hi = -Infinity;
    while (i > 0) {
      const v = upDown ? this.seen[i - 1].y : this.seen[i - 1].size;
      lo = Math.min(lo, v); hi = Math.max(hi, v);
      if (upDown ? hi - lo > 0.035 : hi / lo > 1.09) break;
      i--;
    }
    this.seen.splice(0, i);
    const k = Math.min(1, (now - this.seen[0].t) / HOLD_MS);
    if (k < 1) return { k, say: k > 0.15 ? 'Good, keep it there' : 'Keep it still' };
    g[part] = { size: mid(this.seen.map((s) => s.size)), y: mid(this.seen.map((s) => s.y)) };
    if (!upDown) this.leans.push(...this.seen.map((s) => s.lean));
    this.begin();
    if (this.at + 1 < PARTS.length) { this.at++; return { k: 0, say: '', taken: part }; }
    return { k: 1, say: 'Got it', taken: part, calib: this.calib() };
  }

  // (a little inside what was shown, so all ends are easy to reach)
  // What a SKIP leaves out is not in it: that stays as it was
  calib() {
    const { far, near, up, down } = this.got, c = {};
    if (near) Object.assign(c, { far: far.size * 1.05, near: near.size * 0.95, turn: Math.max(-LEAN_MOST, Math.min(LEAN_MOST, mid(this.leans))) });
    if (down) {
      const in_ = 0.03 * (down.y - up.y);
      Object.assign(c, { high: Math.max(0.15, up.y + in_), low: Math.min(0.95, down.y - in_) });
    }
    return c;
  }
}
