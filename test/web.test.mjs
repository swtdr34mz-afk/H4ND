import { readFileSync } from 'node:fs';
// The app's tests (node, no browser): the mapper's rules, the chord names, what the hand shows (the demo's hand at
// known moments), the scale's rails.   node test/web.test.mjs
import { Mapper, DEFAULTS, chordName, toBytes, cleanParams, SCALES, FIST_ON as FIST_ON_CHECK } from '../web/js/mapper.js';
import { handFeatures, HandTracks, SETTLE_MS, sizeOf, calib, CALIB } from '../web/js/features.js';
import { Space, HOLD_MS } from '../web/js/space.js';
import { View, CamClock } from '../web/js/view.js';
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

// ---- real hands: the points MediaPipe found in photos (a pointing finger, half and quite curled; a V sign and a thumb
// up, 43 pictures of a film). Two pictures between two signs have no right answer (null).
const REAL = JSON.parse(readFileSync(new URL('./real-hands.json', import.meta.url)));
const P3 = (a) => Array.from({ length: 21 }, (_, i) => ({ x: a[i * 3], y: a[i * 3 + 1], z: a[i * 3 + 2] }));
const asRaw = (h, side = h.side === 'Left' ? 'R' : 'L') => ({ pts: P3(h.lm).map((p) => ({ ...p, x: 1 - p.x })), world: P3(h.world).map((p) => ({ ...p, x: -p.x })), side, score: h.score });
{
  let right = 0, all = 0, fists = 0, wantFists = 0, wrongFists = 0;
  for (const h of REAL) {
    const r = asRaw(h), f = handFeatures(r.pts, h.aspect, r.side, r.world);
    if (h.fingers !== null) { all++; if (f.fingers === h.fingers) right++; else console.log('  ', h.name, 'shows', h.fingers, 'read', f.fingers); }
    if (h.fist === 1) { wantFists++; if (f.fist >= FIST_ON_CHECK) fists++; }
    if (h.fist === 0 && f.fist >= FIST_ON_CHECK) wrongFists++;
  }
  ok(right === all && all > 35, `real hands: fingers right in ${right} of ${all}`);
  ok(fists === wantFists && wrongFists === 0, `real hands: ${fists} of ${wantFists} fists, ${wrongFists} wrong ones`);
  // the same hand at the same distance, a V sign or a closed one: the volume must not jump
  const z = REAL.filter((h) => h.name[0] === 'g').map((h) => Math.log(sizeOf(P3(h.lm).map((p) => ({ x: p.x * h.aspect, y: p.y })))));
  const mid = z.reduce((a, b) => a + b) / z.length, sd = Math.sqrt(z.reduce((a, b) => a + (b - mid) ** 2, 0) / z.length);
  ok(sd < 0.045, `real hands: opening and closing moves the distance by ${(sd * 100).toFixed(1)} %`);
}

// ---- 240 hands more, counted by people: webcams (HandsDataset) and 200 students (Sign-Language-Digits-Dataset), both
// Apache 2.0; only their points are here. A pointed, a turned, a dark one among them: a few stay hard.
{
  const many = JSON.parse(readFileSync(new URL('./many-hands.json', import.meta.url)));
  let right = 0, fists = 0, wantFists = 0, wrongFists = 0, thumbs = 0, fives = 0;
  for (const h of many) {
    const f = handFeatures(P3(h.lm), h.a, 'R', P3(h.w));
    right += f.fingers === h.n;
    if (h.n === 0) { wantFists++; fists += f.fist >= FIST_ON_CHECK; } else wrongFists += f.fist >= FIST_ON_CHECK;
    if (h.n === 5) { fives++; thumbs += f.ext[0]; }
  }
  if (process.argv.includes('-v')) console.log(`many hands: ${right} of ${many.length}, thumbs ${thumbs} of ${fives}, fists ${fists} of ${wantFists}, wrong fists ${wrongFists}`);
  ok(right >= many.length * 0.965, `240 hands: fingers right in ${right}`);
  ok(thumbs >= fives - 1, `240 hands: the thumb of an open hand seen in ${thumbs} of ${fives}`);
  ok(fists >= wantFists - 1 && wrongFists <= 2, `240 hands: ${fists} of ${wantFists} fists, ${wrongFists} wrong ones`);
}

