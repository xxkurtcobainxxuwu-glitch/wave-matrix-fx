#include "Parameters.h"
#include "DSP/WaveMatrix.h"

namespace
{
juce::ParameterID pid (int id) { return { P::idStr (id), 1 }; }
std::unique_ptr<juce::RangedAudioParameter> dB (int id, const juce::String& name, float lo, float hi, float def)
{
    return std::make_unique<juce::AudioParameterFloat> (pid (id), name, juce::NormalisableRange<float> (lo, hi, 0.1f), def,
        juce::AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })
            .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue(); }));
}
std::unique_ptr<juce::RangedAudioParameter> pot (int id, const juce::String& name, float def, std::function<juce::String (float)> txt)
{
    return std::make_unique<juce::AudioParameterFloat> (pid (id), name, juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([txt] (float v, int) { return txt (v); })
            .withValueFromStringFunction ([] (const juce::String& s) { return juce::jlimit (0.0f, 1.0f, s.getFloatValue() / 10.0f); }));
}
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto clock = [] (float v) { return juce::String (v * 10.0f, 1); };      // pots shown 0..10 like the pedal's dial
    p.push_back (pot (P::rate, "Rate", 0.40f, [] (float v) { const double hz = wm::Pedal::rateHz (v); return juce::String (hz, hz < 1.0 ? 2 : 1) + " Hz"; }));
    p.push_back (pot (P::width, "Width", 0.60f, clock));
    p.push_back (pot (P::tune, "Tune / Delay", 0.50f, clock));
    p.push_back (pot (P::feedback, "Feedback", 0.40f, clock));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (pid (P::mode), "Mode", Choices::modes, 1));
    p.push_back (std::make_unique<juce::AudioParameterBool> (pid (P::blend), "Blend", true));
    p.push_back (std::make_unique<juce::AudioParameterBool> (pid (P::on), "On", true));
    p.push_back (std::make_unique<juce::AudioParameterBool> (pid (P::gateOn), "Noise Gate On", false));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (pid (P::gate), "Noise Gate Threshold",
        juce::NormalisableRange<float> (-90.0f, -30.0f, 0.1f), -62.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 0) + " dB"; })
            .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue(); })));
    p.push_back (dB (P::inGain, "Input", -18.0f, 18.0f, 0.0f));
    p.push_back (dB (P::outGain, "Output", -24.0f, 12.0f, 0.0f));
    return { p.begin(), p.end() };
}
