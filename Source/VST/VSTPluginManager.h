#pragma once

#include <JuceHeader.h>
#include <memory>

class VSTPluginManager
{
public:
    VSTPluginManager();
    ~VSTPluginManager();

    // Both return the plugins that crashed or hung while they were read.
    juce::StringArray scanForPlugins(const juce::StringArray& paths);
    juce::StringArray scanDefaultPaths();

    // The app starts a copy of itself to read each plugin, so that a faulty plugin cannot
    // close it. When this process is such a copy, this reads the plugin and never returns.
    static void runScanProcessIfRequested();

    const juce::KnownPluginList& getKnownPlugins() const { return knownPlugins; }
    juce::KnownPluginList& getKnownPlugins() { return knownPlugins; }

    std::unique_ptr<juce::AudioPluginInstance> createPluginInstance(
        const juce::PluginDescription& description,
        double sampleRate,
        int blockSize,
        juce::String& errorMessage);

    juce::AudioPluginFormatManager& getFormatManager() { return formatManager; }

    void loadOrScan(const juce::File& cacheFile);
    juce::StringArray rescan();

private:
    void removeDuplicates();

    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList knownPlugins;
    juce::File cacheFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VSTPluginManager)
};