// ---- the square that goes along with the hand
{
  const A = 16 / 9, fps = 30;
  const run = (at, n, v = new View(), t = 0) => { let worst = 0, sq; const seen = []; for (let i = 0; i < n; i++) { t += 1000 / fps; const p = at(t / 1000), was = v.hand, wq = v.sq; sq = v.next(A, t); if (was && p) worst = Math.max(worst, Math.hypot((p.x - sq.x) - (was.x - wq.x), (p.y - sq.y) - (was.y - wq.y)) / p.size); seen.push({ ...sq }); v.saw(p, t); } return { v, t, sq, worst, seen }; };
  const still = run(() => ({ x: 0.9, y: 0.5, size: 0.2 }), 60);
  ok(Math.abs(still.sq.x - 0.9) < 0.08 && still.sq.side < 1.05 && still.sq.side > 0.7, 'the square closes in on the hand');
  const w0 = still.seen[45], w1 = still.seen[59];
  ok(w0.x === w1.x && w0.y === w1.y && w0.side === w1.side, 'a still hand: the square rests');
  // up and down half the picture in 0.3 s: how far the hand jumps in the square, against in the picture
  const mj = (u) => { u = Math.max(0, Math.min(1, u)); return u * u * u * (10 - 15 * u + 6 * u * u); };
  const y = (s) => { const u = s % 1.1; return 0.75 - 0.5 * (u < 0.55 ? mj(u / 0.3) : 1 - mj((u - 0.55) / 0.3)); };
  const quick = run((s) => ({ x: 0.9, y: y(s), size: 0.2 }), 90);
  ok(quick.worst < 0.42, `a quick hand jumps ${quick.worst.toFixed(2)} palms in the square (in the picture: 0.52)`);
  // lost: it looks where the hand was, then everywhere
  const v = quick.v;
  let t = quick.t;
  v.saw(null, t);
  const back = v.next(A, (t += 33));
  ok(Math.abs(back.x - 0.9) < 0.3 && back.side < 1.2, 'a lost hand: first where it was');
  const all = new Set();
  for (let i = 0; i < 30; i++) { v.saw(null, t); const q = v.next(A, (t += 33)); all.add(q.side.toFixed(2) + '@' + q.x.toFixed(2)); }
  ok(all.has('1.78@0.89') && all.has('1.00@0.50') && all.has('1.00@1.28') && all.has('1.00@0.89'), 'then in the whole picture and its thirds');
  // a hand lies on the desk, another is raised: the raised one plays, soon; alone, the lying one is kept
  for (const raised of [false, true]) {
    const u = new View(), low = { x: 0.5, y: 0.82, size: 0.15 }, up = { x: 1.2, y: 0.4, size: 0.2 };
    let s = 0, on = null, flush = false, quiet = 0, longest = 0, took = -1;
    for (let i = 0; i < 150; i++) {
      const q = u.next(A, (s += 33)), sees = (h) => Math.abs(h.x - q.x) < q.side / 2 && Math.abs(h.y - q.y) < q.side / 2 && h.y < (q.floor || 1);
      // (like the tracker: it holds on to its hand; gone, it says so once, then finds the first it sees)
      let p = on && sees(on) && !flush ? on : null;
      if (!p && !on) p = [low, raised && i > 60 ? up : null].find((h) => h && sees(h)) || null;
      on = p;
      quiet = u.saw(p, s) ? quiet + 1 : 0;
      longest = Math.max(longest, quiet);
      if (took < 0 && !quiet && p === up) took = (i - 60) * 33;
    }
    if (raised) ok(took > 0 && took < 900 && u.hand.y < 0.5, `a raised hand plays instead of the one on the desk, after ${took} ms`);
    else ok(u.hand && u.hand.y > 0.8 && longest <= 3, 'alone, a low hand keeps playing');
  }
  // brightness: searched with more light, as it is, and half way; found, it stays with what found it
  {
    const d = new View(), gains = new Set();
    let s = 0;
    d.lit(35);
    for (let i = 0; i < 12; i++) { gains.add(d.next(A, (s += 33)).gain.toFixed(2)); d.saw(null, s); }
    ok(gains.has('3.00') && gains.has('1.00') && gains.has('1.73'), 'a dark picture: brighter, as it is, half way');
    while (d.next(A, (s += 33)).gain !== 1) d.saw(null, s);
    const p = { x: 0.9, y: 0.5, size: 0.2 };
    d.saw(p, s); d.lit(33); d.next(A, (s += 33)); d.saw(p, s); d.lit(40);
    ok(d.next(A, (s += 33)).gain === 1, 'found as it is: left as it is');
    d.saw(p, s); d.lit(12);
    ok(d.next(A, (s += 33)).gain === 3, 'the light goes out: made brighter');
    d.saw(p, s); d.lit(140);
    ok(d.next(A, (s += 33)).gain === 1, 'the light is back');
  }
  // the camera's clock: even pictures, uneven arrivals
  const c = new CamClock();
  let last = 0, worst = 0;
  for (let i = 0; i < 200; i++) { const p = c.at(5e6 + i * 33333, 1000 + i * 33.333 + (i % 7 === 3 ? 18 : i % 5)); if (i > 20) worst = Math.max(worst, Math.abs(p - last - 33.333)); last = p; }
  ok(worst < 1, `the camera's clock is even (${worst.toFixed(2)} ms)`);
  ok(Math.abs(c.at(null, 9000) - 9000) < 1 && c.at(1e6, 9010) > 9000, 'no stamp or another camera: the clock goes on');
}

