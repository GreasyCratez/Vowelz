// Vowelz voices: notes, singers, the two sources of each singer, the mouth they share, the grain memory.
// SPDX-License-Identifier: MIT
//
//   note -> 1..8 singers (a budget shared by all notes)
//   singer -> source A + source B (own pitch and phase): throat pulse, pulse trio, swarm, FM pair, pluck -> ONE mouth (nasal pair
//             + five formants; where the formants sit is a blend of what A and B ask for, so Morph moves the mouth)
//             grain, vowel wave and mouth percussion sources go past the mouth
//   note -> a silent "memory" voice with its own mouth, written to a ring: what the grain voices play
//
// Control values are worked out once a tick (32 samples); formant coefficients move linearly inside it. Nothing allocates after
// the constructor.
#pragma once
#include "gc_memory.h"
#include "vw_dsp.h"

namespace vw {

constexpr int TICK = 64, kNotes = 10, kSingers = 8, kGrains = 6, kRing = 1 << 17, kRingMask = kRing - 1, kMarks = 1024;

enum Kind { kPulse, kChoirK, kSwarmK, kGrainK, kFmK, kWaveK, kPluckK, kBeatK };
struct VoiceDef {
    Kind kind; float effort, breath, noise, bw, f1, f2, nasal, ring, vib, sub, jit; int var; bool fry;
    float trim;                                   // fixed gain so the 24 voices are about as loud as each other
};
// order = the Voice lists in tools/panel.py
constexpr VoiceDef kVoices[24] = {
    //  kind     effort breath noise  bw    f1     f2    nasal ring  vib   sub  jit  var  fry, trim (level match, measured with choice_level)
    {kPulse,   0.00f, 0.00f, 0.0f, 1.0f, 1.00f, 1.00f, 0.00f, 0.0f, 1.0f, 0.0f, 1.0f, 0, false, 1.122f},   // Sung
    {kPulse,  -0.28f, 0.14f, 0.0f, 1.2f, 0.95f, 0.98f, 0.00f, 0.0f, 0.8f, 0.0f, 1.0f, 0, false, 1.349f},   // Sung Soft
    {kPulse,   0.22f, 0.00f, 0.0f, 0.9f, 1.10f, 1.07f, 0.00f, 0.5f, 1.0f, 0.0f, 1.0f, 0, false, 0.912f},   // Sung Bright
    {kPulse,   0.14f, 0.00f, 0.0f, 1.0f, 0.92f, 0.96f, 0.00f, 0.9f, 1.5f, 0.0f, 0.8f, 0, false, 0.891f},   // Opera
    {kPulse,   0.36f, 0.00f, 0.0f, 1.0f, 1.18f, 1.02f, 0.00f, 0.3f, 1.0f, 0.0f, 1.2f, 0, false, 0.724f},   // Belt
    {kPulse,  -0.34f, 0.55f, 0.0f, 1.4f, 0.98f, 1.00f, 0.00f, 0.0f, 0.7f, 0.0f, 1.3f, 0, false, 1.259f},   // Breathy
    {kChoirK,  -0.08f, 0.10f, 0.0f, 1.15f, 1.00f, 1.00f, 0.00f, 0.1f, 1.1f, 0.0f, 1.0f, 0, false, 1.096f},  // Choir
    {kPulse,   0.00f, 1.00f, 1.0f, 2.2f, 1.14f, 1.02f, 0.00f, 0.0f, 0.0f, 0.0f, 1.0f, 0, false, 1.496f},   // Whisper
    {kPulse,  -0.20f, 0.04f, 0.0f, 1.0f, 0.55f, 0.85f, 1.00f, 0.0f, 0.7f, 0.0f, 1.0f, 0, false, 0.616f},   // Hum
    {kPulse,   0.05f, 0.03f, 0.0f, 1.0f, 1.00f, 1.00f, 0.75f, 0.0f, 0.9f, 0.0f, 1.0f, 0, false, 1.148f},   // Nasal
    {kPulse,   0.32f, 0.03f, 0.0f, 0.7f, 0.92f, 0.95f, 0.00f, 0.5f, 0.5f, 0.5f, 1.5f, 0, false, 0.732f},   // Throat Low
    {kPulse,   0.28f, 0.00f, 0.0f, 0.8f, 0.90f, 1.00f, 0.00f, 0.0f, 0.3f, 0.0f, 0.6f, 1, false, 0.653f},   // Overtone
    {kPulse,   0.10f, 0.06f, 0.0f, 1.1f, 1.00f, 1.00f, 0.00f, 0.0f, 0.2f, 0.0f, 5.0f, 0, true, 0.422f},    // Fry
    {kGrainK,  0.00f, 0.05f, 0.0f, 1.0f, 1.00f, 1.00f, 0.00f, 0.0f, 1.0f, 0.0f, 1.0f, 0, false, 1.000f},   // Grain Cloud
    {kGrainK,  0.00f, 0.05f, 0.0f, 1.0f, 1.00f, 1.00f, 0.00f, 0.0f, 1.0f, 0.0f, 1.0f, 1, false, 0.933f},   // Grain Freeze
    {kGrainK,  0.00f, 0.05f, 0.0f, 1.0f, 1.00f, 1.00f, 0.00f, 0.0f, 1.0f, 0.0f, 1.0f, 2, false, 1.000f},   // Grain Pulse
    {kFmK,     0.00f, 0.03f, 0.0f, 1.0f, 1.00f, 1.00f, 0.00f, 0.2f, 0.8f, 0.0f, 0.6f, 0, false, 1.122f},   // FM Voice
    {kFmK,     0.25f, 0.10f, 0.0f, 1.0f, 1.00f, 1.00f, 0.00f, 0.3f, 0.6f, 0.0f, 2.5f, 1, false, 0.841f},   // FM Growl
    {kFmK,    -0.10f, 0.00f, 0.0f, 0.7f, 1.00f, 1.00f, 0.00f, 0.0f, 0.3f, 0.0f, 0.3f, 2, false, 1.334f},   // FM Bell
    {kWaveK,   0.00f, 0.00f, 0.0f, 1.0f, 1.00f, 1.00f, 0.00f, 0.0f, 1.0f, 0.0f, 1.0f, 0, false, 1.000f},   // Vowel Wave
    {kWaveK,   0.00f, 0.00f, 0.0f, 1.0f, 1.00f, 1.00f, 0.00f, 0.0f, 0.6f, 0.0f, 1.0f, 1, false, 1.000f},   // Wave Scan
    {kPluckK,  0.20f, 0.03f, 0.0f, 1.3f, 1.00f, 1.00f, 0.00f, 0.0f, 0.4f, 0.0f, 1.0f, 0, false, 1.334f},   // Pluck
    {kBeatK,   0.20f, 0.05f, 0.0f, 1.2f, 1.00f, 1.00f, 0.00f, 0.0f, 0.0f, 0.0f, 1.0f, 0, false, 1.640f},   // Beatbox
    {kSwarmK,  -0.12f, 0.08f, 0.0f, 1.2f, 1.04f, 1.04f, 0.00f, 0.0f, 0.7f, 0.0f, 2.0f, 0, false, 1.259f},  // Swarm
};
inline bool remembers(const VoiceDef& d) { return d.kind == kGrainK; }

struct Layer { int voice = 0, onset = 0; float semis = 0, level = 1, size = 0, effort = 0, breath = 0, ring = 0.3f; };

// everything the knobs say, worked out once a block
struct Ctl {
    float sr = 44100, morph = 0.2f, vowel = 0.62f, size = 0.46f, effort = 0.5f, breath = 0.2f, vib = 0.45f, cascade = 0, detune = 0.24f, motion = 0;
    float human = 0.55f, stereo = 0.65f, scoop = 0.45f, vibRate = 5.4f, vibWait = 0.38f, velSens = 0.55f, growl = 0, split = 0, air = 0.35f;
    float atk = 0.07f, dec = 0.6f, sus = 0.9f, rel = 0.42f, penv = 0, ptime = 0.12f, nasal = 0, glide = 0, bend = 0, pressAmt = 0.7f;
    float gsize = 0.09f, gscatter = 0.35f, gpos = 0.25f, gdens = 0.55f, grev = 0, gspread = 0.6f; int gpitch = 0; bool gfreeze = false;
    float fmratio = 1, fmindex = 0.35f, fmenv = 0.3f, fmfb = 0, scan = 0.3f, scanRate = 0.25f, pluck = 0.28f; int overtone = 8;
    int singers = 3, harmony = 0, scale = 0, key = 0, cmode = 0, budget = 24, mode = 0, wheelDest = 1;
    float hlevel = 0.75f, bpm = 120;
    float wheel = 0, press = 0;
    float lfoVowel = 0, lfoPitch = 0, lfoMorph = 0, lfoLevel = 0, lfoEffort = 0, lfoPan = 0;
    Layer a, b;
};

struct Grain { float pos = 0, rate = 1, gl = 0, gr = 0; int len = 0, age = 0; bool on = false; };

// one source's running state
struct Src {
    float ph[4] = {0, 0.31f, 0.57f, 0.79f}, mph = 0, lp = 0, last = 0;
    float amp = 1, mul = 1;
    int cyc = 0;
};

struct Singer {
    Tract tract;
    bool nose = false;
    Src src[2];
    Grain grains[2][kGrains];
    float grainWait[2] = {0, 0}, grainLv[2] = {0, 0}, lastAmp = -1;
    Rng rng;
    // who this singer is
    float tractMul = 1, f1Off = 1, f2Off = 1, f3Off = 1, vibRateMul = 1, vibDepthMul = 1, vibWaitMul = 1, scoopCents = -60, detCents = 0, panBase = 0, interval = 0, gain = 1;
    float choirDet[3] = {-9, 0, 8};
    // running
    float delay = 0, age = 0, env = 0, vibPh = 0, drift = 0, wander1 = 0, wander2 = 0, normG = 0, normT = 0, airLp = 0, hpY = 0;
    int stage = 0, normWait = 0;
    bool fresh = true;
};

struct Note {
    int key = -1, channel = 0;
    float vel = 0.8f, pitch = 60, target = 60, age = 0, relAge = 0;
    bool held = false, pedal = false, active = false;
    int nsing = 0;
    uint32_t stamp = 0;
    Singer singers[kSingers];
    // the memory
    gc::Twin<float> ring;                   // two copies: a preset pick swaps them, it wipes nothing
    int marks[kMarks] = {0};
    int write = 0, filled = 0, nmarks = 0, frozenAt = -1;
    Tract memTract; Src mem; Rng memRng; float memNorm = 0, memNormT = 0, memVib = 0;
};

inline float scaleSemis(int scale, int key, int note, int degrees) {      // the semitones up or down to the note `degrees` steps along the scale
    static constexpr int steps[8][12] = {{0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 9, 10}, {0, 2, 4, 5, 7, 9, 10}, {0, 2, 4, 7, 9},
                                         {0, 3, 5, 7, 10}, {0, 2, 3, 5, 7, 8, 11}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};
    static constexpr int len[8] = {7, 7, 7, 7, 5, 5, 7, 12};
    scale = std::max(0, std::min(7, scale));
    const int n = len[scale];
    const int rel = note - key;
    int oct = rel >= 0 ? rel / 12 : -((-rel + 11) / 12);
    const int pc = rel - oct * 12;
    int deg = 0;
    for (int i = 0; i < n; i++) if (steps[scale][i] <= pc) deg = i;
    int d = deg + degrees;
    int o2 = d >= 0 ? d / n : -((-d + n - 1) / n);
    d -= o2 * n;
    return float((oct + o2) * 12 + steps[scale][d] - (oct * 12 + steps[scale][deg]));
}

class Choir {
public:
    Ctl ctl;
    Note notes[kNotes];
    int sounding = 0, singing = 0;
    float levelNow = 0;                     // for the picture
    float lastNote = 60;
    const Pulses* pulses = nullptr;
    const Waves* waves = nullptr;

