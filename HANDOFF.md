# HANDOFF (25.12.)

State: tracking made more exact on branch `tracking-2` (goes out as the next version by itself).

- How it works and all numbers: `docs/tracking.md`. New: `web/js/view.js` (the square that goes along with the hand).
- Finger weights: `FINGER`, `THUMB` in `web/js/features.js`, logistic regressions on 8 and 14 looks of a finger.
- Tests: `node test/web.test.mjs -v`, `tests/mapper_tests.cpp`, `tests/fx_tests.cpp`, the whole way `tests/camera.py`.
- After a change of `web/js/mapper.js` or `features.js`: `node test/make_fixture.mjs`.

- Opened by the DAW D4WN with `?d4wn`: no choice of where to, D4WN answers like H4ND LINK does (product `D4WN`). Test by hand: `tests/d4wn_page.py` (needs a D4WN build).

Open:
- With D4WN the page still shows chords in its own key, D4WN plays them in the key of the song: D4WN could send its key along.
- Not yet tried by a person: a real camera at 60 pictures a second, FL Studio, Cubase. Then fine tune SETTLE_MS, the filters.
- Next: two more moves for one hand, a pinch and a turn; a height range learned in SET UP.
- PHONE CAM (the phone as the camera, QR code, WebRTC): wanted.
- WHERE TO with the swtdr34mz synths as a list (needs a small listener in swtd-common, PIPAPO first).
- Ideas: chords struck by a flick, blending two presets with the hand.
