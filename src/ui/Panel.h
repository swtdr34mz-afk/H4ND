/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
/* H4ND LINK's panel, 1600 x 900 units, drawn as a real desktop box (Render.h): walnut cheeks, a front of finely
 * brushed aluminium anodised midnight blue-black, cream print, cyan displays behind smoked glass. The static parts (the
 * front, the cheeks, the print, grime, fingerprints, dust) are one picture, made again only when the size changes;
 * knobs, switches, buttons, LEDs and displays are their own components above it.
 *
 *  - SENSOR (top left): the hands as the app sees them, live, on a phosphor screen; the link (which port, how many
 *    frames a second), OPEN H4ND (the app in the browser).
 *  - HEIGHT, DISTANCE (top right): the CC each moves, its range (LOW / HIGH, FAR / NEAR), ON, INVERT; the value now.
 *  - CHORD: the chord sounding, the scale, KEY, OCTAVE, RANGE, VELOCITY (fixed or from the distance), CHORDS on / off.
 *  - FREEZE: the big FREEZE button (by hand), what a fist does (OFF, HOLD, LATCH).
 *  - HANDS: which hand plays (ANY, LEFT, RIGHT); hand 2 and its two CCs.
 *  - OUTPUT: SMOOTH, the MIDI channel, where the MIDI goes (through the DAW or a port), PANIC, the MIDI monitor.
 * A right click on any knob or switch opens the host's menu for its parameter (MIDI learn, automation). */
#pragma once
#include "../PluginProcessor.h"
#include "../SectionZoom.h"
#include "../SwtdHelp.h"
#include "Render.h"
#include <map>
#include <tuple>

namespace hui
{
/* the fonts and the switches' pictures, shared by all open windows, let go with the last */
struct Shared {
    Shared();
    juce::Typeface::Ptr semi, bold, cond;
    std::map<std::tuple<int, int, int, int>, juce::Image> toggles;
};
juce::Font font(float size, bool bold = true);
juce::Font lcdFont(float size);

namespace col
{
/* the glass look of the SWTD AUDIO tools */
const juce::Colour PRINT(0xffe9eef0), PRINT_SOFT(0xff8a929c), CYAN(0xff00d4ff), CYAN_DIM(0xff0c2a33), ICE(0xff9ff0ff), PINK(0xffc04dff),
    GREEN(0xff4dff9a), RED(0xffff5a4a), MIDNIGHT(0xff16181e), INK(0xff0a0b0d);
} // namespace col

/* ccName(74) = "CUTOFF" (empty for a CC without a common name) */
juce::String ccName(int cc);

class Panel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1600, H = 900;
    explicit Panel(H4ndProcessor &);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    void poll();
    std::vector<szoom::Section> zoomSections() const;
    szoom::Sharp sharp;
    std::function<void(const juce::String &)> say;   /* (a line in the bar above) */
    /* the tooltip's finder: the parameter or printed label under the mouse */
    swtd::Found find(juce::Component &c, juce::Point<int> pt);

    struct Knob;
    struct Switch;
    struct Btn;
    struct Led;
    struct Lcd;
    struct Sensor;
    struct Monitor;

    void ccMenu(const juce::String &id, juce::Component *target, const juce::String &title);
    void outputMenu(juce::Component *target, juce::Rectangle<int> at = {});
    void channelMenu(juce::Component *target);

private:
    std::unique_ptr<juce::AlertWindow> how;
    H4ndProcessor &proc;
    juce::SharedResourcePointer<dfui::Workers> workers;
    juce::SharedResourcePointer<Shared> shared;
    juce::Image bg;
    float bgScale = 0.0f, lastDensity = 0.0f;
    bool wasMoving = false;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Knob *> knobs;
    std::vector<Switch *> switches;
    std::vector<Btn *> buttons;
    std::vector<Led *> leds;
    std::vector<Lcd *> lcds;
    Sensor *sensor = nullptr;
    Monitor *monitor = nullptr;

    void build();
    juce::Image makeBackground(juce::Rectangle<float> area, float sc);
    void timerCallback() override { poll(); }
    Knob *knob(const juce::String &id, float cx, float cy, float d, dfui::KnobStyle st, uint32_t seed);
    Switch *toggle(const juce::String &id, int positions, float cx, float cy, uint32_t seed);

    template <typename T, typename... A> T *add(A &&...a)
    {
        auto p = std::make_unique<T>(std::forward<A>(a)...);
        T *raw = p.get();
        addAndMakeVisible(*raw);
        parts.push_back(std::move(p));
        return raw;
    }
};
} // namespace hui
