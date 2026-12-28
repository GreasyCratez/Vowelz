// Vowelz bus: filter -> ghost (frequency shift and blur) -> old machine -> echo -> room -> width -> volume.
// SPDX-License-Identifier: MIT
#pragma once
#include "gc_memory.h"
#include "vw_dsp.h"

namespace vw {

struct FxSet {
    float sr = 44100;
    float lpHz = 20000, hpHz = 10, reso = 0.15f;
    float ghost = 0;
    float bits = 0, rate = 0, wobble = 0, noise = 0;
    float eMix = 0, eSamples = 11025, eFb = 0.35f, eTone = 0.45f;
    float rMix = 0.4f, rSize = 0.62f, rDecay = 0.55f, rDamp = 0.45f, rGap = 0.02f;
    float width = 1, volume = 0.4f;
};

struct Svf {
    float s1 = 0, s2 = 0;
    inline void run(float x, float g, float k, float a1, float& lo, float& band, float& hi) {
        const float v3 = x - s2, v1 = a1 * s1 + g * a1 * v3, v2 = s2 + g * v1;
        s1 = 2 * v1 - s1; s2 = 2 * v2 - s2;
        lo = v2; band = v1; hi = x - k * v1 - v2;
    }
    void flush() { if (!(std::fabs(s1) < 1e5f) || !(std::fabs(s2) < 1e5f) || (std::fabs(s1) < 1e-18f && std::fabs(s2) < 1e-18f)) s1 = s2 = 0; }
};

// a pair of allpass chains a quarter turn apart (O. Niemitalo's published coefficients): for the frequency shift
struct Hilbert {
    float x1[8] = {0}, x2[8] = {0}, y1[8] = {0}, y2[8] = {0}, last = 0;
    void run(float x, float& re, float& im) {
        static constexpr float c[8] = {0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f,
                                       0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f};
        float a = x, b = x;
        for (int i = 0; i < 8; i++) {
            float& v = i < 4 ? a : b;
            const float y = c[i] * c[i] * (v + y2[i]) - x2[i];
            x2[i] = x1[i]; x1[i] = v; y2[i] = y1[i]; y1[i] = std::fabs(y) < 1e-18f ? 0.0f : y; v = y;
        }
        re = last; last = a; im = b;
    }
};

struct Line {
    gc::Twin<float> d; int w = 0, mask = 0;      // two copies: a preset pick swaps them, it wipes nothing
    void make(int n) { int s = 1; while (s < n) s <<= 1; d.assign(size_t(s), 0.0f); mask = s - 1; w = 0; }
    void clear() { d.clear(); w = 0; }
    void tend(int n) { d.tend(n); }                  // once a block, before any write
    inline void put(float x) { d[size_t(w)] = x; w = (w + 1) & mask; }
    inline float tap(int n) const { return d[size_t((w - n) & mask)]; }
    inline float at(float n) const { const int i = int(n); const float f = n - float(i); const float a = tap(i), b = tap(i + 1); return a + (b - a) * f; }
};

class Fx {
public:
    Fx() {
        for (auto& l : room) l.make(1 << 14);
        for (auto& l : diff) l.make(1 << 11);
        for (auto& l : blur) l.make(1 << 11);
        pre.make(1 << 15);
        for (auto& l : echo) l.make(1 << 19);
        for (auto& l : wob) l.make(1 << 12);
    }
    void reset(float sr_) {
        sr = sr_;
        for (auto& l : room) l.clear();
        for (auto& l : diff) l.clear();
        for (auto& l : blur) l.clear();
        pre.clear();
        for (auto& l : echo) l.clear();
        for (auto& l : wob) l.clear();
        for (auto& f : lp) f = Svf{};
        for (auto& f : hp) f = Svf{};
        for (auto& h : hil) h = Hilbert{};
        std::memset(damp, 0, sizeof damp);
        eLp[0] = eLp[1] = 0; dcx[0] = dcx[1] = dcy[0] = dcy[1] = 0; hold[0] = hold[1] = 0; holdPh = 0;
        shiftPh = 0; wobPh = 0; lofiEnv = 0; crack = 0;
        snap = true; rng.seed(77);
    }

