/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
#include "FxProcessor.h"
#include "../../common/SwtdFolder.h"
#include "../SwtdGesture.h"
#include "FxEditor.h"

using namespace h4nd;

static const char *SRC[MOVES] = {"h", "d", "x", "t", "p"};

juce::AudioProcessorValueTreeState::ParameterLayout FxProcessor::layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const FxParams d;
    auto F = [&](const String &id, const String &name, float lo, float hi, float def, const char *unit, float skewMid = 0.0f) {
        NormalisableRange<float> r(lo, hi);
        if (skewMid > 0.0f)
            r.setSkewForCentre(skewMid);
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{id, 1}, name, r, def, AudioParameterFloatAttributes().withLabel(unit).withStringFromValueFunction([](float v, int) { return String(v, std::fabs(v) < 10.0f ? 1 : 0); })));
    };
    auto C = [&](const String &id, const String &name, StringArray items, int def) { l.add(std::make_unique<AudioParameterChoice>(ParameterID{id, 1}, name, items, def)); };
    auto B = [&](const String &id, const String &name, bool def) { l.add(std::make_unique<AudioParameterBool>(ParameterID{id, 1}, name, def)); };
    const char *names[MOVES] = {"Height", "Distance", "Side", "Turn", "Pinch"};
    for (int s = 0; s < MOVES; ++s) {
        const String i(SRC[s]), n(names[s]);
        C(i + "Dest", n + " Moves", {"OFF", "FILTER", "RESONANCE", "VOLUME", "REVERB", "PAN"}, d.dest[(size_t)s]);
        F(i + "From", n + " From", 0.0f, 100.0f, d.from[(size_t)s] * 100.0f, "%");
        F(i + "To", n + " To", 0.0f, 100.0f, d.to[(size_t)s] * 100.0f, "%");
    }
    C("filter", "Filter Type", {"LOW PASS", "HIGH PASS", "DJ"}, d.filter);
    F("reso", "Resonance", 0.0f, 100.0f, d.reso * 100.0f, "%");
    F("reverb", "Reverb", 0.0f, 100.0f, d.reverb * 100.0f, "%");
    F("time", "Reverb Time", 0.3f, 20.0f, d.time, "s", 3.0f);
    C("fist", "Fist", {"OFF", "FREEZE", "MUTE"}, d.fist);
    B("over", "Play Over Freeze", d.playOver);
    C("gone", "Hand Gone", {"LET GO", "STAY"}, d.stay ? 1 : 0);
    F("smooth", "Smooth", 0.0f, 500.0f, d.smooth, "ms", 80.0f);
    F("out", "Output", -24.0f, 12.0f, d.outDb, "dB");
    B("freeze", "Freeze", false);
    C("hand", "Hand", {"ANY", "LEFT", "RIGHT"}, 0);
    return l;
}

