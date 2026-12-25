// Vowelz DSP parts: the throat pulse tables, the mouth (formant resonators and the vowel table) and small helpers.
// SPDX-License-Identifier: MIT
//
// Sources. Formants F1-F3: Peterson & Barney 1952 (JASA 24, 175), means for men, women and children. F4, F5 and the bandwidths are
// the usual singing-synthesis values (our choice). Throat pulse: the Liljencrants-Fant model with its one shape number Rd (Fant 1995):
// Ra = (-1 + 4.8 Rd)/100, Rk = (22.4 + 11.8 Rd)/100, Rg = (Rk/4) / (0.11 Rd/(0.5 + 1.2 Rk) - Ra). Rd 0.3 is pressed, 2.7 breathy.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace vw {

constexpr float kPi = 3.14159265358979f, kTau = 6.28318530717959f;
inline float sat(float x) { return x < 0 ? 0.0f : x > 1 ? 1.0f : x; }
inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float dB(float d) { return std::pow(10.0f, d * 0.05f); }

struct Rng {
    uint32_t s = 0x2545F491u;
    void seed(uint32_t v) { s = v * 2654435761u + 0x9E3779B9u; if (!s) s = 1; }
    float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return float(s >> 8) * (1.0f / 16777216.0f); }
    float bi() { return uni() * 2.0f - 1.0f; }
};

// ---- a sine table (no sin() per sample) ---------------------------------------------------------------------------------
struct SineTab {
    float t[1025];
    SineTab() { for (int i = 0; i <= 1024; i++) t[i] = std::sin(kTau * float(i) / 1024.0f); }
    float operator()(float phase) const {                      // phase in cycles, any value
        phase -= float(int(phase));
        if (phase < 0) phase += 1.0f;
        const float x = phase * 1024.0f; const int i = std::min(1023, int(x));
        return t[i] + (t[i + 1] - t[i]) * (x - float(i));
    }
};
inline const SineTab& sineTab() { static const SineTab s; return s; }

// ---- in-place radix-2 FFT, only used while the tables are built ----------------------------------------------------------
inline void fft(float* re, float* im, int n, bool inverse) {
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
    }
    for (int len = 2; len <= n; len <<= 1) {
        const double ang = (inverse ? 2.0 : -2.0) * 3.141592653589793 / len;
        const double wr = std::cos(ang), wi = std::sin(ang);
        for (int i = 0; i < n; i += len) {
            double cr = 1, ci = 0;
            for (int k = 0; k < len / 2; k++) {
                const float ur = re[i + k], ui = im[i + k];
                const float vr = float(re[i + k + len / 2] * cr - im[i + k + len / 2] * ci), vi = float(re[i + k + len / 2] * ci + im[i + k + len / 2] * cr);
                re[i + k] = ur + vr; im[i + k] = ui + vi; re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi;
                const double t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t;
            }
        }
    }
}

// ---- the throat: band-limited pulses -------------------------------------------------------------------------------------
constexpr int kTab = 2048, kLevels = 19, kShapes = 8, kFryShape = 7;
constexpr int kHarm[kLevels] = {1, 2, 3, 4, 6, 8, 11, 16, 23, 32, 45, 64, 91, 128, 181, 256, 362, 512, 724};
constexpr float kRd[kShapes - 1] = {0.3f, 0.55f, 0.8f, 1.1f, 1.5f, 2.0f, 2.7f};
constexpr float kGci = 0.6f;                                   // every table has its closing instant here, so two can be mixed

struct Pulses {
    std::vector<float> data;                                   // shape, level, sample (+1 for reading)
    float* table(int s, int l) { return data.data() + size_t(s * kLevels + l) * (kTab + 1); }
    const float* table(int s, int l) const { return data.data() + size_t(s * kLevels + l) * (kTab + 1); }

