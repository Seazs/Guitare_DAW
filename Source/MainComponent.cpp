#include "MainComponent.h"
#include "UiStyle.h"
#include "Looper/LooperTab.h"
#include <array>
#include <cmath>

namespace
{
    constexpr int maxInputs = 16;

    juce::String getCommandLineOption(const juce::String& name)
    {
        for (const auto& argument : juce::JUCEApplicationBase::getCommandLineParameterArray())
            if (argument.startsWith(name + "="))
                return argument.fromFirstOccurrenceOf("=", false, false).unquoted();
        return {};
    }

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

class SettingsWorkspace : public juce::Component
{
public:
    explicit SettingsWorkspace(juce::AudioDeviceManager& deviceManager)
    {
        lookAndFeel.setColour(juce::ListBox::backgroundColourId, juce::Colour(0xff171c24));
        lookAndFeel.setColour(juce::ListBox::textColourId, UiStyle::textBright);
        lookAndFeel.setColour(juce::ListBox::outlineColourId, UiStyle::outline);
        lookAndFeel.setColour(juce::ResizableWindow::backgroundColourId, UiStyle::card);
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
            deviceManager, 1, maxInputs, 1, 2, false, false, false, false);
        selector->setLookAndFeel(&lookAndFeel);
        selector->setItemHeight(28);
        addAndMakeVisible(selector.get());

        UiStyle::setupTitle(titleLabel, "Settings");
        addAndMakeVisible(titleLabel);
        hintLabel.setText("Audio device", juce::dontSendNotification);
        hintLabel.setFont(UiStyle::makeFont(12.0f));
        hintLabel.setColour(juce::Label::textColourId, UiStyle::textDim);
        addAndMakeVisible(hintLabel);
    }

