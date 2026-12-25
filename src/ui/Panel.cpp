/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
#include "Panel.h"
#include "../SwtdGesture.h"
#include "SwtdGlass.h"
namespace gl = swtd::glass;
#include "BinaryData.h"
#include <cmath>
#include "../../common/SwtdPicture.h"

using dfui::renderKnob;
using dfui::renderRectButton;
using dfui::shadowMargin;

namespace hui
{
/* The fonts: held while a window is open, let go with the last one - never in statics (FL Studio hung on closing,
 * waiting on the system's font service, when they lived until the library was unloaded). */
Shared::Shared()
    : semi(juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize)),
      bold(juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize)),
      cond(juce::Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedBold_ttf, BinaryData::BarlowCondensedBold_ttfSize))
{
}

juce::Font font(float size, bool bold)
{
    juce::SharedResourcePointer<Shared> sh;
    return juce::Font(juce::FontOptions(bold ? sh->bold : sh->semi).withHeight(size));
}
juce::Font lcdFont(float size)
{
    juce::SharedResourcePointer<Shared> sh;
    return juce::Font(juce::FontOptions(sh->cond).withHeight(size));
}

juce::String ccName(int c)
{
    switch (c) {
    case 0: return "BANK";
    case 1: return "MOD";
    case 2: return "BREATH";
    case 4: return "FOOT";
    case 5: return "GLIDE";
    case 7: return "VOLUME";
    case 8: return "BALANCE";
    case 10: return "PAN";
    case 11: return "EXPRESSION";
    case 64: return "SUSTAIN";
    case 65: return "PORTAMENTO";
    case 71: return "RESONANCE";
    case 72: return "RELEASE";
    case 73: return "ATTACK";
    case 74: return "CUTOFF";
    case 75: return "DECAY";
    case 76: return "VIB RATE";
    case 77: return "VIB DEPTH";
    case 91: return "REVERB";
    case 93: return "CHORUS";
    case 94: return "DETUNE";
    case 95: return "PHASER";
    default: return {};
    }
}

namespace
{
constexpr float KNOB_ARC = 2.36f;    /* +-135 degrees (the glass ring) */
/* the print's size, all in one place: at the window's first size on a laptop the smallest legends still come out at
 * about 9 - 10 pixels (Prophet-5-like readability) */
constexpr float PRINT = 1.14f;
/* the layout (panel units) */
constexpr float SX0 = 66.0f, SX1 = 756.0f, TOP = 30.0f, TOPB = 482.0f;
/* HEIGHT, DISTANCE / TURN, PINCH: four cells, two beside each other */
constexpr float CCH = 103.0f, CCY[2] = {30.0f, 147.0f};
constexpr float HX0 = 776.0f, HX1 = 1146.0f, DX0 = 1166.0f, DX1 = 1534.0f, HB = 250.0f, CY0 = 270.0f;
constexpr float R2 = 502.0f, R2B = 866.0f;
constexpr float FX0 = 66.0f, FX1 = 406.0f, NX0 = 426.0f, NX1 = 846.0f, OX0 = 866.0f, OX1 = 1534.0f;
float physScale(juce::Graphics &g) { return g.getInternalContext().getPhysicalPixelScaleFactor(); }

void text(juce::Graphics &g, const juce::String &s, float cx, float cy, float size, juce::Colour c, bool bold = true, float w = 160.0f,
          juce::Justification j = juce::Justification::centred)
{
    size *= PRINT;
    g.setColour(c);
    g.setFont(font(size, bold));
    /* (cx: the text's centre - or its left edge when left-justified, its right edge when right-justified) */
    float x = j.testFlags(juce::Justification::left) ? cx : (j.testFlags(juce::Justification::right) ? cx - w : cx - w * 0.5f);
    auto r = juce::Rectangle<float>(x, cy - size, w, size * 2.0f);
    g.drawFittedText(s, r.toNearestInt(), j, 1, 0.8f);
}

void openHostMenu(juce::Component &c, juce::RangedAudioParameter *p)
{
    if (auto *ed = c.findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (auto *ctx = ed->getHostContext())
            if (auto menu = ctx->getContextMenuForParameter(p))
                menu->showNativeMenu(ed->getMouseXYRelative());
}
juce::String dot() { return juce::String::fromUTF8(" \xc2\xb7 "); }
} // namespace

/* ========================================================================================= Knob === */
struct Panel::Knob : juce::Component
{
    juce::RangedAudioParameter *param;
    std::unique_ptr<juce::ParameterAttachment> att;
    float d;
    dfui::KnobStyle style;
    uint32_t seed;
    float value = 0.0f, dragStart = 0.0f;
    int dragY = 0;
    juce::Image cache;
    float cacheAngle = -100.0f, cacheScale = 0.0f;
    juce::String label;
    std::function<void()> touched;

    Knob(juce::RangedAudioParameter *p, float cx, float cy, float dia, dfui::KnobStyle st, uint32_t sd) : param(p), d(dia), style(st), seed(sd)
    {
        float m = shadowMargin(d);
        setBounds(juce::Rectangle<float>(cx - d * 0.5f - m, cy - d * 0.5f - m, d + 2 * m, d + 2 * m).getSmallestIntegerContainer());
        att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
            value = param->convertTo0to1(v);
            repaint();
        });
        att->sendInitialUpdate();
    }
    /* (also when the window closes in the middle of a move) */
    ~Knob() override { letGo(); }
    bool held = false;
    void letGo()
    {
        if (held)
            swtd::gestureEnd(param);
        held = false;
    }
    float angle() const { return (value * 2.0f - 1.0f) * KNOB_ARC; }
    void paint(juce::Graphics &g) override
    {
        gl::ringKnob(g, juce::Rectangle<float>(d + 6.0f, d + 6.0f).withCentre(getLocalBounds().toFloat().getCentre()), value,
                     d >= 60.0f ? gl::VIOLET : gl::CYAN);
    }
    bool hitTest(int x, int y) override { return getLocalBounds().toFloat().getCentre().getDistanceFrom({(float)x, (float)y}) < d * 0.6f; }
    void show()
    {
        if (touched)
            touched();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            openHostMenu(*this, param);   /* (the host's menu: MIDI learn, automation - never a change of value) */
            return;
        }
        dragStart = value;
        dragY = e.getScreenY();
        held = true;
        swtd::gestureBegin(param);   /* (counted: a wheel still turning keeps it one move) */
        show();
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())
            return;
        const int steps = param->getNumSteps();
        float range = e.mods.isShiftDown() ? 900.0f : (steps > 1 && steps <= 16 ? 160.0f : 220.0f);
        float v = juce::jlimit(0.0f, 1.0f, dragStart + (float)(dragY - e.getScreenY()) / range);
        att->setValueAsPartOfGesture(param->convertFrom0to1(v));
        show();
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        juce::ignoreUnused(e);
        letGo();
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu()) {
            att->setValueAsCompleteGesture(param->convertFrom0to1(param->getDefaultValue()));
            show();
        }
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        const int steps = param->getNumSteps();
        const bool stepped = steps > 1 && steps < 200;
        float step = stepped ? 1.0f / (float)(steps - 1) : 0.02f;
        float v = juce::jlimit(0.0f, 1.0f, value + ((swtd::wheelSteps(this, w) * step)) * (stepped ? 1.0f : std::fabs(w.deltaY) * 5.0f));
        swtd::gestureTouch(this, param);
        att->setValueAsPartOfGesture(param->convertFrom0to1(v));
        show();
    }
};

/* ======================================================================================= Switch === */
/* a bat-handle toggle (Render.h's traced chrome switch): a click on its upper or lower half moves it there; a
 * three-way one, on its middle, to the middle */