// ---- the hands from picture to picture
{
  const V = asRaw(REAL.find((h) => h.name === 'g05')), one = asRaw(REAL.find((h) => h.name === 'nocurl')), fist = asRaw(REAL.find((h) => h.name === 'g18'));
  const A = 4 / 3;
  // the same place for all of them, so only the shape changes
  const at = (h, x, y, side = 'R') => {
    const c = [0, 5, 9, 13, 17].reduce((a, i) => ({ x: a.x + h.pts[i].x / 5, y: a.y + h.pts[i].y / 5 }), { x: 0, y: 0 });
    return { ...h, side, pts: h.pts.map((p) => ({ x: p.x - c.x + x, y: p.y - c.y + y, z: p.z })) };
  };
  for (const fps of [60, 30]) {
    const T = new HandTracks(), dt = 1000 / fps;
    let t = 0, o;
    const go = (h, ms) => { const from = t; let hit = -1; const n0 = o?.f.fingers; for (; t < from + ms;) { t += dt; [o] = T.update([h], A, t); if (hit < 0 && o && o.f.fingers !== n0) hit = t - from; } return hit; };
    go(at(V, 0.5, 0.5), 500);
    ok(o.f.fingers === 2, `${fps} fps: two fingers`);
    const down = go(at(one, 0.5, 0.5), 400);
    ok(o.f.fingers === 1 && down <= SETTLE_MS + 2 * dt + 1, `${fps} fps: two to one finger in ${Math.round(down)} ms (0.1.3: 333 to 367)`);
    const up = go(at(V, 0.5, 0.5), 400);
    ok(o.f.fingers === 2 && up <= SETTLE_MS + 2 * dt + 1, `${fps} fps: one to two in ${Math.round(up)} ms`);
    // one wrong picture in the middle: nothing happens
    t += dt; [o] = T.update([at(fist, 0.5, 0.5)], A, t);
    ok(o.f.fingers === 2, `${fps} fps: one wrong picture changes nothing`);
    go(at(V, 0.5, 0.5), 200);
    // a closing hand: the fist is there before the count falls to nothing, so FREEZE catches the chord
    const m = new Mapper({ ...DEFAULTS, freeze: 1 });
    let cut = 0;
    for (let i = 0; i < 400 / dt; i++) {
      t += dt; [o] = T.update([at(i < 100 / dt ? V : fist, 0.5, 0.5)], A, t);
      const ev = m.update({ hands: [o.f] }, t);
      if (i >= 100 / dt) cut += ev.filter((e) => e.type === 'off').length;
    }
    ok(m.frozen && m.notes.length === 2 && cut === 0, `${fps} fps: a fist freezes the two notes, none cut`);
    // the tracker names the hand wrongly for a third of a second: the same hand goes on, no jump, no new hand
    const id = o.id, y0 = o.f.y;
    for (let i = 0; i < 300 / dt; i++) { t += dt; [o] = T.update([at(fist, 0.5, 0.5, 'L')], A, t); }
    ok(o.id === id && o.side === 'R' && Math.abs(o.f.y - y0) < 0.02, `${fps} fps: a wrong left / right is outvoted`);
    // lost for 200 ms and back: the same hand
    t += 200; [o] = T.update([at(fist, 0.52, 0.5)], A, t);
    ok(o && o.id === id, `${fps} fps: lost for a moment, the same hand`);
    // how far the height trails a moving hand (with the CC's own smoothing)
    const T2 = new HandTracks(), m2 = new Mapper(DEFAULTS);
    let y = 0.8, lag = 0;
    for (t = 0; y > 0.35;) { t += dt; y -= 0.5 * dt / 1000; [o] = T2.update([at(V, 0.5, y)], A, t); if (o) { m2.update({ hands: [o.f] }, t); lag = ((0.88 - y) / 0.62 - m2.cc.h.s) * 0.62 / 0.5 * 1000; } }
    if (process.argv.includes('-v')) console.log(`${fps} fps: down ${Math.round(down)} up ${Math.round(up)} lag ${Math.round(lag)}`);
    ok(lag < 45, `${fps} fps: the filter trails a moving hand by ${Math.round(lag)} ms`);
    // a still hand with the tracker's jitter (+-0.2 % of the picture): the CC rests
    const T3 = new HandTracks(), m3 = new Mapper(DEFAULTS);
    let seed = 7, moves = 0;
    const rnd = () => ((seed = (seed * 1103515245 + 12345) >>> 0) / 4294967296 - 0.5) * 0.004;
    for (t = 0; t < 3000;) { t += dt; [o] = T3.update([at(V, 0.5 + rnd(), 0.5 + rnd())], A, t); if (o) { const n = m3.update({ hands: [o.f] }, t).filter((e) => e.type === 'cc' && e.cc === 74).length; if (t > 500) moves += n; } }
    ok(moves < 40, `${fps} fps: a still hand, ${moves} small CC steps in 2.5 s`);
  }
  // two hands: they keep who is who when the tracker's order changes
  const T = new HandTracks();
  let t = 0, o;
  for (let i = 0; i < 30; i++) { t += 16; const a = at(V, 0.3, 0.5, 'L'), b = at(one, 0.75, 0.5, 'R'); o = T.update(i % 2 ? [a, b] : [b, a], A, t); }
  ok(o.length === 2 && o[0].id < o[1].id && new Set(o.map((h) => h.id)).size === 2 && o.every((h) => (h.f.x < 0.5) === (h.side === 'L')), 'two hands: who is who');
  // LATCH and legato, as before
  const m = new Mapper({ ...DEFAULTS, smooth: 0, freeze: 2 });
  const f = (fi, fingers, x = 0.5) => ({ hands: [{ side: 'R', x, y: 0.5, dist: 0.5, fist: fi, fingers }] });
  t = 0;
  for (let i = 0; i < 20; i++) m.update(f(0.9, 0), (t += 16));
  ok(m.frozen, 'a real fist does');
  const m2 = new Mapper({ ...DEFAULTS, smooth: 0 });
  m2.update(f(0, 1, 0.1), (t += 16));
  const ev = m2.update(f(0, 1, 0.9), (t += 16)).filter((e) => e.type !== 'cc');
  ok(ev.length === 2 && ev[0].type === 'on' && ev[1].type === 'off', 'a new note comes before the old one ends (legato)');
}

