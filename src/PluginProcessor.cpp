/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "PluginEditor.h"

using namespace h4nd;

namespace
{
juce::StringArray scaleNames()
{
    juce::StringArray s;
    for (auto &sc : scales())
        s.add(sc.name);
    return s;
}
/* (JUCE 8.0.10: the track's name is an optional; older: a String) */
template <typename T> juce::String nameOf(const T &v)
{
    if constexpr (std::is_same_v<T, juce::String>)
        return v;
    else
        return v.value_or(juce::String());
}
juce::StringArray keyNames()
{
    juce::StringArray s;
    for (int i = 0; i < 12; ++i)
        s.add(noteNameOf(i));
    return s;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout H4ndProcessor::layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto I = [&](const char *id, const char *name, int lo, int hi, int def, const char *unit = "") {
        l.add(std::make_unique<AudioParameterInt>(ParameterID{id, 1}, name, lo, hi, def, AudioParameterIntAttributes().withLabel(unit)));
    };
    auto B = [&](const char *id, const char *name, bool def) { l.add(std::make_unique<AudioParameterBool>(ParameterID{id, 1}, name, def)); };
    auto C = [&](const char *id, const char *name, StringArray items, int def) {
        l.add(std::make_unique<AudioParameterChoice>(ParameterID{id, 1}, name, items, def));
    };
    const Params d;
    C("hand", "Hand", {"ANY", "LEFT", "RIGHT"}, d.hand);
    I("smooth", "Smooth", 0, 500, d.smooth, "ms");
    I("channel", "MIDI Channel", 1, 16, d.channel);
    B("hOn", "Height On", d.hOn);
    I("hCC", "Height CC", 0, 127, d.hCC);
    I("hLo", "Height Low", 0, 127, d.hLo);
    I("hHi", "Height High", 0, 127, d.hHi);
    B("hInv", "Height Invert", d.hInv);
    B("dOn", "Distance On", d.dOn);
    I("dCC", "Distance CC", 0, 127, d.dCC);
    I("dLo", "Distance Far", 0, 127, d.dLo);
    I("dHi", "Distance Near", 0, 127, d.dHi);
    B("dInv", "Distance Invert", d.dInv);
    B("nOn", "Chords On", d.nOn);
    C("scale", "Scale", scaleNames(), d.scale);
    C("root", "Key", keyNames(), d.root);
    I("octave", "Octave", 0, 7, d.octave);
    I("range", "Range", 1, 4, d.range, "oct");
    C("velMode", "Velocity From", {"FIXED", "DISTANCE"}, d.velMode);
    I("vel", "Velocity", 1, 127, d.vel);
    C("freeze", "Freeze Mode", {"OFF", "HOLD", "LATCH"}, d.freeze);
    B("freezeBtn", "Freeze", d.freezeBtn);
    B("h2On", "Hand 2 On", d.h2On);
    I("h2yCC", "Hand 2 Height CC", 0, 127, d.h2yCC);
    I("h2xCC", "Hand 2 Side CC", 0, 127, d.h2xCC);
    /* (off to start with: a project from before plays as it did) */
    B("tOn", "Turn On", d.tOn);
    I("tCC", "Turn CC", 0, 127, d.tCC);
    I("tLo", "Turn Left", 0, 127, d.tLo);
    I("tHi", "Turn Right", 0, 127, d.tHi);
    B("tInv", "Turn Invert", d.tInv);
    B("pOn", "Pinch On", d.pOn);
    I("pCC", "Pinch CC", 0, 127, d.pCC);
    I("pLo", "Pinch Open", 0, 127, d.pLo);
    I("pHi", "Pinch Closed", 0, 127, d.pHi);
    B("pInv", "Pinch Invert", d.pInv);
    return l;
}

H4ndProcessor::H4ndProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)), params(*this, nullptr, "PARAMS", layout())
{
    auto r = [this](const char *id) { return params.getRawParameterValue(id); };
    raw = {r("hand"), r("smooth"), r("channel"), r("hOn"), r("hCC"), r("hLo"), r("hHi"), r("hInv"), r("dOn"), r("dCC"), r("dLo"), r("dHi"), r("dInv"),
           r("nOn"), r("scale"), r("root"), r("octave"), r("range"), r("velMode"), r("vel"), r("freeze"), r("freezeBtn"), r("h2On"), r("h2yCC"), r("h2xCC"),
           r("tOn"), r("tCC"), r("tLo"), r("tHi"), r("tInv"), r("pOn"), r("pCC"), r("pLo"), r("pHi"), r("pInv")};
    for (auto &v : valueNow)
        v = -1;
    currentName = factoryPresets()[0].name;
    loaded = currentSound();
    loaded.name = currentName;
    loadUserPresets();
    server.onText = [this](const char *d, size_t n) { receive(d, n); };
    server.status = [this](bool hello) {
        juce::String t, s;
        {
            const juce::ScopedLock sl(textLock);
            t = track;
            s = statusText;
        }
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty("type", hello ? "hello" : "status");
        o->setProperty("product", "H4ND LINK");
        o->setProperty("version", JucePlugin_VersionString);
        o->setProperty("port", server.port());
        o->setProperty("track", t);
        o->setProperty("summary", s);
        return juce::JSON::toString(juce::var(o.get()), true).toStdString();
    };
    /* (the link starts here: the app finds the plugin as soon as it is loaded, with its window closed too) */
    server.start();
    startTimerHz(15);
}

