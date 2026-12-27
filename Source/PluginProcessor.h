#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Parameters.h"
#include "DSP/WaveMatrix.h"

class RockMachineProcessor : public juce::AudioProcessor
{
public:
    RockMachineProcessor();
    ~RockMachineProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Wave Matrix"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.6; }
    float lfo() const { return lfoMeter.load(); }

    int getNumPrograms() override;
    int getCurrentProgram() override { return juce::jmax (0, currentPreset); }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // presets
    void loadFactoryPreset (int index);
    bool savePresetToFile (const juce::File&);
    bool loadPresetFromFile (const juce::File&);
    juce::String getPresetName() const { return apvts.state.getProperty ("presetName", "Init").toString(); }
    static juce::File userPresetFolder();
    juce::Array<juce::File> userPresets() const;
    juce::File currentUserPreset() const { return juce::File (apvts.state.getProperty ("presetFile", "").toString()); }

    float param (int id) const { return params[(size_t) id]->load(); }
    void setParam (int id, float plain) { auto* p = apvts.getParameter (P::idStr (id)); p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (plain)); p->endChangeGesture(); }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, lfoMeter { 0.0f };

private:
    void processChunk (float* mono, int n);
    std::array<std::atomic<float>*, P::NumParams> params {};
    wm::Pedal pedal;
    juce::SmoothedValue<float> inG, outG, mixG;
    std::array<float, 64> dryLine {};
    int dryPos = 0, latency = 0;
    bool wasBypassed = false;
    // noise gate (downward expander keyed from the guitar input)
    float gEnv = 0.0f, gGain = 0.0f, gHold = 0.0f, gEnvRel = 0.0f, gEnvAtt = 0.0f, gAtt = 0.0f, gRel = 0.0f, gHoldLen = 0.0f;
    void gateBlock (const float* key, float* wet, int n);
    int currentPreset = 0;
    static constexpr int kChunk = 64;
    float mono[kChunk] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RockMachineProcessor)
};
