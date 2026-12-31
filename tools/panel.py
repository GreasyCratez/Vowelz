"""One ordered contract for Vowelz: the parameter list (order and ids are permanent once released), the page and Q-Link
column of each parameter, and src/vw_params.h for the engine. tools/make_skin.py imports it to draw the skin.

    python tools/panel.py        writes src/vw_params.h and refreshes plugin.json
"""
import json, pathlib

VERSION = "0.1.2"
UID = "Vwlz"
DESCRIPTION = ("A synth made of voices. Every sound is a modelled human voice: a throat pulse with its own jitter, breath and late vibrato "
               "into a modelled mouth, from a child to a giant. Two voices morph into each other (sung, choir, whisper, hum, throat singing, fry, "
               "grain clouds of its own voice, voice FM, vowel waves, pluck, mouth percussion, swarm). Up to eight singers a note with cascade "
               "entries and scale harmony, and a plaster face whose mouth follows the vowel.")
root = pathlib.Path(__file__).resolve().parents[1]

VOICES = ["Sung", "Soft", "Bright", "Opera", "Belt", "Breathy", "Choir", "Whisper", "Hum", "Nasal", "Throat", "Overtone", "Fry",
          "Cloud", "Freeze", "Grains", "FM Voice", "FM Growl", "FM Bell", "Vowel Wave", "Wave Scan", "Pluck", "Beatbox", "Swarm"]
SINGERS = ["1", "2", "3", "4", "5", "6", "7", "8"]
HARMONY = ["Off", "Oct Up", "Oct Down", "Fifth", "Thirds", "Triad", "Open", "Cluster"]
SCALES = ["Major", "Minor", "Dorian", "Mixolyd.", "Maj Penta", "Min Penta", "Harm Min", "Chromatic"]
KEYS = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
CMODES = ["Loose", "1/16", "1/8", "1/4"]
DETAIL = ["Eco", "Normal", "Full"]
MODES = ["Poly", "Mono", "Legato"]
WHEELS = ["Vowel", "Vibrato"]
ONSETS = ["Soft", "Breath", "Glottal", "M", "N", "L", "D", "V", "H"]
DESTS = ["Off", "Vowel", "Filter", "Pitch", "Morph", "Level", "Pan", "Effort"]
CHARS = ["Growl", "Ghost", "Split"]
ETIMES = ["1/16", "1/8", "1/8 D", "1/4", "1/4 D", "1/2"]

pages = {}      # page -> list of columns, each (caption, [parameter indices])
params = []     # (id, name, default, lo, hi, unit, kind, choices, decimals)
slots = []


def page(label):
    global cols
    cols = pages.setdefault(label, [])


def col(caption):
    global slots
    slots = []
    cols.append((caption, slots))


def add(id, name, val, lo=0, hi=100, unit="%", kind="float", choices=None, dec=0):
    slots.append(len(params))
    params.append((id, name, val, lo, hi, unit, kind, choices, dec))


def both(id, name, val=0):
    add(id, name, val, -100, 100, "")


def choice(id, name, opts, index=0):
    add(id, name, index, 0, len(opts) - 1, "", "choice", opts)


def whole(id, name, val, lo, hi, unit=""):
    add(id, name, val, lo, hi, unit, "int")


# Parameter 0 is the master volume (the MPC nudges parameter 0 on every load). It is drawn on SPACE (OUT): a column made now.
out_col = []
page("SPACE")
cols.append(("OUT", out_col))
slots = out_col
add("volume", "Volume", -8.0, -40, 6, "dB", dec=1)

page("VOICE")
col("VOICE")
choice("voicea", "Voice A", VOICES, 0)
choice("voiceb", "Voice B", VOICES, 8)
add("morph", "Morph", 20)
add("vowel", "Vowel", 62)
col("BODY")
add("size", "Size", 46)
add("effort", "Effort", 50)
add("breath", "Breath", 22)
add("vib", "Vibrato", 45)
col("CHOIR")
choice("singers", "Singers", SINGERS, 2)
add("cascade", "Cascade", 8)
choice("harmony", "Harmony", HARMONY, 0)
add("detune", "Detune", 24)
col("AIR")
both("filter", "Filter", 0)
add("motion", "Motion", 18)
add("char", "Character", 0)
add("space", "Space", 40)