    static void lf(float rd, float* out) {                     // one period of the flow derivative
        const double Ra = std::max(0.002, (-1.0 + 4.8 * rd) / 100.0), Rk = (22.4 + 11.8 * rd) / 100.0;
        double Rg = (Rk / 4.0) / (0.11 * rd / (0.5 + 1.2 * Rk) - Ra);
        if (!(Rg > 0.5) || Rg > 3.0) Rg = 1.0;
        const double Tp = 1.0 / (2.0 * Rg), Te = std::min(0.92, Tp * (1.0 + Rk)), Ta = std::min(Ra, (1.0 - Te) * 0.9), wg = 3.141592653589793 / Tp;
        double eps = 1.0 / Ta;
        for (int i = 0; i < 60; i++) eps = (1.0 - std::exp(-eps * (1.0 - Te))) / Ta;
        auto wave = [&](double alpha, bool write) {
            const double E0 = -1.0 / (std::exp(alpha * Te) * std::sin(wg * Te));
            double sum = 0;
            for (int i = 0; i < kTab; i++) {
                const double t = (i + 0.5) / kTab;
                const double v = t <= Te ? E0 * std::exp(alpha * t) * std::sin(wg * t)
                                         : -(1.0 / (eps * Ta)) * (std::exp(-eps * (t - Te)) - std::exp(-eps * (1.0 - Te)));
                if (write) out[i] = float(v);
                sum += v;
            }
            return sum;
        };
        double lo = -60, hi = 60;                              // the area above and below must cancel
        for (int i = 0; i < 70; i++) { const double m = 0.5 * (lo + hi); (wave(m, false) > 0 ? lo : hi) = m; }
        wave(0.5 * (lo + hi), true);
        // rotate so that the closing instant sits at kGci
        const int shift = int((Te - kGci) * kTab + kTab) % kTab;
        std::vector<float> c(out, out + kTab);
        for (int i = 0; i < kTab; i++) out[i] = c[size_t(i + shift) % kTab];
    }

    void build() {
        data.assign(size_t(kShapes * kLevels) * (kTab + 1), 0.0f);
        std::vector<float> wave(kTab), re(kTab), im(kTab), xr(kTab), xi(kTab);
        for (int s = 0; s < kShapes; s++) {
            if (s < kShapes - 1) lf(kRd[s], wave.data());
            else {                                             // fry: a short pressed pulse, then a long shut glottis
                std::vector<float> p(kTab);
                lf(0.5f, p.data());
                const int n = int(kTab * 0.38f), at = int(kTab * kGci);
                std::fill(wave.begin(), wave.end(), 0.0f);
                for (int i = 0; i < n; i++) {
                    const int src = int((i + 0.5f) / n * kTab);
                    wave[size_t((at - int(n * 0.72f) + i + kTab) % kTab)] = p[size_t(src)];
                }
            }
            double mean = 0; for (float v : wave) mean += v; mean /= kTab;
            double e = 0; for (float& v : wave) { v -= float(mean); e += double(v) * v; }
            const float norm = float(1.0 / std::sqrt(e / kTab + 1e-12));
            for (int i = 0; i < kTab; i++) { re[i] = wave[i] * norm; im[i] = 0; }
            fft(re.data(), im.data(), kTab, false);
            for (int l = 0; l < kLevels; l++) {
                const int H = kHarm[l];
                for (int i = 0; i < kTab; i++) { xr[i] = 0; xi[i] = 0; }
                for (int k = 1; k <= H && k < kTab / 2; k++) {
                    xr[k] = re[k]; xi[k] = im[k]; xr[kTab - k] = re[kTab - k]; xi[kTab - k] = im[kTab - k];
                }
                fft(xr.data(), xi.data(), kTab, true);
                float* t = table(s, l);
                for (int i = 0; i < kTab; i++) t[i] = xr[i] / float(kTab);
                t[kTab] = t[0];
            }
        }
    }
    static int level(float maxH) {                             // the richest table that stays under the limit
        int l = 0;
        while (l + 1 < kLevels && float(kHarm[l + 1]) <= maxH) l++;
        return l;
    }
};

// ---- the mouth -----------------------------------------------------------------------------------------------------------
// vowel path: 0 oo, .25 oh, .5 ah, .75 eh, 1 ee. F1 F2 F3. Men: Peterson & Barney 1952 ("oh" is their /aw/), from
// https://www.cs.princeton.edu/courses/archive/spr99/cs325/formants.html . Women and children: Hillenbrand, Getty, Clark &
// Wheeler 1995, Table V (/u o A E i/), read from the copy at https://www.acsu.buffalo.edu/~jsawusch/PSY719/Vowels.pdf .
struct Vowel3 { float f[3]; };
constexpr Vowel3 kMen[5] = {{{300, 870, 2240}}, {{570, 840, 2410}}, {{730, 1090, 2440}}, {{530, 1840, 2480}}, {{270, 2290, 3010}}};
constexpr Vowel3 kWomen[5] = {{{459, 1105, 2735}}, {{555, 1035, 2828}}, {{936, 1551, 2815}}, {{731, 2058, 2979}}, {{437, 2761, 3372}}};
constexpr Vowel3 kChild[5] = {{{494, 1345, 2988}}, {{597, 1137, 2987}}, {{1002, 1688, 2950}}, {{749, 2267, 3310}}, {{452, 3081, 3702}}};

