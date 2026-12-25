// Vowelz probe: runs the real plugin class with no host.   build/probe [part ...] [--wav]
// Formants against the published tables, tuning, jitter and shimmer, aliasing, FM keeps the vowel, ensemble spread, Morph without a
// step, onset clicks, every knob does something, every program (finite, bounded, audible, ends), a random stress run, speed.
// Writes build/levels*.txt for tools/bank.py --level, and the demo WAVs.
#define GC_PLUGIN_ENTRY(X)
#include "../src/Vowelz.cpp"
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <string>
using E = mpc::MidiEvent;
using Clock = std::chrono::steady_clock;
using vec = std::vector<double>;

static int failures = 0;
static void check(bool ok, const char* label) { if (!ok) { std::printf("FAIL %s\n", label); failures++; } }
static Vowelz* plugin;
static float L[512], R[512], *out[] = {L, R};
static double rate = 44100, spent = 0;
static long rendered = 0;
static bool bad = false;

static void block(int n, std::initializer_list<E> events = {}) {
    mpc::ProcessContext c;
    c.outputs = out; c.numOutputs = 2; c.numFrames = n;
    c.midi = events.begin(); c.numMidiEvents = int(events.size());
    c.sampleRate = rate;
    auto start = Clock::now();
    plugin->process(c);
    spent += std::chrono::duration<double>(Clock::now() - start).count();
    rendered += n;
    for (int j = 0; j < n; j++) if (!(std::isfinite(L[j]) && std::isfinite(R[j]) && std::fabs(L[j]) <= 1.0f && std::fabs(R[j]) <= 1.0f)) bad = true;
}
static void run(double seconds) { for (int s = 0; s < int(seconds * rate); s += 256) block(256); }
static void setp(int id, float v) { plugin->set(id, v); }
static void fresh(int program = 0) {
    delete plugin;
    plugin = new Vowelz();
    plugin->prepare(rate, 512);
    plugin->setProgram(program);
    plugin->reset();
}
// one plain singer: nothing moving, no room
static void bare() {
    fresh(0);
    for (int k = 1; k < vw::kSound; k++) setp(k, plugin->param(k).def);
    for (int k : {vw::kmorph, vw::kbreath, vw::kvib, vw::kcascade, vw::kdetune, vw::kmotion, vw::kspace, vw::kchar, vw::kringa, vw::kringb, vw::kscoop, vw::khuman, vw::kvelsens, vw::kair, vw::kfilter}) setp(k, 0);
    setp(vw::ksingers, 0); setp(vw::kvoiceb, 0); setp(vw::konsetb, 0);
}
static vec capture(int N, bool right = false) {
    vec x(N);
    for (int s = 0; s < N; s += 256) { block(256); for (int i = 0; i < 256 && s + i < N; i++) x[s + i] = right ? R[i] : L[i]; }
    return x;
}
static vec both(int N) {          // interleaved
    vec x;
    for (int s = 0; s < N; s += 256) { block(256); for (int i = 0; i < 256; i++) { x.push_back(L[i]); x.push_back(R[i]); } }
    return x;
}
static double db(double p) { return 10 * std::log10(p + 1e-30); }
static double power(const vec& x) { double s = 0; for (double v : x) s += v * v; return s / std::max<size_t>(1, x.size()); }
static double hzOf(int note) { return 440 * std::pow(2.0, (note - 69) / 12.0); }

// period in samples near `guess`, by the autocorrelation peak
static double periodNear(const vec& x, double guess) {
    const int lo = int(guess * 0.96), hi = int(guess * 1.04) + 2, N = int(x.size()) - hi - 2;
    double best = -1e300; int at = lo;
    std::vector<double> r(hi + 2, 0);
    for (int l = lo - 1; l <= hi + 1; l++) { double s = 0; for (int i = 0; i < N; i++) s += x[i] * x[i + l]; r[l] = s; if (l >= lo && l <= hi && s > best) { best = s; at = l; } }
    const double a = r[at - 1], b = r[at], c = r[at + 1];
    return at + 0.5 * (a - c) / (a - 2 * b + c);
}

