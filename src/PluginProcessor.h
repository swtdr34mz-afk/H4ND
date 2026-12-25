/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
/* H4ND LINK - the processor. An instrument that makes no sound: it gets the hands from the H4ND app in the browser
 * (LinkServer: a socket on this computer only) and plays them as MIDI with its own settings - CCs from the height and
 * the distance, chords from the fingers and the side, FREEZE from a fist, two more CCs from a second hand (Mapper.h,
 * the same rules as the app's). The MIDI goes out through the DAW (route the plugin's MIDI to your synth) or straight
 * to a MIDI port. MIDI coming in passes through.
 *
 * Every setting is a parameter (automation, MIDI learn: a right click on any knob). The channel and the output are
 * kept with the project, not in the presets. */
#pragma once
#include "../core/Mapper.h"
#include "DirectOut.h"
#include "LinkServer.h"
#include "Presets.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>

class H4ndProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    H4ndProcessor();
    ~H4ndProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override { offPending = true; }
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    void processBlockBypassed(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "H4ND LINK"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    /* (it makes no sound: a DAW that puts silent plugins to sleep would stop the hand's notes) */
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }
    void updateTrackProperties(const TrackProperties &p) override;

    /* the presets: the factory's, then the user's (Documents/SWTD AUDIO/H4ND LINK Presets) */
    int getNumPrograms() override;
    int getCurrentProgram() override { return current; }
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    static juce::File presetFolder();
    void loadUserPresets();
    bool saveUserPreset(const juce::String &name);
    int importFolder(const juce::File &folder);
    void stepPreset(int d);
    std::vector<h4nd::Preset> userPresets;
    juce::String presetName() const { return currentName; }
    bool edited();

    /* ---- the parameters */
    juce::AudioProcessorValueTreeState params;
    juce::RangedAudioParameter *param(const juce::String &id) { return params.getParameter(id); }
    float value(const juce::String &id) const { return params.getRawParameterValue(id)->load(); }
    void setParam(const juce::String &id, float plain);

    /* ---- the output (message thread): empty = through the DAW */
    juce::String port;
    void setPort(const juce::String &p);
    bool portFailed() const { return port.isNotEmpty() && !direct.isOpen(port); }

    /* ---- the link */
    h4nd::LinkServer server;
    void receive(const char *data, size_t n);   /* a message from the app (a link thread; the tests call it too) */
    static juce::String appUrl() { return "https://swtdr34mz-afk.github.io/H4ND/?to=link"; }

    /* ---- what the panel shows */
    struct Seen {
        h4nd::link::Parsed p;
        double at = -1e9;   /* ms */
    };
    Seen seen();                              /* the last hands that came (a copy) */
    /* linked: a tab of the app is connected, or hands came a moment ago */
    bool linked() { return server.clients() > 0 || juce::Time::getMillisecondCounterHiRes() - seen().at < 600.0; }
    std::atomic<int> fps{0};
    std::array<std::atomic<int>, 6> valueNow{};   /* height, distance, hand 2 y, hand 2 x, turn, pinch (-1: none yet) */
    std::array<std::atomic<int>, 5> notesNow{};
    std::atomic<int> notesCount{0}, degreeNow{-1};
    std::atomic<double> appFreeze{-1e9};      /* when the app last said that its FREEZE is on (gone when the app is) */
    std::atomic<bool> frozenNow{false};
    std::atomic<int> midiOut{0};
    /* the MIDI monitor: the last messages sent (a ring the audio thread writes, the panel reads) */
    static constexpr int kMon = 64;
    std::array<std::atomic<juce::uint32>, kMon> mon{};   /* status << 16 | data1 << 8 | data2 */
    std::atomic<int> monPos{0};
    void panic() { offPending = true; }
    std::atomic<float> uiScale{1.0f};
    bool uiScaleSet = false;
    juce::String trackName() const;
    juce::String summary();                   /* "CUTOFF 74 · VOLUME 7 · CHORDS · CH 1" */
    bool isStandalone() const { return wrapperType == wrapperType_Standalone; }

private:
    juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void timerCallback() override;
    void applyPreset(const h4nd::Preset &p, const juce::String &name);
    h4nd::Preset currentSound();
    
    void emit(const h4nd::Events &ev, int channel, juce::MidiBuffer &midi, int slot);

    struct Raw {
        std::atomic<float> *hand, *smooth, *channel, *hOn, *hCC, *hLo, *hHi, *hInv, *dOn, *dCC, *dLo, *dHi, *dInv, *nOn, *scale, *root,
            *octave, *range, *velMode, *vel, *freeze, *freezeBtn, *h2On, *h2yCC, *h2xCC,
            *tOn, *tCC, *tLo, *tHi, *tInv, *pOn, *pCC, *pLo, *pHi, *pInv;
    } raw{};
    h4nd::Params readParams() const;

    h4nd::Mapper mapper;
    h4nd::Params lastParams;
    bool paramsSet = false;
    int lastChannel = 1, lastSlot = 0;
    h4nd::DirectOut direct;
    std::atomic<int> slot{0};
    std::atomic<bool> offPending{false};

    /* the hands, from the link thread to the audio thread and the panel */
    juce::SpinLock inLock;
    Seen inbox;
    std::atomic<int> inSeq{0};
    int lastSeq = 0;
    std::atomic<int> frameCount{0};
    double fpsEma = 0.0;   /* (a link thread) */
    juce::uint32 lastFpsAt = 0;

    juce::CriticalSection textLock;
    juce::String track, statusText;

    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
    int current = 0;
    juce::String currentName;
    h4nd::Preset loaded;
};
