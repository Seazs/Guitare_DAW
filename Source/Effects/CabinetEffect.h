#pragma once

#include "EffectBase.h"

class CabinetEffect : public EffectBase
{
public:
    CabinetEffect();

    // Cabinets that ship inside the app (Resources/Cabinets).
    struct BuiltInIR
    {
        const char* fileName;    // original file name, also the saved id
        const char* section;     // pack and cab, shown as a heading
        const char* label;       // name shown in the list
    };
    static const std::vector<BuiltInIR>& getBuiltInIRs();

    juce::String getTypeId() const override { return "cabinet"; }
    juce::String getName() const override { return "Cabinet"; }
    void prepareToPlay(double sampleRate, int blockSize) override;
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;
    void releaseResources() override;
    void reset() override;

    std::unique_ptr<juce::Component> createExtraEditor() override;
    std::unique_ptr<juce::XmlElement> createStateXml() const override;
    void restoreStateFromXml(const juce::XmlElement& xml) override;

    void loadIRFromFile(const juce::File& file);
    bool loadBuiltInIR(const juce::String& fileName);
    juce::File getIRFile() const { return irFile; }
    juce::String getBuiltInIRName() const { return builtInName; }
    bool isIRLoaded() const { return irLoaded.load(); }

private:
    EffectParameter& mix = addParameter("mix", "Mix", 0.0f, 1.0f, 0.01f, 1.0f);

    juce::dsp::Convolution convolution;
    juce::dsp::ProcessSpec currentSpec { 44100.0, 128, 2 };
    juce::AudioBuffer<float> dryBuffer;
    std::atomic<bool> irLoaded { false };
    juce::File irFile;
    juce::String builtInName;   // set when a built-in IR is loaded, irFile is then empty

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CabinetEffect)
};