    // n <= 32
    void process(const FxSet& s, float* l, float* r, int n) {
        for (auto& x : room) x.tend(n);
        for (auto& x : diff) x.tend(n);
        for (auto& x : blur) x.tend(n);
        pre.tend(n);
        for (auto& x : echo) x.tend(n);
        for (auto& x : wob) x.tend(n);
        if (snap) { cur = s; snap = false; }
        const float a = std::min(1.0f, float(n) / (0.02f * sr));
        auto go = [a](float& c, float t) { c += (t - c) * a; };
        go(cur.lpHz, s.lpHz); go(cur.hpHz, s.hpHz); go(cur.reso, s.reso); go(cur.ghost, s.ghost); go(cur.bits, s.bits); go(cur.rate, s.rate);
        go(cur.wobble, s.wobble); go(cur.noise, s.noise); go(cur.eMix, s.eMix); go(cur.eFb, s.eFb); go(cur.eTone, s.eTone); go(cur.rMix, s.rMix);
        go(cur.rDecay, s.rDecay); go(cur.rDamp, s.rDamp); go(cur.width, s.width); go(cur.volume, s.volume);
        cur.rSize += (s.rSize - cur.rSize) * a * 0.25f; cur.rGap += (s.rGap - cur.rGap) * a * 0.25f;
        cur.eSamples += (s.eSamples - cur.eSamples) * a * 0.3f;

        filter(l, r, n);
        if (cur.ghost > 0.002f) ghost(l, r, n);
        old(l, r, n);
        echoes(l, r, n);
        space(l, r, n);
        // width, a high pass under the speech, level and a soft ceiling
        const float w = cur.width, vol = cur.volume, dc = 1.0f - 80.0f / sr;
        float* ch[2] = {l, r};
        for (int i = 0; i < n; i++) {
            const float m = 0.5f * (l[i] + r[i]), side = 0.5f * (l[i] - r[i]) * w;
            l[i] = m + side; r[i] = m - side;
            for (int c = 0; c < 2; c++) {
                const float x = ch[c][i];
                const float y = x - dcx[c] + dc * dcy[c];
                dcx[c] = x; dcy[c] = std::fabs(y) < 1e-15f ? 0.0f : y;
                float o = y * vol;
                const float m2 = std::fabs(o);
                if (m2 > 0.7f) { const float over = (m2 - 0.7f) / 0.28f; o = std::copysign(0.7f + 0.28f * over / (1.0f + over), o); }
                ch[c][i] = std::isfinite(o) ? o : 0.0f;
            }
        }
        if (!std::isfinite(dcy[0]) || !std::isfinite(dcy[1])) reset(sr);
    }

private:
    float sr = 44100;
    FxSet cur;
    bool snap = true;
    Svf lp[2], hp[2];
    Hilbert hil[2];
    Line room[8], diff[4], blur[2], pre, echo[2], wob[2];
    float damp[8] = {0}, eLp[2] = {0}, dcx[2] = {0}, dcy[2] = {0}, hold[2] = {0}, holdPh = 0, shiftPh = 0, wobPh = 0, lofiEnv = 0, crack = 0;
    Rng rng;