    Choir() {
        for (auto& n : notes) n.ring.assign(size_t(kRing), 0.0f);
    }
    void reset(float sr) {
        ctl.sr = sr;
        for (auto& n : notes) kill(n);
        pedalDown = 0; stamp = 0; sounding = singing = 0; levelNow = 0; wheelSmooth = 0; fresh = true;
        for (auto& n : notes) n.ring.clear();
    }
    void kill(Note& n) {
        n.key = -1; n.active = n.held = n.pedal = false; n.nsing = 0; n.write = n.filled = n.nmarks = 0; n.frozenAt = -1;
        for (auto& s : n.singers) s = Singer{};
        n.memTract.clear(); n.mem = Src{}; n.memNorm = 0;
    }
    void setPedal(int ch, bool down) {
        if (down) { pedalDown |= 1u << ch; return; }
        pedalDown &= ~(1u << ch);
        for (auto& n : notes) if (n.active && n.channel == ch && n.pedal) { n.pedal = false; if (!n.held) release(n); }
    }
    void allOff(int ch, bool hard) {
        for (auto& n : notes) if (n.active && n.channel == ch) { n.held = n.pedal = false; if (hard) kill(n); else release(n); }
        monoCount = 0;
    }
    void noteOn(int ch, int key, float vel) {
        lastNote = float(key);
        if (ctl.mode != 0) {                                 // Mono and Legato: one note, a little stack of held keys
            removeMono(key);
            if (monoCount < 16) mono[monoCount++] = key;
            for (auto& n : notes)
                if (n.active && n.held) {
                    n.key = key; n.target = float(key);
                    if (ctl.mode == 1) retrigger(n, vel);
                    return;
                }
        }
        start(ch, key, vel);
    }
    void noteOff(int ch, int key) {
        if (ctl.mode != 0) {
            removeMono(key);
            for (auto& n : notes)
                if (n.active && n.held && n.key == key) {
                    if (monoCount > 0) { n.key = mono[monoCount - 1]; n.target = float(n.key); return; }
                }
        }
        for (auto& n : notes)
            if (n.active && n.held && n.key == key && n.channel == ch) {
                n.held = false;
                if (pedalDown >> ch & 1) n.pedal = true; else release(n);
            }
    }

    // n <= TICK samples added into l / r (cleared here)
    void render(float* l, float* r, int n) {
        for (auto& x : notes) x.ring.tend(n);
        std::memset(l, 0, sizeof(float) * size_t(n));
        std::memset(r, 0, sizeof(float) * size_t(n));
        const float dt = float(n) / ctl.sr;
        wheelSmooth += (ctl.wheel - wheelSmooth) * std::min(1.0f, dt * 30.0f);
        const float sm = fresh ? 1.0f : std::min(1.0f, dt * 45.0f);
        fresh = false;
        morphNow += (sat(ctl.morph + ctl.lfoMorph) - morphNow) * sm;
        lvA += (ctl.a.level - lvA) * sm; lvB += (ctl.b.level - lvB) * sm;
        sounding = 0; singing = 0;
        float lv = 0;
        for (auto& note : notes) {
            if (!note.active) continue;
            const float g = ctl.glide > 0.0005f ? std::min(1.0f, dt * 4.0f / ctl.glide) : 1.0f;
            note.pitch += (note.target - note.pitch) * g;
            note.age += dt;
            if (!note.held && !note.pedal) note.relAge += dt;
            const bool mem = remembers(kVoices[ctl.a.voice]) || remembers(kVoices[ctl.b.voice]);
            if (mem) remember(note, n, dt);
            bool alive = false;
            for (int k = 0; k < note.nsing; k++) {
                Singer& s = note.singers[k];
                if (s.stage == 3) continue;
                alive = true;
                if (s.delay > 0) {
                    s.delay -= dt;
                    if (!note.held && !note.pedal) s.stage = 3;                  // never came in
                    continue;
                }
                singing++;
                lv = std::max(lv, s.env * note.vel);
                sing(note, s, l, r, n, dt);
            }
            if (!alive) kill(note); else sounding++;
        }
        levelNow = lv;
    }

private:
    uint32_t pedalDown = 0, stamp = 0;
    int mono[16] = {0}, monoCount = 0;
    float wheelSmooth = 0, morphNow = 0.2f, lvA = 1, lvB = 1;
    bool fresh = true;