H4ndProcessor::~H4ndProcessor()
{
    *alive = false;
    stopTimer();
    server.stop();
    direct.close();
}

bool H4ndProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    const auto o = layouts.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && layouts.getMainInputChannelSet().isDisabled();
}

void H4ndProcessor::prepareToPlay(double, int) { offPending = true; }

void H4ndProcessor::setParam(const juce::String &id, float plain)
{
    if (auto *p = param(id)) {
        swtd::gestureBegin(p);
        p->setValueNotifyingHost(p->convertTo0to1(plain));
        swtd::gestureEnd(p);
    }
}

Params H4ndProcessor::readParams() const
{
    auto i = [](std::atomic<float> *a) { return (int)std::lround(a->load()); };
    Params p;
    p.hand = i(raw.hand), p.smooth = i(raw.smooth), p.channel = juce::jlimit(1, 16, i(raw.channel));
    p.hOn = i(raw.hOn), p.hCC = i(raw.hCC), p.hLo = i(raw.hLo), p.hHi = i(raw.hHi), p.hInv = i(raw.hInv);
    p.dOn = i(raw.dOn), p.dCC = i(raw.dCC), p.dLo = i(raw.dLo), p.dHi = i(raw.dHi), p.dInv = i(raw.dInv);
    p.nOn = i(raw.nOn), p.scale = i(raw.scale), p.root = i(raw.root), p.octave = i(raw.octave), p.range = i(raw.range);
    p.velMode = i(raw.velMode), p.vel = i(raw.vel), p.freeze = i(raw.freeze), p.freezeBtn = i(raw.freezeBtn);
    p.h2On = i(raw.h2On), p.h2yCC = i(raw.h2yCC), p.h2xCC = i(raw.h2xCC);
    p.tOn = i(raw.tOn), p.tCC = i(raw.tCC), p.tLo = i(raw.tLo), p.tHi = i(raw.tHi), p.tInv = i(raw.tInv);
    p.pOn = i(raw.pOn), p.pCC = i(raw.pCC), p.pLo = i(raw.pLo), p.pHi = i(raw.pHi), p.pInv = i(raw.pInv);
    return p;
}

/* (a link thread) the browser's message: a frame of hands goes to the inbox */
void H4ndProcessor::receive(const char *data, size_t n)
{
    Seen s;
    if (!link::parseFrame(data, n, s.p))
        return;
    s.at = juce::Time::getMillisecondCounterHiRes();
    appFreeze = s.p.freeze ? s.at : -1e9;
    double prevAt;
    {
        const juce::SpinLock::ScopedLockType sl(inLock);
        prevAt = inbox.at;
        inbox = s;
    }
    /* frames a second: from the gaps between them, softened */
    const double gap = s.at - prevAt;
    if (gap >= 500.0)
        fpsEma = 0.0;
    else if (gap > 1.0) {
        fpsEma = fpsEma <= 0.0 ? 1000.0 / gap : fpsEma * 0.9 + 0.1 * (1000.0 / gap);
        fps = (int)std::lround(fpsEma);
    }
    inSeq++;
    frameCount++;
}

