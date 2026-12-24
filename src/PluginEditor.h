/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
/* The window: the bar on top (presets back / next, their list - a click -, SAVE, OPEN H4ND, a line for what just
 * happened, the ?, the size A- / A+) and the panel (ui/Panel.h) under it, scaled to the window's width. The window
 * keeps its shape; its size is kept with the project and as the start for new instances; the very first time it
 * opens as large as the screen allows. Section zoom: a click on a section's name. */
#pragma once
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "TipsText.h"
#include "ui/Panel.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "../common/SwtdPicture.h"

namespace hui
{
class Bar : public juce::Component, private juce::Timer
{
public:
    static constexpr int H = 46;
    explicit Bar(H4ndProcessor &p);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseMove(const juce::MouseEvent &) override { repaint(); }
    void mouseExit(const juce::MouseEvent &) override { repaint(); }
    std::function<void(float)> onSize;
    std::function<void(juce::Component *, juce::Rectangle<int>)> onTo;   /* (where the MIDI goes: the panel's menu) */
    void say(const juce::String &s);
    enum { B_PREV, B_NEXT, B_PRESET, B_SAVE, B_OPEN, B_TO, B_SMALLER, B_BIGGER, NB };
    juce::Rectangle<float> box(int b) const;

private:
    void timerCallback() override;
    void presetMenu();
    void saveDialog();
    H4ndProcessor &proc;
    juce::String shown, shownTo, msg;
    juce::uint32 msgUntil = 0;
    bool linked = false;
    std::unique_ptr<juce::AlertWindow> dialog;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace hui

class H4ndEditor : public juce::AudioProcessorEditor
{
public:
    explicit H4ndEditor(H4ndProcessor &);
    ~H4ndEditor() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0b0c0e)); }
    void resized() override;
    hui::Panel &getPanel() { return panel; }
    szoom::Driver &getZoom() { return *zoom; }

private:
    H4ndProcessor &proc;
    juce::SharedResourcePointer<hui::Shared> shared;
    hui::Bar bar{proc};
    juce::Component holder;
    hui::Panel panel;
    std::unique_ptr<szoom::Driver> zoom;
    swtd::Tips tips{this, "h4nd", kTips};
    swtd::HelpButton help{"h4nd"};
    bool sized = false;
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
};
