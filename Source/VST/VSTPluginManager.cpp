#include "VSTPluginManager.h"
#include <algorithm>
#include <vector>

VSTPluginManager::VSTPluginManager()
{
#if JUCE_PLUGINHOST_VST3
    formatManager.addFormat(new juce::VST3PluginFormat());
#endif
}

VSTPluginManager::~VSTPluginManager() = default;

void VSTPluginManager::scanForPlugins(const juce::StringArray& paths)
{
    for (auto* format : formatManager.getFormats())
    {
        // Forget plugins that were uninstalled
        for (const auto& type : knownPlugins.getTypes())
            if (type.pluginFormatName == format->getName() && !format->doesPluginStillExist(type))
                knownPlugins.removeType(type);

        juce::PluginDirectoryScanner scanner(
            knownPlugins,
            *format,
            juce::FileSearchPath(paths.joinIntoString(";")),
            true,
            juce::File());

        juce::String pluginName;
        while (scanner.scanNextFile(true, pluginName))
        {
        }
    }
}

// The plugin list is kept on disk: scanning every plugin at each start is slow.
void VSTPluginManager::loadOrScan(const juce::File& file)
{
    cacheFile = file;

    if (auto xml = juce::parseXML(cacheFile))
    {
        knownPlugins.recreateFromXml(*xml);
        removeDuplicates();
        if (knownPlugins.getNumTypes() > 0)
            return;
    }

    rescan();
}

// The same plugin is often installed in several VST3 folders: keep one copy.
void VSTPluginManager::removeDuplicates()
{
    const auto isSystemCopy = [](const juce::PluginDescription& type)
    {
        return type.fileOrIdentifier.startsWithIgnoreCase("C:\\Program Files\\");
    };

    std::vector<juce::PluginDescription> kept;
    for (const auto& type : knownPlugins.getTypes())
    {
        const auto same = std::find_if(kept.begin(), kept.end(), [&type](const juce::PluginDescription& other)
        {
            return other.pluginFormatName == type.pluginFormatName
                && other.uniqueId == type.uniqueId
                && other.name == type.name;
        });

        if (same == kept.end())
            kept.push_back(type);
        else if (isSystemCopy(type) && !isSystemCopy(*same))
            *same = type;
    }

    knownPlugins.clear();
    for (const auto& type : kept)
        knownPlugins.addType(type);
}

void VSTPluginManager::rescan()
{
    scanDefaultPaths();
    removeDuplicates();

    if (auto xml = knownPlugins.createXml())
    {
        cacheFile.getParentDirectory().createDirectory();
        xml->writeTo(cacheFile);
    }
}

void VSTPluginManager::scanDefaultPaths()
{
    juce::StringArray paths;

#if JUCE_WINDOWS
    paths.add("C:\\Program Files\\Common Files\\VST3");
    paths.add("C:\\Program Files (x86)\\Common Files\\VST3");

    auto localAppData = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
    paths.add(localAppData.getChildFile("VST3").getFullPathName());
#elif JUCE_MAC
    paths.add("/Library/Audio/Plug-Ins/VST3");
    paths.add("~/Library/Audio/Plug-Ins/VST3");
#elif JUCE_LINUX
    paths.add("/usr/lib/vst3");
    paths.add("/usr/local/lib/vst3");
    paths.add("~/.vst3");
#endif

    scanForPlugins(paths);
}

std::unique_ptr<juce::AudioPluginInstance> VSTPluginManager::createPluginInstance(
    const juce::PluginDescription& description,
    double sampleRate,
    int blockSize,
    juce::String& errorMessage)
{
    return formatManager.createPluginInstance(
        description,
        sampleRate,
        blockSize,
        errorMessage);
}
