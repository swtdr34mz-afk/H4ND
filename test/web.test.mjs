// The app's tests (node, no browser): the mapper's rules, the chord names, what the hand shows (the demo's hand at
// known moments), the scale's rails.   node test/web.test.mjs
import { Mapper, DEFAULTS, chordName, toBytes, cleanParams, SCALES, FIST_ON as FIST_ON_CHECK } from '../web/js/mapper.js';
import { handFeatures, FingerVote } from '../web/js/features.js';
import { demoHands, handPoints } from '../web/js/demo.js';

let fails = 0, n = 0;
const ok = (c, what) => { n++; if (!c) { fails++; console.log('FAIL ' + what); } };

// ---- the mapper
{
  const m = new Mapper({ ...DEFAULTS, smooth: 0, freeze: 2 });
  let t = 0;
  const one = (x, y, dist, fist, fingers, side = 'R') => ({ hands: [{ side, x, y, dist, fist, fingers }] });
  let ev = m.update(one(0.5, 0.5, 0.5, 0, 3), (t += 16));
  ok(ev.filter((e) => e.type === 'on').length === 3, 'three fingers: three notes');
  ok(m.values.h === 65 && m.values.d === 79, 'height and distance values');
  ok(m.chordName === 'Am' || m.chordName.length > 0, 'a chord name');
  for (let i = 0; i < 10; i++) m.update(one(0.5, 0.5, 0.5, 1, 0), (t += 16));
  ok(m.frozen && m.notes.length === 3, 'a fist freezes (LATCH)');
  for (let i = 0; i < 40; i++) m.update(one(0.5, 0.5, 0.5, 0, 5), (t += 16));
  ok(m.frozen && m.notes.length === 3, 'frozen: the chord stays when the hand opens');
  ev = m.update(one(0.9, 0.9, 0.9, 0, 5), (t += 16));
  ok(ev.length === 0, 'frozen: a moving hand sends nothing');
  for (let i = 0; i < 10; i++) m.update(one(0.9, 0.9, 0.9, 1, 0), (t += 16));
  ok(!m.frozen && m.notes.length === 0, 'a second fist lets go: silence');
  for (let i = 0; i < 3; i++) m.update(one(0.5, 0.5, 0.5, 0, 3), (t += 16));
  for (let i = 0; i < 10; i++) m.update(one(0.5, 0.5, 0.5, 1, 0), (t += 16));
  for (let i = 0; i < 3; i++) m.update(one(0.5, 0.5, 0.5, 0, 3), (t += 16));
  ok(m.frozen, 'LATCH again');
  for (let i = 0; i < 25; i++) m.update(null, (t += 16));
  ok(!m.frozen && m.notes.length === 0, 'LATCH: the hand gone lets go');
  m.update(one(0.05, 0.5, 0.5, 0, 2), (t += 16));
  ok(m.notes.length === 2 && m.notes[1] - m.notes[0] === 7, 'two fingers: a fifth');
  for (let i = 0; i < 25; i++) m.update(null, (t += 16));
  ok(m.notes.length === 0, 'a lost hand stops its notes');
  // HOLD
  m.setParams({ ...m.p, freeze: 1 });
  m.update(one(0.5, 0.5, 0.5, 0, 3), (t += 16));
  for (let i = 0; i < 10; i++) m.update(one(0.5, 0.5, 0.5, 1, 0), (t += 16));
  ok(m.frozen, 'HOLD: frozen while the fist is closed');
  for (let i = 0; i < 3; i++) m.update(one(0.5, 0.5, 0.5, 0, 3), (t += 16));
  ok(!m.frozen, 'HOLD: open, it plays again');
  // OFF: a fist is silence
  m.setParams({ ...m.p, freeze: 0 });
  m.update(one(0.5, 0.5, 0.5, 0, 3), (t += 16));
  for (let i = 0; i < 10; i++) m.update(one(0.5, 0.5, 0.5, 1, 0), (t += 16));
  ok(!m.frozen && m.notes.length === 0, 'OFF: a fist is silence');
  // the FREEZE button
  m.setParams({ ...m.p, freezeBtn: 1 });
  ok(m.frozen, 'the FREEZE button freezes');
  // LEFT / RIGHT
  const l = new Mapper({ ...DEFAULTS, hand: 1, smooth: 0 });
  l.update({ hands: [{ side: 'R', x: 0.1, y: 0.9, dist: 0.1, fist: 0, fingers: 1 }, { side: 'L', x: 0.9, y: 0.1, dist: 0.9, fist: 0, fingers: 5 }] }, 10);
  ok(l.notes.length === 5 && l.values.h2y === Math.round(0.9 * 127), 'LEFT plays, the right is hand 2');
  ok(JSON.stringify(toBytes({ type: 'cc', cc: 74, val: 100 }, 3)) === '[178,74,100]', 'MIDI bytes');
  ok(cleanParams({ hCC: 999, scale: -4, smooth: 'x' }).hCC === 127 && cleanParams({ scale: -4 }).scale === 0, 'settings are clamped');
}