    void removeMono(int key) {
        int j = 0;
        for (int i = 0; i < monoCount; i++) if (mono[i] != key) mono[j++] = mono[i];
        monoCount = j;
    }
    void release(Note& n) { for (int k = 0; k < n.nsing; k++) if (n.singers[k].stage < 2) n.singers[k].stage = 2; n.relAge = 0; }
    void retrigger(Note& n, float vel) {
        n.vel = vel; n.age = 0;
        for (int k = 0; k < n.nsing; k++) { Singer& s = n.singers[k]; if (s.stage != 3) { s.stage = 0; s.age = 0; } }
    }
    static int wantedFor(int harmony) { static constexpr int w[8] = {1, 2, 2, 2, 2, 3, 4, 4}; return w[std::max(0, std::min(7, harmony))]; }

    void start(int ch, int key, float vel) {
        Note* pick = nullptr;
        for (auto& n : notes) if (!n.active) { pick = &n; break; }
        if (!pick) {                                          // the oldest released, else the oldest
            for (auto& n : notes) if (!n.held && !n.pedal && (!pick || n.stamp < pick->stamp)) pick = &n;
            if (!pick) for (auto& n : notes) if (!pick || n.stamp < pick->stamp) pick = &n;
        }
        // released notes give their singers back first
        int used = 0;
        for (auto& n : notes) if (n.active && &n != pick) used += n.nsing;
        for (auto& n : notes) if (used >= ctl.budget && n.active && !n.held && !n.pedal && &n != pick) { used -= n.nsing; kill(n); }
        kill(*pick);
        Note& n = *pick;
        n.active = n.held = true; n.key = key; n.channel = ch; n.vel = vel; n.target = float(key);
        n.pitch = ctl.glide > 0.0005f && haveLast ? prevPitch : float(key);
        prevPitch = float(key); haveLast = true;
        n.age = n.relAge = 0; n.stamp = ++stamp;
        int want = std::max(ctl.singers, wantedFor(ctl.harmony));
        const VoiceDef& va = kVoices[ctl.a.voice], & vb = kVoices[ctl.b.voice];
        if (va.kind == kBeatK && vb.kind == kBeatK) want = 1;
        const bool heavy = (va.kind == kSwarmK || va.kind == kChoirK) && (vb.kind == kSwarmK || vb.kind == kChoirK || ctl.morph < 0.999f);
        const bool grainy = va.kind == kGrainK || vb.kind == kGrainK;
        const int room = (ctl.budget - used) * (heavy || grainy ? 3 : 4) / 4;          // those cost more: fewer of them
        n.nsing = std::max(1, std::min(std::min(want, kSingers), room));
        const float grid = ctl.cmode == 0 ? 0.0f : (60.0f / ctl.bpm) * (ctl.cmode == 1 ? 0.25f : ctl.cmode == 2 ? 0.5f : 1.0f);
        const float human = ctl.human;
        for (int k = 0; k < n.nsing; k++) {
            Singer& s = n.singers[k];
            s.rng.seed(uint32_t(key * 131 + k * 977 + stamp * 7919));
            auto rnd = [&] { return s.rng.bi(); };
            // singers stand in mirrored left/right pairs, outermost first; every other pair swaps sides, so the harmony
            // parts (the odd singers) do not all end up on one side
            const float mag = n.nsing == 1 ? 0.0f : 1.0f - float(2 * (k / 2)) / float(n.nsing - 1);
            const float side = ((k ^ (k / 2)) & 1) ? mag : -mag;
            s.tractMul = 1.0f + human * 0.07f * rnd();
            s.f1Off = 1.0f + human * 0.06f * rnd(); s.f2Off = 1.0f + human * 0.05f * rnd(); s.f3Off = 1.0f + human * 0.04f * rnd();
            s.vibRateMul = 1.0f + human * 0.2f * rnd(); s.vibDepthMul = 1.0f + human * 0.45f * rnd(); s.vibWaitMul = 1.0f + human * 0.6f * rnd();
            s.scoopCents = -(25.0f + 110.0f * s.rng.uni()) * ctl.scoop;
            s.detCents = ctl.detune * (k == 0 ? 0.25f : 1.0f) * ((k & 1 ? 1.0f : -1.0f) * (6.0f + 16.0f * s.rng.uni()));
            s.panBase = side * ctl.stereo + 0.12f * rnd() * ctl.stereo;
            for (int c = 0; c < 3; c++) s.choirDet[c] = float(c - 1) * (7.0f + 5.0f * s.rng.uni()) + 2.0f * rnd();
            for (int q = 0; q < 2; q++) for (int c = 0; c < 4; c++) s.src[q].ph[c] = s.rng.uni();
            s.vibPh = s.rng.uni();
            float wait = 0;
            if (ctl.cascade > 0.001f && k > 0) {
                if (ctl.cmode == 0) wait = ctl.cascade * (float(k) / float(n.nsing - 1)) * (0.75f + 0.5f * s.rng.uni());
                else wait = float(k) * grid * float(1 + int(ctl.cascade * 2.99f)) * (ctl.cascade < 0.04f ? 0.0f : 1.0f);
            }
            s.delay = wait + (k > 0 ? human * 0.035f * s.rng.uni() : 0.0f);
            // harmony: which step of the scale this singer takes
            int deg = 0; float extra = 0;
            switch (ctl.harmony) {
                case 1: extra = k & 1 ? 12.0f : 0.0f; break;
                case 2: extra = k & 1 ? -12.0f : 0.0f; break;
                case 3: extra = k & 1 ? 7.0f : 0.0f; break;
                case 4: deg = k & 1 ? 2 : 0; break;
                case 5: deg = 2 * (k % 3); break;
                case 6: { static constexpr int o[4] = {0, 4, 7, 9}; deg = o[k % 4]; } break;
                case 7: { static constexpr int c[4] = {0, 1, -1, 2}; deg = c[k % 4]; } break;
                default: break;
            }
            s.interval = extra + (deg ? scaleSemis(ctl.scale, ctl.key, key, deg) : 0.0f);
            s.gain = (s.interval != 0 ? 0.35f + 0.85f * ctl.hlevel : 1.0f) / std::sqrt(float(n.nsing));
        }
        // centre the note by level: harmony singers are quieter or louder than the rest, and the random placing never cancels
        float sum = 0, power = 0;
        for (int k = 0; k < n.nsing; k++) { const float g2 = n.singers[k].gain * n.singers[k].gain; sum += n.singers[k].panBase * g2; power += g2; }
        for (int k = 0; k < n.nsing; k++) n.singers[k].panBase -= sum / std::max(power, 1e-6f);
        n.memRng.seed(uint32_t(key + stamp * 31));
    }
    float prevPitch = 60;
    bool haveLast = false;

