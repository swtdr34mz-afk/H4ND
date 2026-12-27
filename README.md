# H4ND · SWTD AUDIO

**Your hand is the controller.** The webcam sees your hand, no extra hardware: its **height** is the filter, its
**distance** the volume, its **side** the chord's root, your **fingers** play the chord, a **fist** freezes it. Lean it or
pinch, and it turns two more knobs. Like a
theremin, for every sound: any track in your DAW with **H4ND FX**, notes for your synths with **H4ND LINK**, hardware
over MIDI right from the browser.
Live it looks the part: neon bones, sparks from your fingertips, chord rings, a lightning arc between two hands, and
everything turning to ice when you freeze it. Free, no account, the camera picture never leaves your computer.

**Open H4ND:** [swtdr34mz-afk.github.io/H4ND](https://swtdr34mz-afk.github.io/H4ND/) (Chrome or Edge) ·
**H4ND FX and H4ND LINK for your DAW:** [Releases](https://github.com/swtdr34mz-afk/H4ND/releases/latest) ·
**All plugins in one app:** [P0RT4L](https://swtdr34mz-afk.github.io/#p0rt4l) ·
**Bugs & ideas:** [Discord](https://discord.gg/QEp8KqBcdG) · **Support:** [Ko-fi](https://ko-fi.com/swtdr34mz)

![H4ND FX](docs/fx.jpg)

## Start: three steps

1. Put the effect **H4ND FX** on a track (FL Studio: a mixer slot, Cubase: an insert) and click **OPEN H4ND**.
2. **START CAMERA**, hold your open hand far away, near, up, down.
3. **CONNECT**. Chrome asks once whether the page may reach apps on this device: that is the plugin, allow it.

Your hand plays the track, also while the DAW covers the browser (only do not minimise it).

## Three parts

- **The H4ND app** (in the browser): the camera, the hand tracking (Google's MediaPipe, on your graphics chip) and the
  show. It plays a MIDI port of your computer itself (a USB synth, an interface, a virtual port), with its own MAP.
- **H4ND FX** (VST3, AU, LV2; Windows, macOS, Linux): the effect. Height, distance, side, turn and pinch each move what you choose:
  FILTER, RESONANCE, VOLUME, REVERB or PAN, between two ends you set. A fist: FREEZE (the sound stands, your height still
  filters it) or MUTE. The hand gone: the track is as it was, sample for sample, or everything STAYs. No MIDI, no routing.
- **H4ND LINK** (VST3, AU, LV2; Windows, macOS, Linux): put it on a track in your DAW. While the app is open, the
  plugin finds it by itself and turns your hands into MIDI with its own settings. Several instances, several synths,
  each with their own CCs and chords. (Why the app: in many DAWs on the Mac a plugin gets no camera at all.)

## The hand

| Gesture | What it plays (to start with) |
|---|---|
| **Height** | a CC: CUTOFF (CC 74), between LOW and HIGH |
| **Distance** | a CC: VOLUME (CC 7), nearer is more, between FAR and NEAR |
| **Side** | the chord's root, on the scale (A minor pentatonic: no chord sounds wrong), over RANGE octaves |
| **Fingers** | the chord: 1 a note, 2 a fifth, 3 a triad, 4 a seventh, 5 a ninth |
| **Fist** | FREEZE: the chord rings, the CCs hold. LATCH: a fist on, a fist off. HOLD: while it is closed. OFF: a fist is silence |
| **Turn** (off to start with) | a CC: RESONANCE (CC 71). The hand leans left or right like the needle of a meter; upright is the middle |
| **Pinch** (off to start with) | a CC: MOD (CC 1). Thumb and index finger come together, the other fingers stay out; the chord stays |
| **Hand 2** | two more CCs: its height (MOD, CC 1) and its side (RESONANCE, CC 71) |

Every CC can be any CC (a click on its display), every range turned round (INVERT). The chord: 10 scales, any key,
octave and range, velocity fixed or from the distance. Chords off: the hand is a pure CC controller.

![H4ND LINK](docs/panel.jpg)

## H4ND LINK in your DAW

1. Put **H4ND LINK** on an instrument or MIDI track. It makes no sound itself.
2. Route its MIDI out to your synth: in Ableton a MIDI track with *MIDI From: [H4ND LINK's track]*, in Bitwig and
   Reaper the synth after it on the same track, in Logic a track with *Internal MIDI In*, in Cubase the synth's track's
   MIDI input. Or skip the DAW's routing: **PLAYS TO** sends straight to a MIDI port.
3. **OPEN H4ND** (or open the page yourself), **START CAMERA**. The LINK lamp lights, the SENSOR shows your hand.

The plugin listens on this computer only (127.0.0.1, ports 47861-47868, one per instance), and only H4ND's own page
and pages on your computer may connect: no other website can play your synths. Chrome may ask once whether the page
may connect to apps on this device: that is the plugin, allow it.

Every setting is a parameter: automation, and MIDI learn with a right click on any knob. 14 factory presets, your own
with SAVE (Documents / SWTD AUDIO / H4ND LINK Presets), a folder of them with *Import*. The channel and the output stay
with the project when a preset changes. The window: any size (it remembers), a click on a section's name zooms into
it, the **?** opens the manual and switches the tooltips.

## The app

- **START CAMERA** or **TRY THE DEMO** (a hand without a camera).
- **MIDI**: the port and channel the app plays itself; **MAP**: what it plays there (as on the plugin's panel).
- **CAM**: the camera as a dark ghost, clear, or not at all. **STAGE** (or **F**): only the show, full screen, for a
  projector or a stream. **SET UP**: your far, near, up and down, and where the hand plays. **Space**: freeze by hand.
- Good tracking: light on your hand (not behind it), palm to the camera, hand and forearm in the picture. How it works and
  how exact it is: [docs/tracking.md](docs/tracking.md).

## Building

```
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
```
JUCE 8 comes from GitHub (or `-DH4ND_JUCE_DIR=...`). The app is plain HTML and JavaScript in `web/`: serve the folder
(`python3 -m http.server -d web`) and open it; without `web/vendor/` it loads the tracker from the CDN.

Tests: `node test/web.test.mjs` (the app), `node test/make_fixture.mjs --check` and
`cmake -S tests -B build-tests && cmake --build build-tests && build-tests/mapper_tests test/fixture.txt` (the plugin's
mapper plays the app's hands event for event the same), `-DH4ND_SNAPSHOT=ON` builds `H4ndShot` (the panel as
pictures, the self test with a real socket).

## Credits

Hand tracking: [MediaPipe](https://github.com/google-ai-edge/mediapipe) by Google (Apache 2.0), loaded by the page.
Fonts: Fira Sans, Barlow Condensed, Space Grotesk, JetBrains Mono (SIL Open Font License). Built with JUCE.
H4ND by swtdr34mz · SWTD AUDIO. MPL-2.0.
