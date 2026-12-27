#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

#define RM_PARAM_LIST(X) \
    X(rate,"rate") X(width,"width") X(tune,"tune") X(feedback,"feedback") X(mode,"mode") X(blend,"blend") X(on,"on") \
    X(gateOn,"gate_on") X(gate,"gate") X(inGain,"in_gain") X(outGain,"out_gain")

namespace P
{
enum Id
{
#define RM_ENUM(name, str) name,
    RM_PARAM_LIST (RM_ENUM)
#undef RM_ENUM
    NumParams
};
inline const char* idStr (int id)
{
    static const char* ids[] = {
#define RM_STR(name, str) str,
        RM_PARAM_LIST (RM_STR)
#undef RM_STR
    };
    return ids[id];
}
}

namespace Choices
{
    inline const juce::StringArray modes { "Filter Matrix", "Flange", "Chorus", "Double Track" };
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
