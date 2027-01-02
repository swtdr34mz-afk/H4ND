/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
#include "PluginEditor.h"
#include "WindowSize.h"

namespace hui
{
Bar::Bar(H4ndProcessor &p) : proc(p)
{
    timerCallback();
    startTimerHz(6);
}

juce::Rectangle<float> Bar::box(int b) const
{
    static const float X[NB][2] = {{14, 40}, {60, 40}, {110, 380}, {500, 80}, {594, 136}, {744, 330}, {1494, 44}, {1546, 44}};
    return {X[b][0], 7.0f, X[b][1], (float)H - 14.0f};
}

void Bar::say(const juce::String &s)
{
    msg = s;
    msgUntil = juce::Time::getMillisecondCounter() + 4000;
    repaint();
}

void Bar::timerCallback()
{
    const int n = proc.getCurrentProgram();
    auto t = juce::String(n + 1).paddedLeft('0', 2) + "  " + proc.presetName() + (proc.edited() ? "  *" : "");
    const bool l = proc.linked();
    const auto to = proc.port.isEmpty() ? juce::String("MY DAW") : proc.port.toUpperCase() + (proc.portFailed() ? " (BUSY)" : "");
    if (t != shown || l != linked || to != shownTo || (msg.isNotEmpty() && juce::Time::getMillisecondCounter() > msgUntil)) {
        if (juce::Time::getMillisecondCounter() > msgUntil)
            msg.clear();
        shown = t;
        shownTo = to;
        linked = l;
        repaint();
    }
}

void Bar::paint(juce::Graphics &g)
{
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff15171a), 0, 0, juce::Colour(0xff0b0c0e), 0, (float)H, false));
    g.fillAll();
    g.setColour(juce::Colour(0xff00d4ff).withAlpha(0.35f));
    g.fillRect(0.0f, (float)H - 1.0f, (float)getWidth(), 1.0f);
    auto mouse = getMouseXYRelative().toFloat();
    for (int b = 0; b < NB; ++b) {
        auto r = box(b);
        bool over = isMouseOver() && r.contains(mouse);
        if (b == B_PRESET) {
            g.setColour(juce::Colour(0xff16181e));
            g.fillRoundedRectangle(r, 5.0f);
            g.setColour(juce::Colour(0xff00d4ff).withAlpha(over ? 0.8f : 0.45f));
            g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.2f);
            g.setColour(col::CYAN);
            g.setFont(lcdFont(22.0f));
            g.drawFittedText(shown, r.reduced(14, 0).withTrimmedRight(20).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            g.setColour(col::CYAN.darker(0.5f));
            g.setFont(font(15.0f, true));
            g.drawText(juce::String::fromUTF8("\xe2\x96\xbe"), r.removeFromRight(28.0f), juce::Justification::centred);
            continue;
        }
        g.setColour(juce::Colour(0xff00d4ff).withAlpha(over ? 0.14f : 0.05f));
        g.fillRoundedRectangle(r, 5.0f);
        g.setColour(juce::Colour(0xff00d4ff).withAlpha(over ? 0.9f : 0.5f));
        g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.2f);
        if (b == B_TO) {
            auto in = r.reduced(12, 0);
            g.setColour(juce::Colour(0xff9aa4ae));
            g.setFont(font(14.0f, true));
            g.drawText("PLAYS TO", in.removeFromLeft(76.0f), juce::Justification::centredLeft);
            g.setColour(col::CYAN);
            g.setFont(lcdFont(22.0f));
            g.drawFittedText(shownTo, in.withTrimmedRight(18).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            g.setFont(font(15.0f, true));
            g.drawText(juce::String::fromUTF8("\xe2\x96\xbe"), in.removeFromRight(14.0f), juce::Justification::centred);
            continue;
        }
        juce::String t = b == B_PREV ? juce::String::fromUTF8("\xe2\x97\x80") : b == B_NEXT ? juce::String::fromUTF8("\xe2\x96\xb6")
                         : b == B_SAVE ? "SAVE" : b == B_OPEN ? "OPEN H4ND" : b == B_SMALLER ? "A-" : "A+";
        auto tr = r;
        if (b == B_OPEN) {
            /* a lamp: lit while the app is linked */
            auto lamp = juce::Rectangle<float>(7.0f, 7.0f).withCentre({r.getX() + 14.0f, r.getCentreY()});
            g.setColour(linked ? col::GREEN : juce::Colour(0xff2a3138));
            g.fillEllipse(lamp);
            tr = r.withTrimmedLeft(18.0f);
        }
        g.setColour(col::PRINT);
        g.setFont(font(16.0f, true));
        g.drawFittedText(t, tr.toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
    g.setFont(font(14.5f, false));
    const auto line = juce::Rectangle<int>(1092, 0, 310, H);
    if (msg.isNotEmpty()) {
        g.setColour(col::CYAN);
        g.drawFittedText(msg, line, juce::Justification::centredLeft, 1, 0.85f);
    } else {
        g.setColour(juce::Colour(0xff8a939c));
        g.drawFittedText(juce::String::fromUTF8("right click a knob: MIDI learn"), line,
                         juce::Justification::centredLeft, 1, 0.85f);
    }
}

void Bar::presetMenu()
{
    juce::PopupMenu m;
    const int cur = proc.getCurrentProgram();
    const int nf = (int)h4nd::factoryPresets().size();
    m.addSectionHeader("FACTORY");
    for (int i = 0; i < nf; ++i)
        m.addItem(1 + i, juce::String(i + 1).paddedLeft('0', 2) + "  " + proc.getProgramName(i), true, cur == i);
    m.addSeparator();
    m.addSectionHeader("YOURS");
    if (proc.userPresets.empty())
        m.addItem(-1, "(none yet: SAVE makes one)", false);
    for (int i = nf; i < proc.getNumPrograms(); ++i)
        m.addItem(1 + i, juce::String(i + 1).paddedLeft('0', 2) + "  " + proc.getProgramName(i), true, cur == i);
    m.addSeparator();
    m.addItem(10000, "Save as...");
    m.addItem(10001, "Import a folder of presets...");
    m.addItem(10002, "Open the presets folder");
    m.addItem(10003, "Read the presets folder again");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(box(B_PRESET).toNearestInt())),
                    [this, here = juce::Component::SafePointer<juce::Component>(this)](int r) {
                        if (r == 0 || here == nullptr) return;   /* (nothing chosen, or the window was closed under the open menu: this is gone) */
                        if (r == 10000)
                            saveDialog();
                        else if (r == 10001) {
                            chooser = std::make_unique<juce::FileChooser>("A folder with H4ND LINK presets (.h4nd)",
                                                                          juce::File::getSpecialLocation(juce::File::userHomeDirectory));
                            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                                 [this](const juce::FileChooser &fc) {
                                                     auto f = fc.getResult();
                                                     if (f.isDirectory()) {
                                                         int n = proc.importFolder(f);
                                                         say(juce::String(n) + (n == 1 ? " preset" : " presets") + " imported");
                                                     }
                                                 });
                        } else if (r == 10002) {
                            auto f = H4ndProcessor::presetFolder();
                            f.createDirectory();
                            f.startAsProcess();
                        } else if (r == 10003)
                            proc.loadUserPresets();
                        else if (r >= 1)
                            proc.setCurrentProgram(r - 1);
                        timerCallback();
                    });
}