page("SINGERS")
col("A NOTE")
whole("pitcha", "Pitch A", 0, -24, 24, "st")
add("finea", "Fine A", 0, -100, 100, "ct")
add("levela", "Level A", 100)
choice("onseta", "Onset A", ONSETS, 0)
col("A BODY")
both("sizea", "Size A")
both("efforta", "Effort A")
both("breatha", "Breath A")
add("ringa", "Ring A", 30)
col("B NOTE")
whole("pitchb", "Pitch B", 0, -24, 24, "st")
add("fineb", "Fine B", 0, -100, 100, "ct")
add("levelb", "Level B", 100)
choice("onsetb", "Onset B", ONSETS, 3)
col("B BODY")
both("sizeb", "Size B")
both("effortb", "Effort B")
both("breathb", "Breath B")
add("ringb", "Ring B", 30)

page("GRAIN")
col("CLOUD")
add("gsize", "Grain Size", 90, 12, 220, "ms", "log")
add("gscatter", "Grain Scatter", 35)
add("gpos", "Grain Position", 25)
choice("gfreeze", "Grain Freeze", ["Off", "On"], 0)
col("GRAINS")
add("gdens", "Grain Density", 55)
whole("gpitch", "Grain Pitch", 0, -12, 12, "st")
add("grev", "Grain Reverse", 0)
add("gspread", "Grain Spread", 60)
col("VOICE FM")
add("fmratio", "FM Ratio", 1.0, 0.25, 9, "x", "log", dec=2)
add("fmindex", "FM Index", 35)
both("fmenv", "FM Fade", 30)
add("fmfb", "FM Feedback", 0)
col("SPECIAL")
add("scan", "Wave Scan", 30)
add("scanrate", "Scan Speed", 0.25, 0.02, 8, "Hz", "log", dec=2)
add("pluck", "Pluck Time", 280, 40, 2000, "ms", "log")
whole("overtone", "Overtone", 8, 3, 16, "")

page("CHOIR")
col("ENTRIES")
choice("cmode", "Cascade Mode", CMODES, 0)
add("stereo", "Stereo", 65)
add("human", "Human", 55)
choice("detail", "Detail", DETAIL, 1)
col("HARMONY")
choice("key", "Key", KEYS, 0)
choice("scale", "Scale", SCALES, 0)
add("hlevel", "Harmony Level", 75)
add("glide", "Glide", 0, 0, 1000, "ms")
col("HANDS")
choice("mode", "Keys", MODES, 0)
whole("bend", "Bend", 2, 0, 24, "st")
add("press", "Press Effort", 70)
choice("wheel", "Mod Wheel", WHEELS, 1)
col("PITCH")
add("scoop", "Scoop", 45)
add("vibrate", "Vib Speed", 5.4, 3, 8, "Hz", dec=1)
add("vibwait", "Vib Wait", 380, 0, 1500, "ms")
add("velsens", "Touch", 55)

page("SHAPE")
col("LOUDNESS")
add("atk", "Attack", 70, 2, 4000, "ms", "log")
add("dec", "Decay", 600, 10, 6000, "ms", "log")
add("sus", "Hold", 90)
add("rel", "Release", 420, 20, 8000, "ms", "log")
col("TONE")
add("reso", "Resonance", 15)
both("fenv", "Filter Env", 0)
add("fdec", "Env Time", 600, 20, 6000, "ms", "log")
add("keyf", "Key Follow", 40)
col("WAVES")
add("lfo1", "LFO 1 Speed", 0.22, 0.02, 12, "Hz", "log", dec=2)
choice("dest1", "LFO 1 To", DESTS, 1)
add("lfo2", "LFO 2 Speed", 0.13, 0.02, 12, "Hz", "log", dec=2)
choice("dest2", "LFO 2 To", DESTS, 4)
col("MORE")
add("cross", "LFO Cross", 0)
both("penv", "Pitch Env", 0)
add("ptime", "Pitch Time", 120, 10, 2000, "ms", "log")
add("nasal", "Nasal", 0)

