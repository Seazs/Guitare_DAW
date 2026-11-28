#include "MainComponent.h"
#include "Effects/DistortionEffect.h"
#include "Effects/DelayEffect.h"
#include "Effects/ReverbEffect.h"
#include "Effects/Overdrive.h"
#include "Effects/CabinetEffect.h"
#include "Effects/NoiseGateEffect.h"
#include "Effects/PitchEffect.h"
#include "VST/VSTEffect.h"
#include "Looper/LooperTab.h"
#include <array>
#include <cmath>

namespace
{
    class EffectsWorkspace : public juce::Component
    {
    public:
        void paint(juce::Graphics& g) override
        {
            g.fillAll(juce::Colour(0xff11151b));

            for (int i = 0; i < getNumChildComponents(); ++i)
            {
                if (auto* child = getChildComponent(i))
                {
                    if (auto* effect = dynamic_cast<EffectBase*>(child))
                    {
                        auto card = juce::Rectangle<float>(
                            static_cast<float>(child->getX() - 12),
                            static_cast<float>(child->getY() - 48),
                            static_cast<float>(child->getWidth() + 24),
                            static_cast<float>(child->getHeight() + 58));

                        juce::ColourGradient gradient(
                            juce::Colour(0xff252d38), card.getX(), card.getY(),
                            juce::Colour(0xff1b222c), card.getRight(), card.getBottom(), false);
                        g.setGradientFill(gradient);
                        g.fillRoundedRectangle(card, 12.0f);
                        g.setColour(juce::Colour(0xff3c4858));
                        g.drawRoundedRectangle(card.reduced(0.5f), 12.0f, 1.0f);

                        auto header = card.withHeight(38.0f);
                        g.setColour(juce::Colour(0xff7187a6));
                        g.fillRoundedRectangle(header.reduced(12, 10).removeFromLeft(3).toFloat(), 1.5f);

                        g.setColour(juce::Colour(0xffedf3fa));
                        g.setFont(juce::Font(14.0f, juce::Font::bold));
                        g.drawText(effect->getName(), juce::roundToInt(header.getX()) + 22,
                                   juce::roundToInt(header.getY()) + 8, juce::roundToInt(header.getWidth()) - 34, 22,
                                   juce::Justification::centredLeft, false);
                    }
                    else
                    {
                        auto card = child->getBounds().toFloat();
                        g.setColour(juce::Colour(0xff202733));
                    g.fillRoundedRectangle(card, 10.0f);
                    g.setColour(juce::Colour(0xff354252));
                    g.drawRoundedRectangle(card.reduced(0.5f), 10.0f, 1.0f);
                    }
                }
            }
        }
    };

    juce::String findBestDeviceName(const juce::StringArray& deviceNames, const juce::String& preferredName)
    {
        for (const auto& name : deviceNames)
            if (name.equalsIgnoreCase(preferredName))
                return name;

        for (const auto& name : deviceNames)
            if (name.containsIgnoreCase(preferredName))
                return name;

        return {};
    }
}

class PluginListModel : public juce::ListBoxModel
{
public:
    PluginListModel(juce::KnownPluginList& list) : pluginList(list) {}

    int getNumRows() override
    {
        return pluginList.getNumTypes();
    }

    void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override
    {
        if (rowIsSelected)
        {
            g.setColour(juce::Colour(0xff2f82ff).withAlpha(0.65f));
            g.fillRoundedRectangle(2.0f, 2.0f, static_cast<float>(width - 4), static_cast<float>(height - 4), 6.0f);
        }
        else
        {
            g.setColour(rowNumber % 2 == 0 ? juce::Colour(0xff1b222c) : juce::Colour(0xff202733));
            g.fillRect(0, 0, width, height);
        }

        const auto pluginTypes = pluginList.getTypes();
        if (rowNumber < pluginTypes.size())
        {
            const auto& desc = pluginTypes[rowNumber];
            g.setColour(juce::Colours::white);
            g.drawText(desc.name, 4, 0, width - 8, height, juce::Justification::centredLeft);
        }
    }

    bool getPluginDescription(int index, juce::PluginDescription& description) const
    {
        const auto pluginTypes = pluginList.getTypes();
        if (index >= 0 && index < pluginTypes.size())
        {
            description = pluginTypes[index];
            return true;
        }

        return false;
    }

private:
    juce::KnownPluginList& pluginList;
};

