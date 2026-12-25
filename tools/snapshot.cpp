/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
/* H4ndShot: the editor as PNGs without a window (for checking the panel's drawing), the processor's self test, the
 * film's frames.
 *   H4ndShot --selftest [frames.jsonl]          the processor, the presets, the state, the link (a real socket)
 *   H4ndShot out.png [scale] [frames.jsonl]     the whole window (with the demo's hands at 10.9 s), and every section
 *   H4ndShot tips                               every control's tooltip
 *   H4ndShot film <dir> <frames.jsonl>          16 s of the panel playing the demo's hands, 30 frames a second
 * frames.jsonl: node tools/demo_frames.mjs > frames.jsonl (the app's demo hand, as the app sends it) */
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "ui/Render.h"
#include <cstdio>
#include <fstream>

static int fails = 0;
static void check(bool ok, const char *what)
{
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        ++fails;
}

static std::vector<std::string> loadFrames(const char *path)
{
    std::vector<std::string> v;
    if (path == nullptr)
        return v;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line))
        if (!line.empty())
            v.push_back(line);
    return v;
}

static bool writePng(const juce::Image &img, const juce::String &path)
{
    juce::File f(juce::File::getCurrentWorkingDirectory().getChildFile(path));
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat png;
    return os.openedOk() && png.writeImageToStream(img, os);
}

/* a few blocks (the processor runs on wall-clock time: the blocks are as long as they say) */
static void run(H4ndProcessor &p, int blocks, juce::MidiBuffer *collect = nullptr, bool sleep = true)
{
    juce::AudioBuffer<float> buf(2, 256);
    for (int b = 0; b < blocks; ++b) {
        juce::MidiBuffer m;
        p.processBlock(buf, m);
        if (collect)
            for (const auto e : m)
                collect->addEvent(e.getMessage(), 0);
        if (sleep)
            juce::Thread::sleep(5);
    }
}

static std::string hand(double x, double y, double dist, double fist, int fingers, const char *side = "R", double turn = 0.5, double pinch = 0.0)
{
    char b[256];
    std::snprintf(b, sizeof b, "{\"type\":\"frame\",\"t\":1,\"aspect\":1.7778,\"hands\":[{\"side\":\"%s\",\"x\":%.3f,\"y\":%.3f,\"dist\":%.3f,\"fist\":%.3f,\"fingers\":%d,\"turn\":%.3f,\"pinch\":%.3f,\"lm\":[]}]}",
                  side, x, y, dist, fist, fingers, turn, pinch);
    return b;
}

