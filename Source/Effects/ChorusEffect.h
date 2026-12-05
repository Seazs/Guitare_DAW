#pragma once

#include "EffectBase.h"

class ChorusEffect : public EffectBase
{
public:
    ChorusEffect() = default;

    juce::String getTypeId() const override { return "chorus"; }
    juce::String getName() const override { return "Chorus"; }
    void prepareToPlay(double sampleRate, int blockSize) override;
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;
    void releaseResources() override {}
    void reset() override { chorus.reset(); }

private:
    EffectParameter& rate = addParameter("rate", "Rate", 0.05f, 5.0f, 0.05f, 0.8f, " Hz");
    EffectParameter& depth = addParameter("depth", "Depth", 0.0f, 100.0f, 1.0f, 35.0f, " %");
    EffectParameter& mix = addParameter("mix", "Mix", 0.0f, 100.0f, 1.0f, 50.0f, " %");

    juce::dsp::Chorus<float> chorus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChorusEffect)
};
