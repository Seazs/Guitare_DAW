#include "Overdrive.h"
#include "EffectVisuals.h"

void OverdriveEffect::prepareToPlay(double /*sampleRate*/, int /*blockSize*/)
{
}

// Two-Stage Quadratic Soft Clipping (from the paper)
float twoStageQuadraticClip(float x)
{
    const float absX = std::abs(x);
    const float sign = (x > 0.0f) - (x < 0.0f);

    if (absX > 2.0f / 3.0f)
        return sign;
    else if (absX >= 1.0f / 3.0f)
    {
        const float term = 2.0f - 3.0f * absX;
        return sign * (3.0f - term * term) / 3.0f;
    }
    else
        return 2.0f * x;
}

// Hyperbolic tangent - smooth, warm overdrive
float tanhClip(float x)
{
    return std::tanh(x);
}

// Arctangent - similar to tanh, slightly different character
float atanClip(float x)
{
    return std::atan(x) * (2.0f / juce::MathConstants<float>::pi);
}

// Cubic soft clipping - common tube amp approximation
float cubicClip(float x)
{
    if (x > 1.0f) return 2.0f / 3.0f;
    if (x < -1.0f) return -2.0f / 3.0f;
    return x - (x * x * x) / 3.0f;
}

// Hard clipping - aggressive, harsh
float hardClip(float x)
{
    return juce::jlimit(-1.0f, 1.0f, x);
}

// Asymmetric soft clipping - adds even harmonics like real tubes
float asymmetricClip(float x)
{
    if (x > 0.0f)
        return std::tanh(x);
    else
        return std::tanh(x * 0.5f) * 2.0f;
}

float OverdriveEffect::shape(float dry, int clippingType, float mix)
{
    // Drive: amplify signal BEFORE clipping (1x to 50x gain)
    const float driven = dry * (1.0f + (mix * 49.0f));

    float clipped = 0.0f;
    if (clippingType == 1)
        clipped = twoStageQuadraticClip(driven);
    else if (clippingType == 2)
        clipped = tanhClip(driven);
    else if (clippingType == 3)
        clipped = atanClip(driven);
    else if (clippingType == 4)
        clipped = cubicClip(driven);
    else if (clippingType == 5)
        clipped = hardClip(driven);
    else if (clippingType == 6)
        clipped = asymmetricClip(driven);

    // Output level compensation (clipping makes it louder)
    const float outputGain = 0.7f;
    return (dry * (1.0f - mix) + clipped * mix) * outputGain;
}

std::unique_ptr<juce::Component> OverdriveEffect::createExtraEditor()
{
    // The asymmetric type reaches -1.4.
    return std::make_unique<ClippingCurveView>(*this, inputPeak, 1.5f, [this](float x)
    {
        return shape(x, juce::roundToInt(clipping.get()) + 1, intensity.get());
    });
}

void OverdriveEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled())
        return;

    const int clippingType = juce::roundToInt(clipping.get()) + 1;
    const float mix = juce::jlimit(0.0f, 1.0f, intensity.get());
    inputPeak.push(buffer.getMagnitude(startSample, numSamples));

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer(channel, startSample);

        for (int i = 0; i < numSamples; ++i)
            samples[i] = shape(samples[i], clippingType, mix);
    }
}

void OverdriveEffect::releaseResources()
{
}
