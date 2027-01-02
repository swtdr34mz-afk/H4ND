# H4ND · changes

## Unreleased

## 2.5
- Closing the plugin window while a menu is open no longer risks a crash <!-- no-announce -->

## 2.4
- Fixed: closing a project, or taking H4ND LINK or H4ND FX off a track, could crash your DAW once in a while. Closing is safe now.

## 2.3
- **TURN:** lean your hand to the left or right, like the needle of a meter, and it moves one more thing: filter, resonance, volume, reverb or pan in H4ND FX, any CC in H4ND LINK. In H4ND FX it goes on while a fist holds the sound: turn the fist and the frozen sound follows.
- **PINCH:** bring thumb and index finger together for another one. The chord stays while you pinch, and a fist freezes the pinch as it is.
- Both are off to start with, so your projects play as they did. New presets show them: FIVE KNOBS and WAH FINGERS in H4ND FX, SINGING HAND and FOUR KNOBS in H4ND LINK.
- **SET UP learns your height too:** far, near, up, down, each by keeping your hand still for a second. The whole range now fits your arm, and TURN rests where your hand rests. SET UP is quicker as well: it no longer waits a second too long. Run it once more to use it.
- H4ND FX shows how far your hand leans and pinches, right below the picture.
- Fixed: FREEZE in the app (the card, or the space bar) now freezes H4ND FX and H4ND LINK too, not only the app's own MIDI port.
- Fixed: SET UP opens from the demo as well.
- Fixed: the neon hand in the app faded whenever a note's ring lit up.

## 2.2
- **Finger counting learned from 6300 real hands:** half as many wrong counts. The thumb of an open hand is seen now (every tenth was missed), a hand seen from the back or turned to the side reads right far more often.
- **Your other hand no longer takes over:** a hand resting on the mouse or the keys used to keep the tracker, and the raised one did nothing. Now the raised hand plays.
- **The tracker goes along with your hand:** it looks where the hand is going, not where it was, so quick moves stay on your hand.
- **Dark rooms:** a dark hand is made brighter before it is tracked. In my test with a dark, noisy picture the old version lost the hand most of the time, this one hardly ever.
- **Further away:** hands that were too small to be found are found now.
- **Smoother sound:** filter, volume and CCs move in an even line between two camera pictures instead of 30 small steps a second, and follow slow moves more closely.

## 2.1
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner one picture is stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 2.0
- **New: H4ND FX, an effect.** Put it on any track (FL Studio: a mixer slot, Cubase: an insert) and your hand plays that track: height moves the filter, distance the volume, a fist freezes the sound. No MIDI, no routing, works with every synth. Click what a move does to change it: filter, resonance, volume, reverb, pan.
- **The hand keeps playing behind your DAW.** The app used to stop tracking as soon as another window covered the browser. Now it goes on.
- **Tracking rebuilt:** finger rules measured on real hands (a folded thumb no longer counts as a finger), a change of fingers counts after about 0.1 s (it took 0.35 s), the filter follows more than twice as fast, a turned hand or a fist hardly moves the volume any more, left and right are no longer mixed up.
- **SET UP in three steps:** camera, show your hand far and near (nothing to click), choose where it plays. Everything else is under ADVANCED.
- The app shows how many pictures a second your camera sends, and says so when it is too dark or another program holds the camera.
- H4ND LINK: PLAYS TO at the top (your DAW or a MIDI port), with the steps for FL Studio, Cubase and Ableton Live.
- H4ND LINK is no longer put to sleep by a DAW that suspends silent plugins, and opens at a sensible size.
- One hand is tracked by default (quicker); TWO HANDS is under ADVANCED.

## 1.1
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.0
- Version 1.0: version numbers are now the same scheme across all plugins. <!-- no-announce -->

## 0.3
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 0.2.0
<!-- no-announce -->

- **New look:** dark glass panels with glowing edges and lit dot-matrix headings, the same style as the other SWTD AUDIO tools.

## 0.1.5
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 0.1.4
<!-- no-announce -->
- Mac: the installer now puts the VST3 into VST3/SWTDR34MZ, next to the other swtdr34mz plugins, and removes an older copy lying directly in VST3.

## 0.1.1
- Finger counting from how the joints bend (3D), so a turned or tilted hand counts right; a short vote over the last frames ignores a finger read wrong now and then (going from a chord back to one note no longer needs the hand to leave the picture).
- Steadier tracking: a One Euro filter on the points (calm when still, quick when moving), stricter hand detection, and with two hands the playing hand stays the playing hand.
- A fist must show no fingers: a curled hand that still shows fingers no longer freezes the chord by mistake.
- Legato: a new note starts before the old one ends, so mono synths (Repro-1, Moogs) glide on instead of cutting out.
- The root changes a little later at the border between two notes (less flicker between two roots).

## 0.1.0
- The H4ND app: your webcam turns your hand into a controller, in the browser (Chrome, Edge), no extra hardware.
- Height = a CC (cutoff), distance = a CC (volume), side = the chord's root on the scale, fingers = the chord (1 to 5 notes), fist = FREEZE (LATCH, HOLD or OFF), a second hand = two more CCs.
- The show: the camera as a dark ghost, neon bones, sparks and smoke from the fingertips, chord rings, the filter line, a lightning arc between two hands, ice when frozen; STAGE for full screen.
- The app plays a MIDI port itself (WebMIDI) with its own MAP, CALIBRATE for your room, a DEMO hand without a camera.
- H4ND LINK (VST3, AU, LV2; Windows, macOS, Linux): finds the open app by itself and plays your hands as MIDI in your DAW, each instance with its own settings.
- H4ND LINK: SENSOR screen with your hands live, CCs with ranges and INVERT, 10 scales, key, octave, range, velocity, FREEZE button, hand 2, SMOOTH, channel, MIDI straight to a port, PANIC, MIDI monitor.
- 12 presets, your own and a folder import; MIDI learn on every knob; section zoom; any window size, remembered; tooltips and the manual.
- Only H4ND's own page and pages on your computer may connect to H4ND LINK.
