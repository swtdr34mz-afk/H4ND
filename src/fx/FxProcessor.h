/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
/* H4ND FX - the effect: put it on a track, the hand moves the track's filter, volume, reverb and place, a fist freezes
 * it (core/FxEngine.h). No MIDI, no routing. The hands come from the H4ND app in the browser over the same link as
 * H4ND LINK's (LinkServer). */
#pragma once
#include "../../core/FxEngine.h"
#include "../LinkServer.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <map>

class FxProcessor : public juce::AudioProcessor
{
public:
    FxProcessor();
    ~FxProcessor() override;

    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void reset() override { engineReset = true; }
    bool isBusesLayoutSupported(const BusesLayout &) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "H4ND FX"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    /* (a frozen sound stands as long as the fist is closed, also when the track has stopped: never put to sleep) */
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }
    void updateTrackProperties(const TrackProperties &) override;

    int getNumPrograms() override { return (int)factory().size(); }
    int getCurrentProgram() override { return current; }
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int i) override { return i >= 0 && i < getNumPrograms() ? juce::String(factory()[(size_t)i].name) : juce::String(); }
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &) override;
    void setStateInformation(const void *, int) override;

    juce::AudioProcessorValueTreeState params;
    juce::RangedAudioParameter *param(const juce::String &id) const { return params.getParameter(id); }
    float value(const juce::String &id) const { return params.getRawParameterValue(id)->load(); }
    void setParam(const juce::String &id, float plain);

    /* ---- presets */
    struct Preset {
        const char *name, *what;
        std::map<juce::String, float> v;   /* (what is not here: its default) */
    };
    static const std::vector<Preset> &factory();
    static juce::File presetFolder();
    void loadPreset(const juce::File &);
    bool savePreset(const juce::String &name);
    juce::String presetName;

    /* ---- the link and what the panel shows */
    h4nd::LinkServer server;
    void receive(const char *data, size_t n);
    static juce::String appUrl() { return "https://swtdr34mz-afk.github.io/H4ND/?to=fx"; }
    struct Seen {
        h4nd::link::Parsed p;
        double at = -1.0e9;
    };
    Seen seen();
    bool linked() { return server.clients() > 0 || juce::Time::getMillisecondCounterHiRes() - seen().at < 600.0; }
    juce::String trackName() const { const juce::ScopedLock sl(textLock); return track; }
    std::atomic<int> fps{0};
    std::array<std::atomic<float>, (size_t)h4nd::Dest::Count> now{};
    std::atomic<double> appFreeze{-1e9};   /* when the app last said that its FREEZE is on (gone when the app is) */
    std::atomic<bool> frozen{false};
    std::atomic<float> presence{0.0f};
    std::atomic<float> uiScale{0.0f};   /* (0: never opened) */

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    h4nd::FxParams read() const;
    std::map<juce::String, std::atomic<float> *> raw;
    struct Fast {
        std::atomic<float> *dest[h4nd::MOVES], *from[h4nd::MOVES], *to[h4nd::MOVES], *filter, *reso, *reverb, *time, *fist, *over, *stay, *smooth, *out, *freeze, *hand;
    } f{};
    h4nd::FxEngine engine;
    std::atomic<bool> engineReset{false};
    juce::SpinLock inLock;
    Seen inbox;
    h4nd::FxHand hand;      /* (audio thread) */
    double handAt = -1.0e9; /* (audio thread) when a hand was last seen */
    std::atomic<double> fpsEma{0.0};
    std::vector<float> mono;
    juce::CriticalSection textLock;
    juce::String track, status;
    int current = 0;
};
