/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
#include "FxEditor.h"
#include "../../common/SwtdPresets.h"
#include "../SwtdGesture.h"
#include "../WindowSize.h"
#include "../ui/SwtdGlass.h"
#include "BinaryData.h"

namespace gl = swtd::glass;
using juce::Colour;
using R = juce::Rectangle<float>;

static const swtd::TipText kFxTips[] = {
    {"HEIGHT MOVES", "What your hand moves when it goes up and down. Click to choose."},
    {"DISTANCE MOVES", "What your hand moves when it comes near or goes away. Click to choose."},
    {"SIDE MOVES", "What your hand moves when it goes left and right. Click to choose."},
    {"TURN MOVES", "What your hand moves when it leans left and right, like the needle of a meter. Works with a fist too. Click to choose."},
    {"PINCH MOVES", "What your hand moves when thumb and index finger come together, the other fingers open. Click to choose."},
    {"HEIGHT FROM", "Where it stands with the hand at the bottom. More than TO: the other way round."},
    {"HEIGHT TO", "Where it stands with the hand at the top."},
    {"DISTANCE FROM", "Where it stands with the hand far away."},
    {"DISTANCE TO", "Where it stands with the hand near."},
    {"SIDE FROM", "Where it stands with the hand on the left."},
    {"SIDE TO", "Where it stands with the hand on the right."},
    {"TURN FROM", "Where it stands with the hand leaning left. Half way: the hand as it stands by itself."},
    {"TURN TO", "Where it stands with the hand leaning right."},
    {"PINCH FROM", "Where it stands with the hand open."},
    {"PINCH TO", "Where it stands with thumb and index finger together."},
    {"FIST", "What a fist does: FREEZE holds the sound while it is closed, MUTE cuts it."},
    {"FREEZE", "Freezes the sound by hand, until you click again. The height still plays its filter."},
    {"PLAY OVER FREEZE", "On: the track goes on over the frozen sound. Off: the frozen sound stands alone."},
    {"FILTER TYPE", "LOW PASS: up is open. HIGH PASS: up is thin. DJ: open in the middle, dark below, thin above."},
    {"RESONANCE", "How much the filter sings at its edge. It stays tame in the highs."},
    {"REVERB", "The hall behind the track. A hand that moves REVERB takes over from this knob."},
    {"REVERB TIME", "How long the hall rings."},
    {"SMOOTH", "How softly everything follows the hand. Low: at once. High: it floats."},
    {"HAND GONE", "LET GO: the track is as it was without a hand. STAY: everything stays where the hand left it."},
    {"HAND", "Which hand plays. The app tracks one hand, two under ADVANCED."},
    {"OUTPUT", "The level after everything."},
    {"SENSOR", "Your hand as the H4ND app sees it, how it leans, and how near thumb and index finger are."},
    {"OPEN H4ND", "Opens the app with the camera in your browser (Chrome or Edge)."},
    {"PRESET", "INIT and five examples to learn from, and your own."},
    {"SAVE", "Saves how your hand plays as a preset of yours."},
};

namespace fxui
{
Fonts::Fonts() : bold(juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize)) {}
static juce::Font font(float h)
{
    juce::SharedResourcePointer<Fonts> f;
    return juce::Font(juce::FontOptions(f->bold).withHeight(h));
}
static void label(juce::Graphics &g, const juce::String &t, R r, float h = 14.0f, Colour c = gl::TEXT, juce::Justification j = juce::Justification::centred)
{
    g.setColour(c);
    g.setFont(font(h));
    g.drawFittedText(t, r.toNearestInt(), j, 1, 0.8f);
}
static const Colour SOFT(0xff9aa4ae), VIOLET(0xffc04dff), GREEN(0xff4dff9a), ICE(0xff9ff0ff);

/* what a place 0..1 of a destination means */
static juce::String meaning(int dest, float v, int filter)
{
    auto hz = [](float pos) {
        const float f = 45.0f * std::pow(19000.0f / 45.0f, pos);
        return f < 1000.0f ? juce::String((int)std::lround(f)) + " HZ" : juce::String(f / 1000.0f, 1) + " KHZ";
    };
    switch ((h4nd::Dest)dest) {
    case h4nd::Dest::Filter:
        if (filter == 0)
            return v > 0.995f ? juce::String("OPEN") : hz(v);
        if (filter == 1)
            return v < 0.005f ? juce::String("OPEN") : hz(v * 0.88f);
        return std::fabs(v - 0.5f) < 0.02f ? juce::String("OPEN") : v < 0.5f ? "LP " + juce::String((int)std::lround((0.5f - v) * 200.0f)) : "HP " + juce::String((int)std::lround((v - 0.5f) * 200.0f));
    case h4nd::Dest::Volume: return v < 0.03f ? juce::String("SILENT") : juce::String(40.0f * std::log10(v), 1) + " DB";
    case h4nd::Dest::Pan: return std::fabs(v - 0.5f) < 0.01f ? juce::String("MIDDLE") : (v < 0.5f ? "L " : "R ") + juce::String((int)std::lround(std::fabs(v - 0.5f) * 200.0f));
    case h4nd::Dest::Off: return "-";
    default: return juce::String((int)std::lround(v * 100.0f)) + " %";
    }
}

