#pragma once

#include "EffectBase.h"
#include "EffectDsp.h"

// Four-band EQ: bass and treble shelves, two middle bands
class EqEffect : public EffectBase
{
public:
    EqEffect() = default;

    juce::String getTypeId() const override { return "eq"; }
    juce::String getName() const override { return "EQ"; }
    void prepareToPlay(double sampleRate, int blockSize) override;
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;
    void releaseResources() override {}
    void reset() override;
    std::unique_ptr<juce::Component> createExtraEditor() override;

private:
    static std::array<BiquadCoefficients, 4> makeBands(float sampleRate, const std::array<float, 4>& gainsDb);
    std::array<float, 4> getGains() const { return { low.get(), lowMid.get(), highMid.get(), high.get() }; }

    EffectParameter& low = addParameter("low", "100 Hz", -12.0f, 12.0f, 0.5f, 0.0f, " dB");
    EffectParameter& lowMid = addParameter("lowMid", "400 Hz", -12.0f, 12.0f, 0.5f, 0.0f, " dB");
    EffectParameter& highMid = addParameter("highMid", "1.6 kHz", -12.0f, 12.0f, 0.5f, 0.0f, " dB");
    EffectParameter& high = addParameter("high", "5 kHz", -12.0f, 12.0f, 0.5f, 0.0f, " dB");
    EffectParameter& level = addParameter("level", "Level", -12.0f, 12.0f, 0.5f, 0.0f, " dB");

    double sampleRate = 44100.0;
    StereoBiquad bands[4];
    std::array<float, 4> lastGains { 99, 99, 99, 99 };
    juce::SmoothedValue<float> levelSmoothed;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EqEffect)
};
