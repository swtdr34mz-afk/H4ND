/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
/* H4ND FX's window, 1200 x 700 units, the glass look of the SWTD AUDIO tools (SwtdGlass.h). One look says it all: on
 * the left the hand (and, while the app is not linked, the three steps to get it), on the right what each move of the
 * hand does - one row each, HEIGHT -> FILTER, a click changes it -, below the sound. */
#pragma once
#include "../SectionZoom.h"
#include "../SwtdHelp.h"
#include "FxProcessor.h"
#include <functional>
#include <memory>
#include "../../common/SwtdPicture.h"

namespace fxui
{
struct Fonts {
    Fonts();
    juce::Typeface::Ptr bold;
};
class Panel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1200, H = 700;
    explicit Panel(FxProcessor &);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    std::vector<szoom::Section> sections() const;
    swtd::Found find(juce::Component &);
    void open();
    void refresh() { timerCallback(); }   /* (the pictures: no message loop runs there) */
    juce::Rectangle<float> helpSpot() const { return {1140.0f, 14.0f, 28.0f, 28.0f}; }

    struct Ctl;
    struct Knob;
    struct Seg;
    struct Drop;
    struct Push;
    struct Sensor;
    struct Row;

private:
    void timerCallback() override;
    void presetMenu(juce::Component *);
    void saveDialog();
    template <typename T, typename... A> T *add(A &&...a)
    {
        auto p = std::make_unique<T>(std::forward<A>(a)...);
        T *r = p.get();
        addAndMakeVisible(*r);
        parts.push_back(std::move(p));
        return r;
    }
    FxProcessor &proc;
    juce::SharedResourcePointer<Fonts> fonts;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Ctl *> ctls;
    std::unique_ptr<juce::AlertWindow> dialog;
    juce::String shownTrack;
};
} // namespace fxui

class FxEditor : public juce::AudioProcessorEditor
{
public:
    explicit FxEditor(FxProcessor &);
    ~FxEditor() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0a0b0d)); }
    void resized() override;
    fxui::Panel &getPanel() { return panel; }
    szoom::Driver &getZoom() { return zoom; }
    swtd::Tips &getTips() { return tips; }

private:
    FxProcessor &proc;
    juce::SharedResourcePointer<fxui::Fonts> fonts;
    juce::Component holder;
    fxui::Panel panel;
    szoom::Driver zoom;
    swtd::Tips tips;
    swtd::ValueEntry values;
    swtd::HelpButton help{"h4nd"};
    bool sized = false;
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
};