    // ---- the pulse: n samples of one throat added into out ----------------------------------------------------------------
    struct Throat {
        const float* t0; const float* t1; float w;
        inline float at(float ph) const {
            const float x = ph * float(kTab); const int i = int(x); const float f = x - float(i);
            const float a = t0[i] + (t0[i + 1] - t0[i]) * f, b = t1[i] + (t1[i + 1] - t1[i]) * f;
            return a + (b - a) * w;
        }
    };
    Throat throat(float rd, bool fry, float maxH) const {
        const int l = Pulses::level(maxH);
        if (fry) { const float* t = pulses->table(kFryShape, l); return {t, t, 0.0f}; }
        rd = clampf(rd, kRd[0], kRd[kShapes - 2]);
        int i = 0; while (i < kShapes - 3 && kRd[i + 1] < rd) i++;
        return {pulses->table(i, l), pulses->table(i + 1, l), sat((rd - kRd[i]) / (kRd[i + 1] - kRd[i]))};
    }
    static float rdFor(float effort) { return 2.55f * std::pow(0.135f, sat(effort)); }          // 2.55 breathy .. 0.35 pressed

    void newCycle(Src& c, Singer& s, float jit, float growl, float sub) {
        const float h = ctl.human * jit;
        c.mul = 1.0f + 0.017f * h * s.rng.bi();
        c.amp = 1.0f + 0.1f * h * s.rng.bi();
        c.cyc++;
        if (c.cyc & 1) { c.amp *= 1.0f - 0.55f * sub - 0.65f * growl; c.mul *= 1.0f - 0.025f * growl; }
        if (growl > 0) c.mul *= 1.0f + 0.04f * growl * s.rng.bi();
    }

    // One source of one singer. inc is cycles a sample at this tick's pitch. exc goes into the mouth, dl / dr past it.
    void source(Note& note, Singer& s, int q, const Layer& lay, const VoiceDef& d, float hz, float effort, float breath, float voicing, float weight,
                float* exc, float* dl, float* dr, int n, float dt) {
        if (weight < 0.001f && !(d.kind == kGrainK && s.grainLv[q] > 1e-4f)) return;
        Src& c = s.src[q];
        const float sr = ctl.sr;
        const float inc = std::min(0.45f, hz / sr);
        const float maxH = 0.47f * sr / std::max(20.0f, hz);
        const float level = weight * (q ? lvB : lvA) * d.trim;
        (void)lay;
        const float noiseAmt = d.noise > 0.5f ? 1.0f : breath * breath * 1.1f + breath * 0.15f;
        const float tone = (1.0f - d.noise) * voicing * level;
        const float nAmp = noiseAmt * level * (d.noise > 0.5f ? 4.2f : 0.75f);
        const float growl = ctl.growl, split = ctl.split;
        switch (d.kind) {
        case kPulse: case kChoirK: case kSwarmK: case kFmK: case kPluckK: {
            const int count = d.kind == kChoirK || d.kind == kSwarmK ? 3 : 1;
            float fmI = 0, ratio = 1;
            if (d.kind == kFmK) {
                ratio = d.var == 1 ? ctl.fmratio * 0.5f : d.var == 2 ? ctl.fmratio * 3.5f : ctl.fmratio;
                float env = 1.0f;
                if (d.var == 2) env = 0.15f + 0.85f * fastExp(-s.age / 0.7f);
                else if (ctl.fmenv > 0) env = 1.0f - ctl.fmenv * (1.0f - fastExp(-s.age / 0.5f));     // fades down
                else env = 1.0f + ctl.fmenv * fastExp(-s.age / 0.8f);                                  // grows
                fmI = ctl.fmindex * ctl.fmindex * (d.var == 2 ? 2.6f : 2.2f) * env;
                if (d.var == 1) fmI += 0.25f * ctl.fmindex;
            }
            float pe = 1.0f;
            if (d.kind == kPluckK) pe = fastExp(-s.age / std::max(0.02f, ctl.pluck * 0.6f));
            const Throat th = throat(rdFor(effort), d.fry, maxH / (1.0f + fmI * ratio));
            float incs[4];
            for (int v = 0; v < count; v++) {
                float cents = d.kind == kChoirK ? s.choirDet[v] : d.kind == kSwarmK ? float(v - 1) * 30.0f + s.choirDet[v % 3] : 0.0f;
                incs[v] = inc * (cents == 0 ? 1.0f : semiMul(cents * 0.01f));
            }
            const float norm = count == 1 ? 1.0f : 0.62f;
            const float a = tone * norm * pe * (d.kind == kPluckK ? 1.6f : 1.0f);
            float nz = nAmp * (d.kind == kPluckK ? pe : 1.0f);
            const float splitInc = inc * 1.5f;
            const SineTab& sn = sineTab();
            if (count == 1 && fmI == 0 && split <= 0) {                  // the plain singer, with its state in registers
                float ph = c.ph[0], step = incs[0] * c.mul, gain = c.amp * a, lp = c.lp;
                uint32_t r = s.rng.s;
                const bool noisy = nz > 0.0001f, flat = d.noise > 0.5f;
                for (int i = 0; i < n; i++) {
                    ph += step;
                    if (ph >= 1.0f) { ph -= 1.0f; s.rng.s = r; newCycle(c, s, d.jit, growl, d.sub); r = s.rng.s; step = incs[0] * c.mul; gain = c.amp * a; }
                    float y = th.at(ph) * gain;
                    if (noisy) {
                        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                        const float w = float(int32_t(r >> 8)) * (2.0f / 16777216.0f) - 1.0f;
                        lp += 0.2f * (w - lp);
                        y += (w - lp) * (flat ? nz : (0.25f + std::max(0.0f, 10.0f * ph * (0.72f - ph))) * nz);
                    }
                    exc[i] += y;
                }
                c.ph[0] = ph; c.lp = lp; s.rng.s = r;
                break;
            }
            if (count == 1 && split <= 0) {                              // the FM pair, state in registers
                float ph = c.ph[0], mph = c.mph, last = c.last, step = incs[0] * c.mul, gain = c.amp * a, lp = c.lp;
                uint32_t r = s.rng.s;
                const float depth = fmI * (1.0f / kTau), fbk = ctl.fmfb * 0.8f * (1.0f / kTau);
                for (int i = 0; i < n; i++) {
                    ph += step;
                    if (ph >= 1.0f) { ph -= 1.0f; s.rng.s = r; newCycle(c, s, d.jit, growl, d.sub); r = s.rng.s; step = incs[0] * c.mul; gain = c.amp * a; }
                    mph += step * ratio; if (mph >= 1.0f) mph -= float(int(mph));
                    const float x = mph * 1024.0f; const int k = int(x);
                    float p2 = ph + depth * (sn.t[k] + (sn.t[k + 1] - sn.t[k]) * (x - float(k))) + fbk * last + 8.0f;
                    p2 -= float(int(p2));
                    const float o = th.at(p2);
                    last = o * 0.3f;
                    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                    const float w = float(int32_t(r >> 8)) * (2.0f / 16777216.0f) - 1.0f;
                    lp += 0.2f * (w - lp);
                    exc[i] += o * gain + (w - lp) * (0.25f + std::max(0.0f, 10.0f * ph * (0.72f - ph))) * nz;
                }
                c.ph[0] = ph; c.mph = mph; c.last = last; c.lp = lp; s.rng.s = r;
                break;
            }
            if (count > 1 && split <= 0) {                               // trio and swarm, state in registers
                float ph[4], step[4];
                for (int v = 0; v < count; v++) { ph[v] = c.ph[v]; step[v] = incs[v] * c.mul; }
                float gain = c.amp * a, lp = c.lp;
                uint32_t r = s.rng.s;
                for (int i = 0; i < n; i++) {
                    float y = 0;
                    for (int v = 0; v < count; v++) {
                        ph[v] += step[v];
                        if (ph[v] >= 1.0f) { ph[v] -= 1.0f; if (v == 0) { s.rng.s = r; newCycle(c, s, d.jit, growl, d.sub); r = s.rng.s; for (int k = 0; k < count; k++) step[k] = incs[k] * c.mul; gain = c.amp * a; } }
                        y += th.at(ph[v]);
                    }
                    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
                    const float w = float(int32_t(r >> 8)) * (2.0f / 16777216.0f) - 1.0f;
                    lp += 0.2f * (w - lp);
                    exc[i] += y * gain + (w - lp) * (0.25f + std::max(0.0f, 10.0f * ph[0] * (0.72f - ph[0]))) * nz;
                }
                for (int v = 0; v < count; v++) c.ph[v] = ph[v];
                c.lp = lp; s.rng.s = r;
                break;
            }
            for (int i = 0; i < n; i++) {
                float y = 0;
                for (int v = 0; v < count; v++) {
                    float& ph = c.ph[v];
                    ph += incs[v] * c.mul;
                    if (ph >= 1.0f) { ph -= 1.0f; if (v == 0) newCycle(c, s, d.jit, growl, d.sub); }
                    if (fmI > 0) {
                        c.mph += incs[v] * ratio; if (c.mph >= 1.0f) c.mph -= float(int(c.mph));
                        float p2 = ph + (fmI * sn(c.mph) + ctl.fmfb * 0.8f * c.last) * (1.0f / kTau);
                        p2 -= float(int(p2)); if (p2 < 0) p2 += 1.0f;
                        const float o = th.at(p2);
                        c.last = o * 0.3f;
                        y += o;
                    } else y += th.at(ph);
                }
                y *= c.amp * a;
                if (split > 0) { c.ph[3] += splitInc; if (c.ph[3] >= 1.0f) c.ph[3] -= 1.0f; y *= 1.0f + split * 0.95f * sn(c.ph[3]); }
                if (nz > 0.0001f) {
                    const float w = s.rng.bi();
                    c.lp += 0.2f * (w - c.lp);
                    const float ph = c.ph[0];
                    const float gate = d.noise > 0.5f ? 1.0f : 0.25f + (ph < 0.72f ? 10.0f * ph * (0.72f - ph) : 0.0f);
                    y += (w - c.lp) * gate * nz;
                }
                exc[i] += y;
            }
            break;
        }
        case kWaveK: {
            float pos = ctl.vowel;
            if (d.var == 0) pos = sat(ctl.vowel + ctl.scan * 0.45f * sineTab()(note.age * ctl.scanRate + s.vibPh * 0.2f));
            else { const float t = note.age * ctl.scanRate * 0.5f + s.vibPh * 0.15f; const float tri = std::fabs(2.0f * (t - std::floor(t + 0.5f))); pos = sat(lerp(ctl.vowel, tri, ctl.scan)); }
            const float x = pos * float(kWaveVowels - 1); const int v0 = std::min(kWaveVowels - 2, int(x)); const float t = x - float(v0);
            const int l = Waves::level(maxH);
            const float* w0 = waves->table(v0, l), *w1 = waves->table(v0 + 1, l);
            const float pan = clampf(s.panBase, -1.0f, 1.0f), gl = level * voicing * std::sqrt(0.5f * (1 - pan)), gr = level * voicing * std::sqrt(0.5f * (1 + pan));
            const float incD = inc * semiMul(s.choirDet[0] * 0.02f * ctl.detune);
            for (int i = 0; i < n; i++) {
                c.ph[0] += inc * c.mul; if (c.ph[0] >= 1) { c.ph[0] -= 1; newCycle(c, s, d.jit, growl, 0); }
                c.ph[1] += incD; if (c.ph[1] >= 1) c.ph[1] -= 1;
                auto rd = [&](float ph) { const float px = ph * kWaveTab; const int k = int(px); const float f = px - float(k);
                    const float a0 = w0[k] + (w0[k + 1] - w0[k]) * f, a1 = w1[k] + (w1[k + 1] - w1[k]) * f; return a0 + (a1 - a0) * t; };
                float y = (rd(c.ph[0]) + 0.6f * rd(c.ph[1])) * c.amp * 0.19f;
                if (split > 0) { c.ph[3] += inc * 1.5f; if (c.ph[3] >= 1) c.ph[3] -= 1; y *= 1.0f + split * 0.95f * sineTab()(c.ph[3]); }
                if (breath > 0.01f) { const float w = s.rng.bi(); c.lp += 0.25f * (w - c.lp); y += (w - c.lp) * breath * breath * 0.6f; }
                dl[i] += y * gl; dr[i] += y * gr;
            }
            break;
        }
        case kBeatK: {
            if (note.key >= 60) {                             // high keys: sung "ba", a plucked syllable
                const float pe = fastExp(-s.age / std::max(0.02f, ctl.pluck * 0.35f));
                const Throat th = throat(rdFor(effort), false, maxH);
                for (int i = 0; i < n; i++) {
                    c.ph[0] += inc * c.mul; if (c.ph[0] >= 1) { c.ph[0] -= 1; newCycle(c, s, d.jit, growl, 0); }
                    exc[i] += th.at(c.ph[0]) * c.amp * tone * pe * 1.6f + (s.age < 0.015f ? s.rng.bi() * level : 0.0f);
                }
            } else beat(note, s, c, level * (0.4f + 0.6f * voicing), dl, dr, n, dt);
            break;
        }
        case kGrainK: grains(note, s, q, d, hz, level * voicing, dl, dr, n, dt); break;
        }
    }

