/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
/* H4ndFxShot: H4ND FX's window as PNGs without a window, its processor's self test.
 *   H4ndFxShot serve <seconds>: an effect in an endless track, for tests/camera.py
 *   H4ndFxShot --selftest | H4ndFxShot tips | H4ndFxShot <dir> [scale] [frames.jsonl] */
#include "fx/FxEditor.h"
#include "fx/FxProcessor.h"
#include <cstdio>
#include <fstream>

static int fails = 0;
static void check(bool ok, const char *w)
{
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", w);
    fails += !ok;
}
static std::string hand(double y, double dist, double fist, double x = 0.5, const char *side = "R", double turn = 0.5, double pinch = 0.0)
{
    char b[320];
    std::snprintf(b, sizeof b, "{\"type\":\"frame\",\"t\":1,\"aspect\":1.7778,\"hands\":[{\"side\":\"%s\",\"x\":%.3f,\"y\":%.3f,\"dist\":%.3f,\"fist\":%.3f,\"fingers\":3,\"turn\":%.3f,\"pinch\":%.3f,\"lm\":[]}]}", side, x, y, dist, fist, turn, pinch);
    return b;
}
static float play(FxProcessor &p, int blocks, const std::string &h, float *last = nullptr)
{
    juce::AudioBuffer<float> b(2, 480);
    juce::MidiBuffer m;
    static double ph = 0;
    float r = 0;
    for (int k = 0; k < blocks; ++k) {
        if (!h.empty() && k % 2 == 0)
            p.receive(h.data(), h.size());
        for (int i = 0; i < 480; ++i) {
            const float v = 0.3f * (float)std::sin(ph);
            ph += 6.283185307 * 200.0 / 48000.0;
            b.setSample(0, i, v), b.setSample(1, i, v);
        }
        p.processBlock(b, m);
        r = b.getRMSLevel(0, 0, 480);
        juce::Thread::sleep(4);
    }
    if (last)
        *last = r;
    return r;
}
static int selftest()
{
    FxProcessor p;
    p.setPlayConfigDetails(2, 2, 48000.0, 480);
    p.prepareToPlay(48000.0, 480);
    const float dry = play(p, 4, "");
    check(std::fabs(dry - 0.2121f) < 0.002f, "no hand: the track as it is");
    check(play(p, 60, hand(1.0, 0.0, 0.0)) < 0.002f, "a hand far away: silent");
    check(std::fabs(play(p, 60, hand(1.0, 1.0, 0.0)) - dry) < 0.01f, "near: full");
    play(p, 30, hand(1.0, 1.0, 1.0));
    check(p.frozen.load(), "a fist freezes");
    play(p, 30, hand(1.0, 1.0, 0.0));
    check(!p.frozen.load(), "an open hand lets go");
    {
        /* FREEZE pressed in the app: it reaches the plugin, and goes when the app says so - or is gone */
        const auto on = hand(1.0, 1.0, 0.0), fz = "{\"freeze\":1," + on.substr(1);
        play(p, 10, fz);
        check(p.frozen.load(), "FREEZE in the app freezes the track");
        play(p, 10, on);
        check(!p.frozen.load(), "... and lets go");
        play(p, 10, fz);
        juce::Thread::sleep(650);
        play(p, 4, "");
        check(!p.frozen.load(), "... also when the app is closed");
    }
    juce::Thread::sleep(320);
    for (int i = 0; i < 6; ++i)
        play(p, 30, "");
    check(std::fabs(play(p, 2, "") - dry) < 0.002f, "the hand gone: the track as it was");
    /* TURN and PINCH: off to start with, then each on its own */
    check(std::fabs(play(p, 60, hand(1.0, 1.0, 0.0, 0.5, "R", 0.0, 1.0)) - dry) < 0.01f, "TURN and PINCH are off to start with");
    p.setParam("pDest", 3.0f), p.setParam("pFrom", 100.0f), p.setParam("pTo", 0.0f), p.setParam("dDest", 0.0f);
    check(play(p, 60, hand(1.0, 1.0, 0.0, 0.5, "R", 0.5, 1.0)) < 0.002f, "PINCH moves the volume: closed, silent");
    check(std::fabs(play(p, 60, hand(1.0, 1.0, 0.0)) - dry) < 0.01f, "... open, full");
    p.setParam("pDest", 0.0f), p.setParam("tDest", 5.0f), p.setParam("tFrom", 0.0f), p.setParam("tTo", 100.0f);
    check(play(p, 60, hand(1.0, 1.0, 0.0, 0.5, "R", 1.0)) < 0.01f, "TURN moves the place: to the right, the left side is silent");
    check(std::fabs(play(p, 60, hand(1.0, 1.0, 0.0, 0.5, "R", 0.5)) - dry) < 0.01f, "... upright, the middle");
    p.setCurrentProgram(0);
    p.setParam("hand", 1.0f);
    check(std::fabs(play(p, 60, hand(1.0, 0.0, 0.0)) - dry) < 0.002f, "HAND LEFT: a right hand does nothing");
    p.setParam("hand", 0.0f);
    for (int i = 0; i < p.getNumPrograms(); ++i) {
        p.setCurrentProgram(i);
        juce::Thread::sleep(320);
        play(p, 200, "");
        if (i != 1 && i != 3 && i != 4)   /* (those have a reverb of their own / a hand's) */
            check(std::fabs(play(p, 2, "") - dry) < 0.004f, ("without a hand " + p.presetName + " leaves the track alone").toRawUTF8());
    }
    p.setCurrentProgram(2);
    p.setParam("out", -3.0f);
    p.uiScale = 0.8f;
    juce::MemoryBlock a, b;
    p.getStateInformation(a);
    FxProcessor q;
    q.setStateInformation(a.getData(), (int)a.getSize());
    q.getStateInformation(b);
    check(a == b && q.presetName == "DJ HAND" && q.value("filter") == 2.0f && std::fabs(q.value("out") + 3.0f) < 0.01f, "state: round trip");
    q.setCurrentProgram(0);
    check(std::fabs(q.value("out") + 3.0f) < 0.01f, "a preset leaves the output level");
    for (int i = 0; i < 100 && (p.server.port() == 0 || q.server.port() == 0); ++i)
        juce::Thread::sleep(20);
    check(p.server.port() != 0 && q.server.port() != 0 && p.server.port() != q.server.port(), "two of them: a port each");
    /* the window opened and closed, again and again */
    for (int i = 0; i < 5; ++i)
        std::unique_ptr<juce::AudioProcessorEditor>(p.createEditor());
    p.uiScale = 9.0f;
    {
        std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
        check(e->getWidth() <= fxui::Panel::W * 2.5 + 1, "an absurd size kept: no bigger than allowed");
    }
    std::printf(fails ? "%d FAILED\n" : "H4ND FX: all good\n", fails);
    return fails != 0;
}
static void png(const juce::Image &i, const juce::File &f)
{
    f.deleteFile();
    juce::FileOutputStream o(f);
    juce::PNGImageFormat().writeImageToStream(i, o);
}
int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 1 && !std::strcmp(argv[1], "--selftest"))
        return selftest();
    FxProcessor p;
    p.setPlayConfigDetails(2, 2, 48000.0, 480);
    p.prepareToPlay(48000.0, 480);
    if (argc > 2 && !std::strcmp(argv[1], "serve")) {
        /* plays for some seconds like a DAW and says, once a second, what came over the link (tests/camera.py) */
        juce::AudioBuffer<float> b(2, 480);
        juce::MidiBuffer m;
        double ph = 0, last = -1.0;
        int frames = 0, frozen = 0, hands = 0;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int k = 0, sec = 0; sec < juce::String(argv[2]).getIntValue(); ++k) {
            while (juce::Time::getMillisecondCounterHiRes() - t0 < k * 10.0)
                juce::Thread::sleep(1);
            for (int i = 0; i < 480; ++i, ph += 0.0262)
                b.setSample(0, i, 0.3f * (float)std::sin(ph)), b.setSample(1, i, 0.3f * (float)std::sin(ph));
            p.processBlock(b, m);
            const auto s = p.seen();
            frames += s.at != last;
            last = s.at;
            hands += p.presence.load() > 0.5f;
            frozen += p.frozen.load();
            if (k % 100 == 99) {
                std::printf("{\"linked\":%d,\"frames\":%d,\"hand\":%d,\"frozen\":%d,\"filter\":%.3f,\"volume\":%.3f}\n", (int)p.linked(), frames, hands, frozen, p.now[1].load(), p.now[3].load());
                std::fflush(stdout);
                frames = frozen = hands = 0;
                ++sec;
            }
        }
        return 0;
    }
    p.uiScale = 1.0f;
    if (argc > 1 && !std::strcmp(argv[1], "tips")) {
        std::unique_ptr<FxEditor> e(static_cast<FxEditor *>(p.createEditor()));
        int bad = 0;
        for (auto *c : e->getPanel().getChildren()) {
            auto f = e->getPanel().find(*c);
            if (f.label.isEmpty())
                continue;
            auto t = e->getTips().getTipFor(*c);
            std::printf("%-18s %s\n", f.label.toRawUTF8(), t.replace("\n", " | ").toRawUTF8());
            bad += !t.containsChar('\n');
        }
        std::printf("%d without a line\n", bad);
        return bad != 0;
    }
    const juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "shots");
    dir.createDirectory();
    const float sc = argc > 2 ? juce::String(argv[2]).getFloatValue() : 1.0f;
    std::vector<std::string> fr;
    if (argc > 3) {
        std::ifstream in(argv[3]);
        for (std::string l; std::getline(in, l);)
            fr.push_back(l);
    }
    auto shot = [&](const char *name, int frame, int zoom = -1, std::function<void()> before = {}) {
        if (before)
            before();
        std::unique_ptr<FxEditor> e(static_cast<FxEditor *>(p.createEditor()));
        e->setSize((int)(fxui::Panel::W * sc), (int)(fxui::Panel::H * sc));
        if (frame >= 0)
            for (int i = 0; i < 24; ++i) {
                const auto &f = fr[(size_t)juce::jlimit(0, (int)fr.size() - 1, frame - 23 + i)];
                p.receive(f.data(), f.size());
                play(p, 2, "");
            }
        if (zoom >= 0)
            e->getZoom().zoomTo(zoom);
        if (frame >= 0)
            p.receive(fr[(size_t)frame].data(), fr[(size_t)frame].size());
        e->getPanel().refresh();
        png(e->createComponentSnapshot(e->getLocalBounds()), dir.getChildFile(name));
    };
    shot("fx-steps.png", -1);
    if (!fr.empty()) {
        shot("fx.png", 7 * 60);
        shot("fx-turn.png", (int)(17.35 * 60), -1, [&] { p.setCurrentProgram(4); });
        shot("fx-pinch.png", (int)(19.1 * 60), -1, [&] { p.setCurrentProgram(5); });
        p.setCurrentProgram(0);
        shot("fx-frozen.png", (int)(12.6 * 60));
        shot("fx-hall.png", 5 * 60, -1, [&] { p.setCurrentProgram(3); });
        for (int z = 0; z < 8; ++z)
            shot(("fx-zoom" + juce::String(z) + ".png").toRawUTF8(), 7 * 60, z);
    }
    return 0;
}