class SettingsWorkspace : public juce::Component
{
public:
    explicit SettingsWorkspace(juce::AudioDeviceManager& deviceManager)
    {
        lookAndFeel.setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xff171c24));
        lookAndFeel.setColour(juce::Label::textColourId, juce::Colour(0xffd7e0eb));
        lookAndFeel.setColour(juce::GroupComponent::outlineColourId, juce::Colour(0xff3a4656));
        lookAndFeel.setColour(juce::GroupComponent::textColourId, juce::Colour(0xffeef3f8));
        lookAndFeel.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff252d38));
        lookAndFeel.setColour(juce::ComboBox::textColourId, juce::Colour(0xffeef3f8));
        lookAndFeel.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff4a586b));
        lookAndFeel.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2b3543));
        lookAndFeel.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe6edf5));
        lookAndFeel.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffd7e0eb));
        lookAndFeel.setColour(juce::Slider::thumbColourId, juce::Colour(0xff5da2ff));
        lookAndFeel.setColour(juce::Slider::trackColourId, juce::Colour(0xff3d6fa8));
        lookAndFeel.setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff202733));
        lookAndFeel.setColour(juce::PopupMenu::textColourId, juce::Colour(0xffeef3f8));

        selector = std::make_unique<juce::AudioDeviceSelectorComponent>(
            deviceManager, 1, 2, 1, 2, true, false, true, false);
        selector->setLookAndFeel(&lookAndFeel);
        addAndMakeVisible(selector.get());
    }

    ~SettingsWorkspace() override
    {
        selector->setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff171c24));

        auto panel = getLocalBounds().toFloat().withTrimmedBottom(1.0f);
        g.setColour(juce::Colour(0xff202733));
        g.fillRoundedRectangle(panel, 12.0f);
        g.setColour(juce::Colour(0xff354252));
        g.drawRoundedRectangle(panel.reduced(0.5f), 12.0f, 1.0f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(28, 24);
        const int width = juce::jmin(760, area.getWidth());
        selector->setBounds(
            juce::Rectangle<int>(area.getCentreX() - width / 2, area.getY(), width, area.getHeight()));
    }

private:
    juce::LookAndFeel_V4 lookAndFeel;
    std::unique_ptr<juce::AudioDeviceSelectorComponent> selector;
};