    // mouth percussion: one noise or thump by the key's place in the octave
    void beat(Note& note, Singer& s, Src& c, float level, float* dl, float* dr, int n, float) {
        static constexpr float freq[12] = {0, 7500, 1900, 6000, 2600, 900, 0, 5200, 3300, 1300, 9000, 420};
        static constexpr float qv[12] = {0, 1.4f, 1.0f, 3.0f, 6.0f, 1.2f, 0, 2.0f, 5.0f, 4.0f, 0.8f, 7.0f};
        static constexpr float tau[12] = {0.16f, 0.035f, 0.14f, 0.07f, 0.018f, 0.06f, 0.22f, 0.22f, 0.02f, 0.11f, 0.3f, 0.09f};
        const int p = note.key % 12;
        const float sr = ctl.sr, t = s.age;
        const float env = fastExp(-t / tau[p]) * std::min(1.0f, t * 900.0f);
        const float g = level * env * 0.9f;
        if (p == 0 || p == 6) {                               // "boom" and a deeper "doom"
            const float f = (p == 0 ? 52.0f : 40.0f) * (1.0f + 3.2f * fastExp(-t / 0.028f)) * semiMul((ctl.size - 0.5f) * -8.0f);
            for (int i = 0; i < n; i++) {
                c.ph[0] += f / sr; if (c.ph[0] >= 1) c.ph[0] -= 1;
                const float v = sineTab()(c.ph[0]) * g * 1.5f + (t < 0.006f ? s.rng.bi() * level * 0.3f : 0.0f);
                dl[i] += v * 0.7f; dr[i] += v * 0.7f;
            }
            return;
        }
        const float f = std::min(sr * 0.2f, freq[p] * semiMul(float(note.key / 12 - 3) * 2.0f) * semiMul((ctl.size - 0.5f) * -6.0f));
        const float k = 2.0f * std::sin(kPi * f / sr), damp = 1.0f / qv[p];
        for (int i = 0; i < n; i++) {
            const float w = s.rng.bi();
            c.lp += k * c.last;                               // a state-variable band pass
            const float hp = w - c.lp - damp * c.last;
            c.last += k * hp;
            const float v = c.last * g * (p == 1 || p == 10 ? 1.6f : 1.1f) * std::sqrt(damp);
            dl[i] += v; dr[i] += v;
        }
    }