void Bar::saveDialog()
{
    dialog = std::make_unique<juce::AlertWindow>("SAVE PRESET", "How the hand plays (not the channel or the output: they stay with the project):",
                                                 juce::MessageBoxIconType::NoIcon);
    dialog->addTextEditor("name", proc.presetName(), "Name:");
    dialog->addButton("SAVE", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([this](int r) {
        if (r == 1 && dialog != nullptr) {
            auto name = dialog->getTextEditorContents("name");
            if (proc.saveUserPreset(name))
                say("Saved: " + name.trim().toUpperCase());
            else
                say("Could not save into " + H4ndProcessor::presetFolder().getFullPathName());
        }
        timerCallback();
    }), false);
}

void Bar::mouseDown(const juce::MouseEvent &e)
{
    int b = -1;
    for (int i = 0; i < NB; ++i)
        if (box(i).contains(e.position))
            b = i;
    switch (b) {
    case B_PREV: proc.stepPreset(-1); break;
    case B_NEXT: proc.stepPreset(1); break;
    case B_PRESET: presetMenu(); break;
    case B_SAVE: saveDialog(); break;
    case B_OPEN:
        juce::URL(H4ndProcessor::appUrl()).launchInDefaultBrowser();
        say("H4ND opens in your browser (Chrome or Edge): START CAMERA, and the lamp lights");
        break;
    case B_TO: if (onTo) onTo(this, localAreaToGlobal(box(B_TO).toNearestInt())); break;
    case B_SMALLER: if (onSize) onSize(-0.1f); break;
    case B_BIGGER: if (onSize) onSize(0.1f); break;
    default: break;
    }
    timerCallback();
    repaint();
}
} // namespace hui