MainComponent::MainComponent()
{
    appLookAndFeel.setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xff11151b));
    appLookAndFeel.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff252d38));
    appLookAndFeel.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff3b82f6));
    appLookAndFeel.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffc5cfdb));
    appLookAndFeel.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    appLookAndFeel.setColour(juce::ToggleButton::textColourId, juce::Colour(0xffdbe5f0));
    appLookAndFeel.setColour(juce::Slider::trackColourId, juce::Colour(0xff344456));
    appLookAndFeel.setColour(juce::Slider::thumbColourId, juce::Colour(0xff63a4ff));
    appLookAndFeel.setColour(juce::Slider::backgroundColourId, juce::Colour(0xff202733));
    appLookAndFeel.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff252d38));
    appLookAndFeel.setColour(juce::ComboBox::textColourId, juce::Colour(0xffedf3fa));
    appLookAndFeel.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff4a586b));
    appLookAndFeel.setColour(juce::ListBox::backgroundColourId, juce::Colour(0xff171c24));
    appLookAndFeel.setColour(juce::ListBox::textColourId, juce::Colour(0xffdbe5f0));
    setLookAndFeel(&appLookAndFeel);

    addAndMakeVisible(tabs);
    setWantsKeyboardFocus(true);

    appTitle.setText("GuitarFX", juce::dontSendNotification);
    appTitle.setFont(juce::Font(24.0f, juce::Font::bold));
    appTitle.setColour(juce::Label::textColourId, juce::Colour(0xfff2f5f8));
    addAndMakeVisible(appTitle);

    appSubtitle.setText("Live guitar workspace", juce::dontSendNotification);
    appSubtitle.setFont(juce::Font(12.0f));
    appSubtitle.setColour(juce::Label::textColourId, juce::Colour(0xff8e9aaa));
    addAndMakeVisible(appSubtitle);

    audioStatusLabel.setJustificationType(juce::Justification::centredRight);
    audioStatusLabel.setFont(juce::Font(12.0f));
    audioStatusLabel.setColour(juce::Label::textColourId, juce::Colour(0xffaeb9c8));
    addAndMakeVisible(audioStatusLabel);

    addAndMakeVisible(tunerComponent);

    const auto configureNavigationButton = [this](juce::TextButton& button, int tabIndex)
    {
        button.setClickingTogglesState(true);
        button.setRadioGroupId(1001);
        button.onClick = [this, tabIndex] { selectWorkspace(tabIndex); };
        button.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff202733));
        button.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff2f82ff));
        button.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffb7c1ce));
        button.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        addAndMakeVisible(button);
    };

    configureNavigationButton(pedalboardButton, 1);
    configureNavigationButton(pluginsButton, 2);
    configureNavigationButton(looperButton, 3);
    configureNavigationButton(settingsButton, 0);

    // Audio settings tab
    audioSettingsComponent = std::make_unique<SettingsWorkspace>(deviceManager);

    tabs.addTab("Settings", juce::Colour(0xff171c24), audioSettingsComponent.get(), false);

    // Effects container
    effectsContainer = std::make_unique<EffectsWorkspace>();
    effectsViewport.setViewedComponent(effectsContainer.get(), false);
    effectsViewport.setScrollBarsShown(true, false);

    // Create effects
    effects.push_back(std::make_unique<DistortionEffect>());
    effects.push_back(std::make_unique<OverdriveEffect>());
    effects.push_back(std::make_unique<NoiseGateEffect>());
    effects.push_back(std::make_unique<PitchEffect>());
    effects.push_back(std::make_unique<CabinetEffect>());
    effects.push_back(std::make_unique<DelayEffect>());
    effects.push_back(std::make_unique<ReverbEffect>());


    for (auto& effect : effects)
        effectsContainer->addAndMakeVisible(effect.get());

    tabs.addTab("Pedalboard", juce::Colour(0xff171c24), &effectsViewport, false);

    // VST tab
    setupVSTTab();

    // Looper tab
    setupLoopTab();

    selectWorkspace(1);
    setSize(800, 600);
    startTimerHz(10);

    loadPersistedState();

    if (juce::RuntimePermissions::isRequired(juce::RuntimePermissions::recordAudio)
        && !juce::RuntimePermissions::isGranted(juce::RuntimePermissions::recordAudio))
    {
        juce::RuntimePermissions::request(juce::RuntimePermissions::recordAudio,
            [this](bool granted) {
                setAudioChannels(granted ? 2 : 0, 2);
                restoreAudioDeviceState();
            });
    }
    else
    {
        setAudioChannels(2, 2);
        restoreAudioDeviceState();
    }
}

MainComponent::~MainComponent()
{
    stopTimer();
    savePersistedState();
    shutdownAudio();
    setLookAndFeel(nullptr);
}

void MainComponent::selectWorkspace(int tabIndex)
{
    tabs.setCurrentTabIndex(tabIndex, false);
    pedalboardButton.setToggleState(tabIndex == 1, juce::dontSendNotification);
    pluginsButton.setToggleState(tabIndex == 2, juce::dontSendNotification);
    looperButton.setToggleState(tabIndex == 3, juce::dontSendNotification);
    settingsButton.setToggleState(tabIndex == 0, juce::dontSendNotification);
}

juce::File MainComponent::getPersistedStateFile() const
{
    auto baseDirectory = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile(ProjectInfo::projectName);

    return baseDirectory.getChildFile("state.xml");
}

void MainComponent::loadPersistedState()
{
    persistedStateXml.reset();

    const auto stateFile = getPersistedStateFile();
    if (!stateFile.existsAsFile())
    {
        restoreVSTState();
        restoreLooperState();
        return;
    }

    persistedStateXml = juce::XmlDocument::parse(stateFile);
    if (persistedStateXml == nullptr)
    {
        juce::Logger::writeToLog("Failed to parse persisted state file: " + stateFile.getFullPathName());
        return;
    }

    restoreVSTState();
    restoreLooperState();
}