// ---- TURN and PINCH: how a hand leans, thumb and index finger together
{
  const A = 16 / 9, base = { x: 0.5, y: 0.7, size: 0.18, spread: 0.6, left: false };
  const pose = (o, side = 'R') => handFeatures(handPoints({ ...base, ext: [1, 1, 1, 1, 1], roll: 0, ...o, left: side === 'L' }, A), A, side);
  ok(pose({ roll: 0 }).turn === 0.5 || Math.abs(pose({ roll: 0 }).turn - 0.5) < 0.12, 'a hand held up straight: TURN in the middle');
  const L = pose({ roll: -0.5 }), R = pose({ roll: 0.5 });
  ok(Math.abs(R.lean - L.lean - 1) < 0.05, `a lean is measured as it is (${(R.lean - L.lean).toFixed(2)} of 1.00 rad)`);
  ok(L.turn < 0.25 && R.turn > 0.75, `leaning left and right: ${L.turn.toFixed(2)}, ${R.turn.toFixed(2)}`);
  ok(pose({ roll: 0.5, ext: [0, 0, 0, 0, 0] }).turn > 0.7, 'a fist turns too');
  ok(pose({ roll: 0.5, left: true }, 'L').turn > 0.7, 'the left hand leans to the same side');
  ok(pose({}).pinch < 0.1 && pose({ pinch: 1 }).pinch > 0.85, `PINCH: open ${pose({}).pinch.toFixed(2)}, together ${pose({ pinch: 1 }).pinch.toFixed(2)}`);
  ok(pose({ ext: [0, 0, 0, 0, 0] }).pinch === 0, 'a fist is no pinch');
  // what SET UP learned: the hand rests where it leans by itself
  calib.turn = 0.3;
  ok(Math.abs(pose({ roll: 0.3 }).turn - 0.5) < 0.12 && pose({ roll: -0.3 }).turn < 0.2, 'the learned lean is the middle');
  Object.assign(calib, CALIB);
  // a pinched hand that closes to a fist (FREEZE): what the pinch did stays, it does not jump back
  const T = new HandTracks();
  let t = 0, o, low = 1;
  const at = (ps) => { const pts = handPoints({ ...base, roll: 0, ...ps }, A); return { pts, side: 'R', score: 1, world: null }; };
  for (let i = 0; i < 40; i++) [o] = T.update([at({ ext: [1, 1, 1, 1, 1], pinch: 1 })], A, (t += 16));
  ok(o.f.pinch > 0.8, 'pinched, from picture to picture');
  for (let i = 0; i < 40; i++) { const e = Math.max(0, 1 - i / 8); [o] = T.update([at({ ext: [e, e, e, e, e], pinch: e })], A, (t += 16)); low = Math.min(low, o.f.pinch); }
  ok(low > 0.6, `closing to a fist keeps the pinch (${low.toFixed(2)})`);
  for (let i = 0; i < 40; i++) [o] = T.update([at({ ext: [1, 1, 1, 1, 1] })], A, (t += 16));
  ok(o.f.pinch < 0.1, 'an open hand lets go of it');
  // the chord stays while pinching, with PINCH on
  const m = new Mapper({ ...DEFAULTS, smooth: 0, pOn: 1, tOn: 1 });
  const f = (fingers, pinch, turn = 0.5) => ({ hands: [{ side: 'R', x: 0.5, y: 0.5, dist: 0.5, fist: 0, fingers, pinch, turn }] });
  t = 0;
  for (let i = 0; i < 6; i++) m.update(f(5, 0), (t += 16));
  const evs = [];
  for (let i = 0; i < 20; i++) evs.push(...m.update(f(i > 8 ? 3 : 4, Math.min(1, 0.25 + i / 10), 0.5 + i / 40), (t += 16)));
  ok(!evs.some((e) => e.type !== 'cc') && m.notes.length === 5, 'pinching changes no chord');
  ok(m.values.p === 127 && m.values.t > 115 && evs.some((e) => e.cc === 71) && evs.some((e) => e.cc === 1), 'TURN and PINCH as CC 71 and CC 1');
}

