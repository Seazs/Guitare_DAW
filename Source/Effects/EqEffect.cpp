#include "EqEffect.h"

void EqEffect::prepareToPlay(double newSampleRate, int)
{
    sampleRate = newSampleRate;
    for (auto& band : bands)
        band.prepare(sampleRate);
    lastGains.fill(99.0f);
    levelSmoothed.reset(sampleRate, 0.03);
    levelSmoothed.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(level.get()));
}

void EqEffect::reset()
{
    for (auto& band : bands)
        band.reset();
}

void EqEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled())
        return;

    using AC = juce::dsp::IIR::ArrayCoefficients<float>;
    const std::array<float, 4> gains { low.get(), lowMid.get(), highMid.get(), high.get() };
    if (gains != lastGains)
    {
        lastGains = gains;
        const float sr = (float) sampleRate;
        const auto g = [](float db) { return juce::Decibels::decibelsToGain(db); };
        bands[0].set(AC::makeLowShelf(sr, 100.0f, 0.7f, g(gains[0])));
        bands[1].set(AC::makePeakFilter(sr, 400.0f, 1.0f, g(gains[1])));
        bands[2].set(AC::makePeakFilter(sr, 1600.0f, 1.0f, g(gains[2])));
        bands[3].set(AC::makeHighShelf(sr, 5000.0f, 0.7f, g(gains[3])));
    }

    for (auto& band : bands)
        band.process(buffer, startSample, numSamples);

    levelSmoothed.setTargetValue(juce::Decibels::decibelsToGain(level.get()));
    const int channels = juce::jmin(2, buffer.getNumChannels());
    for (int i = 0; i < numSamples; ++i)
    {
        const float l = levelSmoothed.getNextValue();
        for (int c = 0; c < channels; ++c)
            buffer.getWritePointer(c, startSample)[i] *= l;
    }
}