void MainComponent::savePersistedState() const
{
    auto root = std::make_unique<juce::XmlElement>("GUITARFX_STATE");

    auto audioState = deviceManager.createStateXml();
    if (audioState != nullptr)
    {
        auto audioWrapper = std::make_unique<juce::XmlElement>("AUDIO_DEVICE_STATE");
        audioWrapper->addChildElement(audioState.release());
        root->addChildElement(audioWrapper.release());
    }

    if (vstEffectsContainer != nullptr)
    {
        auto vstWrapper = std::make_unique<juce::XmlElement>("VST_CHAIN");

        for (const auto& vstEffect : vstEffects)
            vstWrapper->addChildElement(vstEffect->createStateXml().release());

        root->addChildElement(vstWrapper.release());
    }

    if (looperTabComponent != nullptr)
        root->addChildElement(looperTabComponent->createStateXml().release());

    const auto stateFile = getPersistedStateFile();
    stateFile.getParentDirectory().createDirectory();

    if (!stateFile.replaceWithText(root->toString()))
        juce::Logger::writeToLog("Failed to write persisted state file: " + stateFile.getFullPathName());
}

void MainComponent::restoreAudioDeviceState()
{
    if (persistedStateXml != nullptr)
    {
        if (auto* audioWrapper = persistedStateXml->getChildByName("AUDIO_DEVICE_STATE"))
        {
            if (auto* audioState = audioWrapper->getFirstChildElement())
            {
                if (deviceManager.initialise(2, 2, audioState, true).isEmpty())
                    return;
            }
        }
    }

    configureDefaultAudioDevice();
}

void MainComponent::restoreVSTState()
{
    if (persistedStateXml == nullptr || vstEffectsContainer == nullptr)
        return;

    if (auto* vstWrapper = persistedStateXml->getChildByName("VST_CHAIN"))
    {
        for (auto* pluginState = vstWrapper->getFirstChildElement(); pluginState != nullptr; pluginState = pluginState->getNextElement())
        {
            auto* descriptionWrapper = pluginState->getChildByName("PLUGIN_DESCRIPTION");
            if (descriptionWrapper == nullptr)
                continue;

            auto* descriptionXml = descriptionWrapper->getFirstChildElement();
            if (descriptionXml == nullptr)
                continue;

            juce::PluginDescription description;
            if (!description.loadFromXml(*descriptionXml))
                continue;

            addVSTPlugin(description, pluginState);
        }
    }
}

void MainComponent::restoreLooperState()
{
    if (persistedStateXml == nullptr || looperTabComponent == nullptr)
        return;

    if (auto* looperState = persistedStateXml->getChildByName("LOOPER_STATE"))
        looperTabComponent->restoreStateFromXml(*looperState);
}

void MainComponent::setupVSTTab()
{
    vstTabComponent = std::make_unique<juce::Component>();

    // scanButton.onClick = [this]()
    // {
    //     scanButton.setEnabled(false);
    //     scanButton.setButtonText("Scanning...");

    //     juce::Thread::launch([this]()
    //     {
    //         

    //         juce::MessageManager::callAsync([this]()
    //         {
    //             scanButton.setEnabled(true);
    //             scanButton.setButtonText("Scan for Plugins");
    //             updatePluginList();
    //         });
    //     });
    // };
    // vstTabComponent->addAndMakeVisible(scanButton);
    vstPluginManager.scanDefaultPaths();

    pluginListModel = std::make_unique<PluginListModel>(vstPluginManager.getKnownPlugins());
    pluginListBox.setModel(pluginListModel.get());
    pluginListBox.setRowHeight(24);
    vstTabComponent->addAndMakeVisible(pluginListBox);

    addPluginButton.onClick = [this]()
    {
        int selectedRow = pluginListBox.getSelectedRow();
        if (auto* model = dynamic_cast<PluginListModel*>(pluginListModel.get()))
        {
            juce::PluginDescription description;
            if (model->getPluginDescription(selectedRow, description))
                addVSTPlugin(description);
        }
    };
    vstTabComponent->addAndMakeVisible(addPluginButton);

    vstEffectsContainer = std::make_unique<juce::Component>();
    vstEffectsViewport.setViewedComponent(vstEffectsContainer.get(), false);
    vstEffectsViewport.setScrollBarsShown(true, false);
    vstTabComponent->addAndMakeVisible(vstEffectsViewport);

    tabs.addTab("Plugins", juce::Colour(0xff171c24), vstTabComponent.get(), false);
}