// ---- SET UP, step 2: far, near, up, down, each by keeping still
{
  const S = new Space();
  let t = 0, r;
  const hold = (o, ms = HOLD_MS + 200) => { let last; for (const end = t + ms; t < end;) { t += 16; const x = S.step({ fingers: 5, size: 0.1, cy: 0.5, lean: 0.2, ...o }, t); if (x.taken) return x; last = x; } return last; };
  ok(!hold({ fingers: 1 }).taken && S.now.part === 'far', 'a fist does not measure');
  ok(hold({ size: 0.12 }).taken === 'far', 'far is taken');
  ok(!hold({ size: 0.13 }).taken, 'near: it has to come nearer');
  ok(hold({ size: 0.3, cy: 0.55, lean: 0.24 }).taken === 'near', 'near is taken');
  r = hold({ size: 0.3, cy: 0.55 });
  ok(!r.taken && r.say === 'Higher', 'up: a hand that stays where it was is not up');
  let moving = false;
  for (let i = 0; i < 90; i++) moving ||= !!S.step({ fingers: 5, size: 0.2, cy: 0.55 - i * 0.003, lean: 0 }, (t += 16)).taken;
  ok(!moving, 'a hand on its way is not taken');
  ok(hold({ cy: 0.3, size: 0.2 }).taken === 'up', 'up is taken');
  S.step(null, (t += 16));
  ok(!hold({ cy: 0.4, size: 0.2 }).taken, 'down: far enough below up');
  r = hold({ cy: 0.7, size: 0.2, fingers: 3 });
  ok(r.taken === 'down' && r.calib.far < r.calib.near && r.calib.high > 0.3 && r.calib.high < 0.33 && r.calib.low < 0.7 && r.calib.low > 0.67 && Math.abs(r.calib.turn - 0.22) < 0.03, 'all four: ' + JSON.stringify(r.calib));
  // and it plays: up is the top, down the bottom of the filter's range
  Object.assign(calib, r.calib);
  const A = 16 / 9, y = (cy) => { const p = handPoints({ x: 0.5, y: 0.6, size: 0.18, roll: 0, ext: [1, 1, 1, 1, 1], spread: 0.6 }, A), f = handFeatures(p, A, 'R'); return handFeatures(p.map((q) => ({ ...q, y: q.y + cy - f.cy })), A, 'R').y; };
  ok(y(0.3) === 1 && y(0.7) === 0 && Math.abs(y(0.5) - 0.5) < 0.02, 'the learned height is the whole range');
  Object.assign(calib, CALIB);
  ok(new Space().step(null, 0).k === 0, 'no hand, nothing taken');
  // near held low in the picture: up has to go high enough that down is still in it
  const N = new Space();
  const hold2 = (size, cy) => { for (let i = 0; i < 80; i++) { const x = N.step({ fingers: 5, size, cy, lean: 0 }, (t += 16)); if (x.taken) return x; } return {}; };
  hold2(0.12, 0.8); hold2(0.3, 0.82);
  ok(!hold2(0.2, 0.7).taken && hold2(0.2, 0.52).taken === 'up' && !!hold2(0.2, 0.8).calib, 'a hand held low: down stays within reach');
  // SKIP after far and near: those two count, the height stays as it was
  const K = new Space();
  ok(Object.keys(K.calib()).length === 0, 'SKIP at once changes nothing');
  for (const size of [0.12, 0.3]) for (let i = 0; i < 80; i++) if (K.step({ fingers: 5, size, cy: 0.5, lean: 0 }, (t += 16)).taken) break;
  const c = K.calib();
  ok(c.far > 0.12 && c.near < 0.3 && !('high' in c) && !('low' in c), 'SKIP after near: far and near count');
}

// ---- the rails: every scale has places for its notes and the top root
for (const s of SCALES) ok(s.steps.length >= 5 && s.steps[0] === 0, s.name);

console.log(fails ? `${fails} of ${n} FAILED` : `all ${n} app tests passed`);
process.exit(fails ? 1 : 0);
