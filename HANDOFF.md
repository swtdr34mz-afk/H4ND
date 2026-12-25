# HANDOFF (25.12.)

State: 2.2 is out. Branch `pinch-turn`: TURN and PINCH (two more moves for one hand), SET UP learns up and down; goes out as
the next version by itself. The homepage's manual and pictures for it: PR in the homepage repo, branch `h4nd-pinch-turn`.

- How it works and all numbers: `docs/tracking.md`. The square that goes along with the hand: `web/js/view.js`.
- Finger weights: `FINGER`, `THUMB` in `web/js/features.js`, logistic regressions on 8 and 14 looks of a finger.
- SET UP, step 2 (far, near, up, down): `web/js/space.js`, no page needed to test it.
- `web/js/mapper.js` and `core/Mapper.h` do the same: change both, then `node test/make_fixture.mjs`.
- Tests: `node test/web.test.mjs`, `tests/mapper_tests.cpp`, `tests/fx_tests.cpp`; with a browser and a film
  `tests/camera.py` (the whole way into the plugin), `tests/modes.py` (one and two hands, light and dark).
- Pictures: `H4ndFxShot shots 1 <frames>`, `H4ndShot <png> 1 <frames>`, frames from `node tools/demo_frames.mjs`.
- Released presets are not changed; new ones go to the end of the list.
- Opened by the DAW D4WN with `?d4wn`: no choice of where to, D4WN answers like H4ND LINK does (product `D4WN`). Test by
  hand: `tests/d4wn_page.py` (needs a D4WN build). D4WN does not know `turn` and `pinch` yet: it skips them.

Open:
- With D4WN the page still shows chords in its own key, D4WN plays them in the key of the song: D4WN could send its key along.
- Not yet tried by a person: a real camera at 60 pictures a second, FL Studio, Cubase, TURN and PINCH on real hands in play.
- PHONE CAM (the phone as the camera, QR code, WebRTC): wanted.
- WHERE TO with the swtdr34mz synths as a list (needs a small listener in swtd-common, PIPAPO first).
- Ideas: chords struck by a flick, blending two presets with the hand.