// ---- formants by linear prediction ---------------------------------------------------------------------------------------
static std::vector<double> formants(const vec& x, double maxHz) {
    // down to about twice maxHz: a windowed-sinc low pass, then pick samples
    const int step = std::max(1, int(rate / (2 * maxHz)));
    const double fs = rate / step, pi = 3.141592653589793;
    vec y;
    for (size_t i = 64; i + 64 < x.size(); i += step) {
        double s = 0, w = 0;
        for (int k = -48; k <= 48; k++) { const double t = k * 0.9 / step, sinc = k ? std::sin(pi * t) / (pi * t) : 1.0, win = 0.5 + 0.5 * std::cos(pi * k / 49.0); s += x[i + k] * sinc * win; w += sinc * win; }
        y.push_back(s / w);
    }
    const int order = 12, N = int(y.size());
    vec e(N);
    for (int i = 1; i < N; i++) e[i] = y[i] - 0.94 * y[i - 1];
    double r[order + 1] = {0};
    for (int frame = 0; frame + 512 <= N; frame += 256) {
        double w[512];
        for (int i = 0; i < 512; i++) w[i] = e[frame + i] * (0.54 - 0.46 * std::cos(2 * pi * i / 511));
        for (int l = 0; l <= order; l++) for (int i = 0; i + l < 512; i++) r[l] += w[i] * w[i + l];
    }
    double a[order + 1] = {1}, err = r[0] * 1.000001 + 1e-12;
    for (int m = 1; m <= order; m++) {
        double k = r[m]; for (int j = 1; j < m; j++) k += a[j] * r[m - j]; k = -k / err;
        double t[order + 1]; for (int j = 1; j < m; j++) t[j] = a[j] + k * a[m - j]; for (int j = 1; j < m; j++) a[j] = t[j]; a[m] = k;
        err *= 1 - k * k;
    }
    std::complex<double> z[order];
    for (int i = 0; i < order; i++) z[i] = std::pow(std::complex<double>(0.4, 0.9), i + 1);
    for (int it = 0; it < 600; it++)
        for (int i = 0; i < order; i++) {
            std::complex<double> p = 1, q = 1;
            for (int j = 1; j <= order; j++) p = p * z[i] + a[j];
            for (int j = 0; j < order; j++) if (j != i) q *= z[i] - z[j];
            z[i] -= p / q;
        }
    std::vector<double> f;
    for (auto& r0 : z) {
        const double hz = std::arg(r0) * fs / (2 * pi), bw = -std::log(std::abs(r0)) * fs / pi;
        if (hz > 150 && hz < maxHz - 100 && bw < 500) f.push_back(hz);
    }
    std::sort(f.begin(), f.end());
    return f;
}
static double nearest(const std::vector<double>& f, double want) { double best = 0, d = 1e9; for (double v : f) if (std::fabs(v - want) < d) { d = std::fabs(v - want); best = v; } return best; }

static void formantTest() {
    struct T { const char* n; float size; const vw::Vowel3* t; int note; double top; };
    const T types[5] = {{"child", 0, vw::kChild, 59, 5500}, {"soprano", 20, vw::kWomen, 54, 5000}, {"alto", 40, vw::kWomen, 52, 4500},
                        {"tenor", 60, vw::kMen, 45, 4200}, {"bass", 80, vw::kMen, 41, 3800}};
    const char* vn[5] = {"oo", "oh", "ah", "eh", "ee"};
    std::printf("formants (Hz, measured / published: men Peterson & Barney, women and children Hillenbrand), sung, by linear prediction\n");
    for (const T& t : types) {
        double s1 = 0, s2 = 0; int n = 0;
        std::printf("  %-8s", t.n);
        for (int v = 0; v < 5; v++) {
            bare(); setp(vw::ksize, t.size); setp(vw::kvowel, v * 25.0f);
            block(256, {E::noteOn(0, t.note, 100)}); run(0.5);
            auto f = formants(capture(32768), t.top);
            const double f1 = nearest(f, t.t[v].f[0]), f2 = nearest(f, t.t[v].f[1]);
            const double e1 = 100 * (f1 / t.t[v].f[0] - 1), e2 = 100 * (f2 / t.t[v].f[1] - 1);
            std::printf(" %s %4.0f/%.0f %4.0f/%.0f |", vn[v], f1, t.t[v].f[0], f2, t.t[v].f[1]);
            s1 += std::fabs(e1); s2 += std::fabs(e2); n++;
        }
        std::printf("\n           mean error F1 %.1f %%, F2 %.1f %%\n", s1 / n, s2 / n);
        check(s1 / n < 14 && s2 / n < 10, "formants near the published ones");
    }
}