void MainComponent::setupLoopTab()
{
    looperTabComponent = std::make_unique<LooperTabComponent>();
    tabs.addTab("Looper", juce::Colour(0xff171c24), looperTabComponent.get(), false);
}



void MainComponent::updatePluginList()
{
    pluginListBox.updateContent();
    pluginListBox.repaint();
}

VSTEffect* MainComponent::addVSTPlugin(const juce::PluginDescription& description, const juce::XmlElement* stateToRestore)
{
    auto vstEffect = std::make_unique<VSTEffect>(vstPluginManager, description);
    vstEffect->setOnRemoveCallback([this](VSTEffect* effect) { removeVSTPlugin(effect); });
    vstEffect->prepareToPlay(currentSampleRate, currentBlockSize);

    auto* effect = vstEffect.get();

    if (stateToRestore != nullptr)
        effect->restoreStateFromXml(*stateToRestore);

    vstEffectsContainer->addAndMakeVisible(effect);
    vstEffects.push_back(std::move(vstEffect));
    updateVSTEffectsLayout();

    return effect;
}

void MainComponent::removeVSTPlugin(VSTEffect* effect)
{
    auto it = std::find_if(vstEffects.begin(), vstEffects.end(),
        [effect](const std::unique_ptr<VSTEffect>& e) { return e.get() == effect; });

    if (it != vstEffects.end())
    {
        vstEffectsContainer->removeChildComponent(it->get());
        vstEffects.erase(it);
        updateVSTEffectsLayout();
    }
}

void MainComponent::updateVSTEffectsLayout()
{
    const int margin = 16;
    const int spacing = 8;
    const int effectHeight = 50;

    int requiredHeight = margin * 2 + static_cast<int>(vstEffects.size()) * (effectHeight + spacing);
    const int containerWidth = juce::jmax(1, vstEffectsViewport.getWidth());
    const int containerHeight = juce::jmax(requiredHeight, vstEffectsViewport.getHeight());
    vstEffectsContainer->setSize(containerWidth, containerHeight);

    auto bounds = vstEffectsContainer->getLocalBounds().reduced(margin);

    for (auto& effect : vstEffects)
    {
        effect->setBounds(bounds.removeFromTop(effectHeight));
        bounds.removeFromTop(spacing);
    }
}

void MainComponent::configureDefaultAudioDevice()
{
    const juce::String preferredType = "ASIO";
    const juce::String preferredDeviceName = "Focusrite USB ASIO";

    if (deviceManager.getCurrentAudioDeviceType() != preferredType)
        deviceManager.setCurrentAudioDeviceType(preferredType, true);

    auto* deviceType = deviceManager.getCurrentDeviceTypeObject();

    if (deviceType == nullptr)
    {
        juce::Logger::writeToLog("Audio setup: no current device type object available.");
        return;
    }

    auto setup = deviceManager.getAudioDeviceSetup();

    const auto inputDeviceNames = deviceType->getDeviceNames(true);
    const auto outputDeviceNames = deviceType->getDeviceNames(false);

    const auto selectedInputName = findBestDeviceName(inputDeviceNames, preferredDeviceName);
    const auto selectedOutputName = findBestDeviceName(outputDeviceNames, preferredDeviceName);

    if (selectedInputName.isNotEmpty())
        setup.inputDeviceName = selectedInputName;

    if (selectedOutputName.isNotEmpty())
        setup.outputDeviceName = selectedOutputName;

    if (selectedInputName.isEmpty() && selectedOutputName.isEmpty())
    {
        juce::Logger::writeToLog("Audio setup: preferred ASIO device not found: " + preferredDeviceName);
        return;
    }

    const auto setupError = deviceManager.setAudioDeviceSetup(setup, true);

    if (setupError.isNotEmpty())
        juce::Logger::writeToLog("Audio setup: failed applying preferred device setup: " + setupError);
    else
        juce::Logger::writeToLog("Audio setup: using ASIO device " + preferredDeviceName);
}

