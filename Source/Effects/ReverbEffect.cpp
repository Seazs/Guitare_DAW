#include "ReverbEffect.h"

void ReverbEffect::prepareToPlay(double sampleRate, int /*blockSize*/)
{
    reverb.setSampleRate(sampleRate);
    reverb.reset();
}

void ReverbEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled())
        return;

    const float mix = juce::jlimit(0.0f, 1.0f, intensity.get());

    juce::Reverb::Parameters params;
    params.roomSize = 0.2f + (0.7f * mix);
    params.damping = 0.25f + (0.55f * mix);
    params.wetLevel = 0.05f + (0.55f * mix);
    params.dryLevel = 1.0f;
    params.width = 1.0f;
    params.freezeMode = 0.0f;

    reverb.setParameters(params);

    if (buffer.getNumChannels() >= 2)
    {
        reverb.processStereo(buffer.getWritePointer(0, startSample),
                             buffer.getWritePointer(1, startSample),
                             numSamples);
    }
    else if (buffer.getNumChannels() == 1)
    {
        reverb.processMono(buffer.getWritePointer(0, startSample), numSamples);
    }
}

void ReverbEffect::releaseResources()
{
    reverb.reset();
}

void ReverbEffect::reset()
{
    reverb.reset();
}
