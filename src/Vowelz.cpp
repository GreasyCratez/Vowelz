// GreasyCratez Vowelz: a synth made of modelled human voices. SPDX-License-Identifier: MIT
// Copyright (c) 2026 GreasyCratez
//
// Signal flow (the voices are src/vw_engine.h, the throat and mouth src/vw_dsp.h, the bus src/vw_fx.h):
//   MIDI -> notes -> up to eight singers a note (a budget shared by all notes, the Detail knob)
//   singer: source A + source B (own pitch) -> one mouth (nasal pair + five formants, blended by Morph); grain, vowel wave and
//           percussion sources go past the mouth -> pan
//   -> filter -> ghost -> old machine -> echo -> room -> width -> volume -> soft ceiling
//
// Parameters (the list, order and ids live in tools/panel.py, which writes src/vw_params.h; never reorder them):
//   0 Volume (the MPC nudges parameter 0 on every load, so it is the harmless one), then VOICE, SINGERS, GRAIN, CHOIR, SHAPE, SPACE.
//   Last, two for the face on VOICE: which mouth picture, and the breath lines. Worked out about twelve times a second on the audio
//   thread, reported only when a picture changes, never in the two seconds after a load or a program pick. Nothing reads them.
//
// Aftertouch (channel or key) is effort, scaled by Press Effort. Mod wheel is vowel or vibrato. Pitch bend range is a knob.
// Realtime: no allocation, locks, files or logging in process(). Everything is built in the constructor and prepare().
#include "vw_engine.h"
#include "gc_levels.h"
#include "vw_fx.h"
#include "vw_params.h"
#include "vw_bank.h"
#include "gc_preset_report.h"

#include <atomic>
#include <memory>

using namespace vw;

class Vowelz : public mpc::Plugin {
    std::unique_ptr<Pulses> pulses;
    std::unique_ptr<Waves> waves;
    std::unique_ptr<Choir> choir;
    std::unique_ptr<Fx> fx;
    FxSet set_;
    std::atomic<bool> clear{true};
    float sr = 44100.0f, wheel = 0, lfoPh1 = 0, lfoPh2 = 0, lfo1 = 0, lfo2 = 0, envAge = 100;
    static constexpr int kLive = 2;
    int shown[kLive] = {}, want[kLive] = {}, liveClock = 0, liveQuiet = 0, program_ = -1, linePhase = 0;
    float chanPress = 0, keyPressNow = 0;

    static mpc::PluginInfo infoForHost() {
        mpc::PluginInfo i;
        i.name = "Vowelz";
        i.vendor = "GreasyCratez";
        i.isInstrument = true;
        i.uniqueId = MPC_FOURCC('V', 'w', 'l', 'z');     // == "uid" in plugin.json
        i.version = 1020;                               // 0.1.2 = X*10000 + Y*1000 + Z*10
        i.numInputs = 0;
        i.numOutputs = 2;
        i.tailSamples = 705600;
        return i;
    }
    static int pick(float x, int n) { return std::min(n - 1, std::max(0, int(x + 0.5f))); }
    static int whole(float x) { return int(std::floor(x + 0.5f)); }