static void tuning() {
    double worst = 0, sum = 0; int n = 0;
    for (double sr : {44100.0, 48000.0, 96000.0})
        for (int note : {33, 40, 48, 57, 64, 72, 79, 84}) {
            if (sr != 44100 && note != 33 && note != 64 && note != 84) continue;
            rate = sr; bare(); setp(vw::kvowel, 50);
            block(256, {E::noteOn(0, note, 100)}); run(0.6);
            const double want = sr / hzOf(note), got = periodNear(capture(16384), want);
            const double c = 1200 * std::log2(want / got);
            worst = std::max(worst, std::fabs(c)); sum += std::fabs(c); n++;
        }
    rate = 44100;
    std::printf("tuning: worst %.1f cents, mean %.1f, A1 to C6, 44.1 to 96 kHz (plain singer)\n", worst, sum / n);
    check(worst < 8 && sum / n < 3, "in tune");
}

static void jitterTest() {
    for (float human : {0.0f, 55.0f, 100.0f}) {
        bare(); setp(vw::khuman, human); setp(vw::kvowel, 50);
        block(256, {E::noteOn(0, 45, 100)}); run(1.0);
        const vec x = capture(1 << 17);
        const double P = rate / hzOf(45);
        vec T, A;
        double pos = 100;
        while (pos + 3 * P + 4 < x.size()) {          // each period found by matching it with the next one
            const int W = int(P);
            double best = -1e300; int at = 0; std::vector<double> c(9);
            for (int k = -4; k <= 4; k++) { double s = 0, a = 0, b = 0; const int l = int(P + 0.5) + k; for (int i = 0; i < W; i++) { const double u = x[size_t(pos) + i], v = x[size_t(pos) + i + l]; s += u * v; a += u * u; b += v * v; } c[k + 4] = s / std::sqrt(a * b + 1e-20); if (c[k + 4] > best) { best = c[k + 4]; at = k; } }
            double frac = 0; if (at > -4 && at < 4) { const double a = c[at + 3], b = c[at + 4], d = c[at + 5]; frac = 0.5 * (a - d) / (a - 2 * b + d); }
            const double per = int(P + 0.5) + at + frac;
            double e = 0; for (int i = 0; i < W; i++) e += x[size_t(pos) + i] * x[size_t(pos) + i];
            T.push_back(per); A.push_back(std::sqrt(e / W)); pos += per;
        }
        double jt = 0, sh = 0, mt = 0, ma = 0;
        for (size_t i = 1; i < T.size(); i++) { jt += std::fabs(T[i] - T[i - 1]); sh += std::fabs(A[i] - A[i - 1]); mt += T[i]; ma += A[i]; }
        std::printf("Human %3.0f: jitter %.2f %%, shimmer %.2f %% (singers in the literature: jitter 0.3-0.5 %%, shimmer 2.3-7.7 %%), %zu periods\n", human, 100 * jt / mt, 100 * sh / ma, T.size());
        if (human > 50 && human < 60) check(100 * jt / mt > 0.1 && 100 * jt / mt < 1.2 && 100 * sh / ma > 0.8 && 100 * sh / ma < 8, "jitter and shimmer in a human range");
    }
}

// energy that is on no harmonic, against all
static double aliasOf(const vec& x, double f0) {
    const int N = 32768; std::vector<float> re(N), im(N, 0);
    const double pi = 3.141592653589793;
    for (int i = 0; i < N; i++) { const double a = 2 * pi * i / N; re[i] = float(x[i] * (0.35875 - 0.48829 * std::cos(a) + 0.14128 * std::cos(2 * a) - 0.01168 * std::cos(3 * a))); }
    vw::fft(re.data(), im.data(), N, false);
    double all = 0, off = 0;
    for (int k = 20; k < N / 2; k++) {
        const double hz = k * rate / N, p = double(re[k]) * re[k] + double(im[k]) * im[k];
        const double d = std::fabs(hz - f0 * std::floor(hz / f0 + 0.5));
        all += p; if (d > 7 * rate / N) off += p;
    }
    return db(off / all);
}
static void aliasTest() {
    for (int voice : {0, 4, 16, 19}) for (int note : {84, 93, 96}) {
        bare(); setp(vw::kvoicea, float(voice)); setp(vw::kvoiceb, float(voice)); setp(vw::kfmindex, 60); setp(vw::kfmenv, 0); setp(vw::kscan, 0);
        block(256, {E::noteOn(0, note, 100)}); run(0.6);
        const vec x = capture(32768);
        const double a = aliasOf(x, hzOf(note));          // tuning is checked on its own: here the nominal pitch is the comb
        std::printf("alias: voice %2d note %d: %.0f dB off the harmonics\n", voice, note, a);
        check(a < -35, "no aliasing over C6");
    }
}