H4ndProcessor::Seen H4ndProcessor::seen()
{
    const juce::SpinLock::ScopedLockType sl(inLock);
    return inbox;
}

void H4ndProcessor::emit(const Events &ev, int channel, juce::MidiBuffer &midi, int sl)
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    for (int i = 0; i < ev.n; ++i) {
        const auto &e = ev.e[(size_t)i];
        const juce::uint8 st = (juce::uint8)((e.type == Event::CC ? 0xb0 : e.type == Event::ON ? 0x90 : 0x80) | ((channel - 1) & 15));
        const int mp = monPos.load();
        mon[(size_t)(mp % kMon)] = (juce::uint32)st << 16 | (juce::uint32)e.a << 8 | e.b;
        monPos = mp + 1;
        if (sl > 0)
            direct.push(sl, now, st, e.a, e.b);
        else
            midi.addEvent(juce::MidiMessage(st, e.a, e.b), 0);
    }
    if (ev.n > 0)
        midiOut++;
}

void H4ndProcessor::processBlockBypassed(juce::AudioBuffer<float> &buf, juce::MidiBuffer &midi)
{
    buf.clear();
    if (mapper.notes.count > 0) {
        Events ev;
        mapper.allOff(ev);
        emit(ev, lastChannel, midi, lastSlot);
        notesCount = 0;
    }
}

void H4ndProcessor::processBlock(juce::AudioBuffer<float> &buf, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals nd;
    buf.clear();
    const double now = juce::Time::getMillisecondCounterHiRes();
    Params p = readParams();
    if (now - appFreeze.load() < 600.0)
        p.freezeBtn = 1;
    const int sl = slot.load();
    Events ev;

    /* the channel or the output changed, the transport was reset: the old notes off where they were */
    if (offPending.exchange(false) || p.channel != lastChannel || sl != lastSlot) {
        mapper.allOff(ev);
        emit(ev, lastChannel, midi, lastSlot);
        lastChannel = p.channel;
        lastSlot = sl;
    }
    if (!paramsSet || std::memcmp(&p, &lastParams, sizeof(Params)) != 0) {
        const bool notesMove = !paramsSet || p.scale != lastParams.scale || p.root != lastParams.root || p.octave != lastParams.octave ||
                               p.range != lastParams.range || p.nOn != lastParams.nOn;
        if (notesMove && paramsSet) {
            mapper.allOff(ev);
            emit(ev, p.channel, midi, sl);
        }
        mapper.setParams(p);
        lastParams = p;
        paramsSet = true;
    }

    /* the newest hands, if new ones came (never waiting for the link's thread) */
    bool fresh = false;
    Seen s;
    const int seq = inSeq.load();
    if (seq != lastSeq && inLock.tryEnter()) {
        s = inbox;
        inLock.exit();
        lastSeq = seq;
        fresh = true;
    }
    mapper.update(fresh ? &s.p.frame : nullptr, now, ev);
    emit(ev, p.channel, midi, sl);

    /* for the panel */
    valueNow[0] = mapper.values.h, valueNow[1] = mapper.values.d, valueNow[2] = mapper.values.h2y, valueNow[3] = mapper.values.h2x;
    valueNow[4] = mapper.values.t, valueNow[5] = mapper.values.p;
    for (int i = 0; i < 5; ++i)
        notesNow[(size_t)i] = i < mapper.notes.count ? mapper.notes.n[(size_t)i] : -1;
    notesCount = mapper.notes.count;
    degreeNow = mapper.degree;
    frozenNow = mapper.frozen();
}

void H4ndProcessor::updateTrackProperties(const TrackProperties &p)
{
    const juce::ScopedLock sl(textLock);
    track = nameOf(p.name);
}

juce::String H4ndProcessor::trackName() const
{
    const juce::ScopedLock sl(textLock);
    return track;
}