H4ndEditor::H4ndEditor(H4ndProcessor &p) : AudioProcessorEditor(p), proc(p), panel(p)
{
    addAndMakeVisible(bar);
    addAndMakeVisible(holder);
    holder.addAndMakeVisible(panel);
    bar.onTo = [this](juce::Component *c, juce::Rectangle<int> r) { panel.outputMenu(c, r); };
    panel.say = [this](const juce::String &s) { bar.say(s); };
    zoom = std::make_unique<szoom::Driver>(holder, panel, (float)hui::Panel::W, (float)hui::Panel::H, hui::col::CYAN, hui::col::PRINT, &panel.sharp);
    zoom->setSections(panel.zoomSections());
    const double W = hui::Panel::W, H = hui::Panel::H + hui::Bar::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jlimit(0.4, 2.0, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    /* the very first time: its own size, at most 70 % of the screen (FL Studio puts a frame of its own round it) */
    const double first = juce::jlimit(0.4, juce::jmin(1.0, fit), juce::jmin(area.getWidth() * 0.7 / W, area.getHeight() * 0.7 / H));
    const double kept = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * fit), (int)(H * fit));
    if (auto *c = getConstrainer())
        c->setFixedAspectRatio(W / H);
    double s = keptSet ? kept : winsize::last("H4ND LINK", first);
    s = juce::jlimit(0.4, fit, s);
    bar.onSize = [this, fit](float d) {
        double sc = juce::jlimit(0.4, fit, (double)getWidth() / hui::Panel::W + d);
        setSize((int)std::lround(hui::Panel::W * sc), (int)std::lround((hui::Panel::H + hui::Bar::H) * sc));
    };
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found { return panel.find(c, pt); });
    addAndMakeVisible(help);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
}

H4ndEditor::~H4ndEditor()
{
    winsize::remember("H4ND LINK", (double)proc.uiScale.load());
    zoom.reset();
}

void H4ndEditor::resized()
{
    float s = (float)getWidth() / (float)hui::Panel::W;
    int barH = (int)std::lround(hui::Bar::H * s);
    bar.setTransform(juce::AffineTransform::scale(s));
    bar.setBounds(0, 0, hui::Panel::W, hui::Bar::H);
    holder.setBounds(0, barH, getWidth(), juce::jmax(1, getHeight() - barH));
    panel.setBounds(0, 0, hui::Panel::W, hui::Panel::H);
    if (zoom)
        zoom->resized();
    /* the ?: in the bar, left of A- */
    help.kofiSide(-1).place(1462.0f / hui::Panel::W, (float)barH * 0.5f / (float)juce::jmax(1, getHeight()), 30.0f / hui::Panel::W);
    help.toFront(false);
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("H4ND LINK", (double)s);
}