struct Panel::Ctl : juce::Component {
    juce::RangedAudioParameter *param = nullptr;
    juce::String name;
    std::unique_ptr<juce::ParameterAttachment> att;
    float v = 0.0f;   /* 0..1 */
    Ctl(juce::RangedAudioParameter *p, juce::String n) : param(p), name(std::move(n))
    {
        setTitle(name);
        if (param != nullptr) {
            att = std::make_unique<juce::ParameterAttachment>(*param, [this](float x) {
                v = param->convertTo0to1(x);
                repaint();
            });
            att->sendInitialUpdate();
        }
    }
    int index() const { return param != nullptr ? (int)std::lround(param->convertFrom0to1(v)) : 0; }
    void choose(int i) { att->setValueAsCompleteGesture((float)i); }
    /* the host's menu (MIDI learn, automation) */
    bool hostMenu(const juce::MouseEvent &e)
    {
        if (!e.mods.isPopupMenu())
            return false;
        if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>(); ed != nullptr && param != nullptr)
            if (auto *ctx = ed->getHostContext())
                if (auto m = ctx->getContextMenuForParameter(param))
                    m->showNativeMenu(ed->getMouseXYRelative());
        return true;
    }
    virtual void tick() {}
    void mouseEnter(const juce::MouseEvent &) override { repaint(); }
    void mouseExit(const juce::MouseEvent &) override { repaint(); }
};

struct Panel::Knob : Ctl {
    std::function<juce::String()> text;
    juce::String legend, shown;
    Colour col;
    bool bipolar = false, dragging = false;
    std::function<bool()> alive;
    bool live = true;
    float from = 0.0f;
    int y0 = 0;
    Knob(juce::RangedAudioParameter *p, juce::String n, juce::String leg, float cx, float cy, Colour c) : Ctl(p, std::move(n)), legend(std::move(leg)), col(c)
    {
        setBounds((int)(cx - 46.0f), (int)(cy - 34.0f), 92, 88);
    }
    /* (the window closed in the middle of a move) */
    ~Knob() override
    {
        if (dragging)
            swtd::gestureEnd(param);
    }
    void paint(juce::Graphics &g) override
    {
        const float a = live ? 1.0f : 0.35f;
        gl::ringKnob(g, {16.0f, 0.0f, 60.0f, 60.0f}, v, col.withMultipliedAlpha(isMouseOver(true) || dragging ? 1.0f : 0.92f), bipolar, !live);
        const bool val = (isMouseOver(true) || dragging) && text;
        label(g, val ? text() : legend, {0.0f, 60.0f, 92.0f, 20.0f}, 14.0f, (val ? ICE : gl::TEXT).withMultipliedAlpha(a));
    }
    void tick() override
    {
        const bool l = !alive || alive();
        if (l != live) {
            live = l;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(e))
            return;
        dragging = true;
        from = v;
        y0 = e.getScreenY();
        swtd::gestureBegin(param);   /* (counted: a wheel still turning keeps it one move) */
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (dragging)
            att->setValueAsPartOfGesture(param->convertFrom0to1(juce::jlimit(0.0f, 1.0f, from + (float)(y0 - e.getScreenY()) / (e.mods.isShiftDown() ? 900.0f : 200.0f))));
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (dragging)
            swtd::gestureEnd(param);
        dragging = false;
        repaint();
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu())
            att->setValueAsCompleteGesture(param->convertFrom0to1(param->getDefaultValue()));
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        const int st = swtd::wheelSteps(this, w);
        if (st == 0)
            return;
        swtd::gestureTouch(this, param);
        param->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, v + 0.02f * (float)st));
    }
};

/* a row of keys, one of them lit */
struct Panel::Seg : Ctl {
    juce::StringArray keys;
    Seg(juce::RangedAudioParameter *p, juce::String n, juce::StringArray k, R r) : Ctl(p, std::move(n)), keys(std::move(k)) { setBounds(r.toNearestInt()); }
    R key(int i) const
    {
        const float w = (float)getWidth() / (float)keys.size();
        return R(w * (float)i, 0.0f, w, (float)getHeight()).reduced(2.0f);
    }
    void paint(juce::Graphics &g) override
    {
        const auto m = getMouseXYRelative().toFloat();
        for (int i = 0; i < keys.size(); ++i) {
            const bool on = index() == i, over = isMouseOver() && key(i).contains(m);
            juce::Path b;
            b.addRoundedRectangle(key(i), 5.0f);
            const Colour c = on ? VIOLET : gl::CYAN;
            g.setColour(c.withAlpha(on ? 0.26f : over ? 0.12f : 0.04f));
            g.fillPath(b);
            gl::glowStroke(g, b, c.withAlpha(on ? 0.95f : over ? 0.7f : 0.4f), on ? 1.5f : 1.0f);
            label(g, keys[i], key(i).reduced(3.0f, 0.0f), 14.0f, on ? juce::Colours::white : gl::TEXT.withAlpha(0.8f));
        }
    }
    void mouseMove(const juce::MouseEvent &) override { repaint(); }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(e))
            return;
        for (int i = 0; i < keys.size(); ++i)
            if (key(i).contains(e.position) && i != index())
                choose(i);
    }
};