const std::vector<FxProcessor::Preset> &FxProcessor::factory()
{
    static const std::vector<Preset> v{
        {"INIT", "height the filter, distance the volume, a fist freezes", {}},
        {"DARK SWELL", "a pad out of nothing: soft, wide, the reverb behind it",
         {{"hFrom", 22.0f}, {"hTo", 88.0f}, {"reso", 32.0f}, {"reverb", 24.0f}, {"time", 5.0f}, {"smooth", 90.0f}, {"over", 1.0f}}},
        {"DJ HAND", "one hand, both filters: low pass below, high pass above, the middle open",
         {{"filter", 2.0f}, {"hFrom", 0.0f}, {"hTo", 100.0f}, {"dDest", 0.0f}, {"reso", 42.0f}, {"smooth", 25.0f}, {"gone", 0.0f}}},
        {"INTO THE HALL", "nearer is drier: far away the track stands in a hall",
         {{"hDest", 1.0f}, {"hFrom", 35.0f}, {"dDest", 4.0f}, {"dFrom", 85.0f}, {"dTo", 0.0f}, {"xDest", 5.0f}, {"xFrom", 15.0f}, {"xTo", 85.0f}, {"time", 7.0f}, {"smooth", 60.0f}}},
        {"FIVE KNOBS", "everything one hand can do: height the filter, distance the volume, side the place, turned it sings, pinched it blooms",
         {{"hFrom", 20.0f}, {"hTo", 100.0f}, {"dFrom", 25.0f}, {"xDest", 5.0f}, {"xFrom", 15.0f}, {"xTo", 85.0f}, {"tDest", 2.0f}, {"tFrom", 10.0f}, {"tTo", 80.0f},
          {"pDest", 4.0f}, {"pFrom", 5.0f}, {"pTo", 75.0f}, {"time", 6.0f}, {"smooth", 40.0f}}},
        {"WAH FINGERS", "thumb and index finger talk: together is closed, apart is open. Turn the hand and it walks left and right",
         {{"hDest", 0.0f}, {"dDest", 0.0f}, {"pDest", 1.0f}, {"pFrom", 92.0f}, {"pTo", 24.0f}, {"tDest", 5.0f}, {"tFrom", 20.0f}, {"tTo", 80.0f}, {"reso", 60.0f}, {"smooth", 15.0f}, {"gone", 0.0f}}},
    };
    return v;
}

FxProcessor::FxProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      params(*this, nullptr, "H4NDFX", layout())
{
    auto r = [this](const juce::String &id) { return params.getRawParameterValue(id); };
    for (int s = 0; s < MOVES; ++s)
        f.dest[s] = r(juce::String(SRC[s]) + "Dest"), f.from[s] = r(juce::String(SRC[s]) + "From"), f.to[s] = r(juce::String(SRC[s]) + "To");
    f.filter = r("filter"), f.reso = r("reso"), f.reverb = r("reverb"), f.time = r("time"), f.fist = r("fist"), f.over = r("over");
    f.stay = r("gone"), f.smooth = r("smooth"), f.out = r("out"), f.freeze = r("freeze"), f.hand = r("hand");
    presetName = factory()[0].name;
    for (size_t d = 0; d < now.size(); ++d)
        now[d] = FxEngine::rest((int)d, read());
    server.onText = [this](const char *d, size_t n) { receive(d, n); };
    server.status = [this](bool hello) {
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty("type", hello ? "hello" : "status");
        o->setProperty("product", "H4ND FX");
        o->setProperty("version", JucePlugin_VersionString);
        o->setProperty("port", server.port());
        {
            const juce::ScopedLock sl(textLock);
            o->setProperty("track", track);
        }
        juce::StringArray what;
        static const char *dn[] = {"", "FILTER", "RESONANCE", "VOLUME", "REVERB", "PAN"};
        for (int s = 0; s < MOVES; ++s)
            if (const int d = (int)f.dest[s]->load(); d > 0 && d < 6)
                what.add(dn[d]);
        o->setProperty("summary", what.joinIntoString(juce::String::fromUTF8(" \xc2\xb7 ")));
        return juce::JSON::toString(juce::var(o.get()), true).toStdString();
    };
    server.start();
}

FxProcessor::~FxProcessor() { server.stop(); }

bool FxProcessor::isBusesLayoutSupported(const BusesLayout &l) const
{
    const auto i = l.getMainInputChannelSet(), o = l.getMainOutputChannelSet();
    return i == o && (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo());
}

void FxProcessor::prepareToPlay(double sr, int block)
{
    engine.prepare(sr);
    mono.assign((size_t)juce::jmax(16, block), 0.0f);
}

