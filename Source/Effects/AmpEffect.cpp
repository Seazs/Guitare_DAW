#include "AmpEffect.h"
#include "EffectVisuals.h"
#include <cmath>

namespace
{
    // Preamp gain range in dB for each voice: { at gain 0, at gain 10 }
    constexpr float driveRange[3][2] = { { -6.0f, 14.0f }, { 6.0f, 34.0f }, { 18.0f, 50.0f } };

    // A triode-like stage: soft, and a little harder on one side, which adds even harmonics.
    inline float tubeStage(float x)
    {
        return x >= 0.0f ? std::tanh(x) : std::tanh(1.25f * x) * 0.8f;
    }
}

void AmpEffect::prepareToPlay(double newSampleRate, int blockSize)
{
    sampleRate = newSampleRate;
    preparedBlockSize = juce::jmax(1, blockSize);

    oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
        2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampling->initProcessing((size_t) preparedBlockSize);

    for (auto* filter : { &tighten, &bassFilter, &middleFilter, &trebleFilter, &presenceFilter, &fizz })
        filter->prepare(sampleRate);

    // Low-pass between the two stages, at the oversampled rate
    interStageCoefficient = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * 6500.0f / (float) (sampleRate * 2.0));

    driveSmoothed.reset(sampleRate, 0.03);
    outputSmoothed.reset(sampleRate, 0.03);
    lastTone.fill(-1.0f);
    updateTone();
    driveSmoothed.setCurrentAndTargetValue(driveSmoothed.getTargetValue());
    outputSmoothed.setCurrentAndTargetValue(outputSmoothed.getTargetValue());
    reset();
}

void AmpEffect::reset()
{
    for (auto* filter : { &tighten, &bassFilter, &middleFilter, &trebleFilter, &presenceFilter, &fizz })
        filter->reset();
    if (oversampling != nullptr)
        oversampling->reset();
    interStage.fill(0.0f);
}

std::array<BiquadCoefficients, 6> AmpEffect::makeToneFilters(float sr) const
{
    using AC = juce::dsp::IIR::ArrayCoefficients<float>;
    const auto g = [](float db) { return juce::Decibels::decibelsToGain(db); };
    return { AC::makeHighPass(sr, getVoice() == 2 ? 110.0f : 75.0f, 0.7f),
             AC::makeLowShelf(sr, 110.0f, 0.7f, g(toneToDecibels(bass.get()))),
             // Many amps scoop the middle a little: the knob is centred slightly below flat.
             AC::makePeakFilter(sr, 650.0f, 0.8f, g(toneToDecibels(middle.get()) - 2.0f)),
             AC::makeHighShelf(sr, 2600.0f, 0.7f, g(toneToDecibels(treble.get()))),
             AC::makeHighShelf(sr, 5000.0f, 0.7f, g(toneToDecibels(presence.get()) * 0.75f)),
             AC::makeLowPass(sr, juce::jmin(sr * 0.45f, 9500.0f), 0.7f) };
}

std::unique_ptr<juce::Component> AmpEffect::createExtraEditor()
{
    auto view = std::make_unique<FrequencyResponseView>(*this, 24.0f, [this]
    {
        const auto filters = makeToneFilters(FrequencyResponseView::displayRate);
        return FrequencyResponseView::Response { { filters.begin(), filters.end() }, 0.0f };
    });
    view->setTooltip("Tone of the amp: Bass, Middle, Treble and Presence, without gain and master");
    return view;
}

void AmpEffect::updateTone()
{
    const int v = getVoice();
    const std::array<float, 6> tone { (float) v, bass.get(), middle.get(), treble.get(), presence.get(), 0.0f };

    if (tone != lastTone)
    {
        lastTone = tone;
        const auto coefficients = makeToneFilters((float) sampleRate);
        size_t i = 0;
        for (auto* filter : { &tighten, &bassFilter, &middleFilter, &trebleFilter, &presenceFilter, &fizz })
            filter->set(coefficients[i++]);
    }

    const float driveDb = juce::jmap(gain.get() / 10.0f, driveRange[v][0], driveRange[v][1]);
    driveSmoothed.setTargetValue(juce::Decibels::decibelsToGain(driveDb));

    // Master 0..10: silent to +6 dB, about unity at 6
    const float m = master.get();
    outputSmoothed.setTargetValue(m <= 0.0f ? 0.0f : juce::Decibels::decibelsToGain(-36.0f + m * 6.0f) * (v == 0 ? 0.9f : 0.6f));
}

void AmpEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled() || oversampling == nullptr)
        return;

    updateTone();
    const int channels = juce::jmin(2, buffer.getNumChannels());
    const bool lead = juce::roundToInt(voice.get()) == 2;

    for (int done = 0; done < numSamples;)
    {
        const int count = juce::jmin(preparedBlockSize, numSamples - done);
        const int start = startSample + done;

        tighten.process(buffer, start, count);

        // Gain before the tubes, sample by sample so turning the knob does not click
        for (int i = 0; i < count; ++i)
        {
            const float drive = driveSmoothed.getNextValue();
            for (int c = 0; c < channels; ++c)
                buffer.getWritePointer(c, start)[i] *= drive;
        }

        juce::dsp::AudioBlock<float> block(buffer.getArrayOfWritePointers(), (size_t) channels,
                                           (size_t) start, (size_t) count);
        auto up = oversampling->processSamplesUp(block);

        for (int c = 0; c < channels; ++c)
        {
            auto* data = up.getChannelPointer((size_t) c);
            float state = interStage[(size_t) c];
            for (size_t i = 0; i < up.getNumSamples(); ++i)
            {
                float x = tubeStage(data[i] + 0.1f) - tubeStage(0.1f);     // biased first stage
                state += interStageCoefficient * (x - state);
                x = lead ? tubeStage(state * 3.0f) : state;
                data[i] = x;
            }
            interStage[(size_t) c] = state;
        }

        oversampling->processSamplesDown(block);

        for (auto* filter : { &bassFilter, &middleFilter, &trebleFilter, &presenceFilter, &fizz })
            filter->process(buffer, start, count);

        for (int i = 0; i < count; ++i)
        {
            const float output = outputSmoothed.getNextValue();
            for (int c = 0; c < channels; ++c)
                buffer.getWritePointer(c, start)[i] *= output;
        }

        done += count;
    }
}
