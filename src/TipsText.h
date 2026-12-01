/* the tooltips' words, from the H4ND LINK manual (swtdr34mz-afk.github.io/manuals/h4nd/).
   Made by the manual tools: edit the manual's words there, not here. */
#pragma once
#include "SwtdHelp.h"

static const swtd::TipText kTips[] = {
    { "SENSOR", u8"Your hands as the H4ND app sees them, live. The line: the height and its CC." },
    { "LINK", u8"Whether the H4ND app is linked, how many pictures a second, which track." },
    { "OPEN H4ND", u8"Opens the H4ND app in your browser. START CAMERA there and this lights up." },
    { "HEIGHT CC", u8"What the hand's height moves. Click: cutoff, volume or any CC." },
    { "HEIGHT ON", u8"The height sends its CC, or not." },
    { "DISTANCE CC", u8"What the distance moves. Nearer is more." },
    { "DISTANCE ON", u8"The distance sends its CC, or not." },
    { "LOW", u8"The CC's value with the hand down low." },
    { "HIGH", u8"The CC's value with the hand up high." },
    { "FAR", u8"The CC's value with the hand far away." },
    { "NEAR", u8"The CC's value with the hand near the camera." },
    { "INVERT", u8"Turns it round: up is less, near is less." },
    { "CHORD", u8"The chord playing now, and its notes." },
    { "SCALE", u8"Which notes the hand plays. Click the arrows, or the name for the list." },
    { "KEY", u8"The scale's root note." },
    { "OCTAVE", u8"The octave the lowest root starts in." },
    { "RANGE", u8"How many octaves the hand's side covers, left to right." },
    { "VELOCITY", u8"How hard the notes play, when it is fixed." },
    { "VELOCITY FROM", u8"FIXED: always the same. DISTANCE: nearer plays harder." },
    { "CHORDS", u8"Chords from the fingers, or only the CCs." },
    { "FREEZE", u8"Everything stays as it is: the chord rings, the CCs hold. Click it, or make a fist." },
    { "FIST", u8"What a fist does. OFF: silence. HOLD: frozen while closed. LATCH: one fist on, the next off." },
    { "PLAYS", u8"Which hand plays: the first one seen, or always the left or the right. The other is hand 2." },
    { "HAND 2", u8"The other hand moves two more CCs, or nothing." },
    { "HAND 2 HEIGHT", u8"What hand 2's height moves." },
    { "HAND 2 SIDE", u8"What hand 2's side moves, left to right." },
    { "SMOOTH", u8"How softly the CCs follow the hand. 0: at once, every jitter." },
    { "CHANNEL", u8"The MIDI channel H4ND LINK plays on." },
    { "MIDI TO", u8"Through the DAW (route this track's MIDI to your synth), or straight to a MIDI port." },
    { "PANIC", u8"All notes off." },
    { "MIDI MONITOR", u8"The last MIDI H4ND LINK sent, newest on top." },
};
