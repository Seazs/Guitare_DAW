#pragma once

#include <JuceHeader.h>
#include <memory>

class VSTPluginManager
{
public:
    VSTPluginManager();
    ~VSTPluginManager();

    void scanForPlugins(const juce::StringArray& paths);
    void scanDefaultPaths();

    const juce::KnownPluginList& getKnownPlugins() const { return knownPlugins; }
    juce::KnownPluginList& getKnownPlugins() { return knownPlugins; }

    std::unique_ptr<juce::AudioPluginInstance> createPluginInstance(
        const juce::PluginDescription& description,
        double sampleRate,
        int blockSize,
        juce::String& errorMessage);

    juce::AudioPluginFormatManager& getFormatManager() { return formatManager; }

    void loadOrScan(const juce::File& cacheFile);
    void rescan();

private:
    void removeDuplicates();

    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList knownPlugins;
    juce::File cacheFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VSTPluginManager)
};