static void fmKeeps() {
    for (float v : {0.0f, 50.0f, 100.0f}) {
        std::vector<double> got[2];
        for (int k = 0; k < 2; k++) {
            bare(); setp(vw::ksize, 60); setp(vw::kvoicea, k ? 16.0f : 0.0f); setp(vw::kvoiceb, k ? 16.0f : 0.0f); setp(vw::kvowel, v); setp(vw::kfmratio, 2); setp(vw::kfmindex, 45); setp(vw::kfmenv, 0);
            block(256, {E::noteOn(0, 45, 100)}); run(0.6);
            auto f = formants(capture(32768), 4200);
            const vw::Vowel3& m = vw::kMen[int(v / 25)];
            got[k] = {nearest(f, m.f[0]), nearest(f, m.f[1])};
        }
        std::printf("FM keeps the vowel %3.0f: sung F1 %.0f F2 %.0f, FM F1 %.0f F2 %.0f\n", v, got[0][0], got[0][1], got[1][0], got[1][1]);
        check(std::fabs(got[1][0] / got[0][0] - 1) < 0.2 && std::fabs(got[1][1] / got[0][1] - 1) < 0.12, "FM keeps the formants");
    }
}

static void spread() {
    for (int singers : {1, 4, 8}) {
        bare(); setp(vw::ksingers, float(singers - 1)); setp(vw::kdetune, 40); setp(vw::khuman, 55); setp(vw::kstereo, 70); setp(vw::kvib, 40);
        block(256, {E::noteOn(0, 57, 100)}); run(1.0);
        const vec x = both(88200);
        double mid = 0, side = 0;
        for (size_t i = 0; i < x.size(); i += 2) { mid += std::pow(x[i] + x[i + 1], 2); side += std::pow(x[i] - x[i + 1], 2); }
        std::printf("ensemble: %d singers, side against mid %.1f dB, level %.1f dB\n", singers, db(side / mid), db(power(x)));
        if (singers == 1) check(side < mid * 0.02, "one singer is in the middle"); else check(db(side / mid) > -16, "a section is wide");
    }
}

// the biggest second difference while something changes, against the same without
static double corner2(const vec& x) { double m = 0; for (size_t i = 2; i < x.size(); i++) m = std::max(m, std::fabs(x[i] - 2 * x[i - 1] + x[i - 2])); return m; }
static void morphTest() {
    const int pairs[][2] = {{0, 8}, {0, 7}, {0, 11}, {2, 13}, {0, 16}, {3, 19}, {6, 23}, {10, 1}};
    double worst = -99, step = 0;
    for (auto& pr : pairs) {
        bare(); setp(vw::kvoicea, float(pr[0])); setp(vw::kvoiceb, float(pr[1])); setp(vw::ksingers, 1);
        block(256, {E::noteOn(0, 52, 100)}); run(0.8);
        double still = 0; for (float m : {0.0f, 50.0f, 100.0f}) { setp(vw::kmorph, m); run(0.3); still = std::max(still, corner2(capture(22050))); }
        setp(vw::kmorph, 0); run(0.3);
        vec all; double last = 0;
        for (int s = 0; s < 344; s++) { setp(vw::kmorph, s * 100.0f / 343); block(256); vec b; for (int i = 0; i < 256; i++) { all.push_back(L[i]); b.push_back(L[i]); }
            if (s % 8 == 0) { const double p = db(power(vec(all.end() - std::min<size_t>(all.size(), 2048), all.end()))); if (s > 8) step = std::max(step, std::fabs(p - last)); last = p; } }
        std::printf("  morph %d to %d: %+.1f dB, level step so far %.1f dB\n", pr[0], pr[1], 20 * std::log10(corner2(all) / (still + 1e-9)), step);
        worst = std::max(worst, 20 * std::log10(corner2(all) / (still + 1e-9)));
    }
    std::printf("morph: sharpest corner while turning %.1f dB over the still voices', largest level step in 46 ms %.1f dB\n", worst, step);
    check(worst < 6, "morph has no click");
}

