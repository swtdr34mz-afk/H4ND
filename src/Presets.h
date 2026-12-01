/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
/* A preset is how the hand plays: the CCs and their ranges, the chord (scale, key, octave, range, velocity), FREEZE,
 * hand 2, which hand, how soft. Not the MIDI channel or the output: those belong to the project's synth and stay. */
#pragma once
#include <juce_core/juce_core.h>
#include <map>
#include <vector>

namespace h4nd
{
struct Preset {
    juce::String name;
    std::map<juce::String, float> v;   /* parameter id -> plain value; missing ones: the default */
};

/* the parameters a preset holds (all but channel and the FREEZE button) */
const juce::StringArray &presetParams();
const std::vector<Preset> &factoryPresets();
juce::XmlElement toXml(const Preset &p);
bool fromXml(const juce::XmlElement &x, Preset &p);
} // namespace h4nd