/* what a move of the hand does: the name large, a click opens the list */
struct Panel::Drop : Ctl {
    Drop(juce::RangedAudioParameter *p, juce::String n, R r) : Ctl(p, std::move(n))
    {
        setBounds(r.toNearestInt());
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(2.0f);
        juce::Path b;
        b.addRoundedRectangle(r, 6.0f);
        const bool off = index() == 0;
        const Colour c = off ? SOFT : gl::CYAN;
        g.setColour(c.withAlpha(isMouseOver() ? 0.16f : 0.07f));
        g.fillPath(b);
        gl::glowStroke(g, b, c.withAlpha(isMouseOver() ? 0.95f : 0.6f), 1.3f);
        gl::dotText(g, param->getCurrentValueAsText().toUpperCase(), r.reduced(14.0f, 0.0f).withTrimmedRight(18.0f), 17.0f, c, juce::Justification::centredLeft);
        juce::Path t;
        const float x = r.getRight() - 20.0f, y = r.getCentreY() - 3.0f;
        t.addTriangle(x - 6.0f, y, x + 6.0f, y, x, y + 7.0f);
        g.setColour(c);
        g.fillPath(t);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(e))
            return;
        juce::PopupMenu m;
        m.addSectionHeader(name);
        const auto all = param->getAllValueStrings();
        for (int i = 1; i < all.size(); ++i)
            m.addItem(i + 1, all[i], true, i == index());
        m.addSeparator();
        m.addItem(1, "OFF", true, index() == 0);
        juce::Component::SafePointer<Drop> me(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMinimumWidth(getWidth()), [me](int r) {
            if (r > 0 && me != nullptr)
                me->choose(r - 1);
        });
    }
};

/* a key: on / off for a parameter, or just a click */
struct Panel::Push : Ctl {
    std::function<void()> click;
    std::function<juce::String()> text;
    std::function<bool()> primary;
    juce::String t;
    Colour lit = VIOLET;
    bool dots = false, prim = false;
    float size = 14.0f;
    juce::Justification just = juce::Justification::centred;
    Push(juce::RangedAudioParameter *p, juce::String n, juce::String txt, R r) : Ctl(p, std::move(n)), t(std::move(txt))
    {
        setBounds(r.toNearestInt());
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(2.0f);
        const bool on = param != nullptr && v > 0.5f, over = isMouseOver();
        const Colour c = on ? lit : gl::CYAN;
        juce::Path b;
        b.addRoundedRectangle(r, 6.0f);
        g.setColour(c.withAlpha(on || prim ? 0.27f : over ? 0.13f : 0.05f));
        g.fillPath(b);
        gl::glowStroke(g, b, c.withAlpha(on || prim ? 1.0f : over ? 0.8f : 0.45f), on || prim ? 1.7f : 1.1f);
        if (dots)
            gl::dotText(g, t, r.reduced(10.0f, 0.0f), size, on || prim ? c.brighter(0.4f) : c);
        else
            label(g, t, r.reduced(9.0f, 0.0f), size, on || prim ? juce::Colours::white : gl::TEXT.withAlpha(0.88f), just);
    }
    void tick() override
    {
        const auto n = text ? text() : t;
        const bool p = primary && primary();
        if (n != t || p != prim) {
            t = n;
            prim = p;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(e))
            return;
        if (param != nullptr)
            choose(v > 0.5f ? 0 : 1);
        else if (click)
            click();
    }
};

/* the place a thing has now, between its FROM and TO: a line that lives, its value beside it */
struct Panel::Row : Ctl {
    FxProcessor &proc;
    int s;
    float shown = -1.0f, here = -1.0f;
    juce::String txt;
    Row(FxProcessor &p, int src, R r) : Ctl(nullptr, ""), proc(p), s(src)
    {
        setBounds(r.toNearestInt());
        setInterceptsMouseClicks(false, false);
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat();
        label(g, txt, r.removeFromTop(26.0f), 18.0f, here > 0.5f ? ICE : SOFT, juce::Justification::centredLeft);
        gl::bar(g, r.withTrimmedTop(4.0f).withHeight(13.0f), juce::jmax(0.0f, shown), here > 0.5f ? gl::CYAN : SOFT.withAlpha(0.6f));
    }
    void tick() override
    {
        static const char *id[h4nd::MOVES] = {"hDest", "dDest", "xDest", "tDest", "pDest"};
        const int d = (int)proc.value(id[s]);
        const float val = d > 0 ? proc.now[(size_t)d].load() : 0.0f, h = proc.presence.load();
        const auto t = meaning(d, val, (int)proc.value("filter"));
        if (std::fabs(val - shown) > 0.002f || t != txt || (h > 0.5f) != (here > 0.5f)) {
            shown = val, here = h, txt = t;
            repaint();
        }
    }
};