static void onsets() {
    const char* names[9] = {"Soft", "Breath", "Glottal", "M", "N", "L", "D", "V", "H"};
    for (int o = 0; o < 9; o++) {
        double worst = -99, late = 0, step = 0;
        for (int note : {43, 57, 72}) {
            bare(); setp(vw::konseta, float(o)); setp(vw::konsetb, float(o)); setp(vw::khuman, 40); setp(vw::katk, 2);
            run(0.1);
            vec x; block(256, {E::noteOn(0, note, 120)}); for (int i = 0; i < 256; i++) x.push_back(L[i]);
            auto y = capture(44100); x.insert(x.end(), y.begin(), y.end());
            const vec sus(x.end() - 11025, x.end()), head(x.begin(), x.begin() + 4410);
            worst = std::max(worst, 20 * std::log10(corner2(head) / (corner2(sus) + 1e-9)));
            double peak = 0, first = 0; for (double v : sus) peak = std::max(peak, std::fabs(v));
            size_t on = 0; while (on < x.size() && std::fabs(x[on]) < 1e-7) on++;
            for (size_t i = on; i < on + 22 && i < x.size(); i++) first = std::max(first, std::fabs(x[i]));
            step = std::max(step, first / (peak + 1e-9));
            const double full = db(power(sus));
            for (size_t i = 0; i + 512 < x.size(); i += 64) if (db(power(vec(x.begin() + i, x.begin() + i + 512))) > full - 6) { late = std::max(late, i * 1000.0 / rate); break; }
        }
        std::printf("onset %-8s: sharpest corner in the first 0.1 s %+.1f dB against the held note, first 0.5 ms reach %.0f %% of the held peak, within 6 dB after %.0f ms\n", names[o], worst, 100 * step, late);
        check(step < 0.15, "a note starts from silence");
        check(worst < ((o == 2 || o >= 5) ? 14 : 6), "no onset click");          // glottal stop and consonants are bright by design
    }
    bare(); block(256, {E::noteOn(0, 57, 100)}); run(0.5); vec a = capture(8192); block(256, {E::noteOff(0, 57)}); vec r = capture(44100);
    check(corner2(r) < corner2(a) * 1.5, "release has no click");
    run(1.0); check(power(capture(4096)) < 1e-9, "a note ends");
}