struct Panel::Switch : juce::Component
{
    juce::RangedAudioParameter *param;
    std::unique_ptr<juce::ParameterAttachment> att;
    int n, pos = 0;
    uint32_t seed;
    bool invert;                  /* (an on / off parameter: up is on, as on hardware) */
    float shownScale = 0.0f;
    juce::String label;
    juce::SharedResourcePointer<Shared> shared;
    static constexpr float SIZE = 1.15f;
    Switch(juce::RangedAudioParameter *p, int positions, float cx, float cy, uint32_t sd)
        : param(p), n(positions), seed(sd), invert(dynamic_cast<juce::AudioParameterBool *>(p) != nullptr)
    {
        setBounds(juce::Rectangle<float>(cx - 24.0f, cy - 32.0f, 48.0f, 64.0f).getSmallestIntegerContainer());
        att = std::make_unique<juce::ParameterAttachment>(*param, [this](float v) {
            pos = juce::jlimit(0, n - 1, (int)std::lround(param->convertTo0to1(v) * (float)(n - 1)));
            if (invert)
                pos = n - 1 - pos;
            repaint();
        });
        att->sendInitialUpdate();
    }
    void paint(juce::Graphics &g) override
    {
        /* a lit slot of n cells: the lit one is where the switch is */
        auto r = juce::Rectangle<float>(18.0f, n == 3 ? 46.0f : 38.0f).withCentre(getLocalBounds().toFloat().getCentre());
        juce::Path box;
        box.addRoundedRectangle(r, 5.0f);
        g.setColour(gl::CYAN.withAlpha(0.05f));
        g.fillPath(box);
        gl::glowStroke(g, box, gl::CYAN.withAlpha(0.55f), 1.1f);
        const float ch = r.getHeight() / (float)n;
        auto k = juce::Rectangle<float>(r.getX(), r.getY() + ch * (float)pos, r.getWidth(), ch).reduced(3.0f);
        g.setColour(gl::VIOLET.withAlpha(0.2f));
        g.fillRoundedRectangle(k.expanded(2.0f), 4.0f);
        g.setColour(gl::VIOLET.withAlpha(0.95f));
        g.fillRoundedRectangle(k, 3.0f);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            openHostMenu(*this, param);
            return;
        }
        float y = e.position.y / (float)getHeight();
        int want = n == 3 ? (y < 0.38f ? 0 : (y > 0.62f ? 2 : 1)) : (y < 0.5f ? 0 : 1);
        if (want == pos && n == 2)
            want = 1 - pos;
        const int v = invert ? n - 1 - want : want;
        att->setValueAsCompleteGesture(param->convertFrom0to1((float)v / (float)(n - 1)));
    }
};

/* ====================================================================================== Buttons === */
/* a rubber button, lit through by its LED colour; round ones too (FREEZE) */
struct Panel::Btn : juce::Component
{
    float w, h;
    bool round;
    uint32_t seed;
    juce::Colour ledColour = col::CYAN, ring = juce::Colours::transparentBlack;
    std::function<float()> lit;
    std::function<void()> onDown;
    juce::RangedAudioParameter *param = nullptr;   /* (for the host's menu) */
    juce::String legend, label;
    juce::Image cache;
    float cacheLit = -1.0f, cacheScale = 0.0f, litNow = 0.0f;
    Btn(float cx, float cy, float bw, float bh, uint32_t sd, bool isRound = false) : w(bw), h(bh), round(isRound), seed(sd)
    {
        float m = shadowMargin(h) + h * 0.35f;
        setBounds(juce::Rectangle<float>(cx - w * 0.5f - m, cy - h * 0.5f - m, w + 2 * m, h + 2 * m).getSmallestIntegerContainer());
    }
    void paint(juce::Graphics &g) override
    {
        /* a glass key (round ones a lit ring), its colour lit through when on */
        auto ctr = getLocalBounds().toFloat().getCentre();
        auto r = juce::Rectangle<float>(w, round ? w : h).withCentre(ctr);
        juce::Path box;
        if (round)
            box.addEllipse(r.reduced(2.0f));
        else
            box.addRoundedRectangle(r, juce::jmin(5.0f, h * 0.25f));
        const juce::Colour c = litNow > 0.05f ? ledColour : gl::CYAN;
        g.setColour(c.withAlpha(0.05f + 0.28f * litNow + (isMouseOver() ? 0.06f : 0.0f)));
        g.fillPath(box);
        gl::glowStroke(g, box, c.withAlpha(0.45f + 0.55f * litNow), (round ? 1.8f : 1.1f) + 0.7f * litNow);
        if (legend.isNotEmpty()) {
            g.setFont(font(round ? w * 0.17f : h * 0.5f, true));
            g.setColour(litNow > 0.3f ? c.brighter(0.5f) : col::PRINT.withAlpha(0.82f));
            g.drawText(legend, r.translated(0.0f, -0.3f), juce::Justification::centred, false);
        }
    }
    void mouseEnter(const juce::MouseEvent &) override { repaint(); }
    void mouseExit(const juce::MouseEvent &) override { repaint(); }
    bool hitTest(int x, int y) override
    {
        auto c = getLocalBounds().toFloat().getCentre();
        if (round)
            return c.getDistanceFrom({(float)x, (float)y}) < w * 0.55f;
        return std::fabs((float)x - c.x) < w * 0.65f && std::fabs((float)y - c.y) < h * 0.8f;
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) {
            if (param != nullptr)
                openHostMenu(*this, param);
            return;
        }
        if (onDown)
            onDown();
    }
    void update()
    {
        float l = lit ? lit() : 0.0f;
        if (std::fabs(l - litNow) > 0.05f) {
            litNow = l;
            repaint();
        }
    }
};

/* ========================================================================================== LEDs === */
struct Panel::Led : juce::Component
{
    std::function<float()> level;
    juce::Colour c;
    float shown = 0.0f, size;
    Led(float cx, float cy, juce::Colour colour, float d = 6.0f) : c(colour), size(d)
    {
        setBounds((int)(cx - d * 2.0f), (int)(cy - d * 2.0f), (int)(d * 4.0f), (int)(d * 4.0f));
        setInterceptsMouseClicks(false, false);
    }
    void paint(juce::Graphics &g) override
    {
        auto ctr = getLocalBounds().toFloat().getCentre();
        auto r = juce::Rectangle<float>(size, size).withCentre(ctr);
        g.setColour(juce::Colour(0xff0a0d12));
        g.fillEllipse(r.expanded(size * 0.25f));
        if (shown > 0.02f) {
            g.setColour(c.withAlpha(0.22f * shown));
            g.fillEllipse(r.expanded(size * 0.9f));
        }
        g.setColour(c.withMultipliedBrightness(0.22f).interpolatedWith(c, shown));
        g.fillEllipse(r);
        g.setColour(juce::Colours::white.withAlpha(0.2f + 0.5f * shown));
        g.fillEllipse(juce::Rectangle<float>(size * 0.3f, size * 0.24f).withCentre(ctr.translated(-size * 0.2f, -size * 0.22f)));
    }
    void update()
    {
        float l = level ? juce::jlimit(0.0f, 1.0f, level()) : 0.0f;
        if (std::fabs(l - shown) > 0.03f) {
            shown = l;
            repaint();
        }
    }
};