// singer types along the Size knob: child, soprano, alto, tenor, bass, giant
constexpr int kTypes = 6;
struct TypeDef { const Vowel3* table; float scale, f4, f5; };
constexpr TypeDef kType[kTypes] = {{kChild, 1.0f, 4300, 5300}, {kWomen, 1.03f, 3900, 4950}, {kWomen, 0.94f, 3600, 4500},
                                   {kMen, 1.06f, 3300, 4100}, {kMen, 0.93f, 3000, 3700}, {kMen, 0.76f, 2450, 3050}};

// F1..F5 for a place on the vowel path and the size knob (0..1)
inline void vowelFormants(float vowel, float size, float* f) {
    const float v = sat(vowel) * 4.0f; const int i = std::min(3, int(v)); const float t = v - float(i);
    const float z = sat(size) * float(kTypes - 1); const int j = std::min(kTypes - 2, int(z)); const float u = z - float(j);
    for (int k = 0; k < 3; k++) {
        const float a = lerp(kType[j].table[i].f[k], kType[j].table[i + 1].f[k], t) * kType[j].scale;
        const float b = lerp(kType[j + 1].table[i].f[k], kType[j + 1].table[i + 1].f[k], t) * kType[j + 1].scale;
        f[k] = lerp(a, b, u);
    }
    f[3] = lerp(kType[j].f4, kType[j + 1].f4, u);
    f[4] = lerp(kType[j].f5, kType[j + 1].f5, u);
}

// a two-pole resonator with unity gain at DC (Klatt), its coefficients moving linearly over a tick
struct Res {
    float a = 0, b = 0, g = 1, da = 0, db = 0, dg = 0, y1 = 0, y2 = 0;
    static void coef(float f, float bw, float sr, float& a, float& b, float& g) {
        f = clampf(f, 40.0f, sr * 0.45f); bw = clampf(bw, 20.0f, sr * 0.2f);
        const float r = std::exp(-kPi * bw / sr);
        a = 2.0f * r * std::cos(kTau * f / sr); b = -r * r; g = 1.0f - a - b;
    }
    void to(float f, float bw, float sr, int n, bool snap) {
        float na, nb, ng; coef(f, bw, sr, na, nb, ng);
        if (snap) { a = na; b = nb; g = ng; da = db = dg = 0; return; }
        const float k = 1.0f / float(n);
        da = (na - a) * k; db = (nb - b) * k; dg = (ng - g) * k;
    }
    inline float run(float x) {
        const float y = g * x + a * y1 + b * y2;
        y2 = y1; y1 = y; a += da; b += db; g += dg;
        return y;
    }
};
// the zero that pairs with it (nasal): the inverse filter
struct AntiRes {
    float a = 0, b = 0, g = 1, da = 0, db = 0, dg = 0, x1 = 0, x2 = 0;
    void to(float f, float bw, float sr, int n, bool snap) {
        float na, nb, ng; Res::coef(f, bw, sr, na, nb, ng);
        const float iv = 1.0f / std::max(1e-4f, ng);
        const float ca = -na * iv, cb = -nb * iv, cg = iv;
        if (snap) { a = ca; b = cb; g = cg; da = db = dg = 0; return; }
        const float k = 1.0f / float(n);
        da = (ca - a) * k; db = (cb - b) * k; dg = (cg - g) * k;
    }
    inline float run(float x) {
        const float y = g * x + a * x1 + b * x2;
        x2 = x1; x1 = x; a += da; b += db; g += dg;
        return y;
    }
};

