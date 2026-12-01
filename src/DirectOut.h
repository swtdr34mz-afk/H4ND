/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PUMP3, H4ND · SWTD AUDIO) */
/* The MIDI sent straight to a hardware MIDI port, past the DAW: for DAWs that do not pass a plugin's MIDI on (Ableton
 * with an audio effect, for one), and for the standalone with several synths on several ports.
 *
 * The audio thread only drops messages (with the time they are due) into a lock-free queue; a thread of its own sends
 * them on time. Everything is sent one block late, steadily, so the curve keeps its shape. Ports are opened on the
 * message thread, only those a lane uses. On Windows a port can be open in one program only: one the DAW holds
 * cannot be opened here (the lane then shows it). */
#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <array>
#include <memory>
#include <vector>

namespace h4nd
{
class DirectOut : private juce::Thread
{
public:
    static constexpr int kPorts = 8;
    DirectOut() : juce::Thread("H4ND LINK direct MIDI") {}
    ~DirectOut() override { close(); }

    /* (message thread) the ports the lanes use; the result: which could be opened */
    void use(const juce::StringArray &names, bool retry = false)
    {
        juce::StringArray want;
        for (auto &n : names)
            if (n.isNotEmpty() && !want.contains(n) && want.size() < kPorts)
                want.add(n);
        if (want == names_ && !(retry && !failed.isEmpty()))
            return;
        const juce::ScopedLock sl(lock);
        std::vector<std::unique_ptr<juce::MidiOutput>> next;
        auto devs = juce::MidiOutput::getAvailableDevices();
        failed.clear();
        for (auto &n : want) {
            std::unique_ptr<juce::MidiOutput> o;
            /* (an open one kept as it is) */
            for (size_t i = 0; i < outs.size(); ++i)
                if (outs[i] && names_[(int)i] == n)
                    o = std::move(outs[i]);
            if (!o)
                for (auto &d : devs)
                    if (d.name == n) {
                        o = juce::MidiOutput::openDevice(d.identifier);
                        break;
                    }
            if (!o)
                failed.add(n);
            next.push_back(std::move(o));
        }
        outs = std::move(next);
        names_ = want;
        if (!names_.isEmpty() && !isThreadRunning())
            startThread(juce::Thread::Priority::highest);
    }
    /* the slot of a port (1..), 0 if it is not in use */
    int slotOf(const juce::String &name) const
    {
        int i = names_.indexOf(name);
        return i < 0 ? 0 : i + 1;
    }
    bool isOpen(const juce::String &name) const { return name.isNotEmpty() && slotOf(name) > 0 && !failed.contains(name); }
    juce::StringArray failed;

    static juce::StringArray available()
    {
        juce::StringArray s;
        for (auto &d : juce::MidiOutput::getAvailableDevices())
            s.add(d.name);
        return s;
    }

    /* (audio thread) a message due at the time ms (juce::Time::getMillisecondCounterHiRes) */
    void push(int slot, double ms, juce::uint8 a, juce::uint8 b, juce::uint8 c)
    {
        if (slot < 1)
            return;
        int s1, n1, s2, n2;
        fifo.prepareToWrite(1, s1, n1, s2, n2);
        if (n1 + n2 < 1)
            return;   /* (full: dropped - the next value follows within a millisecond) */
        buf[(size_t)(n1 > 0 ? s1 : s2)] = {slot, ms, {a, b, c}};
        fifo.finishedWrite(1);
    }

    void close()
    {
        stopThread(2000);
        const juce::ScopedLock sl(lock);
        outs.clear();
        names_.clear();
    }

private:
    struct Msg {
        int slot;
        double ms;
        juce::uint8 d[3];
    };
    static constexpr int kQueue = 8192;
    juce::AbstractFifo fifo{kQueue};
    std::array<Msg, kQueue> buf{};
    std::vector<Msg> pending;
    juce::CriticalSection lock;
    std::vector<std::unique_ptr<juce::MidiOutput>> outs;
    juce::StringArray names_;

    void run() override
    {
        pending.reserve(kQueue);
        while (!threadShouldExit()) {
            int s1, n1, s2, n2;
            const int ready = fifo.getNumReady();
            fifo.prepareToRead(ready, s1, n1, s2, n2);
            for (int i = 0; i < n1; ++i)
                pending.push_back(buf[(size_t)(s1 + i)]);
            for (int i = 0; i < n2; ++i)
                pending.push_back(buf[(size_t)(s2 + i)]);
            fifo.finishedRead(n1 + n2);
            const double now = juce::Time::getMillisecondCounterHiRes();
            if (!pending.empty()) {
                const juce::ScopedLock sl(lock);
                size_t keep = 0;
                for (size_t i = 0; i < pending.size(); ++i) {
                    auto &m = pending[i];
                    if (m.ms <= now + 0.3 || m.ms > now + 2000.0) {   /* (due - or a clock gone wrong: now) */
                        const int k = m.slot - 1;
                        if (k >= 0 && k < (int)outs.size() && outs[(size_t)k])
                            outs[(size_t)k]->sendMessageNow(juce::MidiMessage(m.d[0], m.d[1], m.d[2]));
                    } else
                        pending[keep++] = m;
                }
                pending.resize(keep);
            }
            wait(1);
        }
    }
};
} // namespace h4nd
