#pragma once

#include "EffectBase.h"
#include "EffectDsp.h"

class DistortionEffect : public EffectBase
{
public:
    juce::String getTypeId() const override { return "distortion"; }
    juce::String getName() const override { return "Distortion"; }
    void prepareToPlay(double sampleRate, int blockSize) override;
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;
    void releaseResources() override;
    std::unique_ptr<juce::Component> createExtraEditor() override;

private:
    static float shape(float input, float mix);

    EffectParameter& intensity = addParameter("intensity", "Intensity", 0.0f, 1.0f, 0.01f, 0.6f);
    PeakHold inputPeak;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DistortionEffect)

public:
    DistortionEffect() = default;
};
