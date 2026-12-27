#include "PluginProcessor.h"
#include "Presets.h"

RockMachineProcessor::RockMachineProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "WaveMatrix", createParameterLayout())
{
    for (int i = 0; i < P::NumParams; ++i)
        params[(size_t) i] = apvts.getRawParameterValue (P::idStr (i));
    loadFactoryPreset (0);
}

bool RockMachineProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet(), in = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RockMachineProcessor::prepareToPlay (double sampleRate, int)
{
    pedal.prepare (sampleRate);
    inG.reset (sampleRate, 0.03); outG.reset (sampleRate, 0.03);
    latency = 0;
    setLatencySamples (0);
    std::fill (dryLine.begin(), dryLine.end(), 0.0f); dryPos = 0;
    mixG.reset (sampleRate, 0.012); mixG.setCurrentAndTargetValue (param (P::on) > 0.5f ? 1.0f : 0.0f);
    wasBypassed = false;
    const float sr = (float) sampleRate;
    gEnvRel = 1.0f - std::exp (-1.0f / (0.040f * sr));
    gEnvAtt = 1.0f - std::exp (-1.0f / (0.002f * sr));
    gAtt    = 1.0f - std::exp (-1.0f / (0.0008f * sr));
    gRel    = 1.0f - std::exp (-1.0f / (0.120f * sr));
    gHoldLen = 0.045f * sr;
    gEnv = 0.0f; gGain = 1.0f; gHold = 0.0f;
}

void RockMachineProcessor::gateBlock (const float* key, float* wet, int n)
{
    const float thrDb = param (P::gate);
    if (param (P::gateOn) < 0.5f) { for (int i = 0; i < n; ++i) gGain += (1.0f - gGain) * gAtt; return; }
    const float open = juce::Decibels::decibelsToGain (thrDb), close = open * 0.5f;   // 6 dB hysteresis
    for (int i = 0; i < n; ++i)
    {
        // RMS detector: fast rise (2 ms) so picking opens it at once, slower fall (40 ms)
        const float p2 = key[i] * key[i];
        gEnv += (p2 - gEnv) * (p2 > gEnv ? gEnvAtt : gEnvRel);
        const float lvl = std::sqrt (gEnv) * 1.41421356f;     // sine-peak equivalent
        float target;
        if (lvl >= open) { target = 1.0f; gHold = gHoldLen; }
        else if (gHold > 0.0f) { target = 1.0f; gHold -= 1.0f; }
        else if (lvl >= close) target = gGain > 0.5f ? 1.0f : 0.0f;    // hysteresis band: keep the current state
        else target = 0.0f;                                             // closes with a smooth fade (release), like a Boss NS-2
        gGain += (target - gGain) * (target > gGain ? gAtt : gRel);
        wet[i] *= gGain;
    }
}

void RockMachineProcessor::processChunk (float* x, int n)
{
    const bool on = param (P::on) > 0.5f;
    wm::Pedal::Settings s;
    s.rate = param (P::rate); s.width = param (P::width); s.tune = param (P::tune); s.feedback = param (P::feedback);
    s.mode = juce::roundToInt (param (P::mode)); s.blend = param (P::blend) > 0.5f;
    pedal.set (s);
    mixG.setTargetValue (on ? 1.0f : 0.0f);
    float dry[kChunk];
    for (int i = 0; i < n; ++i) dry[i] = x[i];
    // the LFO and bucket brigade keep running in bypass, so switching on is seamless
    pedal.process (x, n);
    for (int i = 0; i < n; ++i) { const float m = mixG.getNextValue(); x[i] = dry[i] + (x[i] - dry[i]) * m; }
    gateBlock (dry, x, n);
    lfoMeter = (float) pedal.lfoValue();
}

void RockMachineProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels(), N = buffer.getNumSamples();
    inG.setTargetValue (juce::Decibels::decibelsToGain (param (P::inGain)));
    outG.setTargetValue (juce::Decibels::decibelsToGain (param (P::outGain)));
    float pkIn = 0.0f, pkOut = 0.0f;
    for (int start = 0; start < N; start += kChunk)
    {
        const int n = std::min (kChunk, N - start);
        for (int i = 0; i < n; ++i)
        {
            float s = buffer.getSample (0, start + i);
            if (nIn > 1) s = 0.5f * (s + buffer.getSample (1, start + i));
            mono[i] = s * inG.getNextValue();
            pkIn = std::max (pkIn, std::abs (mono[i]));
        }
        processChunk (mono, n);
        for (int i = 0; i < n; ++i)
        {
            float y = mono[i] * outG.getNextValue();
            if (! std::isfinite (y)) y = 0.0f;
            y = juce::jlimit (-1.5f, 1.5f, y);
            pkOut = std::max (pkOut, std::abs (y));
            for (int c = 0; c < nOut; ++c) buffer.setSample (c, start + i, y);
        }
    }
    inLevel = std::max (pkIn, inLevel.load() * 0.9f);
    outLevel = std::max (pkOut, outLevel.load() * 0.9f);
}

// ---- presets -----------------------------------------------------------------------
int RockMachineProcessor::getNumPrograms() { return (int) getFactoryPresets().size(); }
const juce::String RockMachineProcessor::getProgramName (int i)
{
    const auto& p = getFactoryPresets();
    return juce::isPositiveAndBelow (i, (int) p.size()) ? juce::String (p[(size_t) i].name) : juce::String();
}
void RockMachineProcessor::setCurrentProgram (int i) { loadFactoryPreset (i); }

void RockMachineProcessor::loadFactoryPreset (int index)
{
    const auto& presets = getFactoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size())) return;
    currentPreset = index;
    const auto& pr = presets[(size_t) index];
    auto setv = [this] (int id, float plain) { auto* p = apvts.getParameter (P::idStr (id)); p->setValueNotifyingHost (p->convertTo0to1 (plain)); };
    setv (P::rate, pr.rate); setv (P::width, pr.width); setv (P::tune, pr.tune); setv (P::feedback, pr.feedback);
    setv (P::mode, (float) pr.mode); setv (P::blend, (float) pr.blend); setv (P::on, 1.0f);
    apvts.state.setProperty ("presetName", pr.name, nullptr);
    apvts.state.setProperty ("presetFile", "", nullptr);
}

juce::Array<juce::File> RockMachineProcessor::userPresets() const
{
    auto files = userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.wmpreset");
    files.sort();
    return files;
}

juce::File RockMachineProcessor::userPresetFolder()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Wave Matrix Presets");
    d.createDirectory();
    return d;
}

bool RockMachineProcessor::savePresetToFile (const juce::File& f)
{
    apvts.state.setProperty ("presetName", f.getFileNameWithoutExtension(), nullptr);
    juce::XmlElement xml ("WaveMatrixPreset");
    for (int id : { P::rate, P::width, P::tune, P::feedback, P::mode, P::blend })
        xml.setAttribute (P::idStr (id), (double) param (id));
    return xml.writeTo (f);
}

bool RockMachineProcessor::loadPresetFromFile (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName ("WaveMatrixPreset")) return false;
    for (int id : { P::rate, P::width, P::tune, P::feedback, P::mode, P::blend })
        if (xml->hasAttribute (P::idStr (id)))
        {
            auto* p = apvts.getParameter (P::idStr (id));
            p->setValueNotifyingHost (p->convertTo0to1 ((float) xml->getDoubleAttribute (P::idStr (id))));
        }
    apvts.state.setProperty ("presetName", f.getFileNameWithoutExtension(), nullptr);
    apvts.state.setProperty ("presetFile", f.getFullPathName(), nullptr);
    return true;
}

void RockMachineProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, destData);
}

void RockMachineProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RockMachineProcessor(); }