/* the hand - or the way to get it here */
struct Panel::Sensor : Ctl {
    FxProcessor &proc;
    double lastAt = -1.0;
    int lastState = -1;
    bool lastFrozen = false;
    Sensor(FxProcessor &p, R r) : Ctl(nullptr, "SENSOR"), proc(p) { setBounds(r.toNearestInt()); }
    int state()   /* 0 no port, 1 not linked, 2 linked, no hand, 3 a hand */
    {
        if (!proc.linked())
            return proc.server.port() == 0 ? 0 : 1;
        const auto s = proc.seen();
        return s.p.frame.n > 0 && juce::Time::getMillisecondCounterHiRes() - s.at < 400.0 ? 3 : 2;
    }
    void paint(juce::Graphics &g) override
    {
        auto b = getLocalBounds().toFloat().reduced(1.0f);
        const int st = state();
        const bool fz = proc.frozen.load();
        const Colour C = fz ? ICE : gl::CYAN;
        g.setGradientFill(juce::ColourGradient(fz ? Colour(0xff10222a) : Colour(0xff07161a), b.getCentreX(), b.getCentreY(), Colour(0xff020607), b.getX(), b.getY(), true));
        g.fillRoundedRectangle(b, 6.0f);
        g.setColour(C.withAlpha(fz ? 0.8f : 0.28f));
        g.drawRoundedRectangle(b, 6.0f, fz ? 1.8f : 1.0f);
        g.setColour(Colour(0xff0f2a30).withAlpha(0.75f));
        const float gh = b.getHeight() - (st >= 2 ? GAUGES : 0.0f);   /* (not behind the gauges) */
        for (int i = 1; i < 6; ++i)
            g.drawHorizontalLine((int)(b.getY() + gh * (float)i / 6.0f), b.getX() + 4.0f, b.getRight() - 4.0f);
        for (int i = 1; i < 8; ++i)
            g.drawVerticalLine((int)(b.getX() + b.getWidth() * (float)i / 8.0f), b.getY() + 4.0f, b.getY() + gh - 4.0f);
        if (st == 0) {
            gl::dotText(g, "ALL 8 PLACES TAKEN", b.withTrimmedBottom(60.0f), 18.0f, gl::AMBER);
            label(g, "H4ND reaches eight plugins at once.", b.withTrimmedTop(40.0f), 16.0f);
            label(g, "Close one H4ND FX or H4ND LINK.", b.withTrimmedTop(90.0f), 16.0f);
            return;
        }
        if (st == 1) {
            gl::dotText(g, "YOUR HAND IS THREE STEPS AWAY", b.withHeight(60.0f).translated(0.0f, 10.0f), 15.0f, gl::CYAN);
            static const char *steps[3][3] = {{"Click OPEN H4ND", "The camera app opens in your", "browser: Chrome or Edge."},
                                              {"START CAMERA", "Allow the camera, then show it", "where your hand plays."},
                                              {"CONNECT", "Chrome asks once whether it may", "reach this plugin: allow it."}};
            for (int i = 0; i < 3; ++i) {
                auto r = R(b.getX() + 38.0f, b.getY() + 78.0f + 94.0f * (float)i, b.getWidth() - 56.0f, 78.0f);
                auto n = r.removeFromLeft(46.0f).withSizeKeepingCentre(42.0f, 42.0f);
                juce::Path c;
                c.addEllipse(n);
                gl::glowStroke(g, c, VIOLET.withAlpha(0.9f), 1.5f);
                gl::dotText(g, juce::String(i + 1), n, 17.0f, VIOLET);
                r.removeFromLeft(18.0f);
                label(g, steps[i][0], r.removeFromTop(32.0f), 20.0f, juce::Colours::white, juce::Justification::centredLeft);
                label(g, steps[i][1], r.removeFromTop(21.0f), 16.0f, SOFT, juce::Justification::centredLeft);
                label(g, steps[i][2], r.removeFromTop(21.0f), 16.0f, SOFT, juce::Justification::centredLeft);
            }
            return;
        }
        const auto s = proc.seen();
        const float asp = juce::jlimit(0.5f, 3.0f, s.p.aspect);
        auto pic = b.withTrimmedBottom(GAUGES).reduced(8.0f, 8.0f);
        pic = pic.getWidth() / pic.getHeight() > asp ? pic.withSizeKeepingCentre(pic.getHeight() * asp, pic.getHeight()) : pic.withSizeKeepingCentre(pic.getWidth(), pic.getWidth() / asp);
        if (st == 2) {
            gl::dotText(g, "SHOW YOUR HAND", b.withTrimmedBottom(GAUGES), 21.0f, C);
            gauges(g, b, nullptr, C);
            return;
        }
        static const int bones[21][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {0, 5}, {5, 6}, {6, 7}, {7, 8}, {5, 9}, {9, 10}, {10, 11}, {11, 12}, {9, 13}, {13, 14}, {14, 15}, {15, 16}, {13, 17}, {0, 17}, {17, 18}, {18, 19}, {19, 20}};
        const int want = (int)proc.value("hand");
        for (int hi = 0; hi < s.p.frame.n && hi < 2; ++hi) {
            if (s.p.lmCount[(size_t)hi] < 21)
                continue;
            const bool plays = want == 0 ? hi == 0 : s.p.frame.hands[(size_t)hi].side == (want == 1 ? 'L' : 'R');
            const Colour c = plays ? C : SOFT.withAlpha(0.6f);
            auto P = [&](int i) { return juce::Point<float>(pic.getX() + s.p.lm[(size_t)hi][(size_t)i * 2] * pic.getWidth(), pic.getY() + s.p.lm[(size_t)hi][(size_t)i * 2 + 1] * pic.getHeight()); };
            if (plays) {   /* its height, right across */
                float y = 0.0f;
                for (int i : {0, 5, 9, 13, 17})
                    y += P(i).y / 5.0f;
                juce::ColourGradient gr(C.withAlpha(0.0f), b.getX(), 0.0f, C.withAlpha(0.0f), b.getRight(), 0.0f, false);
                gr.addColour(0.5, C.withAlpha(0.6f));
                g.setGradientFill(gr);
                g.fillRect(b.getX(), y - 0.8f, b.getWidth(), 1.6f);
            }
            juce::Path p;
            for (auto &bn : bones) {
                p.startNewSubPath(P(bn[0]));
                p.lineTo(P(bn[1]));
            }
            for (auto [w, a] : {std::pair<float, float>{10.0f, 0.12f}, {4.5f, 0.35f}}) {
                g.setColour(c.withMultipliedAlpha(a));
                g.strokePath(p, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setColour(c.brighter(0.6f));
            g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            for (int t : {4, 8, 12, 16, 20}) {
                g.setColour(c.withMultipliedAlpha(0.28f));
                g.fillEllipse(R(17.0f, 17.0f).withCentre(P(t)));
                g.setColour(juce::Colours::white.withAlpha(0.9f));
                g.fillEllipse(R(5.0f, 5.0f).withCentre(P(t)));
            }
        }
        const h4nd::Hand *main = nullptr;
        for (int hi = 0; hi < s.p.frame.n && hi < 2; ++hi)
            if (main == nullptr && (want == 0 || s.p.frame.hands[(size_t)hi].side == (want == 1 ? 'L' : 'R')))
                main = &s.p.frame.hands[(size_t)hi];
        gauges(g, b, main, C);
        if (fz)
            gl::dotText(g, "FROZEN", b.withHeight(40.0f).translated(0.0f, 2.0f), 19.0f, ICE);
    }

    /* below the picture: how the hand leans (a needle), and how near thumb and index finger are (two fingertips) */
    static constexpr float GAUGES = 118.0f;
    void gauges(juce::Graphics &g, R b, const h4nd::Hand *h, Colour C) const
    {
        const auto area = b.removeFromBottom(GAUGES);
        g.setColour(C.withAlpha(0.22f));
        g.fillRect(area.getX() + 8.0f, area.getY(), area.getWidth() - 16.0f, 1.0f);
        g.fillRect(area.getCentreX(), area.getY() + 10.0f, 1.0f, area.getHeight() - 20.0f);
        const bool tOn = proc.value("tDest") > 0.5f, pOn = proc.value("pDest") > 0.5f;
        auto left = area.withTrimmedRight(area.getWidth() * 0.5f), right = area.withTrimmedLeft(area.getWidth() * 0.5f);
        label(g, "TURN", left.withHeight(22.0f).translated(0.0f, 6.0f), 14.0f, tOn ? gl::TEXT : SOFT);
        label(g, "PINCH", right.withHeight(22.0f).translated(0.0f, 6.0f), 14.0f, pOn ? gl::TEXT : SOFT);
        {
            const auto c = juce::Point<float>(left.getCentreX(), left.getBottom() - 14.0f);
            const float rad = 66.0f, way = 1.05f;
            const float v = h != nullptr ? (float)h->turn : 0.5f;
            for (int i = 0; i <= 24; ++i) {
                const float t = (float)i / 24.0f, a = (t - 0.5f) * 2.0f * way;
                const bool lit = h != nullptr && (v >= 0.5f ? t >= 0.5f && t <= v + 0.001f : t <= 0.5f && t >= v - 0.001f);
                const bool big = i % 6 == 0;
                g.setColour((lit ? VIOLET : C).withAlpha(lit ? 0.95f : big ? 0.5f : 0.25f));
                g.drawLine({c.getPointOnCircumference(rad - (big ? 10.0f : 7.0f), a), c.getPointOnCircumference(rad, a)}, lit ? 2.4f : 1.4f);
            }
            if (h != nullptr) {
                const float a = (v - 0.5f) * 2.0f * way;
                const juce::Line<float> n(c.getPointOnCircumference(10.0f, a), c.getPointOnCircumference(rad - 15.0f, a));
                g.setColour(VIOLET.withAlpha(0.22f));
                g.drawLine(n, 7.0f);
                g.setColour(juce::Colours::white.withAlpha(0.95f));
                g.drawLine(n, 2.0f);
            }
            g.setColour((h != nullptr ? VIOLET : SOFT).withAlpha(0.8f));
            g.fillEllipse(R(9.0f, 9.0f).withCentre(c));
        }
        {
            const float v = h != nullptr ? (float)h->pinch : 0.0f, y = right.getCentreY() + 14.0f, cx = right.getCentreX();
            const float gap = 9.0f + 56.0f * (1.0f - v);
            /* the way they go */
            g.setColour(C.withAlpha(0.25f));
            for (int i = -6; i <= 6; ++i)
                g.fillRect(cx + 11.0f * (float)i - 0.7f, y + 21.0f, 1.4f, i % 6 == 0 ? 9.0f : 5.0f);
            if (h != nullptr) {
                g.setColour(VIOLET.withAlpha(0.15f + 0.75f * v));
                g.drawLine(cx - gap, y, cx + gap, y, 1.5f + 2.5f * v);
            }
            for (float sd : {-1.0f, 1.0f}) {
                const R tip = R(20.0f, 20.0f).withCentre({cx + sd * gap, y});
                const Colour tc = h != nullptr ? (v > 0.02f ? VIOLET : C) : SOFT.withAlpha(0.5f);
                g.setColour(tc.withMultipliedAlpha(0.22f));
                g.fillEllipse(tip.expanded(4.0f + 5.0f * v));
                g.setColour(tc.withMultipliedAlpha(0.9f));
                g.drawEllipse(tip.reduced(1.0f), 1.6f);
                g.setColour(juce::Colours::white.withAlpha(h != nullptr ? 0.9f : 0.3f));
                g.fillEllipse(tip.reduced(6.5f));
            }
        }
    }
    void tick() override
    {
        const auto s = proc.seen();
        const int st = state();
        const bool fz = proc.frozen.load();
        if (s.at != lastAt || st != lastState || fz != lastFrozen) {
            lastAt = s.at, lastState = st, lastFrozen = fz;
            repaint();
        }
    }
};

/* ---- the layout */
static const R SENSOR{20.0f, 74.0f, 456.0f, 452.0f}, SOUND{20.0f, 542.0f, 1160.0f, 124.0f};
/* six cells, two beside each other: the five moves, and the fist */
static constexpr float CELL_W = 338.0f, CELL_H = 142.0f;
static R cell(int i) { return {492.0f + 350.0f * (float)(i % 2), 74.0f + 155.0f * (float)(i / 2), CELL_W, CELL_H}; }
static const char *TITLES[h4nd::MOVES + 1] = {"HEIGHT", "DISTANCE", "SIDE", "TURN", "PINCH", "FIST"};

Panel::Panel(FxProcessor &p) : proc(p)
{
    setOpaque(true);
    auto keep = [this](auto *c) { ctls.push_back(c); return c; };
    /* the bar */
    auto *prev = keep(add<Push>(nullptr, "PRESET", "<", R{190.0f, 11.0f, 38.0f, 34.0f}));
    auto *name = keep(add<Push>(nullptr, "PRESET", "", R{232.0f, 11.0f, 260.0f, 34.0f}));
    auto *next = keep(add<Push>(nullptr, "PRESET", ">", R{496.0f, 11.0f, 38.0f, 34.0f}));
    auto *save = keep(add<Push>(nullptr, "SAVE", "SAVE", R{542.0f, 11.0f, 72.0f, 34.0f}));
    prev->size = next->size = 17.0f;
    name->size = 16.0f;
    name->text = [this] { return proc.presetName; };
    auto stepBy = [this](int d) { const int n = proc.getNumPrograms(); proc.setCurrentProgram((proc.getCurrentProgram() + d + n) % n); };
    prev->click = [stepBy] { stepBy(-1); };
    next->click = [stepBy] { stepBy(1); };
    name->click = [this, name] { presetMenu(name); };
    save->click = [this] { saveDialog(); };

    /* the hand */
    keep(add<Sensor>(proc, R{SENSOR.getX() + 16.0f, SENSOR.getY() + 20.0f, SENSOR.getWidth() - 32.0f, 370.0f}));
    auto *op = keep(add<Push>(nullptr, "OPEN H4ND", "OPEN H4ND", R{SENSOR.getRight() - 172.0f, SENSOR.getBottom() - 52.0f, 156.0f, 40.0f}));
    op->dots = true;
    op->size = 14.0f;
    op->primary = [this] { return !proc.linked(); };
    op->click = [this] { open(); };

    /* what it does */
    static const char *ids[h4nd::MOVES] = {"h", "d", "x", "t", "p"};
    static const char *ends[h4nd::MOVES][2] = {{"BOTTOM", "TOP"}, {"FAR", "NEAR"}, {"LEFT", "RIGHT"}, {"LEFT", "RIGHT"}, {"OPEN", "PINCHED"}};
    for (int s = 0; s < h4nd::MOVES; ++s) {
        const juce::String id(ids[s]), t(TITLES[s]);
        const auto r = cell(s);
        keep(add<Drop>(proc.param(id + "Dest"), t + " MOVES", R{r.getX() + 14.0f, r.getY() + 14.0f, CELL_W - 28.0f, 36.0f}));
        keep(add<Row>(proc, s, R{r.getX() + 18.0f, r.getY() + 66.0f, 112.0f, 48.0f}));
        for (int e = 0; e < 2; ++e) {
            auto *k = keep(add<Knob>(proc.param(id + (e ? "To" : "From")), t + (e ? " TO" : " FROM"), ends[s][e], r.getX() + 184.0f + 98.0f * (float)e, r.getY() + 89.0f, e ? VIOLET : gl::CYAN));
            k->text = [this, id, k] { return meaning((int)proc.value(id + "Dest"), k->v, (int)proc.value("filter")); };
            k->alive = [this, id] { return proc.value(id + "Dest") > 0.5f; };
        }
    }
    const auto r = cell(h4nd::MOVES);
    keep(add<Seg>(proc.param("fist"), "FIST", juce::StringArray{"OFF", "FREEZE", "MUTE"}, R{r.getX() + 14.0f, r.getY() + 16.0f, CELL_W - 28.0f, 40.0f}));
    keep(add<Push>(proc.param("over"), "PLAY OVER FREEZE", "PLAY OVER", R{r.getX() + 14.0f, r.getY() + 80.0f, 151.0f, 38.0f}));
    auto *fz = keep(add<Push>(proc.param("freeze"), "FREEZE", "FREEZE", R{r.getX() + 173.0f, r.getY() + 80.0f, 151.0f, 38.0f}));
    fz->dots = true;
    fz->size = 13.0f;
    fz->lit = ICE;

    /* the sound */
    const float cy = SOUND.getY() + 56.0f, ky = SOUND.getY() + 57.0f;
    keep(add<Seg>(proc.param("filter"), "FILTER TYPE", juce::StringArray{"LOW PASS", "HIGH PASS", "DJ"}, R{SOUND.getX() + 16.0f, cy - 4.0f, 258.0f, 40.0f}));
    auto knob = [&](const char *id, const char *nm, const char *leg, float x, Colour c, std::function<juce::String()> t) {
        auto *k = keep(add<Knob>(proc.param(id), nm, leg, SOUND.getX() + x, ky, c));
        k->text = std::move(t);
        return k;
    };
    auto pct = [this](const char *id) { return [this, id] { return juce::String((int)std::lround(proc.value(id))) + " %"; }; };
    knob("reso", "RESONANCE", "RESONANCE", 334.0f, gl::CYAN, pct("reso"));
    knob("reverb", "REVERB", "REVERB", 438.0f, gl::CYAN, pct("reverb"));
    knob("time", "REVERB TIME", "TIME", 542.0f, gl::CYAN, [this] { return juce::String(proc.value("time"), 1) + " S"; });
    knob("smooth", "SMOOTH", "SMOOTH", 646.0f, gl::CYAN, [this] { return juce::String((int)std::lround(proc.value("smooth"))) + " MS"; });
    keep(add<Seg>(proc.param("gone"), "HAND GONE", juce::StringArray{"LET GO", "STAY"}, R{SOUND.getX() + 712.0f, cy - 4.0f, 152.0f, 40.0f}));
    keep(add<Seg>(proc.param("hand"), "HAND", juce::StringArray{"ANY", "LEFT", "RIGHT"}, R{SOUND.getX() + 880.0f, cy - 4.0f, 172.0f, 40.0f}));
    auto *o = knob("out", "OUTPUT", "OUTPUT", 1106.0f, VIOLET, [this] { return juce::String(proc.value("out"), 1) + " DB"; });
    o->bipolar = false;
    for (auto *c : ctls)
        c->tick();
    startTimerHz(30);
}
Panel::~Panel() { stopTimer(); }

void Panel::timerCallback()
{
    for (auto *c : ctls)
        c->tick();
    if (const auto t = proc.trackName(); t != shownTrack) {
        shownTrack = t;
        repaint(0, 0, W, 56);
    }
    repaint(R{SENSOR.getX() + 16.0f, SENSOR.getBottom() - 52.0f, 262.0f, 42.0f}.toNearestInt());
}

void Panel::open()
{
    juce::URL(FxProcessor::appUrl()).launchInDefaultBrowser();
}

void Panel::paint(juce::Graphics &g)
{
    gl::background(g, getLocalBounds().toFloat());
    gl::dotText(g, "H4ND FX", {22.0f, 12.0f, 150.0f, 32.0f}, 24.0f, gl::CYAN, juce::Justification::centredLeft);
    g.setColour(gl::CYAN.withAlpha(0.3f));
    g.fillRect(0.0f, 55.0f, (float)W, 1.0f);
    /* where it plays: always the track it sits on */
    label(g, "YOUR HAND PLAYS", {650.0f, 11.0f, 140.0f, 34.0f}, 14.0f, SOFT, juce::Justification::centredLeft);
    const auto on_ = proc.trackName();
    label(g, on_.isNotEmpty() ? on_.toUpperCase() : juce::String("THIS TRACK"), {792.0f, 11.0f, 280.0f, 34.0f}, 18.0f, gl::CYAN, juce::Justification::centredLeft);

    gl::frame(g, SENSOR, "YOUR HAND");
    for (int i = 0; i <= h4nd::MOVES; ++i)
        gl::frame(g, cell(i), TITLES[i]);
    gl::frame(g, SOUND, "SOUND");
    /* the link's line */
    const bool on = proc.linked();
    const auto lr = R{SENSOR.getX() + 18.0f, SENSOR.getBottom() - 52.0f, 260.0f, 40.0f};
    g.setColour(on ? GREEN : Colour(0xff2a3138));
    g.fillEllipse(R(10.0f, 10.0f).withCentre({lr.getX() + 7.0f, lr.getCentreY()}));
    label(g, on ? "Connected  " + juce::String::fromUTF8("\xc2\xb7") + "  " + juce::String(proc.fps.load()) + " pictures a second" : juce::String("Not connected: the track is untouched"),
          lr.withTrimmedLeft(22.0f), 15.0f, on ? gl::TEXT : SOFT, juce::Justification::centredLeft);
    /* small headings */
    auto head = [&](const char *t, float x, float w) { label(g, t, {SOUND.getX() + x, SOUND.getY() + 28.0f, w, 20.0f}, 14.0f, SOFT); };
    head("FILTER TYPE", 16.0f, 258.0f);
    head("HAND GONE", 712.0f, 152.0f);
    head("HAND", 880.0f, 172.0f);
    const auto fc = cell(h4nd::MOVES);
    label(g, "WHILE CLOSED", {fc.getX() + 14.0f, fc.getY() + 57.0f, CELL_W - 28.0f, 17.0f}, 13.0f, SOFT);
    label(g, "THE FROZEN SOUND", {fc.getX() + 14.0f, fc.getY() + 119.0f, 151.0f, 17.0f}, 13.0f, SOFT);
    label(g, "BY HAND", {fc.getX() + 173.0f, fc.getY() + 119.0f, 151.0f, 17.0f}, 13.0f, SOFT);
    label(g, juce::String("SWTD AUDIO  ") + JucePlugin_VersionString, {22.0f, 673.0f, 300.0f, 20.0f}, 13.0f, SOFT, juce::Justification::centredLeft);
    label(g, "SWTDR34MZ", {978.0f, 673.0f, 200.0f, 20.0f}, 13.0f, SOFT, juce::Justification::centredRight);
}

std::vector<szoom::Section> Panel::sections() const
{
    std::vector<szoom::Section> v;
    auto one = [&](R r, const juce::String &t) { v.push_back({r.expanded(6.0f, 10.0f), {r.getX() + 16.0f, r.getY() - 10.0f, gl::dotWidth(t, 13.0f) + 30.0f, 20.0f}}); };
    one(SENSOR, "YOUR HAND");
    for (int i = 0; i <= h4nd::MOVES; ++i)
        one(cell(i), TITLES[i]);
    one(SOUND, "SOUND");
    return v;
}

swtd::Found Panel::find(juce::Component &c)
{
    if (auto *k = dynamic_cast<Ctl *>(&c))
        return {k->param, k->name};
    return {};
}

void Panel::presetMenu(juce::Component *target)
{
    juce::PopupMenu m;
    const auto &fs = FxProcessor::factory();
    for (size_t i = 0; i < fs.size(); ++i) {
        if (i == 1)
            m.addSectionHeader("SIGNATURE");
        m.addItem((int)i + 1, juce::String(fs[i].name) + (i > 0 ? "   " + juce::String(fs[i].what) : juce::String()), true, proc.presetName == fs[i].name);
    }
    auto own = std::make_shared<std::vector<juce::File>>();
    m.addSectionHeader("YOURS");
    for (auto &e : swtd::presets::scan(FxProcessor::presetFolder(), "*.h4ndfx")) {
        own->push_back(e.file);
        m.addItem(1000 + (int)own->size(), (e.category.isNotEmpty() ? e.category + " / " : juce::String()) + e.file.getFileNameWithoutExtension(), true, proc.presetName == e.file.getFileNameWithoutExtension());
    }
    if (own->empty())
        m.addItem(-1, "(none yet: SAVE makes one)", false);
    m.addSeparator();
    m.addItem(900, "Open the folder");
    juce::Component::SafePointer<Panel> me(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target), [me, own](int r) {
        if (me == nullptr || r <= 0)
            return;
        if (r == 900) {
            FxProcessor::presetFolder().createDirectory();
            FxProcessor::presetFolder().startAsProcess();
        } else if (r > 1000)
            me->proc.loadPreset((*own)[(size_t)(r - 1001)]);
        else
            me->proc.setCurrentProgram(r - 1);
    });
}

void Panel::saveDialog()
{
    dialog = std::make_unique<juce::AlertWindow>("SAVE PRESET", "How your hand plays (the output level stays with the track):", juce::MessageBoxIconType::NoIcon);
    dialog->addTextEditor("name", proc.presetName, "Name:");
    dialog->addButton("SAVE", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Panel> me(this);
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([me](int r) {
        if (me != nullptr && r == 1 && me->dialog != nullptr)
            me->proc.savePreset(me->dialog->getTextEditorContents("name"));
        if (me != nullptr)
            me->dialog.reset();
    }), false);
}
} // namespace fxui

