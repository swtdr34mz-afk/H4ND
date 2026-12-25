// The demo's hands as the app sends them to H4ND LINK (one JSON message a line, 60 a second, 21 s):
//   node tools/demo_frames.mjs > /tmp/demo_frames.jsonl
// The plugin's snapshot tool plays them into the plugin (its film, its tests).
import { demoHands, DEMO_LENGTH } from '../web/js/demo.js';
import { frameOf } from '../web/js/link.js';
import { HandTracks } from '../web/js/features.js';
const aspect = 16 / 9;
const lines = [], tracks = new HandTracks();
for (let f = 0; f < DEMO_LENGTH * 60; f++) {
  const t = (f * 1000) / 60;
  const hands = tracks.update(demoHands(t, aspect).map((h) => ({ ...h, world: null, score: 1 })), aspect, t);
  lines.push(frameOf(hands, t, aspect));
}
process.stdout.write(lines.join('\n') + '\n');