juce::String H4ndProcessor::summary()
{
    auto ccName = [](int c) -> juce::String {
        switch (c) {
        case 1: return "MOD";
        case 7: return "VOLUME";
        case 10: return "PAN";
        case 11: return "EXPRESSION";
        case 71: return "RESONANCE";
        case 74: return "CUTOFF";
        default: return "CC " + juce::String(c);
        }
    };
    juce::StringArray parts;
    if (value("hOn") > 0.5f)
        parts.add(ccName((int)value("hCC")));
    if (value("dOn") > 0.5f)
        parts.add(ccName((int)value("dCC")));
    if (value("tOn") > 0.5f)
        parts.add(ccName((int)value("tCC")));
    if (value("pOn") > 0.5f)
        parts.add(ccName((int)value("pCC")));
    if (value("nOn") > 0.5f)
        parts.add(juce::String(noteNameOf((int)value("root"))) + " " + scales()[(size_t)juce::jlimit(0, 9, (int)value("scale"))].name);
    parts.add("CH " + juce::String((int)value("channel")));
    return parts.joinIntoString(juce::String::fromUTF8(" \xc2\xb7 "));
}

void H4ndProcessor::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter();
    if (now - lastFpsAt >= 1000) {
        lastFpsAt = now;
        if (juce::Time::getMillisecondCounterHiRes() - seen().at > 1000.0)
            fps = 0;
        /* a port that could not be opened: tried again now and then (the DAW may have let go of it) */
        if (portFailed())
            setPort(port);
    }
    auto s = summary();
    const juce::ScopedLock sl(textLock);
    statusText = s;
}

void H4ndProcessor::setPort(const juce::String &p)
{
    port = p;
    if (p.isEmpty()) {
        slot = 0;
        direct.use({});
        return;
    }
    direct.use(juce::StringArray{p}, true);
    slot = direct.isOpen(p) ? direct.slotOf(p) : 0;
}

/* ============================================================================================ presets === */
juce::File H4ndProcessor::presetFolder()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("SWTD AUDIO").getChildFile("H4ND LINK Presets");
}

void H4ndProcessor::loadUserPresets()
{
    userPresets.clear();
    auto files = presetFolder().findChildFiles(juce::File::findFiles, false, "*.h4nd");
    files.sort();
    for (auto &f : files)
        if (auto x = juce::XmlDocument::parse(f)) {
            Preset p;
            if (fromXml(*x, p))
                userPresets.push_back(p);
        }
}

int H4ndProcessor::getNumPrograms() { return (int)factoryPresets().size() + (int)userPresets.size(); }

const juce::String H4ndProcessor::getProgramName(int i)
{
    const int nf = (int)factoryPresets().size();
    if (i >= 0 && i < nf)
        return factoryPresets()[(size_t)i].name;
    if (i >= nf && i < getNumPrograms())
        return userPresets[(size_t)(i - nf)].name;
    return {};
}

void H4ndProcessor::setCurrentProgram(int i)
{
    const int nf = (int)factoryPresets().size();
    if (i < 0 || i >= getNumPrograms())
        return;
    current = i;
    const Preset &p = i < nf ? factoryPresets()[(size_t)i] : userPresets[(size_t)(i - nf)];
    applyPreset(p, p.name);
}

void H4ndProcessor::stepPreset(int d)
{
    const int n = getNumPrograms();
    if (n > 0)
        setCurrentProgram(((current + d) % n + n) % n);
}

void H4ndProcessor::applyPreset(const Preset &p, const juce::String &name)
{
    for (auto &id : presetParams()) {
        auto *prm = param(id);
        if (!prm)
            continue;
        auto it = p.v.find(id);
        const float plain = it != p.v.end() ? it->second : prm->convertFrom0to1(prm->getDefaultValue());
        setParam(id, plain);
    }
    currentName = name;
    loaded = currentSound();
    loaded.name = name;
}

Preset H4ndProcessor::currentSound()
{
    Preset p;
    p.name = currentName;
    for (auto &id : presetParams())
        p.v[id] = value(id);
    return p;
}