    // ---- the memory voice: a sung vowel nobody hears, written down for the grains -----------------------------------------
    void remember(Note& n, int frames, float dt) {
        const VoiceDef& da = kVoices[ctl.a.voice], & db = kVoices[ctl.b.voice];
        const VoiceDef& d = remembers(da) ? da : db;
        const Layer& lay = remembers(da) ? ctl.a : ctl.b;
        const bool freeze = ctl.gfreeze || (d.var == 1 && n.age > 0.7f);
        if (freeze && n.filled > int(ctl.sr * 0.35f)) { if (n.frozenAt < 0) n.frozenAt = n.write; return; }
        n.frozenAt = -1;
        n.memVib += dt * ctl.vibRate;
        const float cents = ctl.vib * ctl.vib * 45.0f * sineTab()(n.memVib) * sat((n.age - 0.3f) * 2.0f);
        const float hz = 440.0f * semiMul(n.pitch + lay.semis + ctl.bend + cents * 0.01f - 69.0f);
        const float effort = sat(effortNow() + lay.effort);
        float f[5];
        const float wander = 0.16f * sineTab()(n.age * 0.55f) + 0.07f * sineTab()(n.age * 1.37f);
        vowelFormants(sat(vowelNow() + wander * (0.4f + ctl.human)), sat(ctl.size + lay.size), f);
        tune(f, hz);
        const bool snap = n.filled == 0;
        static constexpr float bws[5] = {70, 90, 130, 170, 230};
        for (int k = 0; k < 5; k++) n.memTract.to(k, f[k], bws[k], ctl.sr, frames, snap);
        n.memTract.np.to(270, 100, ctl.sr, frames, snap); n.memTract.nz.to(270.0f + 200.0f * ctl.nasal, 100, ctl.sr, frames, snap);
        const float nt = norm(n.memTract, hz, ctl.sr, false);
        n.memNorm = snap ? nt : n.memNorm + (nt - n.memNorm) * 0.2f;
        const Throat th = throat(rdFor(effort), false, 0.47f * ctl.sr / hz);
        const float inc = std::min(0.45f, hz / ctl.sr), br = sat(ctl.breath + lay.breath + d.breath);
        Src& c = n.mem;
        for (int i = 0; i < frames; i++) {
            c.ph[0] += inc * c.mul;
            if (c.ph[0] >= 1.0f) {
                c.ph[0] -= 1.0f;
                c.mul = 1.0f + 0.004f * ctl.human * n.memRng.bi(); c.amp = 1.0f + 0.04f * ctl.human * n.memRng.bi();
                n.marks[n.nmarks++ & (kMarks - 1)] = n.write;
            }
            const float w = n.memRng.bi(); c.lp += 0.2f * (w - c.lp);
            float x = th.at(c.ph[0]) * c.amp + (w - c.lp) * br * br * 0.8f;
            if (ctl.nasal > 0.001f) x = n.memTract.np.run(n.memTract.nz.run(x));
            n.ring[size_t(n.write & kRingMask)] = n.memTract.run(x) * n.memNorm;
            n.write++;
        }
        n.filled = std::min(kRing - 64, n.filled + frames);
        n.memTract.flush();
    }

    void grains(Note& n, Singer& s, int q, const VoiceDef& d, float hz, float level, float* dl, float* dr, int frames, float) {
        const float sr = ctl.sr;
        const float period = sr / std::max(30.0f, hz);
        const int end = n.frozenAt >= 0 ? n.frozenAt : n.write;
        const bool pulse = d.var == 2;
        const float shift = semiMul(float(ctl.gpitch));
        float& wait = s.grainWait[q];
        const float len = pulse ? 2.0f * period : std::max(2.0f * period, ctl.gsize * sr);
        const float interval = pulse ? period * (1.0f + ctl.gscatter * 0.04f * s.rng.bi())
                                     : std::max(period, std::floor(len / (1.2f + ctl.gdens * 4.8f) / period + 0.5f) * period);
        const float overlap = std::max(1.0f, len / interval);
        const float amp = pulse ? 1.0f : 1.15f / std::sqrt(overlap * 0.5f + 0.5f);
        wait -= float(frames);
        while (wait <= 0.0f && n.nmarks > 2 && n.filled > int(2.2f * period)) {
            wait += interval;
            Grain* g = nullptr;
            for (auto& x : s.grains[q]) if (!x.on) { g = &x; break; }
            if (!g) break;
            const float glen = std::min(len, float(n.filled) * 0.6f / std::max(1.0f, shift));
            const float maxBack = float(n.filled) - glen * std::max(1.0f, shift) - 8.0f;
            float back = pulse ? 2.0f * period * std::max(1.0f, shift) : glen * std::max(1.0f, shift) + ctl.gpos * std::min(maxBack, sr * 1.8f);
            if (!pulse) back += ctl.gscatter * s.rng.uni() * std::min(sr * 0.9f, std::max(0.0f, maxBack));
            back = clampf(back, 4.0f, std::max(4.0f, maxBack));
            // start on the beat of the cords nearest to that point
            const int want = end - int(back);
            int mark = want;
            const int have = std::min(n.nmarks, kMarks);
            int lo = 0, hi = have - 1;
            while (lo < hi) { const int m = (lo + hi) / 2; if (n.marks[(n.nmarks - have + m) & (kMarks - 1)] < want) lo = m + 1; else hi = m; }
            mark = n.marks[(n.nmarks - have + lo) & (kMarks - 1)];
            if (mark > end - 2) mark = want;
            g->on = true; g->age = 0; g->len = int(std::min(len, float(n.filled) * 0.6f / std::max(1.0f, shift)));
            g->pos = float(mark & kRingMask);
            g->rate = shift * (pulse ? 1.0f : semiMul(ctl.gscatter * 0.12f * s.rng.bi()));
            if (!pulse && s.rng.uni() < ctl.grev) g->rate = -g->rate;             // backwards from the beat, into older sound
            const float pan = clampf(s.panBase + ctl.gspread * 0.9f * s.rng.bi() * (pulse ? 0.25f : 1.0f), -1.0f, 1.0f);
            g->gl = std::sqrt(0.5f * (1 - pan)) * amp; g->gr = std::sqrt(0.5f * (1 + pan)) * amp;
        }
        if (wait < 0) wait = 0;
        const float lv0 = s.grainLv[q], dlv = (level - lv0) / float(frames);      // the layer's level moves smoothly under the grains
        s.grainLv[q] = level;
        for (auto& g : s.grains[q]) {
            if (!g.on) continue;
            const float step = 1.0f / float(g.len);
            for (int i = 0; i < frames; i++) {
                if (g.age >= g.len) { g.on = false; break; }
                const int k = int(g.pos); const float f = g.pos - float(k);
                const float v = n.ring[size_t(k & kRingMask)] + (n.ring[size_t((k + 1) & kRingMask)] - n.ring[size_t(k & kRingMask)]) * f;
                const float t = float(g.age) * step, h = 4.0f * t * (1.0f - t);          // close to a raised cosine, and cheap
                const float o = v * h * h * (lv0 + dlv * float(i + 1));
                dl[i] += o * g.gl; dr[i] += o * g.gr;
                g.pos += g.rate;
                if (g.pos < 0) g.pos += float(kRing); else if (g.pos >= float(kRing)) g.pos -= float(kRing);
                g.age++;
            }
        }
    }

