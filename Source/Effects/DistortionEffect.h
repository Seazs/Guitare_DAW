#pragma once

#include "EffectBase.h"

class DistortionEffect : public EffectBase
{
public:
    juce::String getTypeId() const override { return "distortion"; }
    juce::String getName() const override { return "Distortion"; }
    void prepareToPlay(double sampleRate, int blockSize) override;
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;
    void releaseResources() override;

private:
    EffectParameter& intensity = addParameter("intensity", "Intensity", 0.0f, 1.0f, 0.01f, 0.6f);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DistortionEffect)

public:
    DistortionEffect() = default;
};
