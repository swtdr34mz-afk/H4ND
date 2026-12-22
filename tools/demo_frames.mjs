// The demo's hands as the app sends them to H4ND LINK (one JSON message a line, 60 a second, 16 s):
//   node tools/demo_frames.mjs > /tmp/demo_frames.jsonl
// The plugin's snapshot tool plays them into the plugin (its film, its tests).
import { demoHands, DEMO_LENGTH } from '../web/js/demo.js';
import { HandTracks } from '../web/js/features.js';
const aspect = 16 / 9;
const lines = [], tracks = new HandTracks();
for (let f = 0; f < DEMO_LENGTH * 60; f++) {
  const t = (f * 1000) / 60;
  const hands = tracks.update(demoHands(t, aspect).map((h) => ({ ...h, world: null, score: 1 })), aspect, t);
  lines.push(JSON.stringify({
    type: 'frame', t: Math.round(t), aspect: +aspect.toFixed(4),
    hands: hands.map((h) => ({
      side: h.f.side, x: +h.f.x.toFixed(4), y: +h.f.y.toFixed(4), dist: +h.f.dist.toFixed(4), fist: +h.f.fist.toFixed(3), fingers: h.f.fingers,
      lm: h.pts.flatMap((p) => [+p.x.toFixed(3), +p.y.toFixed(3)]),
    })),
  }));
}
process.stdout.write(lines.join('\n') + '\n');