    ~SettingsWorkspace() override
    {
        selector->setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(UiStyle::background);
        UiStyle::drawCard(g, cardArea);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(8, 4);
        auto header = area.removeFromTop(42);
        titleLabel.setBounds(header.removeFromLeft(110));
        hintLabel.setBounds(header);
        area.removeFromTop(4);
        cardArea = area;
        area = area.reduced(16, 14);
        const int width = juce::jmin(760, area.getWidth());
        selector->setBounds(area.withSizeKeepingCentre(width, area.getHeight()));
    }

private:
    juce::LookAndFeel_V4 lookAndFeel;
    std::unique_ptr<juce::AudioDeviceSelectorComponent> selector;
    juce::Label titleLabel, hintLabel;
    juce::Rectangle<int> cardArea;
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
    appLookAndFeel.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff3b82f6));
    appLookAndFeel.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff344456));
    appLookAndFeel.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    appLookAndFeel.setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff202733));
    appLookAndFeel.setColour(juce::PopupMenu::textColourId, juce::Colour(0xffeef3f8));
    appLookAndFeel.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff171c24));
    appLookAndFeel.setColour(juce::AlertWindow::backgroundColourId, juce::Colour(0xff202733));
    juce::LookAndFeel::setDefaultLookAndFeel(&appLookAndFeel);
    setLookAndFeel(&appLookAndFeel);

    tabs.setColour(juce::TabbedComponent::backgroundColourId, UiStyle::background);
    tabs.setOutline(0);
    tabs.setIndent(0);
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

    masterLabel.setText("Master", juce::dontSendNotification);
    masterLabel.setFont(juce::Font(juce::FontOptions(12.0f)));
    masterLabel.setJustificationType(juce::Justification::centredRight);
    masterLabel.setColour(juce::Label::textColourId, juce::Colour(0xffaeb9c8));
    addAndMakeVisible(masterLabel);

    masterSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    masterSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 62, 22);
    masterSlider.setRange(-60.0, 12.0, 0.1);
    masterSlider.setSkewFactorFromMidPoint(-12.0);
    masterSlider.setTextValueSuffix(" dB");
    masterSlider.setDoubleClickReturnValue(true, 0.0);
    masterSlider.onValueChange = [this]
    {
        engine.masterGain.store(juce::Decibels::decibelsToGain((float) masterSlider.getValue(), -60.0f));
    };
    addAndMakeVisible(masterSlider);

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

    configureNavigationButton(tracksButton, 1);
    configureNavigationButton(looperButton, 2);
    configureNavigationButton(settingsButton, 0);

    // Audio settings tab
    audioSettingsComponent = std::make_unique<SettingsWorkspace>(deviceManager);

    tabs.addTab("Settings", UiStyle::background, audioSettingsComponent.get(), false);

    // Tracks tab
    vstPluginManager.loadOrScan(getDataDirectory().getChildFile("plugins.xml"));
    tracksWorkspace = std::make_unique<TracksWorkspace>(engine, vstPluginManager,
                                                        getDataDirectory().getChildFile("Presets"));
    tabs.addTab("Tracks", UiStyle::background, tracksWorkspace.get(), false);

    // Looper tab
    setupLoopTab();

    engine.looperCallback = [this](juce::AudioBuffer<float>& buffer, int numSamples)
    {
        looperTabComponent->process(buffer, 0, numSamples);
    };
    engine.tunerCallback = [this](const juce::AudioBuffer<float>& buffer, int numSamples)
    {
        tunerComponent.pushSamples(buffer, 0, numSamples);
    };

    selectWorkspace(1);
    setSize(1200, 780);
    startTimerHz(10);

    loadPersistedState();
    masterSlider.setValue(juce::Decibels::gainToDecibels(engine.masterGain.load(), -60.0f),
                          juce::dontSendNotification);

    // For testing the interface without touching the sound card
    audioDisabled = juce::JUCEApplicationBase::getCommandLineParameterArray().contains("--no-audio");
    if (audioDisabled)
        return;

    deviceManager.addMidiInputDeviceCallback({}, &engine);

    if (juce::RuntimePermissions::isRequired(juce::RuntimePermissions::recordAudio)
        && !juce::RuntimePermissions::isGranted(juce::RuntimePermissions::recordAudio))
    {
        juce::RuntimePermissions::request(juce::RuntimePermissions::recordAudio,
            [this](bool granted) {
                setAudioChannels(granted ? maxInputs : 0, 2);
                restoreAudioDeviceState();
            });
    }
    else
    {
        setAudioChannels(maxInputs, 2);
        restoreAudioDeviceState();
    }
}

MainComponent::~MainComponent()
{
    stopTimer();
    deviceManager.removeMidiInputDeviceCallback({}, &engine);
    savePersistedState();
    shutdownAudio();
    setLookAndFeel(nullptr);
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

void MainComponent::selectWorkspace(int tabIndex)
{
    tabs.setCurrentTabIndex(tabIndex, false);
    tracksButton.setToggleState(tabIndex == 1, juce::dontSendNotification);
    looperButton.setToggleState(tabIndex == 2, juce::dontSendNotification);
    settingsButton.setToggleState(tabIndex == 0, juce::dontSendNotification);
}

// "--state-dir=<folder>" keeps a test run away from the real settings.
juce::File MainComponent::getDataDirectory() const
{
    const auto option = getCommandLineOption("--state-dir");
    if (juce::File::isAbsolutePath(option))
        return juce::File(option);

    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile(ProjectInfo::projectName);
}

juce::File MainComponent::getPersistedStateFile() const
{
    return getDataDirectory().getChildFile("state.xml");
}

void MainComponent::loadPersistedState()
{
    const auto stateFile = getPersistedStateFile();
    if (stateFile.existsAsFile())
    {
        persistedStateXml = juce::XmlDocument::parse(stateFile);

        if (persistedStateXml == nullptr)
            stateFile.copyFileTo(stateFile.getSiblingFile("state-unreadable.xml"));
    }

    restoreTracks();
    restoreLooperState();
}

void MainComponent::savePersistedState() const
{
    auto root = std::make_unique<juce::XmlElement>("GUITARFX_STATE");

    auto audioWrapper = std::make_unique<juce::XmlElement>("AUDIO_DEVICE_STATE");
    if (auto audioState = deviceManager.createStateXml())
        audioWrapper->addChildElement(audioState.release());
    else if (persistedStateXml != nullptr)
        if (auto* previous = persistedStateXml->getChildByName("AUDIO_DEVICE_STATE"))
            audioWrapper = std::make_unique<juce::XmlElement>(*previous);
    root->addChildElement(audioWrapper.release());

    root->addChildElement(engine.createStateXml().release());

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
                if (deviceManager.initialise(maxInputs, 2, audioState, true).isEmpty())
                    return;
            }
        }
    }

    configureDefaultAudioDevice();
}

