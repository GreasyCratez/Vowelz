// The Volume (parameter 0, in its own units) of every program, measured on the finished plugin so that this
// plugin matches the other GreasyCratez instruments. Applied last: it replaces the Volume the bank gives, so after a
// sound change measure again and write this file again; the bank's own level step no longer decides the Volume.
// Saved projects keep their own Volume. Programs that are not listed keep the bank's. MIT, (c) 2026 GreasyCratez.
#pragma once
#include <cstring>
#include <vector>

namespace gclev
{
struct Level { const char* name; float volume; };
static const Level kLevels[] = {
    {"First Breath", -12.4f},
    {"Cathedral Dawn", -15.4f},
    {"Lullaby Close", -13.4f},
    {"Opera House", -16.7f},
    {"Belt It Out", -18.4f},
    {"Deep Brothers", -12.0f},
    {"Small Angels", -12.9f},
    {"Ask and Answer", -15.1f},
    {"Harmony Road", -12.8f},
    {"Fifths Over Stone", -18.6f},
    {"Cluster Cloud", -18.8f},
    {"Octave Procession", -16.1f},
    {"Secret in the Dark", -13.4f},
    {"Ghost Lantern", -14.1f},
    {"Humming Hall", -13.1f},
    {"Morning Nose", -13.5f},
    {"Sigh Pad", -12.8f},
    {"Soft Wordless", -5.8f},
    {"Steppe Drone", -11.7f},
    {"Whistle Over Drone", -14.0f},
    {"Monk Stairs", -17.5f},
    {"Creak and Grumble", -14.2f},
    {"Old Door Choir", -18.7f},
    {"Glass Memory", -14.0f},
    {"Frozen Syllable", -18.2f},
    {"Stretched Hymn", -14.4f},
    {"Pulse Tongue", -12.0f},
    {"Little Folk", -11.7f},
    {"Backwards Choir", -11.6f},
    {"Bell That Says Ah", -13.9f},
    {"Choir of Tines", -7.6f},
    {"Growl Beast", -12.0f},
    {"Robot Heart", -13.2f},
    {"Elastic Words", -7.8f},
    {"Vowel Sweep", -14.9f},
    {"Talking Pad", -13.4f},
    {"Ba Da Doo", -11.4f},
    {"Plucked Harps of Tongue", -15.4f},
    {"Swarm Above", -12.5f},
    {"Hive Voices", -13.8f},
    {"Solo Lead Lady", -9.8f},
    {"Vocal Bass", -11.2f},
    {"Ooh Wah Lead", -8.1f},
    {"Cinema Swell", -16.9f},
    {"Scatter Words", -7.2f},
    {"Radio Ghost", -13.4f},
    {"Split Identity", -15.7f},
};

inline std::vector<float> level(const char* name, std::vector<float> v)
{
    for (const Level& l : kLevels)
        if (!v.empty() && std::strcmp(l.name, name) == 0) { v[0] = l.volume; break; }
    return v;
}
}