static int selftest(const char *framesPath)
{
    {
        H4ndProcessor p;
        p.setPlayConfigDetails(0, 2, 48000.0, 256);
        p.prepareToPlay(48000.0, 256);
        p.setParam("smooth", 0.0f);
        juce::MidiBuffer got;
        run(p, 2, &got);
        /* a hand in the middle, three fingers: A minor pentatonic around A4 - three notes, CC 74 and CC 7 */
        auto f = hand(0.5, 0.5, 0.5, 0.0, 3);
        p.receive(f.data(), f.size());
        run(p, 3, &got);
        int ons = 0, cc74 = -1, cc7 = -1;
        for (const auto e : got) {
            const auto &m = e.getMessage();
            if (m.isNoteOn())
                ++ons;
            if (m.isController() && m.getControllerNumber() == 74)
                cc74 = m.getControllerValue();
            if (m.isController() && m.getControllerNumber() == 7)
                cc7 = m.getControllerValue();
        }
        check(ons == 3, "three fingers play three notes");
        check(cc74 == 65 && cc7 == 79, "height and distance as CC 74 and CC 7");
        check(p.notesCount.load() == 3 && p.valueNow[0].load() == 65, "the panel's values");
        /* a fist: frozen (LATCH) */
        for (int i = 0; i < 12; ++i) {
            auto fz = hand(0.5, 0.5, 0.5, 1.0, 0);
            p.receive(fz.data(), fz.size());
            run(p, 1);
            juce::Thread::sleep(12);
        }
        check(p.frozenNow.load() && p.notesCount.load() == 3, "a fist freezes the chord");
        /* channel 5: the notes go off on channel 1 first */
        got.clear();
        p.setParam("channel", 5.0f);
        run(p, 2, &got);
        int offs1 = 0;
        for (const auto e : got)
            if (e.getMessage().isNoteOff() && e.getMessage().getChannel() == 1)
                ++offs1;
        check(offs1 == 3, "a new channel: the old notes off where they were");
        /* MIDI coming in passes through */
        {
            juce::AudioBuffer<float> buf(2, 256);
            juce::MidiBuffer m;
            m.addEvent(juce::MidiMessage::noteOn(3, 40, (juce::uint8)99), 10);
            p.processBlock(buf, m);
            bool through = false;
            for (const auto e : m)
                through |= e.getMessage().isNoteOn() && e.getMessage().getNoteNumber() == 40 && e.getMessage().getChannel() == 3;
            check(through, "MIDI coming in passes through");
            float peak = buf.getMagnitude(0, 256);
            check(peak == 0.0f, "no sound of its own");
        }
        /* the state: saved, loaded into another, saved again - the same */
        p.setParam("hCC", 71.0f);
        p.setCurrentProgram(3);
        juce::MemoryBlock a, b;
        p.getStateInformation(a);
        H4ndProcessor q;
        q.setStateInformation(a.getData(), (int)a.getSize());
        q.getStateInformation(b);
        check(a == b, "state: round trip");
        check(q.presetName() == "FILTER HAND" && q.value("nOn") < 0.5f && !q.edited(), "state: the preset comes back");
        /* a preset changes how the hand plays, not the channel */
        q.setParam("channel", 9.0f);
        q.setCurrentProgram(1);
        check(q.value("channel") == 9.0f && q.presetName() == "PAD SWELL" && q.value("dCC") == 11.0f, "preset: the channel stays");
        q.setParam("hLo", 3.0f);
        check(q.edited(), "preset: a knob turned shows it edited");
        /* TURN and PINCH: off to start with, then a CC each, and the chord stays while the fingers pinch */
        {
            H4ndProcessor t;
            t.setPlayConfigDetails(0, 2, 48000.0, 256);
            t.prepareToPlay(48000.0, 256);
            auto go = [&](double turn, double pinch, int fingers, juce::MidiBuffer &out) {
                out.clear();
                for (int i = 0; i < 25; ++i) {
                    const auto h = hand(0.5, 0.5, 0.5, 0.0, fingers, "R", turn, pinch);
                    t.receive(h.data(), h.size());
                    run(t, 1, &out, false);
                    juce::Thread::sleep(12);
                }
            };
            auto last = [](const juce::MidiBuffer &m, int cc) {
                int v = -1;
                for (const auto e : m)
                    if (e.getMessage().isControllerOfType(cc))
                        v = e.getMessage().getControllerValue();
                return v;
            };
            juce::MidiBuffer m;
            go(0.9, 0.0, 5, m);
            check(last(m, 71) < 0 && last(m, 1) < 0, "TURN and PINCH are off to start with");
            t.setCurrentProgram(12);
            check(t.presetName() == "SINGING HAND" && t.value("tOn") > 0.5f && t.value("pOn") > 0.5f, "SINGING HAND switches both on");
            t.setParam("tLo", 0.0f), t.setParam("tHi", 127.0f);
            go(1.0, 0.0, 5, m);
            check(last(m, 71) >= 126 && t.valueNow[4].load() >= 126, "TURN to the right: CC 71 up");
            go(0.5, 1.0, 3, m);
            check(last(m, 1) >= 126 && t.valueNow[5].load() >= 126 && t.notesCount.load() == 5, "PINCH: CC 1 up, the chord stays");
            /* FREEZE pressed in the app */
            const auto h = hand(0.5, 0.5, 0.5, 0.0, 5), fz = "{\"freeze\":1," + h.substr(1);
            t.receive(fz.data(), fz.size());
            run(t, 2);
            check(t.frozenNow.load(), "FREEZE in the app freezes the chord");
            t.receive(h.data(), h.size());
            run(t, 2);
            check(!t.frozenNow.load(), "... and lets go");
            /* a project from before 2.3 knows neither: both off, whatever was on before */
            juce::MemoryBlock old;
            H4ndProcessor before;
            before.getStateInformation(old);
            auto x = juce::AudioProcessor::getXmlFromBinary(old.getData(), (int)old.getSize());
            for (int i = x->getNumChildElements(); --i >= 0;) {
                auto *c = x->getChildElement(i);
                const auto id = c->getStringAttribute("id");
                if (id == "tOn" || id == "pOn")
                    x->removeChildElement(c, true);
            }
            juce::AudioProcessor::copyXmlToBinary(*x, old);
            t.setStateInformation(old.getData(), (int)old.getSize());
            check(t.value("tOn") < 0.5f && t.value("pOn") < 0.5f, "an older project: TURN and PINCH off");
        }
        /* (pluginval's state test: an on / off parameter left between 0 and 1, the state restored exactly) */
        auto *on = q.param("hInv");
        on->setValueNotifyingHost(0.69f);
        juce::MemoryBlock m1;
        q.getStateInformation(m1);
        on->setValueNotifyingHost(0.71f);
        q.setStateInformation(m1.getData(), (int)m1.getSize());
        check(std::fabs(on->getValue() - 1.0f) < 0.01f, "state: an on / off parameter restored exactly");
    }
    {
        /* the link, through a real socket: the handshake (the homepage may, other sites may not), a frame */
        H4ndProcessor p;
        p.setPlayConfigDetails(0, 2, 48000.0, 256);
        p.prepareToPlay(48000.0, 256);
        for (int i = 0; i < 100 && p.server.port() == 0; ++i)
            juce::Thread::sleep(20);
        const int port = p.server.port();
        check(port >= h4nd::link::kFirstPort && port < h4nd::link::kFirstPort + h4nd::link::kPorts, "the link listens on one of its eight ports");
        auto talk = [&](const char *origin, std::string &reply, bool sendFrame) {
            juce::StreamingSocket s;
            if (!s.connect("127.0.0.1", port, 2000))
                return false;
            std::string req = "GET /h4nd HTTP/1.1\r\nHost: 127.0.0.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
                              "Sec-WebSocket-Version: 13\r\nOrigin: " + std::string(origin) + "\r\n\r\n";
            s.write(req.data(), (int)req.size());
            char buf[4096];
            for (int i = 0; i < 40 && reply.find("\r\n\r\n") == std::string::npos; ++i)
                if (s.waitUntilReady(true, 50) == 1) {
                    int n = s.read(buf, sizeof buf, false);
                    if (n <= 0)
                        break;
                    reply.append(buf, (size_t)n);
                }
            if (sendFrame) {
                const std::string msg = hand(0.2, 0.9, 0.3, 0.0, 2);
                std::string fr;
                fr += (char)0x81;
                fr += (char)(0x80 | 126);
                fr += (char)(msg.size() >> 8);
                fr += (char)(msg.size() & 255);
                const unsigned char mk[4] = {1, 2, 3, 4};
                fr.append((const char *)mk, 4);
                for (size_t i = 0; i < msg.size(); ++i)
                    fr += (char)(msg[i] ^ mk[i % 4]);
                s.write(fr.data(), (int)fr.size());
                juce::Thread::sleep(150);
                /* the hello came after the handshake */
                for (int i = 0; i < 10; ++i)
                    if (s.waitUntilReady(true, 50) == 1) {
                        int n = s.read(buf, sizeof buf, false);
                        if (n <= 0)
                            break;
                        reply.append(buf, (size_t)n);
                    }
            }
            s.close();
            return true;
        };
        std::string r1, r2;
        check(talk("https://evil.example", r1, false) && r1.find("403") != std::string::npos, "another website is turned away");
        check(talk("https://swtdr34mz-afk.github.io", r2, true) && r2.find("101 Switching") != std::string::npos, "the homepage connects");
        check(r2.find("\"hello\"") != std::string::npos && r2.find("H4ND LINK") != std::string::npos, "the plugin says hello");
        run(p, 2);
        check(p.notesCount.load() == 2 && p.seen().p.frame.n == 1, "a frame through the socket plays (two fingers: a fifth)");
    }
    if (framesPath != nullptr) {
        /* the whole demo, played in: chords change, it freezes, it lets go, nothing hangs */
        auto frames = loadFrames(framesPath);
        check(frames.size() > 500, "the demo's frames");
        H4ndProcessor p;
        p.setPlayConfigDetails(0, 2, 48000.0, 256);
        p.prepareToPlay(48000.0, 256);
        juce::MidiBuffer all;
        int maxNotes = 0, chordChanges = 0, lastCount = 0;
        bool froze = false;
        for (auto &f : frames) {
            p.receive(f.data(), f.size());
            run(p, 1, &all, false);
            juce::Thread::sleep(16);
            maxNotes = juce::jmax(maxNotes, p.notesCount.load());
            froze |= p.frozenNow.load();
            if (p.notesCount.load() != lastCount)
                ++chordChanges, lastCount = p.notesCount.load();
        }
        int on = 0, off = 0;
        for (const auto e : all)
            on += e.getMessage().isNoteOn(), off += e.getMessage().isNoteOff();
        check(maxNotes == 5 && froze && chordChanges > 4, "the demo: five fingers, a freeze, chords changing");
        check(on - off == p.notesCount.load(), "every note on has its note off (or is still playing)");
    }
    std::printf(fails ? "%d FAILED\n" : "all self tests passed\n", fails);
    return fails ? 1 : 0;
}