/* ======================================================================================= Displays === */
/* a small LCD behind smoked glass: cyan, condensed type, one or two lines; a bar under the text if asked */
struct Panel::Lcd : juce::Component
{
    std::function<juce::String()> line1, line2;
    std::function<float()> bar;            /* 0..1 a value bar on line 2 */
    std::function<juce::Colour()> colour;
    std::function<void(const juce::MouseEvent &)> click;
    std::function<void(int)> wheel;
    std::function<bool()> active;          /* (false: switched off - the display dims) */
    juce::String s1, s2, label;
    juce::Colour c = col::CYAN;
    float b = -1.0f;
    bool on = true;
    float size1 = 19.0f, size2 = 16.0f, split = 0.5f;
    juce::Justification just = juce::Justification::centredLeft;
    juce::Image glass;
    float glassScale = 0.0f;
    uint32_t seed;
    Lcd(juce::Rectangle<float> r, uint32_t sd) : seed(sd) { setBounds(r.getSmallestIntegerContainer()); }
    void paint(juce::Graphics &g) override
    {
        auto bnd = getLocalBounds().toFloat();
        g.setColour(gl::CARD);
        g.fillRoundedRectangle(bnd, 5.0f);
        g.setColour(gl::CYAN.withAlpha(0.25f));
        g.drawRoundedRectangle(bnd.reduced(0.5f), 5.0f, 1.0f);
        auto win = bnd.reduced(2.5f);
        auto in = win.reduced(8.0f, 2.0f);
        const bool two = line2 || bar;
        auto r1 = two ? in.removeFromTop(in.getHeight() * split) : in;
        const float dimA = on ? 1.0f : 0.36f;
        auto drawLine = [&](const juce::String &s, juce::Rectangle<float> r, float sz, juce::Justification j) {
            g.setFont(lcdFont(sz));
            g.setColour(c.withAlpha(0.22f * dimA));
            g.drawFittedText(s, r.translated(0.0f, 0.6f).toNearestInt(), j, 1, 0.75f);
            g.setColour(c.withAlpha(dimA));
            g.drawFittedText(s, r.toNearestInt(), j, 1, 0.75f);
        };
        drawLine(s1, r1, size1, just);
        if (two) {
            auto r2 = in;
            if (b >= 0.0f) {
                auto tr = r2.removeFromRight(44.0f);
                if (s2.isNotEmpty())
                    drawLine(s2, tr, size2, juce::Justification::centredRight);
                auto barR = r2.reduced(0.0f, r2.getHeight() * 0.28f).withTrimmedRight(8.0f);
                g.setColour(col::CYAN_DIM);
                g.fillRect(barR);
                const int segs = juce::jmax(8, (int)(barR.getWidth() / 4.0f));
                const float sw = barR.getWidth() / (float)segs;
                const juce::Colour bc = c.withMultipliedAlpha(dimA);
                for (int i = 0; i < segs; ++i)
                    if ((float)(i + 1) / (float)segs <= b + 0.5f / (float)segs) {
                        g.setColour(bc);
                        g.fillRect(barR.getX() + sw * (float)i + 0.6f, barR.getY(), sw - 1.2f, barR.getHeight());
                    }
            } else
                drawLine(s2, r2, size2, just);
        }
    }
    void update()
    {
        auto a = line1 ? line1() : juce::String();
        auto cc = line2 ? line2() : juce::String();
        float nb = bar ? juce::jlimit(0.0f, 1.0f, bar()) : -1.0f;
        bool o = active ? active() : true;
        juce::Colour nc = colour ? colour() : col::CYAN;
        if (a != s1 || cc != s2 || o != on || std::fabs(nb - b) > 0.004f || nc != c) {
            s1 = a, s2 = cc, b = nb, on = o, c = nc;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (click)
            click(e);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (wheel)
            wheel(swtd::wheelSteps(this, w));
    }
};

/* ======================================================================================== SENSOR === */
/* the hands as the app sees them, on a phosphor screen: neon bones, the tips, the playing hand's height as a line with
 * its CC, the scale's places along the bottom; the link's state in its corners. Behind glass, in a black bezel. */
struct Panel::Sensor : juce::Component
{
    H4ndProcessor &proc;
    juce::Image glass;
    float glassScale = 0.0f;
    double lastAt = -1.0;
    int lastClients = -1, lastFps = -1, lastPort = -1;
    bool lastFrozen = false;
    Sensor(H4ndProcessor &p, juce::Rectangle<float> r) : proc(p)
    {
        setBounds(r.getSmallestIntegerContainer());
        setInterceptsMouseClicks(false, false);
    }
    void paint(juce::Graphics &g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xff030405));
        g.fillRoundedRectangle(b, 7.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff252a30), b.getX(), b.getY(), juce::Colour(0xff090b0e), b.getX(), b.getBottom(), false));
        g.drawRoundedRectangle(b.reduced(1.5f), 7.0f, 3.0f);
        auto win = b.reduced(10.0f);
        const bool frozen = proc.frozenNow.load();
        g.setGradientFill(juce::ColourGradient(frozen ? juce::Colour(0xff0e1c22) : juce::Colour(0xff07161a), win.getCentreX(), win.getCentreY(),
                                               juce::Colour(0xff020607), win.getX(), win.getY(), true));
        g.fillRoundedRectangle(win, 4.0f);
        /* the graticule */
        g.setColour(juce::Colour(0xff0f2a30).withAlpha(0.8f));
        for (int i = 1; i < 6; ++i)
            g.drawHorizontalLine((int)(win.getY() + win.getHeight() * (float)i / 6.0f), win.getX() + 4.0f, win.getRight() - 4.0f);
        for (int i = 1; i < 10; ++i)
            g.drawVerticalLine((int)(win.getX() + win.getWidth() * (float)i / 10.0f), win.getY() + 4.0f, win.getBottom() - 4.0f);

        const auto s = proc.seen();
        const double age = juce::Time::getMillisecondCounterHiRes() - s.at;
        /* (linked: a tab is connected - or hands came a moment ago) */
        const int clients = juce::jmax(proc.server.clients(), age < 600.0 ? 1 : 0);
        /* the picture's area in the window: the camera's shape, fitted in */
        const float asp = juce::jlimit(0.5f, 3.0f, s.p.aspect);
        auto pic = win.reduced(12.0f, 30.0f);
        if (pic.getWidth() / pic.getHeight() > asp)
            pic = pic.withSizeKeepingCentre(pic.getHeight() * asp, pic.getHeight());
        else
            pic = pic.withSizeKeepingCentre(pic.getWidth(), pic.getWidth() / asp);
        const juce::Colour C = frozen ? col::ICE : col::CYAN;

        /* the scale's places along the bottom (the playing hand's side picks one) */
        if (proc.value("nOn") > 0.5f && clients > 0) {
            const auto &sc = h4nd::scales()[(size_t)juce::jlimit(0, 9, (int)proc.value("scale"))];
            const int N = sc.len * (int)proc.value("range") + 1;
            const int on = proc.notesCount.load() > 0 ? proc.degreeNow.load() : -1;
            const int root = (int)proc.value("root");
            g.setFont(lcdFont(13.0f));
            for (int i = 0; i < N; ++i) {
                const float x0 = pic.getX() + pic.getWidth() * (0.12f + 0.76f * (float)i / (float)N);
                const float x1 = pic.getX() + pic.getWidth() * (0.12f + 0.76f * (float)(i + 1) / (float)N);
                const int semi = sc.len == 12 ? i : sc.steps[i % sc.len] + 12 * (i / sc.len);
                if (i == on) {
                    g.setGradientFill(juce::ColourGradient(C.withAlpha(0.0f), 0.0f, win.getY(), C.withAlpha(0.18f), 0.0f, win.getBottom(), false));
                    g.fillRect(juce::Rectangle<float>(x0, win.getY() + 3.0f, x1 - x0, win.getHeight() - 6.0f));
                }
                g.setColour(i == on ? C : C.withAlpha(0.65f));
                g.drawText(h4nd::noteNameOf(root + semi), juce::Rectangle<float>(x0, win.getBottom() - 20.0f, x1 - x0, 16.0f), juce::Justification::centred);
            }
        }

        if (clients > 0 && age < 600.0) {
            /* the hands */
            for (int hi = 0; hi < s.p.frame.n && hi < 2; ++hi) {
                const int n = s.p.lmCount[(size_t)hi];
                if (n < 21)
                    continue;
                auto P = [&](int i) { return juce::Point<float>(pic.getX() + s.p.lm[(size_t)hi][(size_t)i * 2] * pic.getWidth(), pic.getY() + s.p.lm[(size_t)hi][(size_t)i * 2 + 1] * pic.getHeight()); };
                static const int bones[21][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {0, 5}, {5, 6}, {6, 7}, {7, 8}, {5, 9}, {9, 10}, {10, 11},
                                                 {11, 12}, {9, 13}, {13, 14}, {14, 15}, {15, 16}, {13, 17}, {0, 17}, {17, 18}, {18, 19}, {19, 20}};
                juce::Path p;
                for (auto &bn : bones) {
                    p.startNewSubPath(P(bn[0]));
                    p.lineTo(P(bn[1]));
                }
                const juce::Colour hc = hi == 0 ? C : C.withRotatedHue(-0.08f).withMultipliedAlpha(0.75f);
                g.setColour(hc.withAlpha(0.12f));
                g.strokePath(p, juce::PathStrokeType(9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour(hc.withAlpha(0.35f));
                g.strokePath(p, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour(hc.brighter(0.6f));
                g.strokePath(p, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                if (hi == 0 && proc.value("pOn") > 0.5f) {   /* PINCH: thumb and index finger, tied together */
                    const float pv = (float)s.p.frame.hands[0].pinch;
                    g.setColour(gl::VIOLET.withAlpha(0.25f + 0.7f * pv));
                    g.drawLine({P(4), P(8)}, 1.2f + 2.4f * pv);
                }
                for (int t : {4, 8, 12, 16, 20}) {
                    auto c = P(t);
                    g.setColour(hc.withAlpha(0.25f));
                    g.fillEllipse(juce::Rectangle<float>(16.0f, 16.0f).withCentre(c));
                    g.setColour(juce::Colours::white.withAlpha(0.9f));
                    g.fillEllipse(juce::Rectangle<float>(5.0f, 5.0f).withCentre(c));
                }
            }
            /* the playing hand's height: a line across with its CC */
            const int hv = proc.valueNow[0].load();
            const auto &mh = s.p.frame.n > 0 ? s.p.frame.hands[0] : h4nd::Hand();
            if (s.p.frame.n > 0 && hv >= 0 && proc.value("hOn") > 0.5f) {
                float y = pic.getY() + pic.getHeight() * (float)(0.88 - 0.62 * mh.y);
                if (s.p.lmCount[0] >= 21) {   /* (the palm itself: SET UP may have learned another way up and down) */
                    y = 0.0f;
                    for (int i : {0, 5, 9, 13, 17})
                        y += (pic.getY() + s.p.lm[0][(size_t)i * 2 + 1] * pic.getHeight()) / 5.0f;
                }
                g.setGradientFill(juce::ColourGradient(C.withAlpha(0.0f), win.getX(), 0.0f, C.withAlpha(0.0f), win.getRight(), 0.0f, false));
                juce::ColourGradient gr(C.withAlpha(0.0f), win.getX(), 0.0f, C.withAlpha(0.0f), win.getRight(), 0.0f, false);
                gr.addColour(0.5, C.withAlpha(0.6f));
                g.setGradientFill(gr);
                g.fillRect(win.getX(), y - 0.8f, win.getWidth(), 1.6f);
                g.setColour(C);
                g.setFont(lcdFont(17.0f));
                const int cc = (int)proc.value("hCC");
                g.drawText((ccName(cc).isNotEmpty() ? ccName(cc) : "CC " + juce::String(cc)) + "  " + juce::String(hv),
                           juce::Rectangle<float>(win.getRight() - 170.0f, y - 22.0f, 160.0f, 20.0f), juce::Justification::centredRight);
            }
            if (s.p.frame.n == 0) {
                g.setColour(C.withAlpha(0.7f));
                g.setFont(lcdFont(26.0f));
                g.drawText("SHOW YOUR HAND", win, juce::Justification::centred);
            }
        } else {
            /* nothing yet: where the app is */
            g.setColour(C.withAlpha(0.9f));
            g.setFont(lcdFont(34.0f));
            const bool blink = (juce::Time::getMillisecondCounter() / 600) % 2 == 0;
            g.drawText(clients > 0 ? "SHOW YOUR HAND" : juce::String("WAITING FOR H4ND") + (blink ? "_" : " "),
                       win.withTrimmedBottom(40.0f), juce::Justification::centred);
            g.setColour(C.withAlpha(0.6f));
            g.setFont(lcdFont(18.0f));
            if (clients == 0)
                g.drawText("OPEN  SWTDR34MZ-AFK.GITHUB.IO/H4ND  IN CHROME OR EDGE  " + juce::String::fromUTF8("\xc2\xb7") + "  OR CLICK OPEN H4ND",
                           win.withTrimmedTop(70.0f), juce::Justification::centred);
        }
        /* the corners: the link, the frames */
        g.setFont(lcdFont(16.0f));
        g.setColour(C.withAlpha(0.85f));
        const int port = proc.server.port();
        g.drawText(port ? "LINK " + juce::String(proc.server.slot()) + "  " + juce::String::fromUTF8("\xc2\xb7") + "  127.0.0.1:" + juce::String(port)
                        : juce::String("LINK: NO FREE PORT (8 IN USE)"),
                   juce::Rectangle<float>(win.getX() + 12.0f, win.getY() + 6.0f, 320.0f, 18.0f), juce::Justification::centredLeft);
        g.drawText(clients > 0 ? juce::String(proc.fps.load()) + " FPS" : juce::String("NOT LINKED"),
                   juce::Rectangle<float>(win.getRight() - 172.0f, win.getY() + 6.0f, 160.0f, 18.0f), juce::Justification::centredRight);
        if (frozen) {
            g.setFont(lcdFont(28.0f));
            g.setColour(col::ICE);
            g.drawText("F R O Z E N", juce::Rectangle<float>(win.getX(), win.getY() + 28.0f, win.getWidth(), 32.0f), juce::Justification::centred);
        }
    }
    void update()
    {
        const auto s = proc.seen();
        const int c = juce::jmax(proc.server.clients(), juce::Time::getMillisecondCounterHiRes() - s.at < 600.0 ? 1 : 0), f = proc.fps.load(),
                  p = proc.server.port();
        const bool fr = proc.frozenNow.load();
        const bool blink = c == 0 && (juce::Time::getMillisecondCounter() / 600) % 2 != lastPort % 2;
        if (s.at != lastAt || c != lastClients || f != lastFps || p != lastPort || fr != lastFrozen || blink) {
            lastAt = s.at, lastClients = c, lastFps = f, lastFrozen = fr;
            lastPort = c == 0 ? (int)((juce::Time::getMillisecondCounter() / 600) % 2) : p;
            repaint();
        }
    }
};

/* ====================================================================================== MONITOR === */
/* the last MIDI messages H4ND LINK sent, newest on top: what, how much, which channel */
struct Panel::Monitor : juce::Component
{
    H4ndProcessor &proc;
    int lastPos = -1;
    juce::Image glass;
    float glassScale = 0.0f;
    Monitor(H4ndProcessor &p, juce::Rectangle<float> r) : proc(p)
    {
        setBounds(r.getSmallestIntegerContainer());
        setInterceptsMouseClicks(false, false);
    }
    void paint(juce::Graphics &g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour(juce::Colour(0xff05070a));
        g.fillRoundedRectangle(b, 3.0f);
        auto win = b.reduced(2.5f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0b161a), win.getX(), win.getY(), juce::Colour(0xff050a0c), win.getX(), win.getBottom(), false));
        g.fillRoundedRectangle(win, 2.0f);
        const int pos = proc.monPos.load();
        const int rows = 6;
        const float rh = (win.getHeight() - 8.0f) / (float)rows;
        g.setFont(lcdFont(18.0f));
        if (pos == 0) {
            g.setColour(col::CYAN.withAlpha(0.45f));
            g.drawText("NO MIDI SENT YET", win, juce::Justification::centred);
        }
        for (int r = 0; r < rows && r < pos; ++r) {
            const juce::uint32 m = proc.mon[(size_t)((pos - 1 - r) % H4ndProcessor::kMon)].load();
            const int st = (int)(m >> 16) & 255, a = (int)(m >> 8) & 255, v = (int)m & 255;
            juce::String what, val, extra;
            if ((st & 0xf0) == 0xb0) {
                what = "CC " + juce::String(a);
                val = juce::String(v);
                extra = ccName(a);
            } else if ((st & 0xf0) == 0x90) {
                what = "NOTE ON";
                val = h4nd::noteName(a);
                extra = "VEL " + juce::String(v);
            } else {
                what = "NOTE OFF";
                val = h4nd::noteName(a);
            }
            auto row = juce::Rectangle<float>(win.getX() + 12.0f, win.getY() + 4.0f + rh * (float)r, win.getWidth() - 24.0f, rh);
            g.setColour(col::CYAN.withAlpha(1.0f - 0.13f * (float)r));
            g.drawText(what, row.withWidth(110.0f), juce::Justification::centredLeft);
            g.drawText(val, row.withTrimmedLeft(110.0f).withWidth(80.0f), juce::Justification::centredLeft);
            g.drawText(extra, row.withTrimmedLeft(200.0f).withWidth(150.0f), juce::Justification::centredLeft);
            g.drawText("CH " + juce::String((st & 15) + 1), row, juce::Justification::centredRight);
        }
    }
    void update()
    {
        const int p = proc.monPos.load();
        if (p != lastPos) {
            lastPos = p;
            repaint();
        }
    }
};

