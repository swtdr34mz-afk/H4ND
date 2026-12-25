/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
/* H4ND FX's sound, without JUCE (tests/fx_tests.cpp plays it): the track goes in, the hand moves it, it comes out.
 *
 *   in -> FREEZE (a fist: the last moment held as a cloud) -> FILTER -> VOLUME -> PAN -> REVERB -> OUTPUT
 *
 * HEIGHT, DISTANCE, SIDE, TURN and PINCH each move one of these, between their FROM and TO. FREEZE comes before the filter, so a
 * frozen sound is still played by the hand's height. Without a hand (and REVERB at 0, OUTPUT at 0 dB) the track passes
 * through untouched, sample for sample. */
#pragma once
#include "swtd_hall.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace h4nd
{
enum class Dest { Off, Filter, Reso, Volume, Reverb, Pan, Count };
enum class FilterType { LowPass, HighPass, Dj };
enum class FistDoes { Nothing, Freeze, Mute };

constexpr int MOVES = 5;   /* what a hand can do: height, distance, side, turn, pinch */

struct FxParams {
    std::array<int, MOVES> dest{{(int)Dest::Filter, (int)Dest::Volume, (int)Dest::Off, (int)Dest::Off, (int)Dest::Off}};
    std::array<float, MOVES> from{{0.15f, 0.0f, 0.0f, 0.0f, 0.0f}}, to{{1.0f, 1.0f, 1.0f, 1.0f, 1.0f}};   /* 0..1 */
    int filter = (int)FilterType::LowPass;
    float reso = 0.2f;         /* 0..1 */
    float reverb = 0.0f;       /* 0..1, the hand's REVERB comes instead of it */
    float time = 3.0f;         /* s */
    int fist = (int)FistDoes::Freeze;
    bool playOver = false;     /* the track goes on over the frozen sound */
    bool stay = false;         /* the hand gone: its last place stays (else: the track as it was) */
    float smooth = 20.0f;      /* ms */
    float outDb = 0.0f;
    bool freezeBtn = false;
    int hand = 0;              /* any, left, right (the processor picks) */
};
struct FxHand {
    bool here = false;
    std::array<float, MOVES> pos{{0.0f, 0.0f, 0.0f, 0.5f, 0.0f}};   /* 0..1 */
    float fist = 0.0f;
    float gap = 33.0f;   /* ms from one picture to the next */
};

class FxEngine
{
public:
    /* where each thing rests: the track untouched */
    static float rest(int dest, const FxParams &p)
    {
        switch ((Dest)dest) {
        case Dest::Filter: return p.filter == (int)FilterType::LowPass ? 1.0f : p.filter == (int)FilterType::HighPass ? 0.0f : 0.5f;
        case Dest::Reso: return p.reso;
        case Dest::Volume: return 1.0f;
        case Dest::Reverb: return p.reverb;
        case Dest::Pan: return 0.5f;
        default: return 0.0f;
        }
    }

    void prepare(double rate)
    {
        sr = (float)rate;
        hall.prepare(sr, 1.6f);
        ringLen = (int)(sr * 1.0f);
        for (auto &r : ring)
            r.assign((size_t)ringLen, 0.0f);
        for (auto &h : held)
            h.assign((size_t)(sr * HOLD_S) + 4, 0.0f);
        hann.resize(1025);
        for (int i = 0; i <= 1024; ++i)
            hann[(size_t)i] = 0.5f - 0.5f * std::cos(2.0f * PI * (float)i / 1024.0f);
        reset();
    }
    void reset()
    {
        hall.clear();
        for (auto &r : ring)
            std::fill(r.begin(), r.end(), 0.0f);
        for (auto &c : filt)
            c = {};
        for (auto &gr : grains)
            gr.len = 0;
        w = 0;
        filled = 0;
        presence = 0.0f;
        frozen = fistOn = false;
        fistFor = 0.0f;
        frz = mut = 0.0f;
        lim = 1.0f;
        hallTail = 0;
        first = true;
    }

    /* what the hand does now (for the panel): the value of each thing, 0..1 */
    float value(Dest d) const { return cur[(size_t)d]; }
    bool isFrozen() const { return frozen; }
    float seen() const { return presence; }

    void process(float *L, float *R, int n, const FxParams &p, const FxHand &h)
    {
        /* the fist: closed for 40 ms, open below 0.45 */
        const float ms = 1000.0f * (float)n / sr;
        if (h.here && h.fist >= 0.7f)
            fistFor += ms;
        else if (!h.here || h.fist < 0.45f)
            fistFor = 0.0f, fistOn = false;
        if (fistFor >= 40.0f)
            fistOn = true;
        const bool wantFreeze = p.freezeBtn || (fistOn && p.fist == (int)FistDoes::Freeze);
        const bool wantMute = fistOn && p.fist == (int)FistDoes::Mute;
        if (wantFreeze && !frozen)
            capture();
        frozen = wantFreeze;

        /* where everything is to be */
        std::array<float, (size_t)Dest::Count> aim{};
        for (int d = 0; d < (int)Dest::Count; ++d)
            aim[(size_t)d] = rest(d, p);
        if (h.here)
            last = h.pos;
        for (int s = 0; s < MOVES; ++s) {
            const int d = p.dest[(size_t)s];
            if (d <= 0 || d >= (int)Dest::Count)
                continue;
            const float v = p.from[(size_t)s] + (p.to[(size_t)s] - p.from[(size_t)s]) * std::min(1.0f, std::max(0.0f, last[(size_t)s]));
            hand[(size_t)d] = v;
        }
        const bool on = h.here || (p.stay && presence > 0.0f);
        if (on && presence <= 0.0f)
            for (int d = 0; d < (int)Dest::Count; ++d)
                handSm[(size_t)d] = way[(size_t)d] = to[(size_t)d] = hand[(size_t)d];   /* (a hand that comes back starts where it is, not where it left) */
        const float outG = std::pow(10.0f, p.outDb / 20.0f);
        if (first) {
            cur = aim;
            handSm = way = to = hand;
            outNow = outG;
            first = false;
        }

        /* from one picture to the next in an even line, then softened: together as late as SMOOTH says. (A jump for every
         * picture, softened alone, was a staircase of 30 steps a second: a quick sweep growled.) */
        const float line = std::min(std::min(60.0f, std::max(6.0f, h.gap)), 2.0f * p.smooth);
        const float soft = std::max(5.0f, p.smooth - 0.5f * line) * 0.001f;
        for (size_t d = 0; d < hand.size(); ++d)
            if (hand[d] != to[d])
                to[d] = hand[d], left[d] = line * 0.001f;

        for (int at = 0; at < n; at += STEP) {
            const int m = std::min(STEP, n - at);
            const float dt = (float)m / sr;
            presence += ((on ? 1.0f : 0.0f) - presence) * (1.0f - std::exp(-dt / (on ? 0.05f : 0.18f)));
            if (!on && presence < 0.002f)
                presence = 0.0f;
            const float k = 1.0f - std::exp(-dt / soft);
            std::array<bool, (size_t)Dest::Count> moved{};
            for (int s = 0; s < MOVES; ++s)
                if (p.dest[(size_t)s] > 0 && p.dest[(size_t)s] < (int)Dest::Count)
                    moved[(size_t)p.dest[(size_t)s]] = true;
            const auto before = cur;
            for (size_t d = 1; d < (size_t)Dest::Count; ++d) {
                if (left[d] <= dt)
                    way[d] = to[d], left[d] = 0.0f;
                else
                    way[d] += (to[d] - way[d]) * (dt / left[d]), left[d] -= dt;
                handSm[d] += (way[d] - handSm[d]) * k;
                const float t = moved[d] ? aim[d] + (handSm[d] - aim[d]) * presence : aim[d];
                cur[d] += (t - cur[d]) * (moved[d] && presence > 0.0f ? 1.0f : 1.0f - std::exp(-dt / 0.02f));
                if (std::fabs(cur[d] - t) < 1.0e-5f)
                    cur[d] = t;
            }
            const float fz = frozen ? 1.0f : 0.0f, mt = wantMute ? 1.0f : 0.0f;
            const float outWas = outNow;
            outNow += (outG - outNow) * (1.0f - std::exp(-dt / 0.02f));
            if (std::fabs(outG - outNow) < 1.0e-5f)
                outNow = outG;
            const float frzWas = frz, mutWas = mut;
            frz = approach(frz, fz, dt / (fz > frz ? 0.05f : 0.25f));
            mut = approach(mut, mt, dt / 0.012f);

            step(L + at, R + at, m, p, before, outWas, frzWas, mutWas);
        }
    }

private:
    static constexpr float PI = 3.14159265358979f, HOLD_S = 0.45f;
    static constexpr int STEP = 32, GRAINS = 10;
    static float approach(float v, float t, float by) { return t > v ? std::min(t, v + by) : std::max(t, v - by); }

    struct Svf {
        float a = 0.0f, b = 0.0f;
    };
    struct Chan {
        Svf s[2];
    };
    /* two state variable filters in a row (Simper's, stable while they are swept): 24 dB; reso on the second */
    static float svf(Svf &s, float x, float g, float k, bool high)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - s.b, v1 = a1 * s.a + a2 * v3, v2 = s.b + a2 * s.a + a3 * v3;
        s.a = 2.0f * v1 - s.a;
        s.b = 2.0f * v2 - s.b;
        return high ? x - k * v1 - v2 : v2;
    }

    void step(float *L, float *R, int m, const FxParams &p, const std::array<float, (size_t)Dest::Count> &was, float outWas, float frzWas, float mutWas)
    {
        /* the filter: which way, how far, how much of it is heard (at its rest: nothing, the dry sound) */
        const float f = cur[(size_t)Dest::Filter];
        bool high = p.filter == (int)FilterType::HighPass;
        float amt = 0.0f, pos = f;   /* pos 0..1: 45 Hz .. 19 kHz */
        if (p.filter == (int)FilterType::LowPass)
            amt = std::min(1.0f, (1.0f - f) / 0.04f);
        else if (high)
            amt = std::min(1.0f, f / 0.04f), pos = f * 0.88f;
        else {
            high = f > 0.5f;
            amt = std::min(1.0f, std::fabs(f - 0.5f) / 0.03f);
            pos = high ? (f - 0.5f) * 2.0f * 0.88f : 1.0f - (0.5f - f) * 2.0f;
        }
        if (high != wasHigh) {   /* (DJ: through the middle, where neither is heard) */
            wasHigh = high;
            for (auto &c : filt)
                c = {};
        }
        const float hz = std::min(sr * 0.45f, 45.0f * std::pow(19000.0f / 45.0f, pos));
        const float g1 = std::tan(PI * hz / sr);
        const float q = cur[(size_t)Dest::Reso];
        const float k1 = 1.75f, k2 = 1.0f / (0.62f + 5.2f * q * q);
        const float comp = 1.0f / (1.0f + 0.45f * q);   /* (a resonant filter is not louder; and no whistling highs:) */
        const float kHi = k2 + (1.2f - k2) * std::min(1.0f, std::max(0.0f, (hz - 2500.0f) / 5000.0f)) * (k2 < 1.2f ? 1.0f : 0.0f);
        const float g0 = gWas < 0.0f ? g1 : gWas, k0 = kWas < 0.0f ? kHi : kWas, a0 = amtWas;
        gWas = g1, kWas = kHi, amtWas = amt;

        const float inv = 1.0f / (float)m;
        const float v0 = was[(size_t)Dest::Volume], v1 = cur[(size_t)Dest::Volume];
        const float r0 = was[(size_t)Dest::Reverb], r1 = cur[(size_t)Dest::Reverb];
        const float p0 = was[(size_t)Dest::Pan], p1 = cur[(size_t)Dest::Pan];
        const bool plain = a0 == 0.0f && amt == 0.0f && v0 == 1.0f && v1 == 1.0f && p0 == 0.5f && p1 == 0.5f && frz == 0.0f && frzWas == 0.0f &&
                           mut == 0.0f && mutWas == 0.0f;

        for (int i = 0; i < m; ++i) {
            const float t = (float)(i + 1) * inv;
            float x[2] = {std::isfinite(L[i]) ? L[i] : 0.0f, std::isfinite(R[i]) ? R[i] : 0.0f};
            if (!frozen) {
                ring[0][(size_t)w] = x[0];
                ring[1][(size_t)w] = x[1];
                w = w + 1 == ringLen ? 0 : w + 1;
                filled = std::min(ringLen, filled + 1);
            }
            const float fr = frzWas + (frz - frzWas) * t;
            if (fr > 0.0f) {
                float c[2];
                cloud(c);
                const float in = p.playOver ? 1.0f : std::sqrt(1.0f - fr), fz = std::sqrt(fr) * (p.playOver ? 0.8f : 1.0f);
                x[0] = x[0] * in + c[0] * fz;
                x[1] = x[1] * in + c[1] * fz;
            }
            if (!plain) {
                const float a = a0 + (amt - a0) * t, g = g0 + (g1 - g0) * t, kk = k0 + (kHi - k0) * t;
                const float vol = v0 + (v1 - v0) * t, mu = 1.0f - (mutWas + (mut - mutWas) * t), pan = p0 + (p1 - p0) * t;
                const float gl = std::min(1.0f, 2.0f * (1.0f - pan)), gr = std::min(1.0f, 2.0f * pan);
                for (int c = 0; c < 2; ++c) {
                    if (a > 0.0f || a0 > 0.0f) {
                        const float y = svf(filt[(size_t)c].s[1], svf(filt[(size_t)c].s[0], x[c], g, k1, high), g, kk, high) * comp;
                        x[c] += (y - x[c]) * a;
                    }
                    x[c] *= vol * vol * mu * (c == 0 ? gl : gr);
                }
            }
            const float rv = r0 + (r1 - r0) * t;
            /* a frozen sound gets a little room of its own: it stands softer */
            const float send = rv + (1.0f - rv) * 0.22f * fr;
            const float mono = (x[0] + x[1]) * 0.5f * send;
            if (std::fabs(mono) > 1.0e-6f)
                hallTail = (int)(sr * (p.time * 1.6f + 1.0f));
            if (hallTail > 0) {
                --hallTail;
                float yl, yr;
                hall.run(mono, p.time, 5200.0f, yl, yr);
                const float dry = 1.0f - 0.4f * rv * rv;
                x[0] = x[0] * dry + yl * 0.9f;
                x[1] = x[1] * dry + yr * 0.9f;
            }
            const float og = outWas + (outNow - outWas) * t;
            x[0] *= og;
            x[1] *= og;
            if (!std::isfinite(x[0]) || !std::isfinite(x[1])) {   /* (never on: silence, and a clean start) */
                x[0] = x[1] = 0.0f;
                hall.clear();
                filt[0] = filt[1] = {};
            }
            /* only a net: nothing below -0.3 dBFS is touched, and nothing at all while the track just passes */
            if (!plain || hallTail > 0 || og != 1.0f) {
                const float pk = std::max(std::fabs(x[0]), std::fabs(x[1])), want = pk > TOP ? TOP / pk : 1.0f;
                lim = want < lim ? want : std::min(1.0f, lim + (1.0f - lim) * limRel());
                if (lim < 0.99999f) {
                    x[0] *= lim;
                    x[1] *= lim;
                }
            }
            L[i] = x[0];
            R[i] = x[1];
        }
        hall.flush();
    }
    static constexpr float TOP = 0.966f;
    float limRel() const { return 12.0f / sr; }

    /* ---- FREEZE: the last 0.45 s, played as ten overlapping grains from anywhere in it - a standing cloud, no loop to
     * hear, no attack coming round again. Its loudness is the moment's own. */
    void capture()
    {
        const int len = (int)(sr * HOLD_S), have = std::min(filled, len);
        heldLen = std::max(64, have);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < heldLen; ++i) {
                const int at = w - heldLen + i;
                held[(size_t)c][(size_t)i] = have > 0 ? ring[(size_t)c][(size_t)((at % ringLen + ringLen) % ringLen)] : 0.0f;
            }
        double e = 0.0;
        for (int i = 0; i < heldLen; ++i)
            e += 0.5 * ((double)held[0][(size_t)i] * held[0][(size_t)i] + (double)held[1][(size_t)i] * held[1][(size_t)i]);
        heldPow = cloudPow = (float)(e / heldLen);
        cloudGain = 1.0f;
        for (int i = 0; i < GRAINS; ++i) {
            spawn(grains[(size_t)i]);
            grains[(size_t)i].at = (int)((float)grains[(size_t)i].len * (float)i / (float)GRAINS);
        }
    }
    struct Grain {
        int from = 0, len = 0, at = 0;
        float l = 1.0f, r = 1.0f;
    };
    float rnd()
    {
        seed = seed * 1664525u + 1013904223u;
        return (float)(seed >> 8) / 16777216.0f;
    }
    void spawn(Grain &g)
    {
        g.len = std::min(heldLen - 8, (int)(sr * (0.19f + 0.13f * rnd())));
        g.from = (int)(rnd() * (float)std::max(1, heldLen - g.len - 4));
        g.at = 0;
        const float pn = 0.5f + (rnd() - 0.5f) * 0.36f;
        g.l = std::sqrt(2.0f * (1.0f - pn));
        g.r = std::sqrt(2.0f * pn);
    }
    void cloud(float *out)
    {
        float l = 0.0f, r = 0.0f;
        for (auto &g : grains) {
            if (g.len <= 0)
                continue;
            const float e = hann[(size_t)((long)g.at * 1024 / g.len)];
            const size_t i = (size_t)(g.from + g.at);
            l += held[0][i] * e * g.l;
            r += held[1][i] * e * g.r;
            if (++g.at >= g.len)
                spawn(g);
        }
        /* ten grains, each hann (its mean power 3/8), in no step with each other */
        l *= 0.516f, r *= 0.516f;
        /* the grains now add up, now cancel: evened out softly, so it stands instead of wobbling */
        const float kE = 9.0f / sr;
        cloudPow += (0.5f * (l * l + r * r) - cloudPow) * kE;
        const float want = std::min(1.7f, std::max(0.55f, std::sqrt((heldPow + 1.0e-9f) / (cloudPow + 1.0e-9f))));
        cloudGain += (want - cloudGain) * kE * 2.0f;
        out[0] = l * cloudGain;
        out[1] = r * cloudGain;
    }

    float sr = 48000.0f;
    swtd::Hall hall;
    std::vector<float> ring[2], held[2], hann;
    int ringLen = 48000, w = 0, filled = 0, heldLen = 64, hallTail = 0;
    std::array<Grain, GRAINS> grains{};
    std::array<Chan, 2> filt{};
    std::array<float, MOVES> last{{0.5f, 0.5f, 0.5f, 0.5f, 0.0f}};
    std::array<float, (size_t)Dest::Count> cur{}, hand{}, handSm{}, to{}, way{}, left{};
    float presence = 0.0f, fistFor = 0.0f, frz = 0.0f, mut = 0.0f, lim = 1.0f, outNow = 1.0f, heldPow = 0.0f, cloudPow = 0.0f, cloudGain = 1.0f;
    float gWas = -1.0f, kWas = -1.0f, amtWas = 0.0f;
    bool frozen = false, fistOn = false, first = true, wasHigh = false;
    uint32_t seed = 22222u;
};
} // namespace h4nd