static void parts() {
    // every sound parameter changes the sound: each at its two ends in a setting where it can be heard
    std::vector<std::string> dead;
    auto play = [&](int id, float v) {
        fresh(0);
        for (int k = 1; k < vw::kSound; k++) setp(k, plugin->param(k).def);
        setp(vw::kmorph, 50); setp(vw::kvoicea, 13); setp(vw::kvoiceb, 16); setp(vw::ksingers, 3); setp(vw::kharmony, 5); setp(vw::kfilter, -35); setp(vw::kchar, 40); setp(vw::kmotion, 50);
        setp(vw::kemix, 30); setp(vw::kfenv, 20); setp(vw::kcascade, 30); setp(vw::kdest1, 1);
        if (id == vw::kscan || id == vw::kscanrate) { setp(vw::kvoicea, 19); setp(vw::kvoiceb, 20); }
        if (id == vw::kpluck) { setp(vw::kvoicea, 21); setp(vw::kvoiceb, 21); }
        if (id == vw::kovertone) { setp(vw::kvoicea, 11); setp(vw::kvoiceb, 0); }
        if (id == vw::kglide || id == vw::kmode) setp(vw::kmode, 2);
        if (id == vw::kcmode || id == vw::kcascade) setp(vw::kcascade, 80);
        if (id == vw::kcross) setp(vw::kdest2, 2);
        if (id == vw::konseta) { setp(vw::kvoicea, 0); setp(vw::kmorph, 0); }
        if (id == vw::kptime) setp(vw::kpenv, 60);
        if (id == vw::kvib || id == vw::kvibrate || id == vw::kvibwait) { setp(vw::kvoicea, 0); setp(vw::kvoiceb, 3); setp(vw::kvib, 70); }
        if (id == vw::kdetail) { setp(vw::ksingers, 7); setp(vw::kvoicea, 0); }
        if (id == vw::keffort || id == vw::kbreath || id == vw::kwidth) setp(vw::kvoicea, 0);
        setp(id, v);
        vec all;
        E bend; bend.size = 3; bend.data[0] = 0xE0; bend.data[1] = 0; bend.data[2] = 90; bend.sampleOffset = 0;
        E push; push.size = 2; push.data[0] = 0xD0; push.data[1] = 90; push.sampleOffset = 0;
        block(256, {E::noteOn(0, 45, 60)}); run(0.15);
        block(256, {bend, push, E::cc(0, 1, 70), E::noteOn(0, 64, 120)});
        if (id == vw::kdetail) block(256, {E::noteOn(0, 67, 100), E::noteOn(0, 71, 100), E::noteOn(0, 74, 100)});
        all = both(44100);
        block(256, {E::noteOff(0, 45), E::noteOff(0, 64)});
        auto b = both(44100); all.insert(all.end(), b.begin(), b.end());
        return all;
    };
    for (int j = 1; j < vw::kSound; j++) {
        const auto d = plugin->param(j);
        auto a = play(j, d.min), b = play(j, d.max);
        double df = 0, s = 0;
        for (size_t i = 0; i < a.size(); i++) { df += (a[i] - b[i]) * (a[i] - b[i]); s += a[i] * a[i] + b[i] * b[i]; }
        if (df < 1e-5 * s) dead.push_back(d.name);
    }
    for (auto& n : dead) std::printf("dead knob: %s\n", n.c_str());
    check(dead.empty(), "every knob does something");
    std::printf("parts: %d of %d sound knobs change the sound\n", int(vw::kSound - 1 - dead.size()), vw::kSound - 1);
}

static void wav(const std::string& path, const vec& x) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { check(false, "wav file"); return; }
    uint32_t bytes = uint32_t(x.size() * 2), sr = uint32_t(rate);
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 4, 1, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 8, 1, f); u32(16); u16(1); u16(2);
    u32(sr); u32(sr * 4); u16(4); u16(16); std::fwrite("data", 4, 1, f); u32(bytes);
    for (double s : x) { int16_t v = int16_t(std::lround(std::max(-1.0, std::min(1.0, s)) * 32767)); std::fwrite(&v, 2, 1, f); }
    std::fclose(f);
}

// the loudest 400 ms (mean of both channels), as the separate level tool measures it
static double loudest(const vec& x) {
    const size_t W = size_t(0.4 * rate) * 2;
    double e = 0, best = 0;
    for (size_t i = 0; i < x.size(); i++) { e += x[i] * x[i]; if (i >= W) e -= x[i - W] * x[i - W]; best = std::max(best, e / W); }
    return best;
}
static void bank() {
    FILE* lv = std::fopen("build/levels.txt", "w");
    double cpuWorst = 0; std::string cpuName;
    for (int pr = 0; pr < plugin->numPrograms(); pr++) {
        fresh(pr); run(2.2);
        spent = 0; rendered = 0; bad = false;
        vec x;
        std::vector<double> loads;
        auto take = [&](int blocks) { for (int b = 0; b < blocks; b++) { if (b % 43 == 0) { if (rendered >= 43 * 256) loads.push_back(100 * spent / (rendered / rate)); spent = 0; rendered = 0; } block(256); for (int i = 0; i < 256; i++) { x.push_back(L[i]); x.push_back(R[i]); } } };
        block(256, {E::noteOn(0, 45, 127), E::noteOn(0, 57, 127), E::noteOn(0, 60, 127), E::noteOn(0, 64, 127), E::noteOn(0, 69, 127)});
        take(int(3 * rate / 256));
        std::sort(loads.begin(), loads.end());
        const double load = loads[loads.size() / 4];                     // quarter-second windows; other work only slows them
        if (load > cpuWorst) { cpuWorst = load; cpuName = plugin->programName(pr); }
        double peak = 0;
        for (double v : x) peak = std::max(peak, std::fabs(v));
        const double loud = loudest(x);
        block(256, {E::noteOff(0, 45), E::noteOff(0, 57), E::noteOff(0, 60), E::noteOff(0, 64), E::noteOff(0, 69)});
        take(int(2 * rate / 256));
        for (int s = 0; s < 40 && !(power(vec(x.end() - 512, x.end())) < 1e-8); s++) { x.clear(); take(int(rate / 256)); }
        const double tail = db(power(vec(x.end() - 512, x.end())));
        // the low register: C2 G2 C3 E3 at velocity 100, held 8 s
        fresh(pr); run(0.5);
        x.clear();
        block(256, {E::noteOn(0, 36, 100), E::noteOn(0, 43, 100), E::noteOn(0, 48, 100), E::noteOn(0, 52, 100)});
        for (int b = 0; b < int(8 * rate / 256); b++) { if (b) block(256); else {} for (int i = 0; i < 256; i++) { x.push_back(L[i]); x.push_back(R[i]); } }
        for (double v : x) peak = std::max(peak, std::fabs(v));
        const double low = loudest(x);
        std::printf("program %2d %-22s full chord A2 up %6.1f dB, low chord %6.1f dB, peak %.2f, tail %5.0f dB, cpu %.1f %%\n", pr, plugin->programName(pr), db(loud), db(low), peak, tail, load);
        std::fprintf(lv, "LEVEL\t%s\t%.2f\t%.4f\t%.2f\n", plugin->programName(pr), db(loud), peak, db(low));
        check(!bad, "finite and bounded");
        check(db(loud) >= -23 && db(loud) <= -16, "a program between -23 and -16 dB (A2 up)");
        check(db(low) >= -23 && db(low) <= -16, "a program between -23 and -16 dB (C2 G2 C3 E3)");
        check(tail < -75, "a program ends after its keys are up");
        check(peak <= 0.9, "no program over 0.9");
    }
    std::printf("programs: %d; worst cpu with a five-key chord %.2f %% of one core (%s)\n", plugin->numPrograms(), cpuWorst, cpuName.c_str());
    check(cpuWorst <= 6.0, "a program within 6 % of a core");
    std::fclose(lv);
}