// The five formants in cascade. F1 to F4 run side by side in one register, each taking what the one before made a sample
// earlier (a four-sample delay nobody can hear, about three times as fast as one after the other); F5 follows. The nasal pair is
// run before, when it is in use.
typedef float v4 __attribute__((vector_size(16)));
struct Tract {
    v4 a = {0, 0, 0, 0}, b = {0, 0, 0, 0}, g = {1, 1, 1, 1}, da = {0, 0, 0, 0}, db = {0, 0, 0, 0}, dg = {0, 0, 0, 0}, y1 = {0, 0, 0, 0}, y2 = {0, 0, 0, 0};
    Res five, np; AntiRes nz;
    void clear() { *this = Tract{}; }
    void to(int k, float f, float bw, float sr, int n, bool snap) {
        if (k == 4) { five.to(f, bw, sr, n, snap); return; }
        float na, nb, ng; Res::coef(f, bw, sr, na, nb, ng);
        if (snap) { a[k] = na; b[k] = nb; g[k] = ng; da[k] = db[k] = dg[k] = 0; return; }
        const float i = 1.0f / float(n);
        da[k] = (na - a[k]) * i; db[k] = (nb - b[k]) * i; dg[k] = (ng - g[k]) * i;
    }
    // the coefficients where this tick ends
    void ends(int k, int n, float& ea, float& eb, float& eg) const {
        if (k == 4) { ea = five.a + five.da * n; eb = five.b + five.db * n; eg = five.g + five.dg * n; return; }
        ea = a[k] + da[k] * n; eb = b[k] + db[k] * n; eg = g[k] + dg[k] * n;
    }
    inline float run(float x) {
        const v4 first = {x, 0, 0, 0};
        const v4 in = __builtin_shufflevector(first, y1, 0, 4, 5, 6);
        const v4 y = g * in + a * y1 + b * y2;
        const float out = y1[3];
        y2 = y1; y1 = y; a += da; b += db; g += dg;
        return five.run(out);
    }
    void flush() {                                             // denormals and a runaway filter are both stopped here
        for (int k = 0; k < 4; k++) if (!(std::fabs(y1[k]) < 1e6f) || std::fabs(y1[k]) < 1e-20f) y1[k] = y2[k] = 0;
        if (!(std::fabs(five.y1) < 1e6f) || std::fabs(five.y1) < 1e-20f) five.y1 = five.y2 = 0;
        if (!(std::fabs(np.y1) < 1e6f) || std::fabs(np.y1) < 1e-20f) np.y1 = np.y2 = 0;
        if (std::fabs(nz.x1) < 1e-20f) nz.x1 = nz.x2 = 0;
    }
};

// ---- ready-made vowel cycles for the two wavetable voices ----------------------------------------------------------------
constexpr int kWaveVowels = 9, kWaveLevels = 12, kWaveTab = 1024;
constexpr int kWaveHarm[kWaveLevels] = {1, 2, 3, 4, 6, 8, 11, 16, 23, 32, 45, 64};
struct Waves {
    std::vector<float> data;
    float* table(int v, int l) { return data.data() + size_t(v * kWaveLevels + l) * (kWaveTab + 1); }
    const float* table(int v, int l) const { return data.data() + size_t(v * kWaveLevels + l) * (kWaveTab + 1); }
    void build() {
        data.assign(size_t(kWaveVowels * kWaveLevels) * (kWaveTab + 1), 0.0f);
        const float f0 = 130.0f, sr = 44100.0f;
        std::vector<float> re(kWaveTab), im(kWaveTab);
        for (int v = 0; v < kWaveVowels; v++) {
            float f[5]; vowelFormants(float(v) / float(kWaveVowels - 1), 0.62f, f);
            float amp[65] = {0};
            for (int k = 1; k <= 64; k++) {
                float h = 1.0f;
                for (int j = 0; j < 5; j++) {
                    float a, b, g; Res::coef(f[j], 70.0f + 30.0f * j, sr, a, b, g);
                    const float w = kTau * f0 * k / sr, re_ = 1 - a * std::cos(w) - b * std::cos(2 * w), im_ = a * std::sin(w) + b * std::sin(2 * w);
                    h *= g / std::sqrt(re_ * re_ + im_ * im_);
                }
                amp[k] = h / std::pow(float(k), 0.9f);
            }
            float norm = 0;
            for (int l = kWaveLevels - 1; l >= 0; l--) {
                std::fill(re.begin(), re.end(), 0.0f); std::fill(im.begin(), im.end(), 0.0f);
                for (int k = 1; k <= kWaveHarm[l]; k++) {       // sine phases, spread a little so the wave is not one spike
                    const float ph = 0.37f * k * k * 0.1f;
                    re[k] = amp[k] * std::sin(ph) * 0.5f; im[k] = -amp[k] * std::cos(ph) * 0.5f;
                    re[kWaveTab - k] = re[k]; im[kWaveTab - k] = -im[k];
                }
                fft(re.data(), im.data(), kWaveTab, true);
                if (l == kWaveLevels - 1) { double e = 0; for (float x : re) e += double(x) * x; norm = float(1.0 / std::sqrt(e / kWaveTab + 1e-12)); }
                float* t = table(v, l);
                for (int i = 0; i < kWaveTab; i++) t[i] = re[i] * norm;
                t[kWaveTab] = t[0];
            }
        }
    }
    static int level(float maxH) { int l = 0; while (l + 1 < kWaveLevels && float(kWaveHarm[l + 1]) <= maxH) l++; return l; }
};

}  // namespace vw
