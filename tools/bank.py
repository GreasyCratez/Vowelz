"""Vowelz factory programs: the source of truth. Writes src/vw_bank.h.

    python tools/bank.py            write the header (uses tools/bank_levels.json when it is there)
    python tools/bank.py --level    read build/levels.txt (written by the probe) and store a Volume for every program
                                    so they all play at about the same loudness, then write the header

A program is a name plus the parameters that differ from the defaults (ids from tools/panel.py; a choice may be given
by its name). Names are moods and places, never brands or artists.
"""
import json, math, sys, pathlib
import panel

root = pathlib.Path(__file__).resolve().parents[1]
TARGET_DB = -19.5       # the middle of the two registers' loudest 400 ms (probe: a full chord from A2, and C2 G2 C3 E3)
PEAK_MAX = 0.85


def prog(name, **kw):
    v = {}
    for k, x in kw.items():
        assert k in panel.ID, (name, k)
        p = panel.params[panel.ID[k]]
        if isinstance(x, str):
            assert p[6] == "choice" and x in p[7], (name, k, x)
            x = p[7].index(x)
        v[k] = x
    return name, v


PROGRAMS = [
    # ---- singing ----
    prog("First Breath", morph=28, lfo1=0.18, dest1="Vowel", motion=34, cascade=14, space=46),
    prog("Cathedral Dawn", voicea="Choir", voiceb="Soft", morph=35, vowel=50, size=52, singers="6", detune=38, atk=520, rel=1800, space=68, rsize=88, rdecay=72),
    prog("Lullaby Close", voicea="Soft", voiceb="Hum", morph=55, vowel=28, size=38, effort=30, breath=40, singers="2", detune=14, vib=34, space=28, rsize=40),
    prog("Opera House", voicea="Opera", voiceb="Bright", morph=12, vowel=50, size=42, effort=66, vib=72, singers="1", ringa=75, space=52, rsize=74, scoop=62),
    prog("Belt It Out", voicea="Belt", voiceb="Bright", morph=30, vowel=68, size=36, effort=78, breath=8, singers="3", detune=20, onseta="Glottal", space=30, atk=20, rel=260),
    prog("Deep Brothers", voicea="Sung", voiceb="Soft", morph=30, vowel=34, size=82, effort=55, singers="4", detune=28, pitcha=-12, pitchb=-12, space=46, rsize=66),
    prog("Small Angels", voicea="Soft", voiceb="Choir", morph=50, vowel=58, size=6, effort=44, singers="5", detune=30, atk=260, rel=1400, space=62, rsize=80, air=60),
    prog("Ask and Answer", voicea="Sung", voiceb="Sung", vowel=45, onseta="N", size=55, singers="4", harmony="Thirds", key="D", scale="Minor", detune=18, cascade=40, cmode="1/8", space=40, emix=18, etime="1/4"),
    prog("Harmony Road", voicea="Sung", voiceb="Bright", morph=40, vowel=55, singers="6", harmony="Triad", scale="Major", detune=22, onseta="D", space=36, atk=40),
    prog("Fifths Over Stone", voicea="Choir", voiceb="Opera", morph=25, vowel=30, size=70, singers="6", harmony="Fifth", detune=26, atk=380, rel=2200, space=66, rsize=92, rdecay=80, filter=-18),
    prog("Cluster Cloud", voicea="Choir", voiceb="Breathy", morph=40, vowel=20, singers="8", harmony="Cluster", detune=62, atk=900, rel=2600, lfo1=0.09, motion=40, space=68, rsize=90, rdecay=82),
    prog("Octave Procession", voicea="Sung", voiceb="Throat", morph=35, vowel=40, size=74, singers="4", harmony="Oct Down", cascade=58, cmode="1/4", space=52, onsetb="Glottal"),
    # ---- breath, whisper, hum ----
    prog("Secret in the Dark", voicea="Whisper", voiceb="Breathy", morph=30, vowel=70, size=40, singers="3", detune=30, space=54, stereo=90, emix=22, etime="1/8 D"),
    prog("Ghost Lantern", voicea="Whisper", voiceb="Soft", morph=62, vowel=38, keyf=55, char=58, chartype="Ghost", singers="4", space=72, rdecay=80, atk=420, rel=1900),
    prog("Humming Hall", voicea="Hum", voiceb="Hum", vowel=30, size=55, singers="5", detune=30, vib=30, atk=220, rel=900, space=60, rsize=70),
    prog("Morning Nose", voicea="Nasal", voiceb="Bright", morph=40, vowel=80, size=33, singers="1", vib=40, pluck=200, space=24, scoop=75),
    prog("Sigh Pad", voicea="Breathy", voiceb="Choir", morph=45, vowel=24, size=48, effort=24, singers="4", detune=40, atk=700, rel=2400, space=66, rsize=82, filter=-22, lfo1=0.11, motion=30),
    prog("Soft Wordless", voicea="Soft", voiceb="Breathy", vowel=60, onseta="M", singers="2", detune=16, keyf=60, space=34, mode="Legato", glide=90),
    # ---- ancient and deep ----
    prog("Steppe Drone", voicea="Throat", voiceb="Overtone", morph=55, vowel=30, size=80, overtone=9, singers="2", detune=12, vib=10, atk=200, rel=1200, space=50, rsize=70, lfo1=0.07, dest1="Vowel", motion=40),
    prog("Whistle Over Drone", voicea="Overtone", voiceb="Overtone", vowel=50, overtone=12, size=72, effort=70, singers="1", vib=20, mode="Legato", glide=140, space=56, rsize=80, lfo1=0.3, dest1="Effort", motion=20),
    prog("Monk Stairs", voicea="Throat", voiceb="Sung", morph=45, vowel=34, size=92, pitcha=-12, singers="6", harmony="Oct Up", atk=300, rel=1600, space=72, rsize=94, rdecay=84),
    prog("Creak and Grumble", voicea="Fry", voiceb="Fry", vowel=55, size=68, effort=52, singers="1", vib=8, lfo1=0.6, dest1="Vowel", motion=55, space=22),
    prog("Old Door Choir", voicea="Fry", voiceb="Choir", morph=45, vowel=20, size=76, singers="4", detune=44, atk=480, rel=2000, space=70, rdecay=86, filter=-14),
    # ---- the voice as grain ----
    prog("Glass Memory", voicea="Cloud", voiceb="Soft", morph=30, vowel=60, singers="4", gsize=140, gscatter=55, gpos=45, gspread=90, atk=260, rel=1600, space=62, rsize=78),
    prog("Frozen Syllable", voicea="Freeze", voiceb="Freeze", vowel=50, singers="4", gsize=110, gscatter=30, detune=30, lfo1=0.07, atk=350, rel=2200, space=66, rdecay=78),
    prog("Stretched Hymn", voicea="Cloud", voiceb="Choir", morph=45, vowel=35, gsize=200, gscatter=20, gdens=80, grev=25, singers="3", atk=600, rel=2600, space=70, rsize=90),
    prog("Pulse Tongue", voicea="Grains", voiceb="Sung", vowel=70, gpitch=-5, singers="2", detune=14, gscatter=10, vib=30, space=30),
    prog("Little Folk", voicea="Grains", voiceb="Grains", gpitch=7, vowel=80, size=20, singers="5", harmony="Thirds", detune=30, atk=30, rel=300, space=34, emix=28, etime="1/8"),
    prog("Backwards Choir", voicea="Cloud", voiceb="Cloud", morph=50, grev=100, gsize=180, gscatter=40, gpitch=-12, singers="4", atk=900, rel=1500, space=70, emix=30, etime="1/4 D"),
    # ---- voice FM ----
    prog("Bell That Says Ah", voicea="FM Bell", voiceb="Soft", morph=20, vowel=50, fmratio=1.0, fmindex=55, singers="2", atk=4, dec=1800, sus=10, rel=1600, space=56, emix=20, etime="1/4"),
    prog("Choir of Tines", voicea="FM Bell", voiceb="FM Voice", morph=40, vowel=80, fmratio=2.0, fmindex=42, singers="3", harmony="Fifth", atk=3, dec=900, sus=0, rel=1200, space=48, emix=30, etime="1/8 D"),
    prog("Growl Beast", voicea="FM Growl", voiceb="Throat", morph=30, vowel=45, size=80, pitcha=-12, pitchb=-12, fmindex=62, char=55, chartype="Growl", singers="3", detune=30, space=28, filter=-12, reso=35),
    prog("Robot Heart", voicea="FM Voice", voiceb="Vowel Wave", morph=40, vowel=75, fmratio=3.0, fmindex=38, vib=12, singers="2", human=10, scoop=0, space=30, emix=24, etime="1/8"),
    prog("Elastic Words", voicea="FM Voice", voiceb="FM Voice", vowel=20, fmratio=0.5, fmindex=48, fmenv=70, singers="1", mode="Legato", glide=80, lfo1=1.6, dest1="Vowel", motion=62, space=18),
    # ---- waves, plucks, mouth ----
    prog("Vowel Sweep", voicea="Vowel Wave", voiceb="Wave Scan", morph=35, scan=70, scanrate=0.4, singers="4", detune=45, atk=300, rel=1500, space=55, filter=-10, lfo2=0.2),
    prog("Talking Pad", voicea="Wave Scan", voiceb="Soft", morph=40, scan=90, scanrate=1.2, singers="3", detune=30, atk=120, rel=800, space=45),
    prog("Ba Da Doo", voicea="Pluck", voiceb="Pluck", vowel=50, pluck=300, singers="2", detune=14, atk=3, sus=40, rel=200, space=28, emix=22, etime="1/8 D"),
    prog("Plucked Harps of Tongue", voicea="Pluck", voiceb="Soft", morph=20, vowel=78, pluck=600, size=20, singers="4", harmony="Triad", cascade=20, space=54, atk=3),
    prog("Mouth Kit", voicea="Beatbox", voiceb="Beatbox", vowel=45, pluck=220, singers="1", sus=100, rel=200, space=14, rsize=28, lfo1=0.2, motion=0, vib=0),
    prog("Swarm Above", voicea="Swarm", voiceb="Swarm", vowel=64, size=14, singers="6", detune=70, atk=500, rel=1400, lfo1=0.33, dest1="Vowel", motion=40, space=58, stereo=100),
    prog("Hive Voices", voicea="Swarm", voiceb="Throat", morph=40, vowel=10, size=78, singers="4", detune=50, atk=350, rel=900, space=40, filter=-28, reso=40, lfo2=1.1, dest2="Filter"),
    # ---- played like a synth ----
    prog("Solo Lead Lady", voicea="Sung", voiceb="Opera", morph=40, vowel=50, size=24, effort=62, singers="1", mode="Legato", glide=70, scoop=80, vib=62, space=36, emix=24, etime="1/4"),
    prog("Vocal Bass", voicea="Bright", voiceb="Throat", morph=45, vowel=40, size=80, effort=70, pitcha=-24, pitchb=-12, singers="1", mode="Mono", atk=6, dec=300, sus=62, rel=140, filter=-40, reso=45, fenv=55, fdec=250, space=10, onseta="D"),
    prog("Ooh Wah Lead", voicea="Bright", voiceb="Belt", vowel=30, size=38, singers="2", detune=18, fenv=20, lfo1=2.2, dest1="Vowel", motion=50, vib=20, mode="Legato", glide=60, space=30),
    prog("Cinema Swell", voicea="Choir", voiceb="Opera", morph=50, vowel=50, size=60, singers="6", harmony="Open", detune=40, atk=1600, rel=2800, penv=0, lfo1=0.05, dest1="Effort", motion=30, space=66, rsize=92),
    prog("Scatter Words", voicea="Sung", voiceb="Grains", morph=45, vowel=45, onseta="L", onsetb="D", singers="6", cascade=75, cmode="1/16", detune=30, sus=40, dec=300, space=40, emix=36, etime="1/8 D"),
    prog("Radio Ghost", voicea="Sung", voiceb="Nasal", morph=30, vowel=65, singers="1", bits=42, srate=34, wobble=48, noise=40, filter=22, scoop=55, space=34),
    prog("Split Identity", voicea="Belt", voiceb="Sung", morph=50, vowel=62, size=48, char=65, chartype="Split", singers="2", detune=12, space=30, emix=16),
]