    // ---- one tick of one singer -------------------------------------------------------------------------------------------
    float vowelNow() const {
        float v = ctl.vowel + ctl.lfoVowel;
        if (ctl.wheelDest == 0) v = lerp(v, 1.0f, wheelSmooth);
        return sat(v);
    }
    float effortNow() const { return sat(ctl.effort + ctl.lfoEffort + ctl.press * ctl.pressAmt * 0.55f); }

    // above the first formant a singer opens the mouth so that the formant follows the note
    static void tune(float* f, float hz) {
        if (f[0] < hz * 1.02f) f[0] = hz * 1.02f;
        if (f[1] < f[0] + 180.0f) f[1] = f[0] + 180.0f;
        if (f[1] < hz * 1.9f && hz > 500.0f) f[1] = hz * 1.9f;
    }
    // the gain that makes the vowel as loud as any other: what the mouth does to the throat's harmonics
    float norm(const Tract& t, float hz, float sr, bool noise) const {
        float ca[5], cb[5], cg[5];
        for (int k = 0; k < 5; k++) t.ends(k, TICK, ca[k], cb[k], cg[k]);
        const int count = noise ? 24 : std::max(2, std::min(20, int(4200.0f / hz)));
        const float step = noise ? 190.0f : hz;
        float sum = 0;
        const float w0 = kTau * step / sr;
        const float cw = std::cos(w0), sw = std::sin(w0);
        float c = cw, sn = sw;
        for (int k = 1; k <= count; k++) {
            const float c2 = 2 * c * c - 1, s2 = 2 * sn * c;
            float h2 = 1;
            for (int j = 0; j < 5; j++) {
                const float re = 1 - ca[j] * c - cb[j] * c2, im = ca[j] * sn + cb[j] * s2;
                h2 *= cg[j] * cg[j] / (re * re + im * im + 1e-12f);
            }
            const float wt = noise ? 1.0f / 24.0f : 0.62f / (float(k) * float(k));
            sum += wt * h2;
            const float nc = c * cw - sn * sw; sn = sn * cw + c * sw; c = nc;
        }
        const float g = 0.2f / std::sqrt(sum + 1e-9f);
        return clampf(std::pow(g / 0.2f, 0.85f) * 0.2f, 0.002f, 4.0f);
    }