static void demos() {
    // four short pieces: program number, notes (start, length, key)
    struct N { double at, len; int key; };
    const std::vector<std::vector<N>> tunes = {
        {{0, 2.2, 57}, {0, 2.2, 64}, {0, 2.2, 69}, {2.3, 2.2, 55}, {2.3, 2.2, 62}, {2.3, 2.2, 71}, {4.6, 3.0, 53}, {4.6, 3.0, 60}, {4.6, 3.0, 69}},
        {{0, 0.7, 62}, {0.8, 0.7, 65}, {1.6, 0.7, 69}, {2.4, 1.6, 67}, {4.2, 0.7, 65}, {5.0, 2.2, 62}},
        {{0, 3.5, 38}, {0.5, 3.0, 50}, {3.8, 3.5, 36}, {4.3, 3.0, 55}},
        {{0, 1.2, 60}, {0.3, 1.2, 67}, {0.6, 1.2, 72}, {1.8, 1.2, 62}, {2.1, 1.2, 69}, {2.4, 1.2, 74}, {3.6, 3.0, 64}, {3.6, 3.0, 71}},
    };
    const int programs[4] = {0, 7, 20, 33};
    for (int d = 0; d < 4; d++) {
        const int pr = programs[d] < plugin->numPrograms() ? programs[d] : 0;
        fresh(pr); run(2.2);
        vec x; double t = 0; const double end = 10.0;
        std::vector<int> state(tunes[d].size(), 0);
        while (t < end) {
            for (size_t i = 0; i < tunes[d].size(); i++) {
                const N& n = tunes[d][i];
                if (state[i] == 0 && t >= n.at) { block(1, {E::noteOn(0, n.key, 96)}); state[i] = 1; }
                if (state[i] == 1 && t >= n.at + n.len) { block(1, {E::noteOff(0, n.key)}); state[i] = 2; }
            }
            block(256); for (int k = 0; k < 256; k++) { x.push_back(L[k]); x.push_back(R[k]); }
            t += 256 / rate;
        }
        const std::string name = "build/demos/" + std::to_string(d + 1) + " " + plugin->programName(pr) + ".wav";
        wav(name, x);
        std::printf("demo: %s\n", name.c_str());
    }
}