def main():
    levels_file = root / "tools/bank_levels.json"
    levels = json.loads(levels_file.read_text()) if levels_file.exists() else {}
    if "--level" in sys.argv:
        for line in (root / "build/levels.txt").read_text().splitlines():
            parts = line.split("\t")
            if len(parts) < 5 or parts[0] != "LEVEL":
                continue
            name, high, peak, low = parts[1], float(parts[2]), float(parts[3]), float(parts[4])
            now = levels.get(name, panel.params[0][2])
            step = min(TARGET_DB - (high + low) / 2, 20 * math.log10(PEAK_MAX / max(peak, 1e-6)))
            levels[name] = round(max(-34.0, min(5.0, now + step)), 1)
        levels_file.write_text(json.dumps(levels, indent=1) + "\n")
    names = [n for n, _ in PROGRAMS]
    assert len(set(names)) == len(names) == 48, len(names)
    out = ["// Written by tools/bank.py: do not edit.", "#pragma once", '#include "vw_params.h"', "namespace vw {",
           "struct BankValue { int id; float value; };", "struct BankProgram { const char* name; int count; BankValue values[48]; };",
           "static const BankProgram factoryBank[] = {"]
    for name, v in PROGRAMS:
        v = dict(v)
        if name in levels:
            v["volume"] = levels[name]
        for k, x in v.items():
            lo, hi = panel.params[panel.ID[k]][3:5]
            assert lo <= x <= hi, (name, k, x)
        assert len(v) <= 48 and len(name) <= 24, name
        items = ", ".join("{k%s, %gf}" % (k, x) if isinstance(x, float) and x != int(x) else "{k%s, %d}" % (k, x)
                          for k, x in v.items())
        out.append('    {"%s", %d, {%s}},' % (name, len(v), items))
    out += ["};", "}"]
    (root / "src/vw_bank.h").write_text("\n".join(out) + "\n")
    print("bank: %d programs%s" % (len(PROGRAMS), "" if levels else " (not levelled yet)"))


if __name__ == "__main__":
    main()
