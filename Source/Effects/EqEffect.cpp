#include "EqEffect.h"
#include "EffectVisuals.h"

std::array<BiquadCoefficients, 4> EqEffect::makeBands(float sr, const std::array<float, 4>& gainsDb)
{
    using AC = juce::dsp::IIR::ArrayCoefficients<float>;
    const auto g = [](float db) { return juce::Decibels::decibelsToGain(db); };
    return { AC::makeLowShelf(sr, 100.0f, 0.7f, g(gainsDb[0])),
             AC::makePeakFilter(sr, 400.0f, 1.0f, g(gainsDb[1])),
             AC::makePeakFilter(sr, 1600.0f, 1.0f, g(gainsDb[2])),
             AC::makeHighShelf(sr, 5000.0f, 0.7f, g(gainsDb[3])) };
}

std::unique_ptr<juce::Component> EqEffect::createExtraEditor()
{
    return std::make_unique<FrequencyResponseView>(*this, 18.0f, [this]
    {
        const auto filters = makeBands(FrequencyResponseView::displayRate, getGains());
        return FrequencyResponseView::Response { { filters.begin(), filters.end() }, level.get() };
    });
}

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

    const auto gains = getGains();
    if (gains != lastGains)
    {
        lastGains = gains;
        const auto coefficients = makeBands((float) sampleRate, gains);
        for (size_t i = 0; i < coefficients.size(); ++i)
            bands[i].set(coefficients[i]);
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