static void stress() {
    vw::Rng rng;
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        rate = sr; fresh(0); bad = false;
        int held[10] = {0};
        for (int b = 0; b < 2000; b++) {
            if (rng.uni() < 0.3f) for (int k = 0; k < 6; k++) { const int j = int(rng.uni() * vw::kSound); const auto& d = plugin->param(j); setp(j, d.min + (d.max - d.min) * rng.uni()); }
            if (rng.uni() < 0.02f) plugin->setProgram(int(rng.uni() * plugin->numPrograms()));
            const int slot = int(rng.uni() * 10), n = 1 + int(rng.uni() * rng.uni() * 511);
            E ev[3]; int ne = 0;
            if (rng.uni() < 0.45f) {
                if (held[slot]) { ev[ne++] = E::noteOff(slot % 3, held[slot], 0); held[slot] = 0; }
                else { held[slot] = 12 + int(rng.uni() * 110); ev[ne++] = E::noteOn(slot % 3, held[slot], 1 + int(rng.uni() * 126), int(rng.uni() * n)); }
            }
            if (rng.uni() < 0.1f) ev[ne++] = E::cc(0, rng.uni() < 0.5f ? 1 : 64, int(rng.uni() * 127), n - 1);
            if (rng.uni() < 0.05f) { E e; e.size = 3; e.data[0] = 0xE0; e.data[1] = uint8_t(rng.uni() * 127); e.data[2] = uint8_t(rng.uni() * 127); e.sampleOffset = 0; ev[ne++] = e; }
            std::sort(ev, ev + ne, [](const E& a, const E& b2) { return a.sampleOffset < b2.sampleOffset; });
            mpc::ProcessContext c;
            c.outputs = out; c.numOutputs = 2; c.numFrames = n; c.midi = ev; c.numMidiEvents = ne; c.sampleRate = rate;
            c.transport.tempoValid = true; c.transport.bpm = 20 + rng.uni() * 380;
            plugin->process(c);
            for (int j = 0; j < n; j++) if (!(std::isfinite(L[j]) && std::isfinite(R[j]) && std::fabs(L[j]) <= 1 && std::fabs(R[j]) <= 1)) bad = true;
        }
        check(!bad, "stress: finite and bounded");
    }
    rate = 44100;
    std::printf("stress: random knobs, programs and notes at 44.1, 48 and 96 kHz, blocks of 1 to 512: done\n");
}

static void speed() {
    // other work on this PC only ever makes a window slower, so the fastest quarter is the fair figure; the median is shown too
    auto time = [&](const char* what) {
        std::vector<double> w;
        for (int k = 0; k < 24; k++) { spent = 0; rendered = 0; run(0.25); w.push_back(100 * spent / (rendered / rate)); }
        std::sort(w.begin(), w.end());
        std::printf("speed: %s: %.2f %% of one core of this PC (median %.2f, %d singers)\n", what, w[5], w[12], plugin->engine().singing);
        return w[5];
    };
    fresh(0); run(0.5); block(256, {E::noteOn(0, 57, 100)}); time("first program, one key");
    for (int detail = 0; detail < 3; detail++) {
        fresh(0); setp(vw::ksingers, 3); setp(vw::kdetail, float(detail));
        for (int k = 0; k < 8; k++) block(256, {E::noteOn(0, 45 + 3 * k, 100)});
        const double v = time(detail == 0 ? "8 notes x 4 singers, Eco" : detail == 1 ? "8 notes x 4 singers, Normal" : "8 notes x 4 singers, Full");
        if (detail == 1) check(v <= 6.0, "8 notes by 4 singers within 6 %");
    }
}

int main(int argc, char** argv) {
    std::vector<std::string> want;
    for (int i = 1; i < argc; i++) want.push_back(argv[i]);
    auto on = [&](const char* n) { return want.empty() || std::find(want.begin(), want.end(), n) != want.end(); };
    plugin = new Vowelz();
    for (auto& [n, f] : std::vector<std::pair<const char*, void (*)()>>{{"formants", formantTest}, {"tuning", tuning}, {"jitter", jitterTest}, {"alias", aliasTest},
            {"fm", fmKeeps}, {"spread", spread}, {"morph", morphTest}, {"onsets", onsets}, {"parts", parts}, {"bank", bank}, {"demos", demos}, {"stress", stress}, {"speed", speed}})
        if (on(n)) f();
    std::printf(failures ? "probe: %d FAILED\n" : "probe: all checks passed\n", failures);
    return failures ? 1 : 0;
}