/* =========================================================================================== Panel === */
Panel::Panel(H4ndProcessor &p) : proc(p)
{
    setSize(W, H);
    build();
    startTimerHz(30);
}

Panel::~Panel() { stopTimer(); }

Panel::Knob *Panel::knob(const juce::String &id, float cx, float cy, float d, dfui::KnobStyle st, uint32_t seed)
{
    auto *prm = proc.param(id);
    auto *k = add<Knob>(prm, cx + dfui::jitter(seed, 3) * 0.4f, cy + dfui::jitter(seed, 4) * 0.4f, d, st, seed);
    k->touched = [this, prm] {
        if (say)
            say(prm->getName(40).toUpperCase() + "  " + prm->getCurrentValueAsText() + " " + prm->getLabel());
    };
    knobs.push_back(k);
    return k;
}

Panel::Switch *Panel::toggle(const juce::String &id, int positions, float cx, float cy, uint32_t seed)
{
    auto *s = add<Switch>(proc.param(id), positions, cx, cy, seed);
    switches.push_back(s);
    return s;
}

void Panel::build()
{
    uint32_t seed = 4101u;
    auto next = [&] { return seed = seed * 1664525u + 1013904223u; };

    /* ---------------- SENSOR */
    sensor = add<Sensor>(proc, juce::Rectangle<float>(84.0f, 54.0f, 654.0f, 364.0f));
    auto *st = add<Lcd>(juce::Rectangle<float>(84.0f, 432.0f, 430.0f, 36.0f), next());
    st->size1 = 19.0f;
    st->label = "LINK";
    st->line1 = [this] {
        const int c = juce::jmax(proc.server.clients(), proc.linked() ? 1 : 0);
        if (proc.server.port() == 0)
            return juce::String("NO FREE PORT: CLOSE AN H4ND LINK");
        if (c == 0)
            return juce::String("WAITING FOR THE H4ND APP");
        auto t = proc.trackName();
        return juce::String("LINKED") + (c > 1 ? " (" + juce::String(c) + " TABS)" : juce::String()) + dot() + juce::String(proc.fps.load()) + " FPS" +
               (t.isNotEmpty() ? dot() + t.toUpperCase().substring(0, 18) : juce::String());
    };
    st->colour = [this] { return proc.linked() ? col::GREEN : col::CYAN; };
    lcds.push_back(st);
    auto *open = add<Btn>(622.0f, 450.0f, 128.0f, 30.0f, next());
    open->legend = "OPEN H4ND";
    open->label = "OPEN H4ND";
    open->lit = [this] { return proc.linked() ? 0.0f : ((juce::Time::getMillisecondCounter() / 700) % 2 ? 0.55f : 0.15f); };
    open->onDown = [this] {
        juce::URL(H4ndProcessor::appUrl()).launchInDefaultBrowser();
        if (say)
            say("H4ND opens in your browser (Chrome or Edge): START CAMERA, and the link lamp lights");
    };
    buttons.push_back(open);
    auto *linkLed = add<Led>(716.0f, 450.0f, col::GREEN, 8.0f);
    linkLed->level = [this] { return proc.linked() ? 1.0f : 0.0f; };
    leds.push_back(linkLed);

    /* ---------------- HEIGHT, DISTANCE, TURN, PINCH */
    auto ccSection = [&](float x0, float y0, const char *loName, const char *hiName, const char *on, const char *cc, const char *lo, const char *hi, const char *inv, int vi, const char *title) {
        auto *l = add<Lcd>(juce::Rectangle<float>(x0 + 16.0f, y0 + 21.0f, 150.0f, 64.0f), next());
        l->label = juce::String(title) + " CC";
        const juce::String ccId = cc, onId = on;
        l->line1 = [this, ccId] {
            const int c = (int)proc.value(ccId);
            return (ccName(c).isNotEmpty() ? ccName(c) + dot() : juce::String()) + "CC " + juce::String(c);
        };
        l->bar = [this, vi] { return juce::jmax(0, proc.valueNow[(size_t)vi].load()) / 127.0f; };
        l->line2 = [this, vi] {
            const int v = proc.valueNow[(size_t)vi].load();
            return v < 0 ? juce::String("-") : juce::String(v);
        };
        l->active = [this, onId] { return proc.value(onId) > 0.5f; };
        l->click = [this, ccId, l, title](const juce::MouseEvent &e) {
            if (e.mods.isPopupMenu())
                openHostMenu(*l, proc.param(ccId));
            else
                ccMenu(ccId, l, juce::String("WHAT THE ") + title + " MOVES");
        };
        l->wheel = [this, l, ccId](int d) { swtd::gestureTouch(l, proc.param(ccId)); proc.setParam(ccId, juce::jlimit(0.0f, 127.0f, proc.value(ccId) + (float)d)); };
        lcds.push_back(l);
        toggle(on, 2, x0 + 192.0f, y0 + 62.0f, next())->label = juce::String(title) + " ON";
        knob(lo, x0 + 238.0f, y0 + 61.0f, 42.0f, dfui::KS_BLACK_POINTER, next())->label = loName;
        knob(hi, x0 + 294.0f, y0 + 61.0f, 42.0f, dfui::KS_BLACK_POINTER, next())->label = hiName;
        toggle(inv, 2, x0 + 342.0f, y0 + 62.0f, next())->label = "INVERT";
    };
    ccSection(HX0, CCY[0], "LOW", "HIGH", "hOn", "hCC", "hLo", "hHi", "hInv", 0, "HEIGHT");
    ccSection(DX0, CCY[0], "FAR", "NEAR", "dOn", "dCC", "dLo", "dHi", "dInv", 1, "DISTANCE");
    ccSection(HX0, CCY[1], "LEFT", "RIGHT", "tOn", "tCC", "tLo", "tHi", "tInv", 4, "TURN");
    ccSection(DX0, CCY[1], "OPEN", "PINCHED", "pOn", "pCC", "pLo", "pHi", "pInv", 5, "PINCH");

    /* ---------------- CHORD */
    auto *chord = add<Lcd>(juce::Rectangle<float>(794.0f, 296.0f, 300.0f, 82.0f), next());
    chord->label = "CHORD";
    chord->size1 = 46.0f;
    chord->size2 = 19.0f;
    chord->split = 0.66f;
    chord->line1 = [this] {
        h4nd::Notes n;
        for (int i = 0; i < proc.notesCount.load() && i < 5; ++i)
            n.add(proc.notesNow[(size_t)i].load());
        auto s = h4nd::chordName(n);
        return s.empty() ? juce::String("-") : juce::String(s);
    };
    chord->line2 = [this] {
        juce::StringArray a;
        for (int i = 0; i < proc.notesCount.load() && i < 5; ++i)
            a.add(h4nd::noteName(proc.notesNow[(size_t)i].load()));
        return a.isEmpty() ? juce::String(proc.value("nOn") > 0.5f ? "OPEN YOUR HAND" : "CHORDS OFF: CCs ONLY") : a.joinIntoString("   ");
    };
    chord->active = [this] { return proc.value("nOn") > 0.5f; };
    chord->colour = [this] { return proc.frozenNow.load() ? col::ICE : col::CYAN; };
    lcds.push_back(chord);
    auto *scale = add<Lcd>(juce::Rectangle<float>(794.0f, 390.0f, 300.0f, 34.0f), next());
    scale->label = "SCALE";
    scale->just = juce::Justification::centred;
    scale->line1 = [this] {
        return juce::String::fromUTF8("\xe2\x97\x80    ") + juce::String(h4nd::noteNameOf((int)proc.value("root"))) + " " +
               proc.param("scale")->getCurrentValueAsText() + juce::String::fromUTF8("    \xe2\x96\xb6");
    };
    scale->active = [this] { return proc.value("nOn") > 0.5f; };
    scale->click = [this, scale](const juce::MouseEvent &e) {
        if (e.mods.isPopupMenu()) {
            openHostMenu(*scale, proc.param("scale"));
            return;
        }
        const int d = e.position.x < (float)scale->getWidth() * 0.25f ? -1 : e.position.x > (float)scale->getWidth() * 0.75f ? 1 : 0;
        if (d != 0) {
            proc.setParam("scale", (float)((((int)proc.value("scale") + d) % 10 + 10) % 10));
            return;
        }
        juce::PopupMenu m;
        m.addSectionHeader("SCALE");
        for (int i = 0; i < 10; ++i)
            m.addItem(1 + i, h4nd::scales()[(size_t)i].name, true, (int)proc.value("scale") == i);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(scale), [this](int r) {
            if (r >= 1)
                proc.setParam("scale", (float)(r - 1));
        });
    };
    scale->wheel = [this, scale](int d) { swtd::gestureTouch(scale, proc.param("scale")); proc.setParam("scale", (float)((((int)proc.value("scale") + d) % 10 + 10) % 10)); };
    lcds.push_back(scale);
    knob("root", 1176.0f, 350.0f, 60.0f, dfui::KS_WHITE, next())->label = "KEY";
    knob("octave", 1282.0f, 350.0f, 44.0f, dfui::KS_ENCODER, next())->label = "OCTAVE";
    knob("range", 1372.0f, 350.0f, 44.0f, dfui::KS_ENCODER, next())->label = "RANGE";
    knob("vel", 1464.0f, 350.0f, 44.0f, dfui::KS_BLACK_POINTER, next())->label = "VELOCITY";
    toggle("nOn", 2, 1150.0f, 446.0f, next())->label = "CHORDS";
    toggle("velMode", 2, 1438.0f, 446.0f, next())->label = "VELOCITY FROM";

    /* ---------------- FREEZE */
    auto *fz = add<Btn>(178.0f, 652.0f, 104.0f, 104.0f, next(), true);
    fz->legend = "FREEZE";
    fz->label = "FREEZE";
    fz->ledColour = col::ICE;
    fz->ring = col::PRINT_SOFT.withAlpha(0.3f);
    fz->param = proc.param("freezeBtn");
    fz->lit = [this] {
        if (proc.value("freezeBtn") > 0.5f)
            return 1.0f;
        return proc.frozenNow.load() ? 0.75f : 0.0f;
    };
    fz->onDown = [this] { proc.setParam("freezeBtn", proc.value("freezeBtn") > 0.5f ? 0.0f : 1.0f); };
    buttons.push_back(fz);
    toggle("freeze", 3, 322.0f, 640.0f, next())->label = "FIST";
    auto *fl = add<Lcd>(juce::Rectangle<float>(84.0f, 770.0f, 304.0f, 40.0f), next());
    fl->label = "FREEZE";
    fl->just = juce::Justification::centred;
    fl->line1 = [this] {
        if (proc.value("freezeBtn") > 0.5f)
            return juce::String("FROZEN BY HAND");
        if (proc.frozenNow.load())
            return juce::String("FROZEN");
        const int m = (int)proc.value("freeze");
        return juce::String(m == 0 ? "FIST: SILENCE" : m == 1 ? "MAKE A FIST: HOLD" : "MAKE A FIST: FREEZE");
    };
    fl->colour = [this] { return proc.frozenNow.load() ? col::ICE : col::CYAN; };
    lcds.push_back(fl);

    /* ---------------- HANDS */
    toggle("hand", 3, 470.0f, 600.0f, next())->label = "PLAYS";
    toggle("h2On", 2, 626.0f, 600.0f, next())->label = "HAND 2";
    for (int i = 0; i < 2; ++i) {
        auto *seenL = add<Led>(i == 0 ? 742.0f : 800.0f, 596.0f, col::CYAN, 8.0f);
        const char want = i == 0 ? 'L' : 'R';
        seenL->level = [this, want] {
            const auto s = proc.seen();
            if (juce::Time::getMillisecondCounterHiRes() - s.at > 400.0)
                return 0.0f;
            for (int k = 0; k < s.p.frame.n; ++k)
                if (s.p.frame.hands[(size_t)k].side == want)
                    return 1.0f;
            return 0.0f;
        };
        leds.push_back(seenL);
    }
    auto h2lcd = [&](float y, const char *id, int vi, const char *what) {
        auto *l = add<Lcd>(juce::Rectangle<float>(444.0f, y, 384.0f, 52.0f), next());
        l->label = juce::String("HAND 2 ") + what;
        const juce::String ccId = id;
        l->line1 = [this, ccId, what] {
            const int c = (int)proc.value(ccId);
            return juce::String(what) + "  " + juce::String::fromUTF8("\xe2\x86\x92") + "  " + (ccName(c).isNotEmpty() ? ccName(c) + dot() : juce::String()) + "CC " +
                   juce::String(c);
        };
        l->bar = [this, vi] { return juce::jmax(0, proc.valueNow[(size_t)vi].load()) / 127.0f; };
        l->line2 = [this, vi] {
            const int v = proc.valueNow[(size_t)vi].load();
            return v < 0 ? juce::String("-") : juce::String(v);
        };
        l->active = [this] { return proc.value("h2On") > 0.5f; };
        l->click = [this, ccId, l](const juce::MouseEvent &e) {
            if (e.mods.isPopupMenu())
                openHostMenu(*l, proc.param(ccId));
            else
                ccMenu(ccId, l, "WHAT HAND 2 MOVES");
        };
        l->wheel = [this, l, ccId](int d) { swtd::gestureTouch(l, proc.param(ccId)); proc.setParam(ccId, juce::jlimit(0.0f, 127.0f, proc.value(ccId) + (float)d)); };
        lcds.push_back(l);
    };
    h2lcd(682.0f, "h2yCC", 2, "HEIGHT");
    h2lcd(746.0f, "h2xCC", 3, "SIDE");

    /* ---------------- OUTPUT */
    knob("smooth", 950.0f, 622.0f, 70.0f, dfui::KS_WHITE_ROUND, next())->label = "SMOOTH";
    auto *ch = add<Lcd>(juce::Rectangle<float>(1040.0f, 566.0f, 112.0f, 44.0f), next());
    ch->label = "CHANNEL";
    ch->just = juce::Justification::centred;
    ch->size1 = 22.0f;
    ch->line1 = [this] { return "CH " + juce::String((int)proc.value("channel")); };
    ch->click = [this, ch](const juce::MouseEvent &e) {
        if (e.mods.isPopupMenu())
            openHostMenu(*ch, proc.param("channel"));
        else
            channelMenu(ch);
    };
    ch->wheel = [this, ch](int d) { swtd::gestureTouch(ch, proc.param("channel")); proc.setParam("channel", juce::jlimit(1.0f, 16.0f, proc.value("channel") + (float)d)); };
    lcds.push_back(ch);
    auto *out = add<Lcd>(juce::Rectangle<float>(1168.0f, 566.0f, 348.0f, 44.0f), next());
    out->label = "MIDI TO";
    out->size1 = 20.0f;
    out->line1 = [this] {
        if (proc.port.isEmpty())
            return juce::String("THROUGH THE DAW");
        return (proc.portFailed() ? "! " : "") + proc.port.toUpperCase().substring(0, 30);
    };
    out->colour = [this] { return proc.portFailed() ? col::RED : col::CYAN; };
    out->click = [this, out](const juce::MouseEvent &) { outputMenu(out); };
    lcds.push_back(out);
    auto *outLed = add<Led>(1060.0f, 648.0f, col::CYAN, 8.0f);
    outLed->level = [this, last = 0, t = 0u]() mutable {
        const int k = proc.midiOut.load();
        const auto now = juce::Time::getMillisecondCounter();
        if (k != last)
            last = k, t = now;
        return juce::jmax(0.0f, 1.0f - (float)(now - t) / 150.0f);
    };
    leds.push_back(outLed);
    auto *panic = add<Btn>(1474.0f, 648.0f, 72.0f, 26.0f, next());
    panic->legend = "PANIC";
    panic->label = "PANIC";
    panic->ledColour = col::RED;
    panic->lit = [this, t = 0u]() mutable {
        (void)t;
        return 0.0f;
    };
    panic->onDown = [this] {
        proc.panic();
        if (say)
            say("PANIC: all notes off");
    };
    buttons.push_back(panic);
    monitor = add<Monitor>(proc, juce::Rectangle<float>(1040.0f, 676.0f, 476.0f, 170.0f));

    poll();   /* (everything shows its state from the first paint on) */
}