bool H4ndProcessor::edited()
{
    auto a = currentSound();
    for (auto &kv : a.v) {
        auto it = loaded.v.find(kv.first);
        if (it == loaded.v.end() || std::fabs(it->second - kv.second) > 1.0e-4f)
            return true;
    }
    return false;
}

bool H4ndProcessor::saveUserPreset(const juce::String &nameIn)
{
    auto name = nameIn.trim().toUpperCase().substring(0, 28);
    if (name.isEmpty())
        return false;
    auto folder = presetFolder();
    folder.createDirectory();
    Preset p = currentSound();
    p.name = name;
    auto file = folder.getChildFile(juce::File::createLegalFileName(name) + ".h4nd");
    if (!toXml(p).writeTo(file))
        return false;
    loadUserPresets();
    currentName = name;
    loaded = p;
    for (int i = (int)factoryPresets().size(); i < getNumPrograms(); ++i)
        if (getProgramName(i) == name)
            current = i;
    return true;
}

int H4ndProcessor::importFolder(const juce::File &folder)
{
    int n = 0;
    auto dest = presetFolder();
    dest.createDirectory();
    for (auto &f : folder.findChildFiles(juce::File::findFiles, true, "*.h4nd"))
        if (auto x = juce::XmlDocument::parse(f)) {
            Preset p;
            if (fromXml(*x, p) && f.copyFileTo(dest.getChildFile(f.getFileName())))
                ++n;
        }
    loadUserPresets();
    return n;
}

/* ============================================================================================== state === */
void H4ndProcessor::getStateInformation(juce::MemoryBlock &destData)
{
    auto state = params.copyState();
    juce::ValueTree r("LINK");
    r.setProperty("port", port, nullptr);
    r.setProperty("preset", currentName, nullptr);
    r.setProperty("program", current, nullptr);
    r.setProperty("loaded", toXml(loaded).toString(juce::XmlElement::TextFormat().singleLine()), nullptr);
    r.setProperty("uiScale", uiScaleSet ? (double)uiScale.load() : 0.0, nullptr);
    state.removeChild(state.getChildWithName("LINK"), nullptr);
    state.appendChild(r, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void H4ndProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || !xml->hasTagName(params.state.getType()))
        return;
    auto state = juce::ValueTree::fromXml(*xml);
    auto r = state.getChildWithName("LINK");
    if (r.isValid()) {
        currentName = r.getProperty("preset", currentName).toString();
        current = juce::jlimit(0, juce::jmax(0, getNumPrograms() - 1), (int)r.getProperty("program", 0));
        /* (by its name: the user's own come after the factory's, and those get more now and then) */
        for (int i = 0; i < getNumPrograms(); ++i)
            if (getProgramName(i) == currentName) {
                current = i;
                break;
            }
        if (auto lx = juce::XmlDocument::parse(r.getProperty("loaded", "").toString()))
            fromXml(*lx, loaded);
        const double s = r.getProperty("uiScale", 0.0);
        if (s > 0.1) {
            uiScale = (float)s;
            uiScaleSet = true;
        }
        const juce::String pt = r.getProperty("port", "").toString();
        /* (opening a MIDI port belongs on the message thread) */
        juce::MessageManager::callAsync([alive = alive, this, pt] {
            if (alive->load())
                setPort(pt);
        });
    }
    params.replaceState(state);
    /* (replaceState leaves a parameter alone when its saved value rounds to its current one: every one set exactly) */
    for (auto *ap : getParameters())
        if (auto *rp = dynamic_cast<juce::RangedAudioParameter *>(ap)) {
            auto pt = state.getChildWithProperty("id", rp->getParameterID());
            /* (one that a project from an older version does not know: as it starts, off) */
            const float want = pt.isValid() && pt.hasProperty("value") ? rp->convertTo0to1((float)(double)pt.getProperty("value")) : rp->getDefaultValue();
            if (std::fabs(rp->getValue() - want) > 1.0e-6f)
                rp->setValueNotifyingHost(want);
        }
    offPending = true;
}

juce::AudioProcessorEditor *H4ndProcessor::createEditor() { return new H4ndEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new H4ndProcessor(); }
