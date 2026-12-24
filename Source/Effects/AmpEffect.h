#pragma once

#include "EffectBase.h"
#include "EffectDsp.h"

// A guitar amp: preamp gain, tone stack and master volume.
// Put a Cabinet after it for the sound of a speaker.
class AmpEffect : public EffectBase
{
public:
    AmpEffect() = default;

    juce::String getTypeId() const override { return "amp"; }
    juce::String getName() const override { return "Amp"; }
    void prepareToPlay(double sampleRate, int blockSize) override;
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;
    void releaseResources() override {}
    void reset() override;
    std::unique_ptr<juce::Component> createExtraEditor() override;

private:
    void updateTone();
    int getVoice() const { return juce::jlimit(0, 2, juce::roundToInt(voice.get())); }

    // In the order of the signal: tighten, bass, middle, treble, presence, fizz
    std::array<BiquadCoefficients, 6> makeToneFilters(float sampleRate) const;

    EffectParameter& voice = addChoice("voice", "Voice", { "Clean", "Crunch", "Lead" }, 1);
    EffectParameter& gain = addParameter("gain", "Gain", 0.0f, 10.0f, 0.1f, 5.0f);
    EffectParameter& bass = addParameter("bass", "Bass", 0.0f, 10.0f, 0.1f, 5.0f);
    EffectParameter& middle = addParameter("middle", "Middle", 0.0f, 10.0f, 0.1f, 5.0f);
    EffectParameter& treble = addParameter("treble", "Treble", 0.0f, 10.0f, 0.1f, 5.0f);
    EffectParameter& presence = addParameter("presence", "Presence", 0.0f, 10.0f, 0.1f, 5.0f);
    EffectParameter& master = addParameter("master", "Master", 0.0f, 10.0f, 0.1f, 6.0f);

    double sampleRate = 44100.0;
    int preparedBlockSize = 0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    StereoBiquad tighten, bassFilter, middleFilter, trebleFilter, presenceFilter, fizz;
    std::array<float, 2> interStage {};
    float interStageCoefficient = 0.5f;
    juce::SmoothedValue<float> driveSmoothed, outputSmoothed;
    std::array<float, 6> lastTone { -1, -1, -1, -1, -1, -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AmpEffect)
};