/* the film: 16 s, the panel playing the demo's hands, 30 frames a second, the whole window at its own size (the
 * homepage's film crops and cuts them) */
static int filmFrames(const char *dirPath, const char *framesPath)
{
    auto frames = loadFrames(framesPath);
    if (frames.empty())
        return 1;
    juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile(dirPath);
    dir.createDirectory();
    H4ndProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000.0, 256);
    proc.prepareToPlay(48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(hui::Panel::W, hui::Panel::H + hui::Bar::H);
    auto &pn = dynamic_cast<H4ndEditor *>(ed.get())->getPanel();
    const float VW = (float)ed->getWidth(), VH = (float)ed->getHeight();
    juce::AudioBuffer<float> buf(2, 256);
    int n = 0;
    for (size_t i = 0; i < frames.size(); ++i) {
        proc.receive(frames[i].data(), frames[i].size());
        juce::MidiBuffer m;
        proc.processBlock(buf, m);
        juce::Thread::sleep(16);
        if (i % 2)
            continue;
        pn.poll();
        juce::Image img(juce::Image::RGB, (int)VW, (int)VH, true);
        {
            juce::Graphics g(img);
            g.fillAll(juce::Colour(0xff0a0c10));
            const float z = juce::jmin(VW / (float)ed->getWidth(), VH / (float)ed->getHeight());
            g.addTransform(juce::AffineTransform::translation((VW / z - (float)ed->getWidth()) * 0.5f, (VH / z - (float)ed->getHeight()) * 0.5f).scaled(z));
            ed->paintEntireComponent(g, true);
        }
        writePng(img, dir.getChildFile("f" + juce::String(n++).paddedLeft('0', 4) + ".png").getFullPathName());
    }
    std::printf("wrote %d frames into %s\n", n, dir.getFullPathName().toRawUTF8());
    return 0;
}

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 1 && juce::String(argv[1]) == "--selftest")
        return selftest(argc > 2 ? argv[2] : nullptr);
    if (argc > 3 && juce::String(argv[1]) == "film")
        return filmFrames(argv[2], argv[3]);

    H4ndProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000.0, 256);
    proc.prepareToPlay(48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(hui::Panel::W, hui::Panel::H + hui::Bar::H);
    auto &pn = dynamic_cast<H4ndEditor *>(ed.get())->getPanel();

    if (argc > 1 && juce::String(argv[1]) == "tips") {
        swtd::Tips t(ed.get(), "h4nd", kTips);
        t.setFinder([&pn](juce::Component &c, juce::Point<int> pt) { return pn.find(c, pt); });
        int n = 0, missing = 0;
        for (auto *c : pn.getChildren()) {
            auto tip = t.getTipFor(*c);
            if (tip.isEmpty())
                continue;
            ++n;
            if (!tip.containsChar('\n'))
                ++missing;
            std::printf("%s\n---\n", tip.toRawUTF8());
        }
        std::printf("%d controls with a tip, %d with a name only\n", n, missing);
        return missing > 0 ? 1 : 0;
    }

    /* the demo's hands, up to 10.9 s (five fingers, a C6/9), so the displays show something (a first picture before,
     * so the panel's background is made already and the hands are fresh when it is drawn) */
    ed->createComponentSnapshot(ed->getLocalBounds(), true, argc > 2 ? (float)std::atof(argv[2]) : 1.0f);
    if (argc > 3) {
        proc.setParam("tOn", 1.0f), proc.setParam("pOn", 1.0f);   /* (all four cells lit) */
        auto frames = loadFrames(argv[3]);
        for (size_t i = 0; i < frames.size() && i < 654; ++i) {
            proc.receive(frames[i].data(), frames[i].size());
            run(proc, 1, nullptr, false);
            juce::Thread::sleep(16);
        }
    }
    pn.poll();
    juce::String out = argc > 1 ? argv[1] : "h4nd.png";
    float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
    bool ok = writePng(img, out);
    std::printf("%s %s (%dx%d)\n", ok ? "wrote" : "FAILED", out.toRawUTF8(), img.getWidth(), img.getHeight());
    /* every section, larger (as the section zoom shows it) */
    const char *tag[9] = {"sensor", "height", "distance", "turn", "pinch", "chord", "freeze", "hands", "output"};
    auto secs = pn.zoomSections();
    for (size_t i = 0; i < secs.size() && i < 9; ++i) {
        auto r = secs[i].area.getUnion(secs[i].tab).expanded(10.0f);
        const float z = juce::jmin(2.2f, 1500.0f / r.getWidth());
        juce::Image si(juce::Image::ARGB, (int)(r.getWidth() * z), (int)(r.getHeight() * z), true);
        juce::Graphics g(si);
        g.addTransform(juce::AffineTransform::translation(-r.getX(), -r.getY()).scaled(z));
        pn.paintEntireComponent(g, true);
        auto name = out.upToLastOccurrenceOf(".png", false, false) + "-" + tag[i] + ".png";
        writePng(si, name);
        std::printf("wrote %s\n", name.toRawUTF8());
    }
    ed.reset();
    return ok ? 0 : 1;
}
