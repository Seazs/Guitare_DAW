#include "DistortionEffect.h"

void DistortionEffect::prepareToPlay(double /*sampleRate*/, int /*blockSize*/)
{
}

void DistortionEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled())
        return;

    const float mix = juce::jlimit(0.0f, 1.0f, intensity.get());

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer(channel, startSample);

        for (int i = 0; i < numSamples; ++i)
        {
            const float input = samples[i];
            const float drive = 1.0f + (mix * 29.0f);
            const float distorted = std::tanh(input * drive);
            samples[i] = juce::jmap(mix, input, distorted);
        }
    }
}

void DistortionEffect::releaseResources()
{
}
