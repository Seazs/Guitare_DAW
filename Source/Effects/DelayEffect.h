#pragma once

#include "EffectBase.h"

class DelayEffect : public EffectBase
{
public:
    juce::String getTypeId() const override { return "delay"; }
    juce::String getName() const override { return "Delay"; }
    void prepareToPlay(double sampleRate, int blockSize) override;
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;
    void releaseResources() override;
    void reset() override;

private:
    EffectParameter& intensity = addParameter("intensity", "Intensity", 0.0f, 1.0f, 0.01f, 0.35f);
    EffectParameter& delayTime = addParameter("time", "Time", 0.1f, 2.0f, 0.01f, 0.4f, " s");

    juce::AudioBuffer<float> delayBuffer;
    int writePosition = 0;
    double currentSampleRate = 44100.0;
    static constexpr float feedback = 0.45f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DelayEffect)

public:
    DelayEffect() = default;
};