    // ---- parameters -> settings, once a block ------------------------------------------------------------------------
    void derive(const float* p, const mpc::ProcessContext& ctx) {
        auto pc = [&](int k) { return p[k] * 0.01f; };
        Ctl& c = choir->ctl;
        c.sr = sr;
        float bpm = float(ctx.transport.bpm);
        if (!ctx.transport.tempoValid || !(bpm >= 20 && bpm <= 400)) bpm = 120;
        c.bpm = bpm;
        c.morph = pc(kmorph); c.vowel = pc(kvowel); c.size = pc(ksize); c.effort = pc(keffort); c.breath = pc(kbreath) * pc(kbreath) * 0.6f + pc(kbreath) * 0.35f;
        c.vib = pc(kvib); c.singers = 1 + pick(p[ksingers], 8); c.cascade = pc(kcascade); c.harmony = pick(p[kharmony], 8); c.detune = pc(kdetune);
        c.motion = pc(kmotion); c.growl = 0; c.split = 0;
        const int ct = pick(p[kchartype], 3);
        const float ch = pc(kchar);
        if (ct == 0) c.growl = ch; else if (ct == 2) c.split = ch;
        set_.ghost = ct == 1 ? ch : 0.0f;
        c.a.voice = pick(p[kvoicea], kVoiceTypes); c.b.voice = pick(p[kvoiceb], kVoiceTypes);
        c.a.onset = pick(p[konseta], 9); c.b.onset = pick(p[konsetb], 9);
        c.a.semis = float(whole(p[kpitcha])) + p[kfinea] * 0.01f; c.b.semis = float(whole(p[kpitchb])) + p[kfineb] * 0.01f;
        c.a.level = pc(klevela); c.b.level = pc(klevelb);
        c.a.size = pc(ksizea) * 0.5f; c.b.size = pc(ksizeb) * 0.5f;
        c.a.effort = pc(kefforta) * 0.5f; c.b.effort = pc(keffortb) * 0.5f;
        c.a.breath = pc(kbreatha) * 0.6f; c.b.breath = pc(kbreathb) * 0.6f;
        c.a.ring = pc(kringa); c.b.ring = pc(kringb);
        c.gsize = p[kgsize] * 0.001f; c.gscatter = pc(kgscatter); c.gpos = pc(kgpos); c.gfreeze = p[kgfreeze] > 0.5f;
        c.gdens = pc(kgdens); c.gpitch = whole(p[kgpitch]); c.grev = pc(kgrev); c.gspread = pc(kgspread);
        c.fmratio = p[kfmratio]; c.fmindex = pc(kfmindex); c.fmenv = pc(kfmenv); c.fmfb = pc(kfmfb);
        c.scan = pc(kscan); c.scanRate = p[kscanrate]; c.pluck = p[kpluck] * 0.001f; c.overtone = whole(p[kovertone]);
        c.cmode = pick(p[kcmode], 4); c.stereo = pc(kstereo); c.human = pc(khuman);
        static constexpr int budget[3] = {10, 16, 24};
        c.budget = budget[pick(p[kdetail], 3)];
        c.key = pick(p[kkey], 12); c.scale = pick(p[kscale], 8); c.hlevel = pc(khlevel); c.glide = p[kglide] * 0.001f;
        c.mode = pick(p[kmode], 3); c.bend = bendNow * float(whole(p[kbend])); c.pressAmt = pc(kpress); c.wheelDest = pick(p[kwheel], 2);
        c.wheel = wheel; c.press = std::max(chanPress, keyPressNow);
        c.scoop = pc(kscoop); c.vibRate = p[kvibrate]; c.vibWait = p[kvibwait] * 0.001f; c.velSens = pc(kvelsens);
        c.atk = p[katk] * 0.001f; c.dec = p[kdec] * 0.001f; c.sus = pc(ksus); c.rel = p[krel] * 0.001f;
        c.penv = pc(kpenv); c.ptime = p[kptime] * 0.001f; c.nasal = pc(knasal); c.air = pc(kair);

        set_.sr = sr;
        set_.reso = pc(kreso);
        set_.bits = pc(kbits); set_.rate = pc(ksrate); set_.wobble = pc(kwobble); set_.noise = pc(knoise);
        static constexpr float beats[6] = {0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
        set_.eMix = pc(kemix); set_.eSamples = beats[pick(p[ketime], 6)] * 60.0f / bpm * sr; set_.eFb = pc(kefb); set_.eTone = pc(ketone);
        set_.rMix = pc(kspace); set_.rSize = pc(krsize); set_.rDecay = pc(krdecay); set_.rDamp = pc(krdamp); set_.rGap = p[krgap] * 0.001f;
        set_.width = pc(kwidth); set_.volume = dB(p[kvolume]) * 1.6f;
    }

    // the two slow waves and the filter's own envelope, every tick
    void waveforms(const float* p, int n) {
        const float dt = float(n) / sr;
        lfoPh2 += dt * p[klfo2]; lfoPh2 -= std::floor(lfoPh2);
        lfo2 = sineTab()(lfoPh2);
        lfoPh1 += dt * p[klfo1] * std::exp(0.6931f * 2.0f * p[kcross] * 0.01f * lfo2); lfoPh1 -= std::floor(lfoPh1);
        lfo1 = sineTab()(lfoPh1);
        Ctl& c = choir->ctl;
        const float m = p[kmotion] * 0.01f;
        float d[8] = {0};
        d[pick(p[kdest1], 8)] += lfo1 * m;
        d[pick(p[kdest2], 8)] += lfo2 * m;
        c.lfoVowel = d[1] * 0.3f; c.lfoPitch = d[3] * 0.7f; c.lfoMorph = d[4] * 0.45f; c.lfoLevel = d[5] * 0.45f; c.lfoPan = d[6] * 0.9f; c.lfoEffort = d[7] * 0.3f;
        envAge += dt;
        const float f = p[kfilter] * 0.01f;
        const float env = p[kfenv] * 0.01f * std::exp(-envAge / std::max(0.01f, p[kfdec] * 0.001f));
        const float follow = p[kkeyf] * 0.01f * (choir->lastNote - 60.0f) / 12.0f;
        float lpOct = std::log2(20000.0f), hpOct = std::log2(10.0f);
        if (f < 0) lpOct += f * 6.3f + (follow + env * 4.0f + d[2] * 2.0f) * std::min(1.0f, -f * 4.0f);
        else if (f > 0) hpOct += f * 8.0f + (follow + env * 4.0f + d[2] * 2.0f) * std::min(1.0f, f * 4.0f);
        if (f >= 0 && (p[kfenv] != 0 || d[2] != 0)) lpOct = std::min(lpOct, std::log2(2400.0f) + follow + env * 4.0f + d[2] * 2.0f);
        set_.lpHz = std::pow(2.0f, std::min(lpOct, 14.35f));
        set_.hpHz = std::pow(2.0f, std::max(hpOct, 3.32f));
    }

    float bendNow = 0;
    void midi(const mpc::MidiEvent& e) {
        const int ch = e.channel();
        if (e.isNoteOn()) { envAge = 0; choir->noteOn(ch, e.note() & 127, float(e.velocity()) / 127.0f); return; }
        if (e.isNoteOff()) { choir->noteOff(ch, e.note() & 127); keyPressNow = 0; return; }
        if (e.isPitchBend()) { bendNow = float(e.pitchBend()) / 8192.0f; return; }
        if (e.isAftertouch()) { chanPress = float(e.data[1] & 127) / 127.0f; return; }
        if ((e.data[0] & 0xF0) == 0xA0) { keyPressNow = float(e.data[2] & 127) / 127.0f; return; }
        if (!e.isController()) return;
        const int cc = e.controller(), v = e.controllerValue();
        if (cc == 1) wheel = float(v) / 127.0f;
        else if (cc == 64) choir->setPedal(ch, v >= 64);
        else if (cc == 121) { bendNow = 0; wheel = 0; chanPress = keyPressNow = 0; choir->setPedal(ch, false); }
        else if (cc == 120 || cc == 123) { choir->setPedal(ch, false); choir->allOff(ch, cc == 120); }
    }

    // ---- the face: which mouth, and how many breath lines ------------------------------------------------------------
    void show(int frames, const float* p) {
        if (currentProgram() != program_) { program_ = currentProgram(); liveQuiet = int(2 * sr); }
        if (liveQuiet > 0) { liveQuiet -= frames; return; }
        if ((liveClock -= frames) > 0) return;
        liveClock = int(sr / 12);
        const Ctl& c = choir->ctl;
        float v = c.vowel + c.lfoVowel;
        if (c.wheelDest == 0) v += (1.0f - v) * wheel;
        const float e = sat(p[keffort] * 0.01f + c.press * c.pressAmt * 0.55f + c.lfoEffort);
        const int vi = std::min(kMouthV - 1, std::max(0, int(sat(v) * float(kMouthV - 1) + 0.5f)));
        const int ei = e < 0.34f ? 0 : e < 0.67f ? 1 : 2;
        const VoiceDef& front = kVoices[c.morph > 0.5f ? c.b.voice : c.a.voice];
        want[0] = front.nasal >= 0.99f ? kMouthV * kMouthE : ei * kMouthV + vi;     // a hum closes the lips: the last picture
        const int singers = std::min(8, choir->singing);
        linePhase = (linePhase + 1) % kLinePhases;
        want[1] = singers == 0 || choir->levelNow < 0.02f ? 0 : 1 + (singers - 1) * kLinePhases + linePhase;
        const int count[kLive] = {kMouthV * kMouthE + 1, 1 + 8 * kLinePhases};
        for (int k = 0; k < kLive; k++) {
            const float value = float(want[k]) / float(count[k] - 1);
            if (want[k] == shown[k] && std::fabs(get(kSound + k) - value) < 1e-3f) continue;
            shown[k] = want[k];
            set(kSound + k, value);
            notifyHostParameterChanged(kSound + k);
        }
    }

  public:
    Vowelz() : mpc::Plugin(infoForHost()), pulses(std::make_unique<Pulses>()), waves(std::make_unique<Waves>()),
               choir(std::make_unique<Choir>()), fx(std::make_unique<Fx>()) {
        pulses->build(); waves->build(); sineTab();
        choir->pulses = pulses.get(); choir->waves = waves.get();
        std::vector<float> seed(Count);
        for (int j = 0; j < Count; j++) {
            auto d = descriptor(j);
            if (j >= kSound) d.automatable = false;
            addParam(d);
            seed[j] = d.def;
        }
        for (const auto& program : factoryBank) {
            std::vector<float> v = seed;
            for (int j = 0; j < program.count; j++) v[program.values[j].id] = program.values[j].value;
            addProgram(program.name, gclev::level(program.name, v));
        }
        choir->reset(sr); fx->reset(sr);
    }

    bool formatValue(int index, float value, std::string& out) override {
        if (index >= Count) return false;
        if (index >= kSound) { out.clear(); return true; }               // the picture: no text
        char b[32];
        const int n = whole(value);
        auto signedPair = [&](const char* lo, const char* hi, const char* mid) {
            if (n == 0) out = mid; else { std::snprintf(b, sizeof b, "%s %d", n < 0 ? lo : hi, std::abs(n)); out = b; }
            return true;
        };
        switch (index) {
            case kvowel: {
                static const char* const v[] = {"oo", "oo-oh", "oh", "oh-ah", "ah", "ah-eh", "eh", "eh-ee", "ee"};
                out = v[std::min(8, std::max(0, whole(value * 0.08f)))]; return true;
            }
            case ksize: {
                static const char* const v[] = {"Child", "Soprano", "Alto", "Tenor", "Bass", "Giant"};
                out = v[std::min(5, std::max(0, whole(value * 0.05f)))]; return true;
            }
            case keffort: {
                static const char* const v[] = {"Sigh", "Soft", "Sung", "Firm", "Pressed"};
                out = v[std::min(4, std::max(0, n / 20))]; return true;
            }
            case kfilter: return signedPair("Dark", "Thin", "Open");
            case kcascade: if (n == 0) { out = "Together"; return true; } break;
            case kfmenv: return signedPair("Grows", "Fades", "Steady");
            case ksizea: case ksizeb: return signedPair("Smaller", "Bigger", "Same");
            case kefforta: case keffortb: case kbreatha: case kbreathb: return signedPair("Less", "More", "Same");
            case kfenv: return signedPair("Down", "Up", "Off");
            case kpenv: return signedPair("Falls", "Drops", "Off");
            case kpitcha: case kpitchb: case kgpitch: std::snprintf(b, sizeof b, "%+d st", n); out = n ? b : "0 st"; return true;
            case kbend: case kglide: if (n == 0) { out = "Off"; return true; } break;
            case kovertone: std::snprintf(b, sizeof b, "%d%s", n, n == 1 ? "st" : n == 2 ? "nd" : n == 3 ? "rd" : "th"); out = b; return true;
            case kfmratio: std::snprintf(b, sizeof b, "%.2f x", value); out = b; return true;
            default: break;
        }
        const char* u = unitOf[index];
        if (!*u) return false;
        out = param(index).display(value) + " " + u;                     // the MPC shows only this text, so the unit goes in it
        return true;
    }
    void prepare(double, int) override { reset(); }
    void reset() override { clear.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override {
        if (ctx.numOutputs < 1) return;
        float p[Count];
        for (int j = 0; j < Count; j++) {
            const float x = get(j);
            p[j] = std::isfinite(x) ? x : param(j).def;
        }
        const float rate = ctx.sampleRate >= 16000 && ctx.sampleRate <= 192000 ? float(ctx.sampleRate) : 44100.0f;
        if (clear.exchange(false, std::memory_order_acq_rel) || sr != rate) {
            sr = rate;
            choir->reset(sr); fx->reset(sr);
            wheel = bendNow = chanPress = keyPressNow = 0; envAge = 100; lfoPh1 = 0; lfoPh2 = 0.25f;
            liveQuiet = int(2 * sr); liveClock = 0;
            std::fill(shown, shown + kLive, -1); std::fill(want, want + kLive, 0);
        }
        derive(p, ctx);
        int event = 0, done = 0;
        while (done < ctx.numFrames) {
            bool noted = false;
            while (event < ctx.numMidiEvents && ctx.midi[event].sampleOffset <= done) { midi(ctx.midi[event++]); noted = true; }
            if (noted) { Ctl& c = choir->ctl; c.wheel = wheel; c.press = std::max(chanPress, keyPressNow); c.bend = bendNow * float(whole(p[kbend])); }
            int n = std::min(TICK, ctx.numFrames - done);
            if (event < ctx.numMidiEvents) n = std::min(n, std::max(1, ctx.midi[event].sampleOffset - done));
            waveforms(p, n);
            float l[TICK], r[TICK];
            choir->render(l, r, n);
            fx->process(set_, l, r, n);
            for (int i = 0; i < n; i++) {
                if (ctx.numOutputs > 1) { ctx.outputs[0][done + i] = l[i]; ctx.outputs[1][done + i] = r[i]; }
                else ctx.outputs[0][done + i] = 0.5f * (l[i] + r[i]);
            }
            done += n;
        }
        while (event < ctx.numMidiEvents) midi(ctx.midi[event++]);
        show(ctx.numFrames, p);
    }

    // for the probe
    Choir& engine() { return *choir; }
};
GC_PLUGIN_ENTRY(Vowelz)