page("SPACE")
out_c = cols.pop(0)
col("ROOM")
add("rsize", "Room Size", 62)
add("rdecay", "Room Decay", 55)
add("rdamp", "Room Damp", 45)
add("rgap", "Room Gap", 20, 0, 120, "ms")
col("ECHO")
add("emix", "Echo", 0)
choice("etime", "Echo Time", ETIMES, 2)
add("efb", "Echo Repeat", 35, 0, 92)
add("etone", "Echo Tone", 45)
col("OLD")
add("bits", "Bit Crush", 0)
add("srate", "Rate Crush", 0)
add("wobble", "Wobble", 0)
add("noise", "Old Noise", 0)
cols.append(out_c)
slots = out_col
slots.insert(0, len(params))
params.append(("chartype", "Character Type", 0, 0, len(CHARS) - 1, "", "choice", CHARS, 0))
add("width", "Width", 100, 0, 200)
add("air", "Air Shine", 35)
slots.append(slots.pop(slots.index(0)))          # Volume sits at the bottom of the column

# Display parameters, appended after the sound. Not on a Q-Link, not automatable, no text.
MOUTHS_V, MOUTHS_E, LINE_PHASES = 9, 3, 6
page("LIVE")
col("LIVE")
add("nmouth", "Mouth Now", 0.6, 0, 1, "")
add("nlines", "Breath Now", 0, 0, 1, "")

ID = {p[0]: i for i, p in enumerate(params)}
assert len(ID) == len(params), "two parameters share an id"
assert len({p[1] for p in params}) == len(params), "two parameters share a name"
SOUND = ID["nmouth"]
TABS = [("VOICE", 0, 0), ("SINGERS", 1, 0), ("GRAIN", 2, 0), ("CHOIR", 3, 0), ("SHAPE", 4, 0), ("SPACE", 5, 0)]


def rocker(i):
    """two choices = a switch"""
    return params[i][6] == "choice" and len(params[i][7]) == 2


def generate():
    p = {"name": "Vowelz", "manufacturer": "GreasyCratez", "author": "GreasyCratez", "version": VERSION, "sdk-version": "1.2", "format": "vst2",
         "kind": "instrument", "uid": UID, "numInputs": 0, "numOutputs": 2, "category": "Synth",
         "file32": "VST/vowelz-arm32.so", "file64": "VST/vowelz-arm64.so", "description": DESCRIPTION,
         "url": "https://greasy.wtf/cratez", "license": "MIT"}
    (root / "plugin.json").write_text(json.dumps(p, indent=2) + "\n")
    src = ["// Written by tools/panel.py: do not edit. The order and the ids are permanent.", "#pragma once",
           '#include "mpc_plugin.h"', "namespace vw {", "enum Param { " + ", ".join("k" + a[0] for a in params) + ", Count };",
           "constexpr int kSound = k%s, kMouthV = %d, kMouthE = %d, kLinePhases = %d, kVoiceTypes = %d;" % (params[SOUND][0], MOUTHS_V, MOUTHS_E, LINE_PHASES, len(VOICES)),
           "inline mpc::Param descriptor(int i) {", "    switch (i) {"]
    for i, (id, name, v, lo, hi, u, k, c, dec) in enumerate(params):
        a = '%s,%s,%s,""' % (lo, hi, v)
        if k in ("float", "log"):
            a += ",%d" % dec
        if k == "choice":
            a = "{" + ",".join(json.dumps(t) for t in c) + "}," + str(v)
        src.append('    case %d: return mpc::%sParam("%s","%s",%s);' % (i, k, id, name, a))
    (root / "src/vw_params.h").write_text("\n".join(src + ["    default: return {};", "    }", "}",
        "constexpr const char* unitOf[] = {" + ",".join('"%s"' % p[5] for p in params) + "};", "}"]) + "\n")
    print("panel: %d parameters (%d sound), %d pages" % (len(params), SOUND, len(TABS)))


if __name__ == "__main__":
    generate()