FxParams FxProcessor::read() const
{
    FxParams p;
    for (size_t s = 0; s < (size_t)MOVES; ++s)
        p.dest[s] = (int)std::lround(f.dest[s]->load()), p.from[s] = f.from[s]->load() * 0.01f, p.to[s] = f.to[s]->load() * 0.01f;
    p.filter = (int)std::lround(f.filter->load());
    p.reso = f.reso->load() * 0.01f;
    p.reverb = f.reverb->load() * 0.01f;
    p.time = f.time->load();
    p.fist = (int)std::lround(f.fist->load());
    p.playOver = f.over->load() > 0.5f;
    p.stay = f.stay->load() > 0.5f;
    p.smooth = f.smooth->load();
    p.outDb = f.out->load();
    p.freezeBtn = f.freeze->load() > 0.5f;
    p.hand = (int)std::lround(f.hand->load());
    return p;
}

void FxProcessor::receive(const char *data, size_t n)
{
    Seen s;
    if (!link::parseFrame(data, n, s.p))
        return;
    s.at = juce::Time::getMillisecondCounterHiRes();
    appFreeze = s.p.freeze ? s.at : -1e9;
    double gap;
    {
        const juce::SpinLock::ScopedLockType sl(inLock);
        gap = s.at - inbox.at;
        inbox = s;
    }
    if (gap >= 500.0)
        fpsEma = 0.0;
    else if (gap > 1.0) {
        const double e = fpsEma.load(), v = e <= 0.0 ? 1000.0 / gap : e * 0.9 + 100.0 / gap;
        fpsEma = v;
        fps = (int)std::lround(v);
    }
}

FxProcessor::Seen FxProcessor::seen()
{
    const juce::SpinLock::ScopedLockType sl(inLock);
    return inbox;
}

void FxProcessor::processBlock(juce::AudioBuffer<float> &buf, juce::MidiBuffer &)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), ch = buf.getNumChannels();
    if (n == 0 || ch == 0)
        return;
    if (engineReset.exchange(false))
        engine.reset();
    FxParams p = read();
    const double t = juce::Time::getMillisecondCounterHiRes();
    p.freezeBtn |= t - appFreeze.load() < 600.0;
    /* the newest hand (never waiting for the link's thread) */
    if (inLock.tryEnter()) {
        const double at = inbox.at;
        const auto fr = inbox.p.frame;
        inLock.exit();
        if (at > handAt || t - at > 300.0) {
            const Hand *h = nullptr;
            for (int i = 0; i < fr.n && i < 2; ++i)
                if (!h && (p.hand == 0 || fr.hands[(size_t)i].side == (p.hand == 1 ? 'L' : 'R')))
                    h = &fr.hands[(size_t)i];
            if (h && t - at < 300.0) {
                hand.here = true;
                hand.pos = {{(float)h->y, (float)h->dist, (float)h->x, (float)h->turn, (float)h->pinch}};
                hand.fist = (float)h->fist;
                const double e = fpsEma.load();
                hand.gap = e > 1.0 ? (float)(1000.0 / e) : 33.0f;
                handAt = at;
            } else if (t - handAt > 250.0)   /* (a picture or two without it: it is still there) */
                hand.here = false;
        }
    }
    if (ch == 1) {
        if ((int)mono.size() < n)
            mono.resize((size_t)n);   /* (a host that breaks its word on the block size) */
        std::copy_n(buf.getReadPointer(0), n, mono.data());
        engine.process(buf.getWritePointer(0), mono.data(), n, p, hand);
    } else
        engine.process(buf.getWritePointer(0), buf.getWritePointer(1), n, p, hand);
    for (size_t d = 0; d < now.size(); ++d)
        now[d] = engine.value((Dest)d);
    frozen = engine.isFrozen();
    presence = engine.seen();
}

void FxProcessor::updateTrackProperties(const TrackProperties &p)
{
    const juce::ScopedLock sl(textLock);
    track = p.name.value_or(juce::String());
}

void FxProcessor::setParam(const juce::String &id, float plain)
{
    if (auto *p = param(id)) {
        swtd::gestureBegin(p);
        p->setValueNotifyingHost(p->convertTo0to1(plain));
        swtd::gestureEnd(p);
    }
}

