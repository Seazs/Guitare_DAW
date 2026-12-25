#include "VSTPluginManager.h"
#include <algorithm>
#include <cstdlib>
#include <set>
#include <vector>

#if JUCE_WINDOWS
extern "C" __declspec(dllimport) int __stdcall SetDllDirectoryW(const wchar_t* pathName);
extern "C" __declspec(dllimport) void* __stdcall LoadLibraryW(const wchar_t* fileName);
extern "C" __declspec(dllimport) unsigned int __stdcall SetErrorMode(unsigned int mode);
extern "C" __declspec(dllimport) void* __stdcall GetCurrentProcess();
extern "C" __declspec(dllimport) int __stdcall TerminateProcess(void* process, unsigned int exitCode);
#endif

namespace
{
// JUCE loads a plugin with LoadLibrary on its full path, and Windows then looks for the
// plugin's own DLLs next to the application, not next to the plugin. Plugins that ship
// their DLLs inside the bundle (Contents/x86_64-win) fail to load unless that folder is
// added to the search while the plugin is loaded.
class PluginDllSearchScope
{
public:
    explicit PluginDllSearchScope(const juce::String& pluginPath)
    {
#if JUCE_WINDOWS
        juce::File plugin(pluginPath);
        auto binaryFolder = plugin.isDirectory() ? plugin.getChildFile("Contents").getChildFile("x86_64-win")
                                                 : plugin.getParentDirectory();
        if (binaryFolder.isDirectory())
            active = SetDllDirectoryW(binaryFolder.getFullPathName().toWideCharPointer()) != 0;
#else
        juce::ignoreUnused(pluginPath);
#endif
    }

    ~PluginDllSearchScope()
    {
#if JUCE_WINDOWS
        if (active)
            SetDllDirectoryW(nullptr);
#endif
    }

private:
    bool active = false;

    JUCE_DECLARE_NON_COPYABLE(PluginDllSearchScope)
};

// Some plugins leave code running after their last instance is deleted, and crash if Windows
// then unloads their DLL. The extra reference taken here keeps the DLL loaded until the
// process ends. Call it inside a PluginDllSearchScope.
void keepPluginLoaded(const juce::String& pluginPath)
{
#if JUCE_WINDOWS
    static std::set<juce::String> loaded;
    juce::File binary(pluginPath);
    if (binary.isDirectory())
        binary = binary.getChildFile("Contents").getChildFile("x86_64-win").getChildFile(binary.getFileName());

    const auto path = binary.getFullPathName();
    if (loaded.count(path) == 0 && LoadLibraryW(path.toWideCharPointer()) != nullptr)
        loaded.insert(path);
#else
    juce::ignoreUnused(pluginPath);
#endif
}

const juce::String scanOption = "--scan-plugin=", scanOutputOption = "--scan-output=";
constexpr int scanTimeoutMs = 60000;

// Reads one plugin in another process. Returns false if that process crashed or hung.
bool scanInOtherProcess(const juce::String& pluginPath, juce::KnownPluginList& list)
{
    const juce::TemporaryFile output(".xml");
    const auto app = juce::File::getSpecialLocation(juce::File::currentExecutableFile);

    juce::ChildProcess process;
    if (!process.start(juce::StringArray { app.getFullPathName(), scanOption + pluginPath,
                                           scanOutputOption + output.getFile().getFullPathName() }, 0))
        return false;

    if (!process.waitForProcessToFinish(scanTimeoutMs))
        process.kill();

    const auto xml = juce::parseXML(output.getFile());
    if (xml == nullptr)
        return false;

    for (const auto* entry : xml->getChildIterator())
    {
        juce::PluginDescription description;
        if (description.loadFromXml(*entry))
            list.addType(description);
    }
    return true;
}
}

