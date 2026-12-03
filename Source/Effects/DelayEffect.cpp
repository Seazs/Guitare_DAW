#include "DelayEffect.h"

void DelayEffect::prepareToPlay(double sampleRate, int /*blockSize*/)
{
    currentSampleRate = sampleRate;
    const int maxDelaySamples = static_cast<int>(2.0 * currentSampleRate) + 2;

    delayBuffer.setSize(2, juce::jmax(1, maxDelaySamples));
    delayBuffer.clear();
    writePosition = 0;
}

void DelayEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled())
        return;

    const float mix = juce::jlimit(0.0f, 1.0f, intensity.get());
    const int numChannels = juce::jmin(buffer.getNumChannels(), delayBuffer.getNumChannels());
    const int bufferLength = delayBuffer.getNumSamples();

    if (numChannels == 0 || bufferLength == 0)
        return;

    const int delaySamples = juce::jlimit(1, bufferLength - 1,
        static_cast<int>(delayTime.get() * currentSampleRate));

    for (int i = 0; i < numSamples; ++i)
    {
        const int readPosition = (writePosition + bufferLength - delaySamples) % bufferLength;

        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto* samples = buffer.getWritePointer(channel, startSample);
            auto* delayData = delayBuffer.getWritePointer(channel);

            const float input = samples[i];
            const float delayedSample = delayData[readPosition];

            delayData[writePosition] = input + (delayedSample * feedback);
            samples[i] = input + (delayedSample * mix);
        }

        writePosition = (writePosition + 1) % bufferLength;
    }
}

void DelayEffect::releaseResources()
{
    delayBuffer.setSize(0, 0);
    writePosition = 0;
}

void DelayEffect::reset()
{
    delayBuffer.clear();
}
