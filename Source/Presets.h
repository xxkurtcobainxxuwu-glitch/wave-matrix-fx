#pragma once
#include <vector>

// Factory presets. Pots 0..1 (shown 0..10). mode: 0 FILTER MATRIX 1 FLANGE 2 CHORUS 3 DOUBLE TRACK. TUNE is reversed (1 = shortest delay).
struct FactoryPreset { const char* name; float rate, width, tune, feedback; int mode; int blend; };

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> p = {
        { "Grunge Flange",       0.32f, 0.75f, 0.55f, 0.62f, 1, 1 },
        { "Liquid Solo",     0.22f, 0.65f, 0.45f, 0.70f, 1, 1 },
        { "Swirl Machine",    0.55f, 0.80f, 0.60f, 0.55f, 1, 1 },
        { "Jet Plane",                     0.18f, 1.00f, 0.70f, 0.85f, 1, 1 },
        { "Metal Chime (Filter Matrix)",   0.00f, 0.50f, 0.70f, 0.75f, 0, 1 },
        { "Hollow Comb",                   0.00f, 0.50f, 0.35f, 0.55f, 0, 1 },
        { "Squeal Machine",                0.00f, 0.50f, 0.80f, 1.00f, 0, 1 },
        { "Lush Chorus",                   0.45f, 0.70f, 0.50f, 0.15f, 2, 1 },
        { "12-String Shimmer",             0.60f, 0.45f, 0.70f, 0.25f, 2, 1 },
        { "Seasick Vibrato",               0.50f, 0.85f, 0.75f, 0.00f, 2, 0 },
        { "Leslie Spin",                   0.80f, 0.60f, 0.65f, 0.20f, 2, 0 },
        { "Slapback",                      0.00f, 0.00f, 0.55f, 0.00f, 3, 1 },
        { "Double Track (ADT)",            0.00f, 0.00f, 0.85f, 0.00f, 3, 1 },
        { "Rockabilly Repeats",            0.00f, 0.00f, 0.35f, 0.55f, 3, 1 },
    };
    return p;
}
