#pragma once

#include "EffectBase.h"

// Evens out the level: loud notes are turned down, then everything is brought back up.
class CompressorEffect : public EffectBase
{
public:
    CompressorEffect() = default;

    juce::String getTypeId() const override { return "compressor"; }
    juce::String getName() const override { return "Compressor"; }
    void prepareToPlay(double sampleRate, int blockSize) override;
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;
    void releaseResources() override {}
    void reset() override { reductionDb = 0.0f; }

    // UI: how much the level is turned down now, in dB (positive)
    float getReduction() const { return currentReduction.load(); }

private:
    EffectParameter& threshold = addParameter("threshold", "Threshold", -60.0f, 0.0f, 0.5f, -24.0f, " dB");
    EffectParameter& ratio = addParameter("ratio", "Ratio", 1.0f, 20.0f, 0.1f, 4.0f, ":1");
    EffectParameter& attack = addParameter("attack", "Attack", 0.5f, 100.0f, 0.5f, 8.0f, " ms");
    EffectParameter& release = addParameter("release", "Release", 20.0f, 1000.0f, 5.0f, 150.0f, " ms");
    EffectParameter& makeup = addParameter("makeup", "Makeup", 0.0f, 24.0f, 0.5f, 6.0f, " dB");
    EffectParameter& mix = addParameter("mix", "Mix", 0.0f, 100.0f, 1.0f, 100.0f, " %");

    double sampleRate = 44100.0;
    float reductionDb = 0.0f;
    std::atomic<float> currentReduction { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CompressorEffect)
};