    void filter(float* l, float* r, int n) {
        const float lpf = clampf(cur.lpHz, 60.0f, sr * 0.45f), hpf = clampf(cur.hpHz, 10.0f, sr * 0.3f);
        const float gl = std::tan(kPi * lpf / sr), gh = std::tan(kPi * hpf / sr);
        const float k = 1.414f * (1.0f - cur.reso * 0.9f);
        const float al = 1.0f / (1 + gl * (gl + k)), ah = 1.0f / (1 + gh * (gh + k));
        // wide open the filters are stepped round, so the sound is untouched
        const float useL = sat((18500.0f - cur.lpHz) / 1500.0f), useH = sat((cur.hpHz - 14.0f) / 8.0f);
        float* ch[2] = {l, r};
        for (int c = 0; c < 2; c++) {
            float lo, bd, hi;
            for (int i = 0; i < n; i++) {
                float x = ch[c][i];
                lp[c].run(x, gl, k, al, lo, bd, hi); x += (lo - x) * useL;
                hp[c].run(x, gh, k, ah, lo, bd, hi); x += (hi - x) * useH;
                ch[c][i] = x;
            }
            lp[c].flush(); hp[c].flush();
        }
    }
    void ghost(float* l, float* r, int n) {
        const float amt = cur.ghost;
        const float step = (6.0f + 90.0f * amt * amt) / sr;
        const SineTab& sn = sineTab();
        const int t0 = int(0.0137f * sr), t1 = int(0.0171f * sr);
        float* ch[2] = {l, r};
        float ph = shiftPh;
        for (int c = 0; c < 2; c++) {
            ph = shiftPh;
            for (int i = 0; i < n; i++) {
                float re, im;
                hil[c].run(ch[c][i], re, im);
                ph += c ? -step : step; ph -= std::floor(ph);
                float y = re * sn(ph + 0.25f) - im * sn(ph);
                const float d = blur[c].tap(std::min(t0 + c * (t1 - t0), 2000));
                const float v = y + d * 0.62f;
                blur[c].put(v);
                y = d - v * 0.62f;
                ch[c][i] += (y * 1.1f - ch[c][i] * 0.55f) * amt;
            }
        }
        shiftPh = ph;
    }
    void old(float* l, float* r, int n) {
        float* ch[2] = {l, r};
        if (cur.wobble > 0.002f) {
            const float depth = cur.wobble * 0.0022f * sr;
            const SineTab& sn = sineTab();
            for (int i = 0; i < n; i++) {
                wobPh += 1.0f / sr; if (wobPh > 1000.0f) wobPh -= 1000.0f;
                const float m = sn(wobPh * 0.73f) + 0.35f * sn(wobPh * 5.3f) * 0.3f;
                for (int c = 0; c < 2; c++) {
                    wob[c].put(ch[c][i]);
                    ch[c][i] = wob[c].at(2.0f + depth * (1.35f + (c ? -m : m) * 0.6f + 0.4f * sn(wobPh * 0.41f)));
                }
            }
        }
        if (cur.bits > 0.002f) {
            const float steps = std::pow(2.0f, 14.0f - cur.bits * 10.0f), inv = 1.0f / steps;
            for (int c = 0; c < 2; c++) for (int i = 0; i < n; i++) ch[c][i] = std::floor(ch[c][i] * steps + 0.5f) * inv;
        }
        if (cur.rate > 0.002f) {
            const float inc = std::pow(2.0f, -cur.rate * 4.2f) * 44100.0f / sr;
            for (int i = 0; i < n; i++) {
                holdPh += inc;
                if (holdPh >= 1.0f) { holdPh -= std::floor(holdPh); hold[0] = l[i]; hold[1] = r[i]; }
                l[i] = hold[0]; r[i] = hold[1];
            }
        }
        if (cur.noise > 0.002f) {
            float e = 0; for (int i = 0; i < n; i++) e = std::max(e, std::fabs(l[i]) + std::fabs(r[i]));
            lofiEnv = std::max(e, lofiEnv * std::exp(-float(n) / (0.8f * sr)));
            const float g = cur.noise * cur.noise * std::min(1.0f, lofiEnv * 20.0f);      // only while something sounds
            if (lofiEnv < 1e-6f) lofiEnv = 0;
            for (int i = 0; i < n; i++) {
                if (rng.uni() < 9.0f / sr) crack = rng.bi();
                crack *= 0.93f;
                const float h = rng.bi() * 0.012f;
                l[i] += (h + crack * 0.12f) * g; r[i] += (rng.bi() * 0.012f + crack * 0.12f) * g;
            }
        }
    }
    void echoes(float* l, float* r, int n) {
        const float d = clampf(cur.eSamples, 32.0f, float(echo[0].mask - 4));
        const float fb = std::min(0.92f, cur.eFb), k = 0.08f + 0.85f * cur.eTone * cur.eTone, mix = cur.eMix;
        for (int i = 0; i < n; i++) {
            const float a = echo[0].at(d), b = echo[1].at(d);
            eLp[0] += k * (a - eLp[0]); eLp[1] += k * (b - eLp[1]);
            const float in = 0.5f * (l[i] + r[i]) * (mix > 0.001f ? 1.0f : 0.0f);
            float p = in + eLp[1] * fb, q = eLp[0] * fb;                 // it bounces left, right, left
            if (std::fabs(p) < 1e-15f) p = 0; if (std::fabs(q) < 1e-15f) q = 0;
            echo[0].put(clampf(p, -4.0f, 4.0f)); echo[1].put(clampf(q, -4.0f, 4.0f));
            l[i] += eLp[0] * mix * 1.1f; r[i] += eLp[1] * mix * 1.1f;
        }
    }
    void space(float* l, float* r, int n) {
        static constexpr float len[8] = {0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0533f, 0.0617f, 0.0683f, 0.0797f};
        static constexpr float dif[4] = {0.0047f, 0.0036f, 0.0127f, 0.0093f};
        const float scale = 0.35f + 1.35f * cur.rSize;
        const float t60 = 0.25f * std::pow(60.0f, cur.rDecay);           // 0.25 s .. 15 s
        const float dk = 1.0f - 0.82f * cur.rDamp;
        float d[8], g[8];
        for (int k = 0; k < 8; k++) {
            d[k] = std::min(len[k] * scale * sr, float(room[k].mask - 4));
            g[k] = std::pow(10.0f, -3.0f * d[k] / (t60 * sr));
        }
        const float mix = cur.rMix, wet = mix * 1.25f, dry = 1.0f - 0.45f * mix * mix;
        const int gap = 1 + int(cur.rGap * sr);
        for (int i = 0; i < n; i++) {
            pre.put(0.5f * (l[i] + r[i]));
            float x = pre.tap(std::min(gap, pre.mask));
            for (int k = 0; k < 4; k++) {
                const int m = std::min(int(dif[k] * sr), diff[k].mask);
                const float z = diff[k].tap(m), v = x - 0.62f * z;
                diff[k].put(std::fabs(v) < 1e-15f ? 0.0f : v);
                x = z + 0.62f * v;
            }
            float o[8];
            for (int k = 0; k < 8; k++) { const float t = room[k].at(d[k]); damp[k] += dk * (t - damp[k]); o[k] = damp[k] * g[k]; }
            // each side takes two short and two long lines of each pair, or the side with the shorter ones is louder
            const float wl = o[0] - o[3] + o[4] - o[7], wr = o[1] - o[2] + o[5] - o[6];
            // Hadamard 8x8
            for (int st = 1; st < 8; st <<= 1)
                for (int k = 0; k < 8; k += st << 1)
                    for (int j = k; j < k + st; j++) { const float u = o[j], v = o[j + st]; o[j] = u + v; o[j + st] = u - v; }
            for (int k = 0; k < 8; k++) {
                float v = o[k] * 0.35355339f + x * 0.5f * (k & 2 ? -1.0f : 1.0f);
                if (std::fabs(v) < 1e-15f) v = 0;
                room[k].put(clampf(v, -8.0f, 8.0f));
            }
            l[i] = l[i] * dry + wl * wet * 0.55f;
            r[i] = r[i] * dry + wr * wet * 0.55f;
        }
    }
};

}  // namespace vw