void MainComponent::prepareToPlay(int samplesPerBlockExpected, double sampleRate)
{
    currentSampleRate = sampleRate;
    currentBlockSize = samplesPerBlockExpected;
    tunerComponent.prepareToPlay(sampleRate);

    for (auto& effect : effects)
        effect->prepareToPlay(sampleRate, samplesPerBlockExpected);

    for (auto& vstEffect : vstEffects)
        vstEffect->prepareToPlay(sampleRate, samplesPerBlockExpected);

    if (looperTabComponent != nullptr)
        looperTabComponent->prepareToPlay(sampleRate, samplesPerBlockExpected);
}

void MainComponent::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    auto* buffer = bufferToFill.buffer;

    // The guitar input is mono, but the device may expose it on either input channel.
    if (buffer->getNumChannels() >= 2 && bufferToFill.numSamples > 0)
    {
        const auto leftLevel = buffer->getMagnitude(0, bufferToFill.startSample, bufferToFill.numSamples);
        const auto rightLevel = buffer->getMagnitude(1, bufferToFill.startSample, bufferToFill.numSamples);

        if (leftLevel > 0.0f || rightLevel > 0.0f)
        {
            const int sourceChannel = rightLevel > leftLevel ? 1 : 0;
            const int otherChannel = 1 - sourceChannel;

            buffer->copyFrom(otherChannel, bufferToFill.startSample, *buffer, sourceChannel,
                             bufferToFill.startSample, bufferToFill.numSamples);

            if (sourceChannel == 1)
                buffer->copyFrom(1, bufferToFill.startSample, *buffer, 0,
                                 bufferToFill.startSample, bufferToFill.numSamples);
        }
    }

    tunerComponent.pushSamples(*buffer, bufferToFill.startSample, bufferToFill.numSamples);

    // Process built-in effects
    for (auto& effect : effects)
        effect->process(*buffer, bufferToFill.startSample, bufferToFill.numSamples);

    // Process VST effects
    for (auto& vstEffect : vstEffects)
        vstEffect->process(*buffer, bufferToFill.startSample, bufferToFill.numSamples);

    if (looperTabComponent != nullptr)
        looperTabComponent->process(*buffer, bufferToFill.startSample, bufferToFill.numSamples);
}

void MainComponent::releaseResources()
{
    for (auto& effect : effects)
        effect->releaseResources();

    for (auto& vstEffect : vstEffects)
        vstEffect->releaseResources();

    if (looperTabComponent != nullptr)
        looperTabComponent->releaseResources();
}

void MainComponent::timerCallback()
{
    auto* audioDevice = deviceManager.getCurrentAudioDevice();
    if (audioDeviceNeedsRecovery.load()
        || audioDevice == nullptr
        || !audioDevice->isOpen()
        || !audioDevice->isPlaying())
        tryRestoreAudioDevice();

    audioStatusLabel.setText(
        audioDevice != nullptr && audioDevice->isOpen()
            ? audioDevice->getName() + "  |  " + juce::String(audioDevice->getCurrentSampleRate(), 0) + " Hz"
            : "Audio device unavailable",
        juce::dontSendNotification);

}

void MainComponent::tryRestoreAudioDevice()
{
    if (restoringAudioDevice)
        return;

    restoringAudioDevice = true;
    deviceManager.closeAudioDevice();
    restoreAudioDeviceState();
    restoringAudioDevice = false;

    if (deviceManager.getCurrentAudioDevice() != nullptr)
        audioDeviceNeedsRecovery.store(false);
}

void MainComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff11151b));
    juce::ColourGradient topGradient(
        juce::Colour(0xff202735), 0.0f, 0.0f,
        juce::Colour(0xff151a22), static_cast<float>(getWidth()), 72.0f, false);
    g.setGradientFill(topGradient);
    g.fillRect(0, 0, getWidth(), 72);

    g.setColour(juce::Colour(0xff2d3745));
    g.fillRect(0, 71, getWidth(), 1);

    juce::ColourGradient sideGradient(
        juce::Colour(0xff1a2029), 0.0f, 72.0f,
        juce::Colour(0xff151a21), 192.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(sideGradient);
    g.fillRect(0, 72, 192, getHeight() - 72);

    g.setColour(juce::Colour(0xff2a3340));
    g.fillRect(191, 72, 1, getHeight() - 72);

    auto statusArea = juce::Rectangle<float>(
        static_cast<float>(getWidth() - 326),
        18.0f,
        310.0f,
        36.0f);
    g.setColour(juce::Colour(0xff202733));
    g.fillRoundedRectangle(statusArea, 18.0f);
    g.setColour(juce::Colour(0xff3a4655));
    g.drawRoundedRectangle(statusArea.reduced(0.5f), 18.0f, 1.0f);
}