    void sing(Note& note, Singer& s, float* l, float* r, int n, float dt) {
        const float sr = ctl.sr;
        const VoiceDef& da = kVoices[ctl.a.voice], & db = kVoices[ctl.b.voice];
        const float m = sat(morphNow);
        const float ga = sineTab()(0.25f + m * 0.25f), gb = sineTab()(m * 0.25f);          // equal power
        const bool useB = m > 0.5f;
        const int onset = useB ? ctl.b.onset : ctl.a.onset;
        const VoiceDef& dd = useB ? db : da;
        const float age = s.age;
        s.age += dt;
        // ---- how the note starts: a closed mouth, a breath or a jolt, which opens into the vowel
        float con = 0, conF1 = 0, conF2 = 0, conF3 = 2500, conNasal = 0, voicing = 1, conBreath = 0, conEffort = 0, conLevel = 1, atk = ctl.atk;
        auto glide = [&](float hold, float go) { return age < hold ? 1.0f : age < hold + go ? 1.0f - (age - hold) / go : 0.0f; };
        const bool pluckish = dd.kind == kPluckK || (dd.kind == kBeatK && note.key >= 60);
        if (pluckish) { con = glide(0.012f, 0.09f); conF1 = 220; conF2 = note.key & 1 ? 1700.0f : 900.0f; atk = 0.003f; }
        else switch (onset) {
            case 0: atk = std::max(atk, 0.04f); break;
            case 1: voicing = sat((age - 0.05f) * 9.0f); conBreath = 0.75f * (1.0f - sat((age - 0.09f) * 6.0f)); atk = std::max(atk, 0.05f); break;
            case 2: atk = 0.006f; conEffort = 0.25f * fastExp(-age / 0.05f); break;
            case 3: con = glide(0.085f, 0.07f); conF1 = 250; conF2 = 1000; conF3 = 2200; conNasal = 1; conLevel = 1.0f - 0.4f * con; atk = std::min(atk, 0.02f); break;
            case 4: con = glide(0.085f, 0.07f); conF1 = 250; conF2 = 1700; conF3 = 2600; conNasal = 1; conLevel = 1.0f - 0.4f * con; atk = std::min(atk, 0.02f); break;
            case 5: con = glide(0.07f, 0.09f); conF1 = 360; conF2 = 1250; conF3 = 2800; conLevel = 1.0f - 0.3f * con; atk = std::min(atk, 0.015f); break;
            case 6: con = glide(0.012f, 0.055f); conF1 = 200; conF2 = 1750; conF3 = 2700; conBreath = 0.55f * (1.0f - sat(age / 0.022f)); atk = 0.004f; break;
            case 7: con = glide(0.07f, 0.06f); conF1 = 260; conF2 = 1100; conF3 = 2300; conBreath = 0.35f * con; conLevel = 1.0f - 0.25f * con; atk = std::min(atk, 0.02f); break;
            case 8: voicing = sat((age - 0.085f) * 22.0f); conBreath = 0.85f * (1.0f - sat((age - 0.09f) * 14.0f)); atk = std::min(atk, 0.025f); break;
            default: break;
        }
        atk = std::max(atk, 0.005f);
        // ---- the envelope (worked out at the tick's ends, drawn straight between)
        const float e0 = s.env;
        if (s.stage == 0) { s.env += dt / std::max(0.002f, atk); if (s.env >= 1.0f) { s.env = 1.0f; s.stage = 1; } }
        else if (s.stage == 1) s.env += (ctl.sus - s.env) * std::min(1.0f, dt * 4.0f / std::max(0.01f, ctl.dec));
        else {
            s.env *= fastExp(-dt * 6.0f / std::max(0.02f, ctl.rel));
            if (s.env < 0.0006f) { s.env = 0; s.stage = 3; }
        }
        if (s.stage == 1 && ctl.sus < 0.001f && s.env < 0.0006f) { s.env = 0; s.stage = 3; }
        const float e1 = s.env;
        // ---- movement
        s.drift += (-s.drift * dt / 0.45f) + std::sqrt(dt) * s.rng.bi() * 2.6f;
        s.drift = clampf(s.drift, -1.6f, 1.6f);
        s.wander1 += -s.wander1 * dt / 0.3f + std::sqrt(dt) * s.rng.bi() * 2.2f; s.wander1 = clampf(s.wander1, -1.2f, 1.2f);
        s.wander2 += -s.wander2 * dt / 0.5f + std::sqrt(dt) * s.rng.bi() * 2.0f; s.wander2 = clampf(s.wander2, -1.2f, 1.2f);
        float vdepth = ctl.vib;
        if (ctl.wheelDest == 1) vdepth = vdepth + (1.0f - vdepth) * wheelSmooth;
        s.vibPh += dt * ctl.vibRate * s.vibRateMul * (1.0f + 0.04f * s.wander2);
        if (s.vibPh >= 1.0f) s.vibPh -= 1.0f;
        const float wait = (ctl.wheelDest == 1 ? ctl.vibWait * (1.0f - wheelSmooth) : ctl.vibWait) * s.vibWaitMul;
        const float ramp = sat((age - wait) * 2.2f);
        const float vib = sineTab()(s.vibPh) * ramp * (1.0f + 0.12f * s.wander1);
        const float vibKind = (da.vib * (1 - m) + db.vib * m) * s.vibDepthMul;
        const float cents = vdepth * vdepth * 120.0f * vib * vibKind + s.drift * ctl.human * 9.0f + s.scoopCents * fastExp(-age / 0.075f) + s.detCents;
        const float common = note.pitch + s.interval + ctl.bend + cents * 0.01f + ctl.penv * 12.0f * fastExp(-age / std::max(0.005f, ctl.ptime)) + ctl.lfoPitch - 69.0f;
        const float hzA = clampf(440.0f * semiMul(common + ctl.a.semis), 16.0f, 4500.0f);
        const float hzB = clampf(440.0f * semiMul(common + ctl.b.semis), 16.0f, 4500.0f);
        const float hz = useB ? hzB : hzA;

        // ---- the mouth
        const float effort = sat(effortNow() + (useB ? ctl.b.effort : ctl.a.effort) + conEffort);
        const float effA = sat(effortNow() + ctl.a.effort + da.effort + conEffort), effB = sat(effortNow() + ctl.b.effort + db.effort + conEffort);
        const float size = sat(ctl.size + lerp(ctl.a.size, ctl.b.size, m));
        float f[5];
        vowelFormants(sat(vowelNow() + 0.02f * s.wander2 * ctl.human), size, f);
        const float f1m = lerp(da.f1, db.f1, m), f2m = lerp(da.f2, db.f2, m), bwm = lerp(da.bw, db.bw, m);
        const float jaw = 1.0f + 0.22f * (effort - 0.5f);
        const float hum = sat((1.0f - f1m) * 2.2f);                  // Hum closes the lips: F1 goes to the nose
        f[0] = lerp(f[0] * f1m * jaw, 260.0f, hum) * s.tractMul * s.f1Off * (1.0f + 0.018f * s.wander1 * ctl.human);
        f[1] = f[1] * f2m * s.tractMul * s.f2Off * (1.0f + 0.014f * s.wander2 * ctl.human);
        f[2] *= s.tractMul * s.f3Off;
        f[3] *= s.tractMul; f[4] *= s.tractMul;
        float bw[5] = {70.0f * bwm, 90.0f * bwm, 130.0f * bwm, 170.0f * bwm, 230.0f * bwm};
        // the singer's formant: the third to fifth move together and ring
        const float ring = sat(lerp(ctl.a.ring + da.ring, ctl.b.ring + db.ring, m) - 0.3f + 0.3f * lerp(ctl.a.ring, ctl.b.ring, m));
        if (ring > 0.001f) {
            const float c = 2750.0f + 500.0f * (1.0f - size);
            f[2] = lerp(f[2], c, ring * 0.75f); f[3] = lerp(f[3], c + 450.0f, ring * 0.85f); f[4] = lerp(f[4], c + 1100.0f, ring * 0.6f);
            bw[2] *= 1.0f - 0.45f * ring; bw[3] *= 1.0f - 0.5f * ring;
        }
        tune(f, hz);
        if (con > 0) { f[0] = lerp(f[0], conF1, con); f[1] = lerp(f[1], conF2, con); f[2] = lerp(f[2], conF3, con); bw[0] *= 1 + con; bw[1] *= 1 + 1.5f * con; }
        // overtone singing: two formants sit together on one harmonic of the drone
        const float ot = (da.var == 1 && da.kind == kPulse ? 1 - m : 0) + (db.var == 1 && db.kind == kPulse ? m : 0);
        if (ot > 0.001f) {
            const float target = hz * float(ctl.overtone);
            f[1] = lerp(f[1], target, ot); f[2] = lerp(f[2], target * 1.02f, ot); bw[1] = lerp(bw[1], 28.0f, ot); bw[2] = lerp(bw[2], 34.0f, ot);
        }
        const float nas = sat(lerp(da.nasal, db.nasal, m) + ctl.nasal + conNasal * con);
        const bool snap = s.fresh;
        for (int k = 0; k < 5; k++) s.tract.to(k, f[k], bw[k], sr, n, snap);
        const bool nose = nas > 0.001f;                          // at rest the nasal pair cancels out: leave it out
        if (nose || s.nose) {
            const bool fresh = snap || !s.nose;
            s.tract.np.to(270.0f * s.tractMul, 100.0f, sr, n, fresh);
            s.tract.nz.to((270.0f + 230.0f * nas) * s.tractMul, 100.0f + 80.0f * nas, sr, n, fresh);
        }
        const bool useNose = nose || s.nose;
        s.nose = nose;
        const float noiseOnly = lerp(da.noise, db.noise, m);
        if (--s.normWait <= 0 || snap) {
            s.normWait = 6;
            s.normT = norm(s.tract, hz, sr, noiseOnly > 0.5f);
            if (ot > 0.001f) s.normT *= lerp(1.0f, 0.55f, ot);
        }
        const float g0 = snap ? s.normT : s.normG;
        s.normG = g0 + (s.normT - g0) * 0.3f;
        s.fresh = false;
        // ---- the sources
        float exc[TICK] = {0}, dl[TICK] = {0}, dr[TICK] = {0};
        const float brA = sat(ctl.breath + ctl.a.breath + da.breath + conBreath), brB = sat(ctl.breath + ctl.b.breath + db.breath + conBreath);
        if (da.kind == kGrainK && db.kind == kGrainK) {          // two grain layers share the memory: play the louder half's kind once
            source(note, s, 0, useB ? ctl.b : ctl.a, useB ? db : da, hz, useB ? effB : effA, useB ? brB : brA, voicing, 1.0f, exc, dl, dr, n, dt);
        } else {
            source(note, s, 0, ctl.a, da, hzA, effA, brA, voicing, ga, exc, dl, dr, n, dt);
            source(note, s, 1, ctl.b, db, hzB, effB, brB, voicing, gb, exc, dl, dr, n, dt);
        }
        // ---- out
        const float vel = 1.0f - ctl.velSens + ctl.velSens * note.vel * note.vel * 1.35f;
        const float pan = clampf(s.panBase + ctl.lfoPan, -1.0f, 1.0f);
        const float pl = std::sqrt(0.5f * (1 - pan)), pr = std::sqrt(0.5f * (1 + pan));
        const float shim = 1.0f + 0.1f * vdepth * vib * vibKind;
        // a low voice carries less than a high one (fewer pulses a second): even out most of it, as a player's ear expects
        const float keyGain = dd.kind == kBeatK ? (note.key >= 60 ? 1.7f : 0.8f)
                                                : semiMul(-0.45f * (clampf(note.pitch + s.interval, 36.0f, 84.0f) - 58.0f));
        const float amp = keyGain * s.gain * vel * conLevel * (1.0f + ctl.lfoLevel) * shim * (0.7f + 0.6f * effort) * 1.15f;
        const float a0 = e0 * e0 * (3 - 2 * e0), a1 = e1 * e1 * (3 - 2 * e1);
        float g = a0 * (s.lastAmp < 0 ? amp : s.lastAmp);
        const float dg = (a1 * amp - g) / float(n);
        s.lastAmp = amp;
        const float shine = ctl.air * ctl.air * 0.05f;
        for (int i = 0; i < n; i++) {
            const float x = exc[i];
            s.airLp += 0.35f * (x - s.airLp);
            const float v = useNose ? s.tract.np.run(s.tract.nz.run(x + 1e-18f)) : x + 1e-18f;
            float y = s.tract.run(v) * s.normG + (x - s.airLp) * shine;
            g += dg;
            l[i] += (y * pl + dl[i]) * g;
            r[i] += (y * pr + dr[i]) * g;
        }
        s.tract.flush();
    }

    static float fastExp(float x) { return std::exp(x < -30.0f ? -30.0f : x); }
    static float semiMul(float semis) { return std::exp(0.05776226505f * semis); }
};

}  // namespace vw
