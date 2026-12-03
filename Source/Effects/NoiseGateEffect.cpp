#include "NoiseGateEffect.h"
#include <cmath>

void NoiseGateEffect::prepareToPlay(double sampleRate, int /*blockSize*/)
{
    currentSampleRate = sampleRate;
    reset();
}

void NoiseGateEffect::reset()
{
    envelope = 0.0f;
    gain = 0.0f;
}

void NoiseGateEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled())
        return;

    const float openLevel = juce::Decibels::decibelsToGain(threshold.get(), -100.0f);
    const auto coefficient = [this](float milliseconds)
    {
        return (float) std::exp(-1.0 / (milliseconds * 0.001 * currentSampleRate));
    };
    const float envelopeFall = coefficient(20.0f);
    const float openCoefficient = coefficient(1.0f);
    const float closeCoefficient = coefficient(release.get());

    for (int i = 0; i < numSamples; ++i)
    {
        float level = 0.0f;
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            level = juce::jmax(level, std::abs(buffer.getSample(channel, startSample + i)));

        envelope = juce::jmax(level, envelope * envelopeFall);

        const float target = envelope >= openLevel ? 1.0f : 0.0f;
        gain = target + (gain - target) * (target > gain ? openCoefficient : closeCoefficient);

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.getWritePointer(channel, startSample)[i] *= gain;
    }
}

void NoiseGateEffect::releaseResources()
{
}