void Panel::poll()
{
    const bool moving = sharp.moving || dfui::inMotion();
    if (wasMoving && !moving)
        repaint();
    wasMoving = moving;
    for (auto *b : buttons)
        b->update();
    for (auto *l : leds)
        l->update();
    for (auto *l : lcds)
        l->update();
    sensor->update();
    monitor->update();
}

swtd::Found Panel::find(juce::Component &c, juce::Point<int>)
{
    swtd::Found f;
    for (auto *k : knobs)
        if (&c == k)
            return {k->param, k->label};
    for (auto *s : switches)
        if (&c == s)
            return {s->param, s->label};
    for (auto *b : buttons)
        if (&c == b)
            return {b->param, b->label};
    for (auto *l : lcds)
        if (&c == l)
            return {nullptr, l->label};
    if (&c == sensor)
        return {nullptr, "SENSOR"};
    if (&c == monitor)
        return {nullptr, "MIDI MONITOR"};
    return f;
}

/* ================================================================================== the menus === */
void Panel::ccMenu(const juce::String &id, juce::Component *target, const juce::String &title)
{
    juce::PopupMenu m;
    const int cur = (int)proc.value(id);
    m.addSectionHeader(title);
    for (int c : {74, 71, 7, 11, 1, 10, 73, 72, 91, 93, 5, 64})
        m.addItem(1000 + c, ccName(c) + "  (CC " + juce::String(c) + ")", true, cur == c);
    juce::PopupMenu other;
    for (int gr = 0; gr < 8; ++gr) {
        juce::PopupMenu sub;
        for (int c = gr * 16; c < gr * 16 + 16; ++c)
            sub.addItem(1000 + c, "CC " + juce::String(c) + (ccName(c).isNotEmpty() ? "  " + ccName(c) : juce::String()), true, cur == c);
        other.addSubMenu("CC " + juce::String(gr * 16) + " - " + juce::String(gr * 16 + 15), sub, true, juce::Image(), cur / 16 == gr);
    }
    m.addSubMenu("Another CC (your synth's manual has its number)", other);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target), [this, id](int r) {
        if (r >= 1000 && r < 1128)
            proc.setParam(id, (float)(r - 1000));
    });
}

