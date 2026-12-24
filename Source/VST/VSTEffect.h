#pragma once

#include "../Effects/EffectBase.h"
#include "VSTPluginManager.h"
#include <bitset>
#include <memory>

class VSTEffect : public EffectBase, private juce::AudioProcessorListener
{
public:
    VSTEffect(VSTPluginManager& manager, const juce::PluginDescription& description);
    ~VSTEffect() override;

    juce::String getTypeId() const override { return "vst"; }
    juce::String getName() const override { return pluginDescription.name; }
    void prepareToPlay(double sampleRate, int blockSize) override;
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) override;
    void releaseResources() override;
    void processWithMidi(juce::AudioBuffer<float>& buffer, int numSamples, const juce::MidiBuffer& midi) override;
    void setPlayHead(juce::AudioPlayHead* newPlayHead) override;
    void releaseNotes() override { flushNotes = true; }
    void reset() override { flushNotes = true; }
    void applyMidiValue(const juce::String& key, float value) override;

    // The plugin control the user moved last, for MIDI learn. Empty key if none.
    juce::String getLastMovedKey() const;
    juce::String getControlName(const juce::String& key) const;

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
    void run(juce::AudioBuffer<float>& buffer, int startSample, int numSamples);
    juce::AudioProcessorParameter* findControl(const juce::String& key) const;

    void audioProcessorParameterChanged(juce::AudioProcessor*, int index, float) override;
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int index) override;

    VSTPluginManager& pluginManager;
    juce::PluginDescription pluginDescription;
    std::unique_ptr<juce::AudioPluginInstance> pluginInstance;
    std::unique_ptr<juce::DocumentWindow> editorWindow;
    juce::String loadError;
    juce::AudioPlayHead* playHead = nullptr;

    juce::AudioBuffer<float> pluginBuffer;
    juce::MidiBuffer midiBuffer;
    std::bitset<16 * 128> heldNotes;    // audio thread
    bool flushNotes = false;            // audio thread
    std::atomic<int> lastMoved { -1 };
    std::atomic<bool> sawGesture { false };

    juce::MemoryBlock pendingState;     // read from disk, not given to the plugin yet

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VSTEffect)
};
