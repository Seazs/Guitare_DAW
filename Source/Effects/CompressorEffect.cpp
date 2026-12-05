#include "CompressorEffect.h"
#include <cmath>

void CompressorEffect::prepareToPlay(double newSampleRate, int)
{
    sampleRate = newSampleRate;
    reset();
}

void CompressorEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled())
    {
        currentReduction.store(0.0f);
        return;
    }

    const int channels = juce::jmin(2, buffer.getNumChannels());
    const float thresholdDb = threshold.get();
    const float slope = 1.0f - 1.0f / juce::jmax(1.0f, ratio.get());
    const float attackCoefficient = std::exp(-1.0f / (0.001f * attack.get() * (float) sampleRate));
    const float releaseCoefficient = std::exp(-1.0f / (0.001f * release.get() * (float) sampleRate));
    const float makeupGain = juce::Decibels::decibelsToGain(makeup.get());
    const float wet = mix.get() / 100.0f;
    constexpr float knee = 6.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        // Both channels share one detector, so the stereo image does not move.
        float peak = 0.0f;
        for (int c = 0; c < channels; ++c)
            peak = juce::jmax(peak, std::abs(buffer.getSample(c, startSample + i)));

        const float levelDb = juce::Decibels::gainToDecibels(peak, -120.0f);
        const float over = levelDb - thresholdDb;
        float target = 0.0f;
        if (over > knee * 0.5f)
            target = slope * over;
        else if (over > -knee * 0.5f)
            target = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);

        const float coefficient = target > reductionDb ? attackCoefficient : releaseCoefficient;
        reductionDb = target + coefficient * (reductionDb - target);

        const float gain = juce::Decibels::decibelsToGain(-reductionDb) * makeupGain;
        for (int c = 0; c < channels; ++c)
        {
            auto* data = buffer.getWritePointer(c, startSample);
            data[i] = data[i] * (1.0f - wet) + data[i] * gain * wet;
        }
    }

    currentReduction.store(reductionDb);
}