void Panel::channelMenu(juce::Component *target)
{
    juce::PopupMenu m;
    m.addSectionHeader("MIDI CHANNEL");
    for (int c = 1; c <= 16; ++c)
        m.addItem(c, "Channel " + juce::String(c), true, (int)proc.value("channel") == c);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target), [this](int r) {
        if (r >= 1)
            proc.setParam("channel", (float)r);
    });
}

void Panel::outputMenu(juce::Component *target, juce::Rectangle<int> at)
{
    juce::PopupMenu m;
    m.addSectionHeader("WHERE YOUR HAND PLAYS");
    m.addItem(1, "My DAW: a synth on another track", true, proc.port.isEmpty());
    juce::PopupMenu howTo;
    howTo.addItem(10, "FL Studio");
    howTo.addItem(11, "Cubase");
    howTo.addItem(12, "Ableton Live");
    m.addSubMenu("How to connect the synth in ...", howTo);
    auto ports = h4nd::DirectOut::available();
    m.addSeparator();
    m.addSectionHeader("STRAIGHT TO A MIDI PORT");
    if (ports.isEmpty())
        m.addItem(-1, "(no MIDI outputs found)", false);
    for (int p = 0; p < ports.size(); ++p)
        m.addItem(100 + p, ports[p], true, proc.port == ports[p]);
    m.addSeparator();
    m.addItem(-2, "Only filter, volume and freeze? Put H4ND FX on the track: no routing at all", false);
    auto opt = juce::PopupMenu::Options().withTargetComponent(target);
    if (!at.isEmpty())
        opt = opt.withTargetScreenArea(at);
    m.showMenuAsync(opt, [this, ports](int r) {
        if (r >= 10 && r <= 12) {
            static const char *dn[] = {"FL STUDIO", "CUBASE", "ABLETON LIVE"};
            static const char *st[] = {
                "1. H4ND LINK's window: the gear at the top left, then the MIDI settings: OUTPUT PORT 5.\n"
                "2. Your synth's window: the same place, INPUT PORT 5.\n"
                "3. Open your hand: the synth plays.\n\n"
                "FL Studio may pass on the notes only. For filter, volume and freeze put H4ND FX on the synth's mixer track.",
                "1. Load your synth as an instrument track.\n"
                "2. Its MIDI input (left, in the Inspector): H4ND LINK - MIDI out.\n"
                "3. Switch on the track's Monitor button (the small loudspeaker).",
                "1. Put your synth on a MIDI track of its own.\n"
                "2. MIDI From: the track with H4ND LINK, and below it H4ND LINK.\n"
                "3. Monitor: In."};
            how = std::make_unique<juce::AlertWindow>(dn[r - 10], st[r - 10], juce::MessageBoxIconType::NoIcon);
            how->addButton("OK", 0, juce::KeyPress(juce::KeyPress::returnKey), juce::KeyPress(juce::KeyPress::escapeKey));
            how->enterModalState(true, nullptr, false);
            return;
        }
        if (r == 1)
            proc.setPort({});
        else if (r >= 100 && r - 100 < ports.size()) {
            proc.setPort(ports[r - 100]);
            if (say)
                say(proc.portFailed() ? ports[r - 100] + " could not be opened (in use by the DAW?)" : "MIDI goes straight to " + ports[r - 100]);
        }
    });
}