void MainComponent::restoreTracks()
{
    if (persistedStateXml != nullptr)
    {
        if (auto* tracksXml = persistedStateXml->getChildByName("TRACKS"))
        {
            engine.restoreStateFromXml(*tracksXml);
            tracksWorkspace->refresh();
            return;
        }

        if (auto* legacyChain = persistedStateXml->getChildByName("VST_CHAIN"))
        {
            const auto stateFile = getPersistedStateFile();
            stateFile.copyFileTo(stateFile.getSiblingFile("state-before-tracks.xml"));
            engine.importLegacyChain(*legacyChain);
        }
    }

    if (engine.getTracks().empty())
        engine.addTrack("Guitar", Track::inputAuto);

    tracksWorkspace->refresh();
}

void MainComponent::restoreLooperState()
{
    if (persistedStateXml == nullptr || looperTabComponent == nullptr)
        return;

    if (auto* looperState = persistedStateXml->getChildByName("LOOPER_STATE"))
        looperTabComponent->restoreStateFromXml(*looperState);
}

void MainComponent::setupLoopTab()
{
    looperTabComponent = std::make_unique<LooperTabComponent>();
    tabs.addTab("Looper", UiStyle::background, looperTabComponent.get(), false);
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
    tunerComponent.prepareToPlay(sampleRate);

    int numInputs = 0;
    if (auto* device = deviceManager.getCurrentAudioDevice())
        numInputs = device->getActiveInputChannels().countNumberOfSetBits();
    engine.prepareToPlay(sampleRate, samplesPerBlockExpected, numInputs);

    if (looperTabComponent != nullptr)
        looperTabComponent->prepareToPlay(sampleRate, samplesPerBlockExpected);
}

void MainComponent::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    engine.process(bufferToFill);
}

void MainComponent::releaseResources()
{
    engine.releaseResources();

    if (looperTabComponent != nullptr)
        looperTabComponent->releaseResources();
}

void MainComponent::timerCallback()
{
    if (engine.masterClipped.exchange(false))
        clipTicksLeft = 15;
    else if (clipTicksLeft > 0)
        --clipTicksLeft;
    masterLabel.setText(clipTicksLeft > 0 ? "CLIP" : "Master", juce::dontSendNotification);
    masterLabel.setColour(juce::Label::textColourId,
                          juce::Colour(clipTicksLeft > 0 ? 0xffff5c63 : 0xffaeb9c8));

    masterMeter = juce::jmax(engine.masterPeak.exchange(0.0f), masterMeter * 0.6f);
    repaint(masterMeterArea);

    if (audioDisabled)
    {
        audioStatusLabel.setText("Audio disabled", juce::dontSendNotification);
        return;
    }

    if (--midiCheckTicks <= 0)
    {
        midiCheckTicks = 20;
        updateMidiDevices();
    }

    auto* audioDevice = deviceManager.getCurrentAudioDevice();
    if (audioDeviceNeedsRecovery.load()
        || audioDevice == nullptr
        || !audioDevice->isOpen()
        || !audioDevice->isPlaying())
        tryRestoreAudioDevice();

    audioDevice = deviceManager.getCurrentAudioDevice();
    audioStatusLabel.setText(
        audioDevice != nullptr && audioDevice->isOpen()
            ? audioDevice->getName() + "  |  " + juce::String(audioDevice->getCurrentSampleRate(), 0) + " Hz"
            : "Audio device unavailable",
        juce::dontSendNotification);

    // Read again: the device may have been reopened above.
    if (auto* device = deviceManager.getCurrentAudioDevice())
    {
        juce::StringArray names;
        const auto all = device->getInputChannelNames();
        const auto enabledInputs = device->getActiveInputChannels();
        for (int i = 0; i < all.size(); ++i)
            if (enabledInputs[i])
                names.add(all[i]);
        tracksWorkspace->setInputNames(names);
    }
}

