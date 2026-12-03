#pragma once

#include "../Effects/EffectBase.h"
#include "VSTPluginManager.h"
#include <memory>

class VSTEffect : public EffectBase
{
public:
    VSTEffect(VSTPluginManager& manager, const juce::PluginDescription& description);
    ~VSTEffect() override;

    juce::String getTypeId() const override { return "vst"; }
    juce::String getName() const override { return pluginDescription.name; }
    void prepareToPlay(double sampleRate, int blockSize) override;
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;
    void releaseResources() override;

    std::unique_ptr<juce::XmlElement> createStateXml() const override;
    void restoreStateFromXml(const juce::XmlElement& xml) override;
    static bool readDescription(const juce::XmlElement& xml, juce::PluginDescription& description);

    bool isLoaded() const { return pluginInstance != nullptr; }
    bool isInstrument() const { return pluginDescription.isInstrument; }
    juce::String getLoadError() const { return loadError; }

    void showPluginEditor(const juce::String& title);
    void closePluginEditor();

private:
    bool loadPlugin(double sampleRate, int blockSize);
    void configureBuses();
    void applyPendingState();

    VSTPluginManager& pluginManager;
    juce::PluginDescription pluginDescription;
    std::unique_ptr<juce::AudioPluginInstance> pluginInstance;
    std::unique_ptr<juce::DocumentWindow> editorWindow;
    juce::String loadError;

    juce::AudioBuffer<float> pluginBuffer;
    juce::MidiBuffer midiBuffer;

    juce::MemoryBlock pendingState;     // read from disk, not given to the plugin yet

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VSTEffect)
};
