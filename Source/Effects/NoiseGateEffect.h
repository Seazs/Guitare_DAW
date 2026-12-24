#pragma once

#include "EffectBase.h"
#include "EffectDsp.h"

class NoiseGateEffect : public EffectBase
{
public:
    juce::String getTypeId() const override { return "gate"; }
    juce::String getName() const override { return "Noise Gate"; }
    void prepareToPlay(double sampleRate, int blockSize) override;
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;
    void releaseResources() override;
    void reset() override;
    std::unique_ptr<juce::Component> createExtraEditor() override;

private:
    EffectParameter& threshold = addParameter("threshold", "Threshold", -90.0f, 0.0f, 0.5f, -55.0f, " dB");
    EffectParameter& release = addParameter("release", "Release", 5.0f, 1000.0f, 1.0f, 100.0f, " ms");

    double currentSampleRate = 44100.0;
    float envelope = 0.0f;
    float gain = 0.0f;
    PeakHold inputPeak, openAmount;     // for the picture

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NoiseGateEffect)

public:
    NoiseGateEffect() = default;
};