// Opens every MIDI input, including those plugged in later. A device that refuses
// to open (used by another program) is tried again only after being unplugged.
void MainComponent::updateMidiDevices()
{
    const auto devices = juce::MidiInput::getAvailableDevices();
    juce::StringArray present;

    for (const auto& device : devices)
    {
        present.add(device.identifier);
        if (deviceManager.isMidiInputDeviceEnabled(device.identifier))
        {
            triedMidiDevices.removeString(device.identifier);
        }
        else if (!triedMidiDevices.contains(device.identifier))
        {
            triedMidiDevices.add(device.identifier);
            deviceManager.setMidiInputDeviceEnabled(device.identifier, true);
        }
    }

    for (int i = triedMidiDevices.size(); --i >= 0;)
        if (!present.contains(triedMidiDevices[i]))
            triedMidiDevices.remove(i);

    tracksWorkspace->setMidiDevices(devices);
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

    auto meter = masterMeterArea.toFloat();
    g.setColour(juce::Colour(0xff10141a));
    g.fillRoundedRectangle(meter, 3.0f);
    const float level = juce::jlimit(0.0f, 1.0f,
        juce::jmap(juce::Decibels::gainToDecibels(masterMeter, -60.0f), -60.0f, 0.0f, 0.0f, 1.0f));
    if (level > 0.0f)
    {
        g.setColour(juce::Colour(masterMeter > 1.0f ? 0xffe0565b : (masterMeter > 0.7f ? 0xffe8a33d : 0xff65d89b)));
        g.fillRoundedRectangle(meter.withWidth(meter.getWidth() * level), 3.0f);
    }
}

void MainComponent::resized()
{
    auto content = getLocalBounds();
    auto topBar = content.removeFromTop(72);
    appTitle.setBounds(topBar.removeFromLeft(150).reduced(20, 8));
    topBar.removeFromRight(336);
    auto masterArea = topBar.removeFromRight(juce::jmin(330, topBar.getWidth())).reduced(0, 12);
    masterMeterArea = masterArea.removeFromBottom(8).withTrimmedLeft(62);
    masterLabel.setBounds(masterArea.removeFromLeft(56));
    masterArea.removeFromLeft(4);
    masterSlider.setBounds(masterArea);
    appSubtitle.setVisible(topBar.getWidth() > 160);
    appSubtitle.setBounds(topBar.removeFromLeft(180).reduced(0, 12));
    audioStatusLabel.setBounds(juce::Rectangle<int>(getWidth() - 318, 18, 294, 36).reduced(8, 6));

    auto navigation = content.removeFromLeft(192).reduced(16, 18);
    tracksButton.setBounds(navigation.removeFromTop(42));
    navigation.removeFromTop(7);
    looperButton.setBounds(navigation.removeFromTop(42));
    navigation.removeFromTop(7);
    settingsButton.setBounds(navigation.removeFromTop(42));

    tunerComponent.setBounds(24, getHeight() - 178, 144, 150);

    tabs.setTabBarDepth(0);
    tabs.setBounds(content.reduced(16, 12));
}

bool MainComponent::keyPressed(const juce::KeyPress& key)
{
    if (looperTabComponent != nullptr && looperTabComponent->handleKeyPress(key))
        return true;

    return tracksWorkspace != nullptr && tracksWorkspace->handleKeyPress(key);
}
