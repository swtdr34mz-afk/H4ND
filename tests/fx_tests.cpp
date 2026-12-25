/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (H4ND · SWTD AUDIO) */
/* H4ND FX's sound engine, without JUCE. With a file name: also writes a listening example (fx_tests out.wav). */
#include "../core/FxEngine.h"
#include <chrono>
#include <cstdio>
#include <cstring>
using namespace h4nd;
static int fails = 0;
#define CHECK(c, ...) do { std::printf("%s  ", (c) ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); if (!(c)) ++fails; } while (0)

struct Sig {
    std::vector<float> l, r;
};
static uint32_t sd = 1;
static float rnd() { sd = sd * 1664525u + 1013904223u; return (float)(sd >> 8) / 8388608.0f - 1.0f; }
/* a pad (saws, a minor chord) or a sine */
static Sig pad(float sr, float sec, float level = 0.25f)
{
    Sig s;
    const int n = (int)(sr * sec);
    s.l.resize((size_t)n), s.r.resize((size_t)n);
    const float f[4] = {110.0f, 220.7f, 261.6f, 329.6f};
    float ph[4] = {0.1f, 0.4f, 0.7f, 0.2f};
    for (int i = 0; i < n; ++i) {
        float v = 0.0f;
        for (int k = 0; k < 4; ++k) {
            ph[k] += f[k] / sr;
            ph[k] -= std::floor(ph[k]);
            v += (2.0f * ph[k] - 1.0f) * 0.25f;
        }
        s.l[(size_t)i] = v * level * 2.0f;
        s.r[(size_t)i] = v * level * 1.9f;
    }
    return s;
}
static float rms(const std::vector<float> &x, size_t a, size_t b)
{
    double s = 0;
    for (size_t i = a; i < b; ++i) s += (double)x[i] * x[i];
    return (float)std::sqrt(s / (double)(b - a));
}
static float peak(const std::vector<float> &x) { float p = 0; for (float v : x) p = std::max(p, std::fabs(v)); return p; }
/* power above a frequency (a one pole high pass, twice) over all */
static float highs(const std::vector<float> &x, size_t a, size_t b, float hz, float sr)
{
    const float k = std::exp(-6.2832f * hz / sr);
    float l1 = 0, l2 = 0;
    double s = 0, all = 0;
    for (size_t i = a; i < b; ++i) {
        l1 = x[i] + (l1 - x[i]) * k;
        const float h = x[i] - l1;
        l2 = h + (l2 - h) * k;
        s += (double)(h - l2) * (h - l2);
        all += (double)x[i] * x[i];
    }
    return (float)std::sqrt(s / (all + 1e-20));
}
/* the hand as it comes: 60 times a second, held between */
template <typename H> static void play(FxEngine &e, Sig &s, FxParams p, H hand, float sr, int block = 256)
{
    FxHand h;
    double next = 0;
    for (int at = 0; at < (int)s.l.size(); at += block) {
        const double t = at / (double)sr;
        if (t >= next) { h = hand((float)t); next += 1.0 / 60.0; }
        e.process(s.l.data() + at, s.r.data() + at, std::min(block, (int)s.l.size() - at), p, h);
    }
}
static FxHand at(float y, float d, float x = 0.5f, float fist = 0.0f) { FxHand h; h.here = true; h.pos = {{y, d, x}}; h.fist = fist; return h; }

