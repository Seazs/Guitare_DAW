#pragma once

#include "EffectBase.h"
#include "EffectDsp.h"

class OverdriveEffect : public EffectBase
{
public:
    juce::String getTypeId() const override { return "overdrive"; }
    juce::String getName() const override { return "Overdrive"; }
    void prepareToPlay(double sampleRate, int blockSize) override;
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;
    void releaseResources() override;
    std::unique_ptr<juce::Component> createExtraEditor() override;

private:
    static float shape(float dry, int clippingType, float mix);

    EffectParameter& intensity = addParameter("intensity", "Intensity", 0.0f, 1.0f, 0.01f, 0.6f);
    EffectParameter& clipping = addChoice("clipping", "Clipping",
        { "Two-Stage Quadratic", "Tanh", "Arctangent", "Cubic", "Hard", "Asymmetric" }, 0);
    PeakHold inputPeak;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OverdriveEffect)

public:
    OverdriveEffect() = default;
};