void VSTPluginManager::runScanProcessIfRequested()
{
    juce::String plugin, output;
    for (const auto& argument : juce::JUCEApplicationBase::getCommandLineParameterArray())
    {
        if (argument.startsWith(scanOption))
            plugin = argument.substring(scanOption.length()).unquoted();
        else if (argument.startsWith(scanOutputOption))
            output = argument.substring(scanOutputOption.length()).unquoted();
    }
    if (plugin.isEmpty() || !juce::File::isAbsolutePath(output))
        return;

#if JUCE_WINDOWS
    SetErrorMode(0x0001 | 0x0002 | 0x8000);  // no Windows error boxes
#endif

    juce::XmlElement xml("SCAN");
    VSTPluginManager manager;
    for (auto* format : manager.formatManager.getFormats())
    {
        PluginDllSearchScope dllSearch(plugin);
        keepPluginLoaded(plugin);
        juce::OwnedArray<juce::PluginDescription> found;
        format->findAllTypesForFile(found, plugin);
        for (const auto* description : found)
            xml.addChildElement(description->createXml().release());
    }
    xml.writeTo(juce::File(output));

    // End at once: a normal exit would run the plugin's own clean-up, which may crash or hang.
#if JUCE_WINDOWS
    TerminateProcess(GetCurrentProcess(), 0);
#endif
    std::_Exit(0);
}

VSTPluginManager::VSTPluginManager()
{
#if JUCE_PLUGINHOST_VST3
    formatManager.addFormat(new juce::VST3PluginFormat());
#endif
}

VSTPluginManager::~VSTPluginManager() = default;

juce::StringArray VSTPluginManager::scanForPlugins(const juce::StringArray& paths)
{
    juce::StringArray failed;
    for (auto* format : formatManager.getFormats())
    {
        // Forget plugins that were uninstalled
        for (const auto& type : knownPlugins.getTypes())
            if (type.pluginFormatName == format->getName() && !format->doesPluginStillExist(type))
                knownPlugins.removeType(type);

        const auto files = format->searchPathsForPlugins(
            juce::FileSearchPath(paths.joinIntoString(";")), true, false);

        for (const auto& file : files)
        {
            if (knownPlugins.isListingUpToDate(file, *format) || scanInOtherProcess(file, knownPlugins))
                continue;

            juce::Logger::writeToLog("Plugin crashed or hung while it was scanned: " + file);
            failed.add(juce::File(file).getFileNameWithoutExtension());
        }
    }

    failed.removeDuplicates(true);
    return failed;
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

juce::StringArray VSTPluginManager::rescan()
{
    const auto failed = scanDefaultPaths();
    removeDuplicates();

    if (auto xml = knownPlugins.createXml())
    {
        cacheFile.getParentDirectory().createDirectory();
        xml->writeTo(cacheFile);
    }
    return failed;
}

juce::StringArray VSTPluginManager::scanDefaultPaths()
{
    juce::StringArray paths;

#if JUCE_WINDOWS
    paths.add("C:\\Program Files\\Common Files\\VST3");
    paths.add("C:\\Program Files (x86)\\Common Files\\VST3");

    // The standard folder for plugins installed for one user
    paths.add(juce::File::getSpecialLocation(juce::File::windowsLocalAppData)
                  .getChildFile("Programs\\Common\\VST3").getFullPathName());
    paths.add(juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                  .getChildFile("VST3").getFullPathName());
#elif JUCE_MAC
    paths.add("/Library/Audio/Plug-Ins/VST3");
    paths.add("~/Library/Audio/Plug-Ins/VST3");
#elif JUCE_LINUX
    paths.add("/usr/lib/vst3");
    paths.add("/usr/local/lib/vst3");
    paths.add("~/.vst3");
#endif

    return scanForPlugins(paths);
}

std::unique_ptr<juce::AudioPluginInstance> VSTPluginManager::createPluginInstance(
    const juce::PluginDescription& description,
    double sampleRate,
    int blockSize,
    juce::String& errorMessage)
{
    PluginDllSearchScope dllSearch(description.fileOrIdentifier);
    keepPluginLoaded(description.fileOrIdentifier);
    return formatManager.createPluginInstance(
        description,
        sampleRate,
        blockSize,
        errorMessage);
}