// ---- chord names
ok(chordName([57, 60, 64]) === 'Am', 'Am');
ok(chordName([57, 60, 64, 67]) === 'Am7', 'Am7');
ok(chordName([60, 64, 67, 71]) === 'Cmaj7', 'Cmaj7');
ok(chordName([60, 62, 64, 67, 69]) === 'C6/9', 'C6/9');
ok(chordName([62, 64, 69]) === 'Dsus2', 'Dsus2');
ok(chordName([59, 62, 65, 69]) === 'Bm7b5', 'Bm7b5');
ok(chordName([57, 64]) === 'A5', 'A5');

// ---- what the hand shows: the demo's hand (fingers counted, a fist seen, height and distance)
{
  const f = (ms) => handFeatures(demoHands(ms, 16 / 9).find((h) => h.side === 'R').pts, 16 / 9, 'R');
  ok(f(1000).fingers === 3, 'demo 1 s: three fingers');
  ok(f(8400).fingers === 1, 'demo 8.4 s: one finger');
  ok(f(11000).fingers === 5, 'demo 11 s: five fingers');
  ok(f(12000).fist > 0.9 && f(12000).fingers === 0, 'demo 12 s: a fist');
  ok(f(2000).y > 0.8 && f(500).y < 0.45, 'demo: the hand rises');
  ok(f(7000).dist > 0.8 && f(4600).dist < 0.2, 'demo: the hand comes near');
  ok(f(8400).fist < FIST_ON_CHECK, 'one finger out is no fist');
  // a hand turned and mirrored (a left one) still counts its fingers
  for (const roll of [-0.5, 0, 0.5])
    for (const left of [false, true]) {
      const pts = handPoints({ x: 0.5, y: 0.7, size: 0.18, roll, ext: [1, 1, 1, 0, 0], spread: 0.6, left }, 16 / 9);
      ok(handFeatures(pts, 16 / 9, left ? 'L' : 'R').fingers === 3, `thumb + two, roll ${roll}${left ? ', left' : ''}`);
    }
}

// ---- tracking 2: the joints' bends (3D), the finger vote, the fist that needs a closed hand, legato
{
  const W = (pts) => pts.map((p) => ({ x: p.x * 16 / 9, y: p.y, z: 0 }));
  for (const [ms, want] of [[1000, 3], [8400, 1], [11000, 5], [12000, 0]]) {
    const h = demoHands(ms, 16 / 9)[0];
    ok(handFeatures(h.pts, 16 / 9, h.side, W(h.pts)).fingers === want, `3D: demo ${ms} ms, ${want} fingers`);
  }
  for (const roll of [-0.5, 0.5]) {
    const pts = handPoints({ x: 0.5, y: 0.7, size: 0.18, roll, ext: [1, 1, 1, 0, 0], spread: 0.6 }, 16 / 9);
    ok(handFeatures(pts, 16 / 9, 'R', W(pts)).fingers === 3, `3D: thumb + two, roll ${roll}`);
  }
  // five fingers, then one finger read with a two now and then (the bug: the chord stayed until the hand left)
  const v = new FingerVote();
  let t = 0, got = 0;
  for (let i = 0; i < 30; i++) got = v.apply('R', 5, (t += 16));
  ok(got === 5, 'vote: five');
  got = v.apply('R', 2, (t += 16));
  ok(got === 5, 'vote: one wrong frame changes nothing');
  let at = -1;
  for (let i = 0; i < 30; i++) { got = v.apply('R', i % 4 === 3 ? 2 : 1, (t += 16)); if (got === 1 && at < 0) at = i * 16; }
  ok(got === 1 && at >= 0 && at <= 200, `vote: one finger wins, flicker or not (after ${at} ms)`);
  const m = new Mapper({ ...DEFAULTS, smooth: 0, freeze: 2 });
  const one = (fist, fingers, x = 0.5) => ({ hands: [{ side: 'R', x, y: 0.5, dist: 0.5, fist, fingers }] });
  t = 0;
  for (let i = 0; i < 20; i++) m.update(one(0.9, 3), (t += 16));
  ok(!m.frozen, 'a curled hand still showing three fingers does not freeze');
  for (let i = 0; i < 20; i++) m.update(one(0.9, 0), (t += 16));
  ok(m.frozen, 'a real fist does');
  const m2 = new Mapper({ ...DEFAULTS, smooth: 0 });
  m2.update(one(0, 1, 0.1), (t += 16));
  const ev = m2.update(one(0, 1, 0.9), (t += 16)).filter((e) => e.type !== 'cc');
  ok(ev.length === 2 && ev[0].type === 'on' && ev[1].type === 'off', 'a new note comes before the old one ends (legato)');
}

// ---- the rails: every scale has places for its notes and the top root
for (const s of SCALES) ok(s.steps.length >= 5 && s.steps[0] === 0, s.name);

console.log(fails ? `${fails} of ${n} FAILED` : `all ${n} app tests passed`);
process.exit(fails ? 1 : 0);
