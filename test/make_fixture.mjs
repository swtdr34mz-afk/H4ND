// Makes test/fixture.txt: hands (the demo's, and random ones) run through the JS mapper with several settings, and
// the MIDI that came out. The plugin's tests (tests/mapper_tests.cpp) run the same frames through the C++ port and
// must get the same MIDI, event by event.
//   node test/make_fixture.mjs        (writes test/fixture.txt)
//   node test/make_fixture.mjs --check (fails if the file is not what the JS makes now)
import { writeFileSync, readFileSync } from 'node:fs';
import { Mapper, DEFAULTS } from '../web/js/mapper.js';
import { demoHands } from '../web/js/demo.js';
import { handFeatures } from '../web/js/features.js';

let seed = 12345;
const rnd = () => ((seed = (seed * 1103515245 + 12345) >>> 0) / 4294967296);

const SETS = [
  {},
  { hand: 2, scale: 1, root: 0, octave: 4, range: 1, freeze: 1, velMode: 0, vel: 90, smooth: 0 },
  { hand: 1, scale: 9, root: 5, range: 3, freeze: 0, hInv: 1, dCC: 11, dLo: 0, dHi: 100, smooth: 200 },
  { scale: 0, root: 2, octave: 2, range: 4, h2On: 0, nOn: 1, freeze: 2, smooth: 25 },
  { scale: 7, hOn: 0, dOn: 0, freezeBtn: 1 },
  { tOn: 1, pOn: 1, tLo: 100, tHi: 20, pInv: 1, h2On: 0 },
  { tOn: 1, tCC: 10, pOn: 1, pCC: 91, nOn: 0, smooth: 60, freeze: 2, tInv: 1 },
];
const lines = [];
const r6 = (v) => +v.toFixed(6);
SETS.forEach((set, si) => {
  const p = { ...DEFAULTS, ...set };
  lines.push('P ' + Object.keys(DEFAULTS).map((k) => `${k}=${p[k]}`).join(' '));
  const m = new Mapper(p);
  let t = 0;
  // the demo, twice round (and its gaps: frames with no hands)
  for (let i = 0; i < 1000; i++) {
    t += 16 + (i % 3);
    let hands = null;
    if (i % 7 !== 3) hands = demoHands(t + si * 777, 16 / 9).map((h) => handFeatures(h.pts, 16 / 9, h.side));
    if (i > 600 && i < 640) hands = [];
    const frame = hands ? { hands: hands.map((h) => ({ side: h.side, x: r6(h.x), y: r6(h.y), dist: r6(h.dist), fist: r6(h.fist), fingers: h.fingers, turn: r6(h.turn), pinch: r6(h.pinch) })) } : null;
    emit(m, frame, t);
  }
  // random hands: jumps, fists, fingers coming and going, hands lost
  for (let i = 0; i < 700; i++) {
    t += 5 + Math.floor(rnd() * 40);
    let frame = null;
    if (rnd() > 0.1) {
      const n = rnd() < 0.15 ? 0 : rnd() < 0.7 ? 1 : 2;
      const hands = [];
      for (let k = 0; k < n; k++) hands.push({ side: rnd() < 0.5 ? 'L' : 'R', x: r6(rnd()), y: r6(rnd()), dist: r6(rnd()), fist: r6(rnd()), fingers: Math.floor(rnd() * 6), turn: r6(rnd()), pinch: r6(Math.max(0, rnd() * 2 - 1)) });
      frame = { hands };
    }
    emit(m, frame, t);
  }
  function emit(mm, frame, tt) {
    const ev = mm.update(frame, tt);
    if (frame) lines.push(`F ${tt} ${frame.hands.length}` + frame.hands.map((h) => ` ${h.side} ${h.x} ${h.y} ${h.dist} ${h.fist} ${h.fingers} ${h.turn} ${h.pinch}`).join(''));
    else lines.push(`T ${tt}`);
    for (const e of ev) lines.push(e.type === 'cc' ? `E C ${e.cc} ${e.val}` : e.type === 'on' ? `E N ${e.note} ${e.vel}` : `E O ${e.note} 0`);
    lines.push(`S ${mm.frozen ? 1 : 0} ${mm.notes.join(',') || '-'} ${mm.chordName || '-'}`);
  }
});
const text = lines.join('\n') + '\n';
const file = new URL('./fixture.txt', import.meta.url);
if (process.argv.includes('--check')) {
  const old = readFileSync(file, 'utf8');
  if (old !== text) { console.error('test/fixture.txt is not what the JS mapper makes now: run node test/make_fixture.mjs'); process.exit(1); }
  console.log('fixture: up to date (' + lines.length + ' lines)');
} else {
  writeFileSync(file, text);
  console.log('wrote test/fixture.txt (' + lines.length + ' lines)');
}
