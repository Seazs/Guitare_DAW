#pragma once

#include <JuceHeader.h>
#include <array>

// A biquad for two channels whose settings can change on the audio thread
// without allocating: the coefficient storage is created in prepare().
struct StereoBiquad
{
    std::array<juce::dsp::IIR::Filter<float>, 2> filters;

    void prepare(double sampleRate)
    {
        for (auto& filter : filters)
        {
            filter.coefficients = new juce::dsp::IIR::Coefficients<float>(
                juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter(sampleRate, 1000.0f, 0.7f, 1.0f));
            filter.reset();
        }
    }

    void set(const std::array<float, 6>& coefficients)
    {
        for (auto& filter : filters)
            *filter.coefficients = coefficients;
    }

    void reset()
    {
        for (auto& filter : filters)
            filter.reset();
    }

    void process(juce::AudioBuffer<float>& buffer, int start, int count)
    {
        const int channels = juce::jmin(2, buffer.getNumChannels());
        for (int c = 0; c < channels; ++c)
        {
            auto* data = buffer.getWritePointer(c, start);
            auto& filter = filters[(size_t) c];
            for (int i = 0; i < count; ++i)
                data[i] = filter.processSample(data[i]);
        }
    }

    void process(juce::dsp::AudioBlock<float>& block)
    {
        const int channels = juce::jmin(2, (int) block.getNumChannels());
        for (int c = 0; c < channels; ++c)
        {
            auto* data = block.getChannelPointer((size_t) c);
            auto& filter = filters[(size_t) c];
            for (size_t i = 0; i < block.getNumSamples(); ++i)
                data[i] = filter.processSample(data[i]);
        }
    }
};

// Knob positions 0..10 with 5 as flat, turned into +/- 12 dB
inline float toneToDecibels(float knob) { return (knob - 5.0f) * 2.4f; }