void FxProcessor::setCurrentProgram(int i)
{
    if (i < 0 || i >= getNumPrograms())
        return;
    current = i;
    const auto &pr = factory()[(size_t)i];
    for (auto *ap : getParameters())
        if (auto *rp = dynamic_cast<juce::RangedAudioParameter *>(ap)) {
            const auto id = rp->getParameterID();
            if (id == "freeze" || id == "out")
                continue;   /* (the track's level is the project's) */
            auto it = pr.v.find(id);
            setParam(id, it != pr.v.end() ? it->second : rp->convertFrom0to1(rp->getDefaultValue()));
        }
    setParam("freeze", 0.0f);
    presetName = pr.name;
}

juce::File FxProcessor::presetFolder() { return swtd::folder::of("H4ND FX").getChildFile("Presets"); }

bool FxProcessor::savePreset(const juce::String &nameIn)
{
    const auto name = nameIn.trim().toUpperCase().substring(0, 28);
    if (name.isEmpty())
        return false;
    presetFolder().createDirectory();
    juce::XmlElement x("H4NDFX");
    x.setAttribute("name", name);
    for (auto *ap : getParameters())
        if (auto *rp = dynamic_cast<juce::RangedAudioParameter *>(ap))
            if (rp->getParameterID() != "freeze" && rp->getParameterID() != "out")
                x.setAttribute(rp->getParameterID(), (double)rp->convertFrom0to1(rp->getValue()));
    if (!x.writeTo(presetFolder().getChildFile(juce::File::createLegalFileName(name) + ".h4ndfx")))
        return false;
    presetName = name;
    return true;
}

void FxProcessor::loadPreset(const juce::File &file)
{
    auto x = juce::XmlDocument::parse(file);
    if (x == nullptr || !x->hasTagName("H4NDFX"))
        return;
    for (auto *ap : getParameters())
        if (auto *rp = dynamic_cast<juce::RangedAudioParameter *>(ap)) {
            const auto id = rp->getParameterID();
            if (id != "freeze" && id != "out")
                setParam(id, (float)x->getDoubleAttribute(id, rp->convertFrom0to1(rp->getDefaultValue())));
        }
    presetName = x->getStringAttribute("name", file.getFileNameWithoutExtension());
}

void FxProcessor::getStateInformation(juce::MemoryBlock &dest)
{
    auto st = params.copyState();
    st.setProperty("preset", presetName, nullptr);
    st.setProperty("program", current, nullptr);
    st.setProperty("uiScale", (double)uiScale.load(), nullptr);
    if (auto x = st.createXml())
        copyXmlToBinary(*x, dest);
}

void FxProcessor::setStateInformation(const void *data, int size)
{
    auto x = getXmlFromBinary(data, size);
    if (x == nullptr || !x->hasTagName(params.state.getType()))
        return;
    auto st = juce::ValueTree::fromXml(*x);
    presetName = st.getProperty("preset", presetName).toString();
    current = juce::jlimit(0, getNumPrograms() - 1, (int)st.getProperty("program", 0));
    uiScale = (float)(double)st.getProperty("uiScale", 0.0);
    params.replaceState(st);
    /* (replaceState leaves a parameter alone when its saved value rounds to its current one: every one set exactly) */
    for (auto *ap : getParameters())
        if (auto *rp = dynamic_cast<juce::RangedAudioParameter *>(ap)) {
            auto pt = st.getChildWithProperty("id", rp->getParameterID());
            /* (one that a project from an older version does not know: as it starts, off) */
            const float want = pt.isValid() && pt.hasProperty("value") ? rp->convertTo0to1((float)(double)pt.getProperty("value")) : rp->getDefaultValue();
            if (std::fabs(rp->getValue() - want) > 1.0e-6f)
                rp->setValueNotifyingHost(want);
        }
}

juce::AudioProcessorEditor *FxProcessor::createEditor() { return new FxEditor(*this); }
#ifndef H4ND_NO_FACTORY
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new FxProcessor(); }
#endif
