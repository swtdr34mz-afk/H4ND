# HANDOFF (22.12.)

State: H4ND 2.0 on branch `h4nd-2` (tracking on a worker thread, H4ND FX, SET UP in three steps).

- Tracking: `web/js/track-worker.js` (thread), `web/js/features.js` (rules, `HandTracks`), measured on `test/real-hands.json`.
- H4ND FX: `core/FxEngine.h` (sound), `src/fx/` (plugin). Tests: `tests/fx_tests.cpp`, `H4ndFxShot --selftest`.
- The whole way, with a covered browser: `tests/camera.py` (runs in CI, job `panel`).

- Opened by the DAW D4WN with `?d4wn`: no choice of where to, D4WN answers like H4ND LINK does (product `D4WN`). Test by hand: `tests/d4wn_page.py` (needs a D4WN build).

Open:
- With D4WN the page still shows chords in its own key, D4WN plays them in the key of the song: D4WN could send its key along.
- Not yet tried by a person: a real camera at 60 pictures a second, FL Studio, Cubase. Then fine tune SETTLE_MS, the filters.
- Next: WHERE TO with the swtdr34mz synths as a list (needs a small listener in swtd-common, one plugin first).
- PHONE CAM (the phone as the camera, QR code, WebRTC).
- Ideas: chords struck by a flick of the hand, blending two presets with the hand.
