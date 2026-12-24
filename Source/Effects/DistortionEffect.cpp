#include "DistortionEffect.h"
#include "EffectVisuals.h"

float DistortionEffect::shape(float input, float mix)
{
    const float drive = 1.0f + (mix * 29.0f);
    return juce::jmap(mix, input, std::tanh(input * drive));
}

std::unique_ptr<juce::Component> DistortionEffect::createExtraEditor()
{
    return std::make_unique<ClippingCurveView>(*this, inputPeak, 1.1f,
                                               [this](float x) { return shape(x, intensity.get()); });
}

void DistortionEffect::prepareToPlay(double /*sampleRate*/, int /*blockSize*/)
{
}

void DistortionEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled())
        return;

    const float mix = juce::jlimit(0.0f, 1.0f, intensity.get());
    inputPeak.push(buffer.getMagnitude(startSample, numSamples));

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer(channel, startSample);

        for (int i = 0; i < numSamples; ++i)
            samples[i] = shape(samples[i], mix);
    }
}

void DistortionEffect::releaseResources()
{
}