/* ============================================================================= the background === */
juce::Image Panel::makeBackground(juce::Rectangle<float> area, float sc)
{
    std::vector<juce::Point<float>> hot;
    for (auto *k : knobs)
        hot.push_back(k->getBounds().toFloat().getCentre());
    for (auto *b : buttons)
        hot.push_back(b->getBounds().toFloat().getCentre());
    juce::Image face = swtd::picture(juce::Image::ARGB, juce::jmax(1, (int)std::ceil(area.getWidth() * sc)), juce::jmax(1, (int)std::ceil(area.getHeight() * sc)), true);
    {
        juce::Graphics g(face);
        g.addTransform(juce::AffineTransform::translation(-area.getX(), -area.getY()).scaled(sc));
        gl::background(g, {0.0f, 0.0f, (float)W, (float)H});
    }
    juce::Image ink = swtd::picture(juce::Image::ARGB, face.getWidth(), face.getHeight(), true);
    {
        juce::Graphics g(ink);
        g.addTransform(juce::AffineTransform::translation(-area.getX(), -area.getY()).scaled(sc));
        const juce::Colour P = col::PRINT, PS = col::PRINT_SOFT;
        auto frame = [&](juce::Rectangle<float> r, const juce::String &name) { gl::frame(g, r, name, gl::CYAN, 13.0f); };
        frame({SX0, TOP, SX1 - SX0, TOPB - TOP}, "SENSOR");
        frame({HX0, CCY[0], HX1 - HX0, CCH}, "HEIGHT");
        frame({DX0, CCY[0], DX1 - DX0, CCH}, "DISTANCE");
        frame({HX0, CCY[1], HX1 - HX0, CCH}, "TURN");
        frame({DX0, CCY[1], DX1 - DX0, CCH}, "PINCH");
        frame({HX0, CY0, DX1 - HX0, TOPB - CY0}, "CHORD");
        frame({FX0, R2, FX1 - FX0, R2B - R2}, "FREEZE");
        frame({NX0, R2, NX1 - NX0, R2B - R2}, "HANDS");
        frame({OX0, R2, OX1 - OX0, R2B - R2}, "OUTPUT");

        auto ticks = [&](float, float, float, int = 10) {}; /* (the ring shows where it stands) */
        /* names around a stepped knob (the key's, the octave's) */
        auto around = [&](float cx, float cy, float r0, const juce::StringArray &names, float size) {
            const int n = names.size();
            for (int k = 0; k < n; ++k) {
                float a = ((float)k / (float)(n - 1) * 2.0f - 1.0f) * KNOB_ARC;
                text(g, names[k], cx + std::sin(a) * r0, cy - std::cos(a) * r0 + size * 0.35f, size, PS, true, 30.0f);
            }
        };

        /* SENSOR */

        /* HEIGHT, DISTANCE, TURN, PINCH */
        static const char *ends[4][2] = {{"LOW", "HIGH"}, {"FAR", "NEAR"}, {"LEFT", "RIGHT"}, {"OPEN", "PINCHED"}};
        for (int s = 0; s < 4; ++s) {
            const float x0 = s % 2 == 0 ? HX0 : DX0, y = CCY[s / 2] + 24.0f;
            text(g, "ON", x0 + 192.0f, y, 10.5f, P, true, 40.0f);
            text(g, ends[s][0], x0 + 238.0f, y, 10.5f, P, true, 50.0f);
            text(g, ends[s][1], x0 + 294.0f, y, 10.5f, P, true, 58.0f);
            text(g, "INVERT", x0 + 342.0f, y, 10.5f, P, true, 50.0f);
        }

        /* CHORD */
        text(g, "KEY", 1176.0f, 296.0f, 12.0f, P);
        text(g, "OCTAVE", 1282.0f, 306.0f, 11.5f, P);
        text(g, "RANGE", 1372.0f, 306.0f, 11.5f, P);
        text(g, "VELOCITY", 1464.0f, 306.0f, 11.5f, P, true, 90.0f);
        juce::StringArray keys;
        for (int i = 0; i < 12; ++i)
            keys.add(h4nd::noteNameOf(i));
        around(1176.0f, 350.0f, 44.0f, keys, 8.5f);
        around(1282.0f, 350.0f, 33.0f, {"0", "1", "2", "3", "4", "5", "6", "7"}, 8.5f);
        around(1372.0f, 350.0f, 33.0f, {"1", "2", "3", "4"}, 8.5f);
        g.setColour(P.withAlpha(0.8f));
        ticks(1464.0f, 350.0f, 28.0f);
        text(g, "OCT", 1372.0f, 388.0f, 8.5f, PS, true, 40.0f);
        text(g, "CHORDS", 1176.0f, 430.0f, 10.5f, PS, true, 70.0f, juce::Justification::centredLeft);
        text(g, "CC ONLY", 1176.0f, 462.0f, 10.5f, PS, true, 70.0f, juce::Justification::centredLeft);
        text(g, "FIXED", 1464.0f, 430.0f, 10.5f, PS, true, 60.0f, juce::Justification::centredLeft);
        text(g, "DISTANCE", 1464.0f, 462.0f, 10.5f, PS, true, 64.0f, juce::Justification::centredLeft);
        text(g, "FINGERS:  1 NOTE  " + dot() + " 2 FIFTH " + dot() + " 3 TRIAD " + dot() + " 4 SEVENTH " + dot() + " 5 NINTH", 944.0f, 448.0f, 9.5f, PS, true, 300.0f);
        text(g, "SIDE: THE ROOT ON THE SCALE", 944.0f, 466.0f, 9.5f, PS, true, 300.0f);

        /* FREEZE */
        text(g, "CLICK: FREEZE BY HAND", 178.0f, 728.0f, 9.5f, PS, true, 200.0f);
        text(g, "FIST", 322.0f, 582.0f, 12.0f, P);
        text(g, "OFF", 348.0f, 612.0f, 10.5f, PS, true, 50.0f, juce::Justification::centredLeft);
        text(g, "HOLD", 348.0f, 640.0f, 10.5f, PS, true, 50.0f, juce::Justification::centredLeft);
        text(g, "LATCH", 348.0f, 668.0f, 10.5f, PS, true, 50.0f, juce::Justification::centredLeft);
        text(g, "LATCH: A FIST ON, A FIST OFF", 236.0f, 830.0f, 9.5f, PS, true, 320.0f);
        text(g, "HOLD: WHILE THE FIST IS CLOSED", 236.0f, 848.0f, 9.5f, PS, true, 320.0f);

        /* HANDS */
        text(g, "PLAYS", 470.0f, 546.0f, 12.0f, P);
        text(g, "ANY", 496.0f, 572.0f, 10.5f, PS, true, 50.0f, juce::Justification::centredLeft);
        text(g, "LEFT", 496.0f, 600.0f, 10.5f, PS, true, 50.0f, juce::Justification::centredLeft);
        text(g, "RIGHT", 496.0f, 628.0f, 10.5f, PS, true, 50.0f, juce::Justification::centredLeft);
        g.setColour(P.withAlpha(0.3f));
        g.drawLine(568.0f, 534.0f, 568.0f, 660.0f, 1.0f);
        text(g, "HAND 2", 626.0f, 546.0f, 12.0f, P);
        text(g, "ON", 652.0f, 584.0f, 10.5f, PS, true, 40.0f, juce::Justification::centredLeft);
        text(g, "OFF", 652.0f, 616.0f, 10.5f, PS, true, 40.0f, juce::Justification::centredLeft);
        text(g, "SEEN", 771.0f, 546.0f, 12.0f, P);
        text(g, "LEFT", 742.0f, 622.0f, 9.5f, PS, true, 50.0f);
        text(g, "RIGHT", 800.0f, 622.0f, 9.5f, PS, true, 50.0f);
        text(g, "THE OTHER HAND: TWO MORE CCs", 636.0f, 832.0f, 9.5f, PS, true, 380.0f);

        /* OUTPUT */
        text(g, "SMOOTH", 950.0f, 552.0f, 12.0f, P);
        g.setColour(P.withAlpha(0.8f));
        ticks(950.0f, 622.0f, 44.0f);
        text(g, "0", 912.0f, 668.0f, 9.0f, PS, true, 20.0f);
        text(g, "500 MS", 990.0f, 668.0f, 9.0f, PS, true, 50.0f);
        text(g, "CHANNEL", 1096.0f, 552.0f, 11.0f, P, true, 100.0f);
        text(g, "MIDI TO", 1342.0f, 552.0f, 11.0f, P, true, 100.0f);
        text(g, "MIDI OUT", 1078.0f, 648.0f, 10.0f, PS, true, 80.0f, juce::Justification::centredLeft);
        text(g, "ALL NOTES OFF", 1428.0f, 648.0f, 9.5f, PS, true, 110.0f, juce::Justification::centredRight);
        text(g, "MIDI MONITOR", 1278.0f, 668.0f, 9.5f, PS, true, 140.0f);
        text(g, "THROUGH THE DAW:", 952.0f, 722.0f, 9.5f, PS, true, 160.0f);
        text(g, "ROUTE THIS TRACK'S", 952.0f, 740.0f, 9.5f, PS, true, 160.0f);
        text(g, "MIDI TO YOUR SYNTH.", 952.0f, 758.0f, 9.5f, PS, true, 160.0f);
        text(g, "MIDI COMING IN", 952.0f, 790.0f, 9.5f, PS, true, 160.0f);
        text(g, "PASSES THROUGH.", 952.0f, 808.0f, 9.5f, PS, true, 160.0f);

        /* the name, the maker */
        {
            const float h = 18.0f, cw = 6.0f * h / 8.2f;
            gl::dotText(g, "H", {72.0f, 875.0f, cw, h}, h, gl::CYAN, juce::Justification::centredLeft);
            gl::dotText(g, "4", {72.0f + cw, 875.0f, cw, h}, h, gl::VIOLET, juce::Justification::centredLeft);
            gl::dotText(g, "ND LINK", {72.0f + 2.0f * cw, 875.0f, 7.0f * cw, h}, h, gl::CYAN, juce::Justification::centredLeft);
        }
        text(g, "YOUR HAND AS MIDI " + dot() + " SWTD AUDIO", 800.0f, 884.0f, 10.0f, PS, true, 400.0f);
        gl::dotText(g, "SWTDR34MZ", {1388.0f, 878.0f, 140.0f, 13.0f}, 10.0f, gl::VIOLET, juce::Justification::centredRight);
    }
    juce::Graphics g(face);
    g.drawImageAt(ink, 0, 0);
    return face;
}

