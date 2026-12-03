#pragma once

#include "EffectBase.h"

class ReverbEffect : public EffectBase
{
public:
    juce::String getTypeId() const override { return "reverb"; }
    juce::String getName() const override { return "Reverb"; }
    void prepareToPlay(double sampleRate, int blockSize) override;
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;
    void releaseResources() override;
    void reset() override;

private:
    EffectParameter& intensity = addParameter("intensity", "Intensity", 0.0f, 1.0f, 0.01f, 0.3f);
    juce::Reverb reverb;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ReverbEffect)

public:
    ReverbEffect() = default;
};
