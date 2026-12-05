#include "ChorusEffect.h"

void ChorusEffect::prepareToPlay(double sampleRate, int blockSize)
{
    chorus.prepare({ sampleRate, (juce::uint32) juce::jmax(1, blockSize), 2 });
    chorus.setCentreDelay(7.0f);
    chorus.setFeedback(0.0f);
    chorus.reset();
}

void ChorusEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled())
        return;

    chorus.setRate(rate.get());
    chorus.setDepth(depth.get() / 100.0f);
    chorus.setMix(mix.get() / 100.0f);

    juce::dsp::AudioBlock<float> block(buffer.getArrayOfWritePointers(),
                                       (size_t) juce::jmin(2, buffer.getNumChannels()),
                                       (size_t) startSample, (size_t) numSamples);
    chorus.process(juce::dsp::ProcessContextReplacing<float>(block));
}