int main(int argc, char **argv)
{
    for (float sr : {44100.0f, 96000.0f}) {
        std::printf("---- %.0f Hz\n", sr);
        FxParams p;
        {
            FxEngine e; e.prepare(sr);
            Sig s = pad(sr, 1.0f), o = s;
            play(e, s, p, [](float) { return FxHand(); }, sr);
            CHECK(std::memcmp(s.l.data(), o.l.data(), s.l.size() * 4) == 0 && std::memcmp(s.r.data(), o.r.data(), s.r.size() * 4) == 0, "no hand: the track passes sample for sample");
        }
        {
            /* a hand plays and goes: after two seconds the track is as it was again */
            FxEngine e; e.prepare(sr);
            Sig s = pad(sr, 5.0f), o = s;
            play(e, s, p, [](float t) { return t < 1.0f ? at(0.3f, 0.6f) : FxHand(); }, sr);
            const size_t a = (size_t)(sr * 4), n = s.l.size() - a;
            CHECK(std::memcmp(&s.l[a], &o.l[a], n * 4) == 0, "the hand gone: the track as it was");
        }
        {
            /* a camera of 30 pictures a second, a hand going up evenly: the volume goes up evenly too, not in 30 steps */
            FxEngine e; e.prepare(sr);
            FxHand h = at(1.0f, 0.0f);
            h.gap = 1000.0f / 30.0f;
            std::vector<float> l(32, 0.1f), r(32, 0.1f);
            float was = 0.0f, lo = 1e9f, hi = 0.0f, late = 0.0f;
            int pic = -1;
            for (int i = 0; i * 32 < (int)(sr * 1.4f); ++i) {
                const float t = (float)i * 32.0f / sr;
                if ((int)(t * 30.0f) != pic)
                    pic = (int)(t * 30.0f), h.pos[1] = std::min(1.0f, std::max(0.0f, ((float)pic / 30.0f - 0.4f) / 0.8f));
                e.process(l.data(), r.data(), 32, p, h);
                const float v = e.value(Dest::Volume), rate = (v - was) * sr / 32.0f;
                was = v;
                if (t > 0.6f && t < 1.15f) {
                    lo = std::min(lo, rate), hi = std::max(hi, rate);
                    late = std::max(late, ((t - 0.4f) / 0.8f - v) * 0.8f);
                }
            }
            CHECK(hi < 1.6f * lo && late < 0.045f, "30 pictures a second: no steps (its speed %.2f to %.2f a second), %.0f ms behind", lo, hi, late * 1000.0f);
        }
        {
            /* STAY */
            FxEngine e; e.prepare(sr);
            FxParams q = p; q.stay = true;
            Sig s = pad(sr, 4.0f), o = s;
            play(e, s, q, [](float t) { return t < 1.0f ? at(1.0f, 0.5f) : FxHand(); }, sr);
            const float r = rms(s.l, (size_t)(sr * 3), s.l.size()) / rms(o.l, (size_t)(sr * 3), s.l.size());
            CHECK(std::fabs(r - 0.25f) < 0.03f, "STAY: the volume stays where the hand left it (%.2f)", r);
        }
        {
            /* distance: quiet far, full near */
            float v[3];
            int k = 0;
            for (float d : {0.0f, 0.5f, 1.0f}) {
                FxEngine e; e.prepare(sr);
                Sig s = pad(sr, 1.5f), o = s;
                play(e, s, p, [d](float) { return at(1.0f, d); }, sr);
                v[k++] = rms(s.l, (size_t)sr, s.l.size()) / rms(o.l, (size_t)sr, s.l.size());
            }
            CHECK(v[0] < 0.002f && v[1] > 0.2f && v[1] < 0.3f && std::fabs(v[2] - 1.0f) < 0.01f, "distance is the volume (%.3f %.2f %.2f)", v[0], v[1], v[2]);
        }
        {
            /* height: dark low, open high; each type */
            float h[3];
            int k = 0;
            for (float y : {0.0f, 0.5f, 1.0f}) {
                FxEngine e; e.prepare(sr);
                Sig s = pad(sr, 1.5f);
                play(e, s, p, [y](float) { return at(y, 1.0f); }, sr);
                h[k++] = highs(s.l, (size_t)sr, s.l.size(), 1000.0f, sr);
            }
            CHECK(h[0] < h[1] * 0.5f && h[1] < h[2] * 0.8f, "height opens the filter (%.3f %.3f %.3f)", h[0], h[1], h[2]);
            FxEngine e; e.prepare(sr);
            FxParams q = p; q.filter = (int)FilterType::Dj; q.from[0] = 0.0f;
            Sig s = pad(sr, 2.0f), o = s;
            play(e, s, q, [](float) { return at(0.5f, 1.0f); }, sr);
            CHECK(std::fabs(rms(s.l, (size_t)sr, s.l.size()) / rms(o.l, (size_t)sr, s.l.size()) - 1.0f) < 0.01f, "DJ: the middle is open");
        }
        {
            /* fast sweeps with full resonance, a wild hand: no clicks (steps between samples), nothing over the net */
            FxEngine e; e.prepare(sr);
            FxParams q = p; q.reso = 1.0f; q.dest = {{1, 3, 5}}; q.smooth = 0;
            Sig s;
            const int n = (int)(sr * 4);
            for (int i = 0; i < n; ++i) { const float v = 0.4f * std::sin(6.2832f * 110.0f * (float)i / sr); s.l.push_back(v); s.r.push_back(v); }
            play(e, s, q, [](float t) { return at(0.5f + 0.5f * std::sin(t * 19.0f), 0.5f + 0.5f * std::sin(t * 23.0f), 0.5f + 0.5f * std::sin(t * 13.0f)); }, sr);
            float step = 0;
            for (size_t i = 1; i < s.l.size(); ++i) step = std::max(step, std::fabs(s.l[i] - s.l[i - 1]));
            CHECK(step * sr / 44100.0f < 0.05f, "a wild hand: no clicks (largest step %.4f)", step);
        }
        {
            /* FREEZE: the pad stops, the frozen sound stands: as loud, no gaps, for 20 seconds, and lets go cleanly */
            FxEngine e; e.prepare(sr);
            FxParams q = p; q.dest = {{0, 0, 0}};
            Sig s = pad(sr, 24.0f), o = s;
            for (size_t i = (size_t)(sr * 1.5f); i < s.l.size(); ++i) s.l[i] = s.r[i] = 0.0f;
            play(e, s, q, [](float t) { return at(1, 1, 0.5f, t > 1.0f && t < 21.0f ? 1.0f : 0.0f); }, sr);
            const float in = rms(o.l, 0, (size_t)sr);
            float lo = 9, hi = 0;
            for (float t = 2.0f; t < 20.5f; t += 0.1f) { const float v = rms(s.l, (size_t)(sr * t), (size_t)(sr * (t + 0.1f))) / in; lo = std::min(lo, v); hi = std::max(hi, v); }
            const float mean = rms(s.l, (size_t)(sr * 2), (size_t)(sr * 20)) / in;
            CHECK(mean > 0.7f && mean < 1.45f && lo > 0.55f && hi < 1.65f, "FREEZE stands: %.2f of the loudness (%.2f .. %.2f)", mean, lo, hi);
            CHECK(rms(s.l, s.l.size() - (size_t)(sr * 0.2f), s.l.size()) < 0.05f * in, "the fist open: it lets go");
            CHECK(peak(s.l) <= 0.97f, "FREEZE: peak %.2f", peak(s.l));
        }
        {
            /* a frozen sound is still filtered by the height; PLAY OVER lets the track through */
            float h[2];
            int k = 0;
            for (float y : {0.1f, 1.0f}) {
                FxEngine e; e.prepare(sr);
                Sig s = pad(sr, 4.0f);
                play(e, s, p, [y](float t) { return at(y, 1.0f, 0.5f, t > 1.0f ? 1.0f : 0.0f); }, sr);
                h[k++] = highs(s.l, (size_t)(sr * 2), s.l.size(), 1000.0f, sr);
            }
            CHECK(h[0] < h[1] * 0.5f, "the height plays the frozen sound (%.3f %.3f)", h[0], h[1]);
        }
        {
            FxEngine e; e.prepare(sr);
            FxParams q = p; q.fist = (int)FistDoes::Mute;
            Sig s = pad(sr, 2.0f);
            play(e, s, q, [](float t) { return at(1, 1, 0.5f, t > 1.0f ? 1.0f : 0.0f); }, sr);
            CHECK(rms(s.l, (size_t)(sr * 1.2f), s.l.size()) < 1e-5f, "a fist mutes");
        }
        {
            /* reverb: a tail, bounded; loud noise, everything up: the net holds, always numbers */
            FxEngine e; e.prepare(sr);
            FxParams q = p; q.dest = {{4, 2, 5}}; q.reso = 1.0f; q.time = 12.0f; q.outDb = 12.0f;
            Sig s;
            for (int i = 0; i < (int)(sr * 6); ++i) { s.l.push_back(rnd()); s.r.push_back(rnd()); }
            s.l[1000] = NAN; s.r[2000] = INFINITY;
            play(e, s, q, [](float t) { return at(0.5f + 0.5f * std::sin(t * 3), 0.5f + 0.5f * std::sin(t * 5), 0.5f, std::fmod(t, 1.0f) > 0.5f ? 1.0f : 0.0f); }, sr);
            bool ok = true;
            for (float v : s.l) ok &= std::isfinite(v);
            CHECK(ok && peak(s.l) <= 0.97f && peak(s.r) <= 0.97f, "the worst: finite, peak %.3f", peak(s.l));
        }
        {
            FxEngine e; e.prepare(sr);
            FxParams q = p; q.reverb = 0.5f; q.dest = {{0, 0, 0}};
            Sig s = pad(sr, 6.0f);
            for (size_t i = (size_t)sr; i < s.l.size(); ++i) s.l[i] = s.r[i] = 0.0f;
            play(e, s, q, [](float) { return FxHand(); }, sr);
            const float a = rms(s.l, (size_t)(sr * 1.3f), (size_t)(sr * 1.5f)), b = rms(s.l, (size_t)(sr * 5), s.l.size());
            CHECK(a > 0.003f && b < a * 0.2f, "REVERB: a tail that ends (%.4f, then %.5f)", a, b);
        }
        {
            /* TURN on PAN: the hand leans left, then right; PINCH on REVERB: only while thumb and finger are together */
            FxParams q = p;
            q.dest = {{0, 0, 0, (int)Dest::Pan, 0}};
            auto lean = [&](float turn) {
                FxEngine e; e.prepare(sr);
                Sig s = pad(sr, 2.0f);
                play(e, s, q, [&](float) { FxHand h = at(0.5f, 0.5f, 0.5f, 0.0f); h.pos[3] = turn; return h; }, sr);
                return std::pair<float, float>(rms(s.l, (size_t)sr, s.l.size()), rms(s.r, (size_t)sr, s.r.size()));
            };
            const auto l = lean(0.0f), m = lean(0.5f), r = lean(1.0f);
            CHECK(l.first > l.second * 4.0f && r.second > r.first * 4.0f && std::fabs(m.first - m.second) < 0.1f * m.first,
                  "TURN pans: left %.3f/%.3f, middle %.3f/%.3f, right %.3f/%.3f", l.first, l.second, m.first, m.second, r.first, r.second);
            q.dest = {{0, 0, 0, 0, (int)Dest::Reverb}};
            q.reverb = 0.0f;
            auto tail = [&](float pinch) {
                FxEngine e; e.prepare(sr);
                Sig s = pad(sr, 3.0f);
                for (size_t i = (size_t)(sr * 1.5f); i < s.l.size(); ++i) s.l[i] = s.r[i] = 0.0f;
                play(e, s, q, [&](float) { FxHand h = at(0.5f, 0.5f, 0.5f, 0.0f); h.pos[4] = pinch; return h; }, sr);
                return rms(s.l, (size_t)(sr * 1.7f), (size_t)(sr * 2.0f));
            };
            const float dry = tail(0.0f), wet = tail(1.0f);
            CHECK(wet > 0.003f && dry < wet * 0.05f, "PINCH opens the reverb: %.5f open, %.4f pinched", dry, wet);
        }
        for (int block : {1, 7, 64, 1024, 4096}) {
            FxEngine e; e.prepare(sr);
            Sig s = pad(sr, 0.6f);
            play(e, s, p, [](float t) { return at(t, 0.8f, 0.5f, t > 0.3f ? 1.0f : 0.0f); }, sr, block);
            bool ok = true;
            for (float v : s.l) ok &= std::isfinite(v);
            CHECK(ok && peak(s.l) < 0.97f, "blocks of %d", block);
        }
        {
            FxEngine e; e.prepare(sr);
            FxParams q = p; q.reverb = 0.4f;
            Sig s = pad(sr, 10.0f);
            const auto t0 = std::chrono::steady_clock::now();
            play(e, s, q, [](float t) { return at(0.5f, 0.8f, 0.5f, t > 2.0f ? 1.0f : 0.0f); }, sr);
            const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::printf("      everything on: %.2f %% of one core\n", el * 10.0);
        }
    }
    if (argc > 1) {
        const float sr = 48000;
        FxEngine e; e.prepare(sr);
        FxParams p; p.reverb = 0.12f;
        Sig s = pad(sr, 14.0f);
        play(e, s, p, [](float t) { return t < 1.0f ? FxHand() : at(0.5f - 0.5f * std::cos((t - 1) * 1.1f), t < 6 ? 0.9f : 0.75f, 0.5f, t > 7 && t < 11 ? 1.0f : 0.0f); }, sr);
        FILE *f = std::fopen(argv[1], "wb");
        const uint32_t n = (uint32_t)s.l.size(), bytes = n * 4;
        auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
        auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
        std::fwrite("RIFF", 1, 4, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(1); u16(2); u32(48000); u32(192000); u16(4); u16(16);
        std::fwrite("data", 1, 4, f); u32(bytes);
        for (uint32_t i = 0; i < n; ++i) { u16((uint16_t)(int16_t)(s.l[i] * 32767)); u16((uint16_t)(int16_t)(s.r[i] * 32767)); }
        std::fclose(f);
    }
    std::printf(fails ? "%d FAILED\n" : "all effect tests passed\n", fails);
    return fails ? 1 : 0;
}