void MainComponent::resized()
{
    auto content = getLocalBounds();
    auto topBar = content.removeFromTop(72);
    appTitle.setBounds(topBar.removeFromLeft(150).reduced(20, 8));
    appSubtitle.setBounds(topBar.removeFromLeft(180).reduced(0, 12));
    audioStatusLabel.setBounds(juce::Rectangle<int>(getWidth() - 318, 18, 294, 36).reduced(8, 6));

    auto navigation = content.removeFromLeft(192).reduced(16, 18);
    pedalboardButton.setBounds(navigation.removeFromTop(42));
    navigation.removeFromTop(7);
    pluginsButton.setBounds(navigation.removeFromTop(42));
    navigation.removeFromTop(7);
    looperButton.setBounds(navigation.removeFromTop(42));
    navigation.removeFromTop(7);
    settingsButton.setBounds(navigation.removeFromTop(42));

    tunerComponent.setBounds(24, getHeight() - 178, 144, 150);

    tabs.setTabBarDepth(0);
    tabs.setBounds(content.reduced(16, 12));

    if (effectsContainer == nullptr)
        return;

    const auto getEffectHeight = [](const EffectBase* effect)
    {
        if (dynamic_cast<const DelayEffect*>(effect) != nullptr)
            return 140;

        if (dynamic_cast<const OverdriveEffect*>(effect) != nullptr)
            return 140;

        if (dynamic_cast<const CabinetEffect*>(effect) != nullptr)
            return 140;

        if (dynamic_cast<const PitchEffect*>(effect) != nullptr)
            return 176;

        if (dynamic_cast<const NoiseGateEffect*>(effect) != nullptr)
            return 140;

        return 104;
    };

    const int margin = 16;
    const int spacing = 12;

    int requiredHeight = margin * 2;
    for (size_t i = 0; i < effects.size(); ++i)
    {
        requiredHeight += getEffectHeight(effects[i].get());
        if (i + 1 < effects.size())
            requiredHeight += spacing;
    }

    const int containerWidth = juce::jmax(1, effectsViewport.getWidth());
    const int containerHeight = juce::jmax(requiredHeight, effectsViewport.getHeight());
    effectsContainer->setSize(containerWidth, containerHeight);

    auto effectBounds = effectsContainer->getLocalBounds().reduced(margin);

    for (size_t i = 0; i < effects.size(); ++i)
    {
        constexpr int headerHeight = 38;
        auto cardBounds = effectBounds.removeFromTop(getEffectHeight(effects[i].get()));
        effects[i]->setBounds(cardBounds.withTrimmedTop(headerHeight).reduced(12, 10));
        if (i + 1 < effects.size())
            effectBounds.removeFromTop(spacing);
    }
    effectsContainer->repaint();

    // Layout VST tab
    if (vstTabComponent != nullptr)
    {
        auto vstBounds = vstTabComponent->getLocalBounds().reduced(16);
        auto topSection = vstBounds.removeFromTop(200);

        scanButton.setBounds(topSection.removeFromTop(30));
        topSection.removeFromTop(8);

        auto listSection = topSection.removeFromTop(120);
        pluginListBox.setBounds(listSection);
        topSection.removeFromTop(8);

        addPluginButton.setBounds(topSection.removeFromTop(30));

        vstBounds.removeFromTop(16);
        vstEffectsViewport.setBounds(vstBounds);
        updateVSTEffectsLayout();
    }
}

bool MainComponent::keyPressed(const juce::KeyPress& key)
{
    if (looperTabComponent != nullptr && looperTabComponent->handleKeyPress(key))
        return true;

    return false;
}