void Panel::paint(juce::Graphics &g)
{
    const float density = physScale(g);
    if (sharp.moving || (lastDensity > 0.0f && std::fabs(density - lastDensity) > 0.001f))
        dfui::markMotion();
    lastDensity = density;
    const float full = dfui::bucket(juce::jlimit(0.5f, 3.0f, sharp.full(density)));
    if (bg.isNull() || (!dfui::inMotion() && std::fabs(full - bgScale) > 0.01f)) {
        bgScale = full;
        bg = makeBackground({0.0f, 0.0f, (float)W, (float)H}, full);
    }
    g.drawImage(bg, getLocalBounds().toFloat());
    sharp.draw(g, density, bgScale, [this](juce::Graphics &zg, float zd) {
        auto part = sharp.r.expanded(4.0f).getIntersection({0.0f, 0.0f, (float)W, (float)H});
        auto img = makeBackground(part, juce::jmin(zd, 6.0f));
        zg.drawImage(img, part);
    }, dfui::inMotion());
}

std::vector<szoom::Section> Panel::zoomSections() const
{
    std::vector<szoom::Section> v;
    auto f = font(15.0f * PRINT, true);
    auto add = [&](juce::Rectangle<float> area, const char *name) {
        v.push_back({area.expanded(0.0f, 2.0f).withTrimmedTop(-8.0f), szoom::tabFor(name, f, area.getX() + 20.0f, area.getY() - 9.0f, 18.0f)});
    };
    add({SX0, TOP, SX1 - SX0, TOPB - TOP}, "SENSOR");
    add({HX0, CCY[0], HX1 - HX0, CCH}, "HEIGHT");
    add({DX0, CCY[0], DX1 - DX0, CCH}, "DISTANCE");
    add({HX0, CCY[1], HX1 - HX0, CCH}, "TURN");
    add({DX0, CCY[1], DX1 - DX0, CCH}, "PINCH");
    add({HX0, CY0, DX1 - HX0, TOPB - CY0}, "CHORD");
    add({FX0, R2, FX1 - FX0, R2B - R2}, "FREEZE");
    add({NX0, R2, NX1 - NX0, R2B - R2}, "HANDS");
    add({OX0, R2, OX1 - OX0, R2B - R2}, "OUTPUT");
    return v;
}
} // namespace hui