FxEditor::FxEditor(FxProcessor &p)
    : AudioProcessorEditor(p), proc(p), panel(p), zoom(holder, panel, (float)fxui::Panel::W, (float)fxui::Panel::H, gl::CYAN, gl::TEXT), tips(this, "h4nd", kFxTips), values(this, tips)
{
    addAndMakeVisible(holder);
    holder.addAndMakeVisible(panel);
    zoom.setSections(panel.sections());
    tips.setFinder([this](juce::Component &c, juce::Point<int>) { return panel.find(c); });
    addAndMakeVisible(help);
    help.withZoom();
    const double W = fxui::Panel::W, H = fxui::Panel::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    const double fit = juce::jlimit(0.5, 2.5, juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H));
    /* the first time: its own size, at most 70 % of the screen; then the size it was left at, never over the screen */
    const double first = juce::jlimit(0.5, 1.0, juce::jmin(area.getWidth() * 0.7 / W, area.getHeight() * 0.7 / H));
    const double kept = (double)proc.uiScale.load();
    const double s = juce::jlimit(0.5, fit, kept > 0.1 ? kept : winsize::last("H4ND FX", first));
    setResizable(true, true);
    setResizeLimits((int)(W * 0.5), (int)(H * 0.5), (int)(W * fit), (int)(H * fit));
    if (auto *c = getConstrainer())
        c->setFixedAspectRatio(W / H);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
}

FxEditor::~FxEditor() { winsize::remember("H4ND FX", (double)proc.uiScale.load()); }

void FxEditor::resized()
{
    const float s = (float)getWidth() / (float)fxui::Panel::W;
    holder.setBounds(getLocalBounds());
    panel.setBounds(0, 0, fxui::Panel::W, fxui::Panel::H);
    zoom.resized();
    const auto hs = panel.helpSpot();
    help.kofiSide(-1).place(hs.getCentreX() / fxui::Panel::W, hs.getCentreY() / fxui::Panel::H, hs.getWidth() / fxui::Panel::W);
    juce::ignoreUnused(s);
    help.toFront(false);
    if (sized)
        proc.uiScale = s;
}
