/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
#include "Presets.h"

namespace h4nd
{
const juce::StringArray &presetParams()
{
    static const juce::StringArray ids{"hand", "smooth", "hOn", "hCC", "hLo", "hHi", "hInv", "dOn", "dCC", "dLo", "dHi", "dInv", "nOn",
                                       "scale", "root", "octave", "range", "velMode", "vel", "freeze", "h2On", "h2yCC", "h2xCC",
                                       "tOn", "tCC", "tLo", "tHi", "tInv", "pOn", "pCC", "pLo", "pHi", "pInv"};
    return ids;
}

namespace
{
/* scales: 0 MAJOR 1 MINOR 2 DORIAN 3 PHRYGIAN 4 LYDIAN 5 MIXOLYDIAN 6 HARM MINOR 7 PENTA MAJOR 8 PENTA MINOR 9 CHROMATIC
 * keys: 0 C .. 9 A .. 11 B; freeze: 0 OFF 1 HOLD 2 LATCH */
Preset P(const char *name, std::initializer_list<std::pair<const char *, float>> v)
{
    Preset p;
    p.name = name;
    for (auto &kv : v)
        p.v[kv.first] = kv.second;
    return p;
}
} // namespace

const std::vector<Preset> &factoryPresets()
{
    static const std::vector<Preset> list = [] {
        std::vector<Preset> v;
        /* the default: a theremin for chords - cutoff up high, volume near, A minor pentatonic (no wrong chord) */
        v.push_back(P("THEREMIN CHORDS", {}));
        /* a pad that swells: expression instead of volume, slow, wide */
        v.push_back(P("PAD SWELL", {{"smooth", 180}, {"dCC", 11}, {"dLo", 20}, {"hLo", 25}, {"hHi", 110}, {"scale", 2}, {"root", 2}, {"octave", 3}, {"range", 2}, {"velMode", 0}, {"vel", 80}}));
        /* bass: low, one octave, single notes and fifths come naturally with one or two fingers */
        v.push_back(P("BASS HAND", {{"smooth", 30}, {"scale", 1}, {"root", 4}, {"octave", 1}, {"range", 1}, {"hLo", 20}, {"hHi", 100}, {"dCC", 11}, {"freeze", 1}}));
        /* no notes: the hand is a two-axis filter controller */
        v.push_back(P("FILTER HAND", {{"nOn", 0}, {"smooth", 40}, {"hLo", 0}, {"hHi", 127}, {"dCC", 71}, {"dLo", 0}, {"dHi", 110}, {"h2On", 0}}));
        /* the mod wheel in the air: height to CC 1, distance to expression */
        v.push_back(P("MOD WHEEL ARM", {{"nOn", 0}, {"hCC", 1}, {"hLo", 0}, {"hHi", 127}, {"dCC", 11}, {"dLo", 40}, {"smooth", 90}}));
        /* bright major chords in the middle of the keyboard */
        v.push_back(P("MAJOR KEYS", {{"scale", 0}, {"root", 0}, {"octave", 4}, {"range", 2}, {"smooth", 50}}));
        /* every semitone, three octaves, as a theremin is */
        v.push_back(P("CHROMATIC THEREMIN", {{"scale", 9}, {"root", 0}, {"octave", 3}, {"range", 3}, {"freeze", 0}, {"smooth", 20}}));
        /* a fist holds the drone: low, slow, latching */
        v.push_back(P("DRONE FREEZE", {{"scale", 8}, {"root", 2}, {"octave", 2}, {"range", 1}, {"smooth", 300}, {"velMode", 0}, {"vel", 85}, {"dCC", 11}}));
        /* floating lydian, cutoff only from the middle up */
        v.push_back(P("LYDIAN SPACE", {{"scale", 4}, {"root", 5}, {"octave", 3}, {"hLo", 50}, {"hHi", 127}, {"smooth", 120}}));
        /* dark: harmonic minor, phrygian colours on the second hand */
        v.push_back(P("NOIR MINOR", {{"scale", 6}, {"root", 11}, {"octave", 2}, {"range", 2}, {"smooth", 80}, {"h2yCC", 91}, {"h2xCC", 74}}));
        /* both hands as a controller: four CCs, no notes */
        v.push_back(P("TWO-HAND CONTROLLER", {{"nOn", 0}, {"hCC", 74}, {"dCC", 71}, {"h2yCC", 1}, {"h2xCC", 10}, {"smooth", 50}, {"hLo", 0}, {"hHi", 127}, {"dLo", 0}}));
        /* stabs: fixed velocity, no smoothing, HOLD freeze for staccato stops */
        v.push_back(P("STAB HOLD", {{"scale", 5}, {"root", 7}, {"octave", 3}, {"smooth", 0}, {"velMode", 0}, {"vel", 112}, {"freeze", 1}}));
        /* chords that sing: turned the resonance, pinched the mod wheel (vibrato, on most synths) */
        v.push_back(P("SINGING HAND", {{"scale", 8}, {"root", 9}, {"octave", 3}, {"range", 2}, {"smooth", 70}, {"tOn", 1}, {"tCC", 71}, {"tLo", 5}, {"tHi", 100}, {"pOn", 1}, {"pCC", 1}}));
        /* no notes: one hand on four knobs - cutoff, volume, resonance, the mod wheel */
        v.push_back(P("FOUR KNOBS", {{"nOn", 0}, {"smooth", 40}, {"hLo", 0}, {"hHi", 127}, {"h2On", 0}, {"tOn", 1}, {"tCC", 71}, {"pOn", 1}, {"pCC", 1}}));
        return v;
    }();
    return list;
}

juce::XmlElement toXml(const Preset &p)
{
    juce::XmlElement x("H4NDPRESET");
    x.setAttribute("name", p.name);
    for (auto &kv : p.v) {
        auto *e = x.createNewChildElement("P");
        e->setAttribute("id", kv.first);
        e->setAttribute("v", (double)kv.second);
    }
    return x;
}

bool fromXml(const juce::XmlElement &x, Preset &p)
{
    if (!x.hasTagName("H4NDPRESET"))
        return false;
    p = {};
    p.name = x.getStringAttribute("name").trim().substring(0, 40);
    for (auto *e : x.getChildWithTagNameIterator("P"))
        if (presetParams().contains(e->getStringAttribute("id")))
            p.v[e->getStringAttribute("id")] = (float)e->getDoubleAttribute("v");
    return p.name.isNotEmpty();
}
} // namespace h4nd
