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
        selector = std::make_unique<juce::AudioDeviceSelectorComponent>(
            deviceManager, 1, maxInputs, 1, 2, false, false, false, false);
        selector->setItemHeight(28);
        addAndMakeVisible(selector.get());

        UiStyle::setupTitle(titleLabel, "Settings");
        addAndMakeVisible(titleLabel);
        hintLabel.setText("Style and audio device", juce::dontSendNotification);
        hintLabel.setFont(UiStyle::makeFont(12.0f));
        UiStyle::setThemeColour(hintLabel, juce::Label::textColourId, UiStyle::textDim);
        addAndMakeVisible(hintLabel);

        styleLabel.setText("Style", juce::dontSendNotification);
        styleLabel.setFont(UiStyle::makeFont(15.0f, true));
        UiStyle::setThemeColour(styleLabel, juce::Label::textColourId, UiStyle::textBright);
        addAndMakeVisible(styleLabel);

        for (const auto& name : UiStyle::getThemeNames())
        {
            auto* button = themeButtons.add(new juce::TextButton(name));
            const int index = themeButtons.size() - 1;
            button->setClickingTogglesState(true);
            button->setRadioGroupId(1002);
            button->onClick = [this, index] { if (onThemeChosen) onThemeChosen(index); };
            addAndMakeVisible(button);
        }
    }

    std::function<void(int)> onThemeChosen;

    void showTheme(int index)
    {
        for (int i = 0; i < themeButtons.size(); ++i)
            themeButtons[i]->setToggleState(i == index, juce::dontSendNotification);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(UiStyle::background);
        UiStyle::drawCard(g, styleArea);
        UiStyle::drawCard(g, cardArea);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(8, 4);
        auto header = area.removeFromTop(42);
        titleLabel.setBounds(header.removeFromLeft(110));
        hintLabel.setBounds(header);
        area.removeFromTop(4);
        styleArea = area.removeFromTop(58);
        area.removeFromTop(10);
        auto styles = styleArea.reduced(16, 14);
        styleLabel.setBounds(styles.removeFromLeft(70));
        const int buttonWidth = juce::jmin(120, styles.getWidth() / juce::jmax(1, themeButtons.size()));
        for (auto* button : themeButtons)
            button->setBounds(styles.removeFromLeft(buttonWidth).withTrimmedRight(8));

        cardArea = area;
        area = area.reduced(16, 14);
        const int width = juce::jmin(760, area.getWidth());
        selector->setBounds(area.withSizeKeepingCentre(width, area.getHeight()));
    }

private:
    std::unique_ptr<juce::AudioDeviceSelectorComponent> selector;
    juce::Label titleLabel, hintLabel, styleLabel;
    juce::OwnedArray<juce::TextButton> themeButtons;
    juce::Rectangle<int> cardArea, styleArea;
};

MainComponent::MainComponent()
{
    UiStyle::selectTheme(0);
    UiStyle::setupLookAndFeel(appLookAndFeel);
    juce::LookAndFeel::setDefaultLookAndFeel(&appLookAndFeel);
    setLookAndFeel(&appLookAndFeel);

    UiStyle::setThemeColour(tabs, juce::TabbedComponent::backgroundColourId, UiStyle::background);
    tabs.setOutline(0);
    tabs.setIndent(0);
    addAndMakeVisible(tabs);
    setWantsKeyboardFocus(true);

    appTitle.setText("GuitarFX", juce::dontSendNotification);
    appTitle.setFont(UiStyle::makeFont(23.0f, true));
    UiStyle::setThemeColour(appTitle, juce::Label::textColourId, UiStyle::textBright);
    addAndMakeVisible(appTitle);

    appSubtitle.setText("Live guitar workspace", juce::dontSendNotification);
    appSubtitle.setFont(UiStyle::makeFont(13.0f));
    UiStyle::setThemeColour(appSubtitle, juce::Label::textColourId, UiStyle::textDim);
    addAndMakeVisible(appSubtitle);

    audioStatusLabel.setJustificationType(juce::Justification::centredRight);
    audioStatusLabel.setFont(UiStyle::makeFont(13.0f));
    UiStyle::setThemeColour(audioStatusLabel, juce::Label::textColourId, UiStyle::textNormal);
    addAndMakeVisible(audioStatusLabel);

    addAndMakeVisible(tunerComponent);
    tunerComponent.onClick = [this] { showTunerView(true); };

    cpuLabel.setJustificationType(juce::Justification::centredRight);
    cpuLabel.setFont(UiStyle::makeFont(13.0f));
    cpuLabel.setTooltip("How much of the time for each audio block is used. Above 70 %, sound may crackle.");
    UiStyle::setThemeColour(cpuLabel, juce::Label::textColourId, UiStyle::textDim);
    addAndMakeVisible(cpuLabel);

    tempoBar.isTempoLocked = [this] { return looperTabComponent != nullptr && looperTabComponent->isTempoLocked(); };
    addAndMakeVisible(tempoBar);

    masterLabel.setText("Master", juce::dontSendNotification);
    masterLabel.setFont(juce::Font(juce::FontOptions(12.0f)));
    masterLabel.setJustificationType(juce::Justification::centredRight);
    UiStyle::setThemeColour(masterLabel, juce::Label::textColourId, UiStyle::textNormal);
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
        UiStyle::GuitarLookAndFeel::setNavigation(button);
        addAndMakeVisible(button);
    };

    configureNavigationButton(tracksButton, 1);
    configureNavigationButton(looperButton, 2);
    configureNavigationButton(practiceButton, 3);
    configureNavigationButton(settingsButton, 0);

    // Audio settings tab
    auto settings = std::make_unique<SettingsWorkspace>(deviceManager);
    settings->showTheme(UiStyle::currentTheme);
    settings->onThemeChosen = [this](int index) { applyTheme(index); };
    audioSettingsComponent = std::move(settings);

    tabs.addTab("Settings", UiStyle::background, audioSettingsComponent.get(), false);

    // Tracks tab
    vstPluginManager.loadOrScan(getDataDirectory().getChildFile("plugins.xml"));
    tracksWorkspace = std::make_unique<TracksWorkspace>(engine, vstPluginManager,
                                                        getDataDirectory().getChildFile("Presets"));
    tabs.addTab("Tracks", UiStyle::background, tracksWorkspace.get(), false);

    // Looper tab
    setupLoopTab();

    // Practice tab
    practiceTab = std::make_unique<PracticeTab>(getDataDirectory().getChildFile("practice.xml"), engine.clock);
    practiceTab->setTempoLockCheck([this] { return looperTabComponent->isTempoLocked(); });
    tabs.addTab("Practice", UiStyle::background, practiceTab.get(), false);

    engine.looperBeginCallback = [this] { looperTabComponent->beginBlock(); };
    engine.looperCallback = [this](juce::AudioBuffer<float>& buffer, int numSamples)
    {
        looperTabComponent->process(buffer, 0, numSamples);
    };
    engine.bandCallback = [this](juce::AudioBuffer<float>& buffer, int numSamples) { practiceTab->renderBand(buffer, numSamples); };
    engine.tunerCallback = [this](const juce::AudioBuffer<float>& buffer, int numSamples)
    {
        tunerComponent.pushSamples(buffer, 0, numSamples);
        practiceTab->pushSamples(buffer, numSamples);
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

void MainComponent::applyTheme(int index)
{
    UiStyle::selectTheme(index);
    UiStyle::setupLookAndFeel(appLookAndFeel);
    static_cast<SettingsWorkspace*>(audioSettingsComponent.get())->showTheme(UiStyle::currentTheme);

    // The pages that are not shown have no parent, so they are refreshed one by one.
    for (auto* component : std::initializer_list<juce::Component*> { this, audioSettingsComponent.get(),
                                                                     tracksWorkspace.get(), looperTabComponent.get(),
                                                                     practiceTab.get() })
    {
        component->sendLookAndFeelChange();
        UiStyle::refreshTheme(*component);
    }
    for (int i = 0; i < tabs.getNumTabs(); ++i)
        tabs.setTabBackgroundColour(i, UiStyle::background);
    if (auto* window = findParentComponentOfClass<juce::ResizableWindow>())
        window->setBackgroundColour(UiStyle::background);
}

void MainComponent::showTunerView(bool show)
{
    if (!show)
    {
        tunerView.reset();
        return;
    }
    if (tunerView != nullptr)
        return;

    tunerView = std::make_unique<TunerView>(tunerComponent);
    tunerView->onClose = [safe = juce::Component::SafePointer<MainComponent>(this)] { juce::MessageManager::callAsync([safe]
                                                                  { if (safe != nullptr) safe->showTunerView(false); }); };
    addAndMakeVisible(*tunerView);
    tunerView->setBounds(getLocalBounds());
}

void MainComponent::selectWorkspace(int tabIndex)
{
    tabs.setCurrentTabIndex(tabIndex, false);
    tracksButton.setToggleState(tabIndex == 1, juce::dontSendNotification);
    looperButton.setToggleState(tabIndex == 2, juce::dontSendNotification);
    practiceButton.setToggleState(tabIndex == 3, juce::dontSendNotification);
    settingsButton.setToggleState(tabIndex == 0, juce::dontSendNotification);
}

// "--state-dir=<folder>" keeps a test run away from the real settings.
juce::File MainComponent::getDataDirectory() const
{
    const auto option = getCommandLineOption("--state-dir");
    if (juce::File::isAbsolutePath(option))
        return juce::File(option);

    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("NewProject"); // Original app name: keeps existing settings and loops.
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

    if (persistedStateXml != nullptr)
        applyTheme(UiStyle::getThemeNames().indexOf(persistedStateXml->getStringAttribute("theme")));

    restoreTracks();
    restoreLooperState();
}

void MainComponent::savePersistedState() const
{
    auto root = std::make_unique<juce::XmlElement>("GUITARFX_STATE");
    root->setAttribute("theme", UiStyle::getThemeNames()[UiStyle::currentTheme]);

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
    looperTabComponent->setEngine(&engine);
    engine.onLooperMidi = [this](const juce::String& key) { looperTabComponent->handleMidiAction(key); };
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
    practiceTab->prepareToPlay(sampleRate);

    int numInputs = 0;
    if (auto* device = deviceManager.getCurrentAudioDevice())
        numInputs = device->getActiveInputChannels().countNumberOfSetBits();
    engine.prepareToPlay(sampleRate, samplesPerBlockExpected, numInputs);

    if (looperTabComponent != nullptr)
    {
        looperTabComponent->prepareToPlay(sampleRate, samplesPerBlockExpected);
        if (auto* device = deviceManager.getCurrentAudioDevice())
            looperTabComponent->setRoundTripLatency(device->getInputLatencyInSamples()
                                                    + device->getOutputLatencyInSamples());
    }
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
    UiStyle::setThemeColour(masterLabel, juce::Label::textColourId,
                            clipTicksLeft > 0 ? UiStyle::bad : UiStyle::textNormal);

    masterMeter = juce::jmax(engine.masterPeak.exchange(0.0f), masterMeter * 0.6f);
    repaint(masterMeterArea);

    const float cpu = audioDisabled ? 0.0f : (float) deviceManager.getCpuUsage();
    cpuLabel.setText("CPU " + juce::String(juce::roundToInt(cpu * 100.0f)) + " %", juce::dontSendNotification);
    UiStyle::setThemeColour(cpuLabel, juce::Label::textColourId, cpu > 0.7f ? UiStyle::bad : UiStyle::textDim);

    // Save regularly, so a crash does not lose the tracks and their settings.
    if (++stateSaveTicks >= 600)
    {
        stateSaveTicks = 0;
        savePersistedState();
    }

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
    const bool running = audioDevice != nullptr && audioDevice->isOpen() && audioDevice->isPlaying();
    if (running != audioRunning)
    {
        audioRunning = running;
        repaint();
    }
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
    g.fillAll(UiStyle::background);
    g.setColour(UiStyle::headerFill);
    g.fillRect(0, 0, getWidth(), 72);
    g.setColour(UiStyle::cardOutline);
    g.fillRect(0, 71, getWidth(), 1);

    UiStyle::drawLogo(g, juce::Rectangle<float>(18.0f, 18.0f, 36.0f, 36.0f));

    g.setColour(UiStyle::sidebar);
    g.fillRect(0, 72, 192, getHeight() - 72);

    g.setColour(UiStyle::cardOutline);
    g.fillRect(191, 72, 1, getHeight() - 72);

    auto statusArea = juce::Rectangle<float>(
        static_cast<float>(getWidth() - 326),
        18.0f,
        310.0f,
        36.0f);
    g.setColour(UiStyle::card);
    g.fillRoundedRectangle(statusArea, 8.0f);
    g.setColour(UiStyle::cardOutline);
    g.drawRoundedRectangle(statusArea.reduced(0.5f), 8.0f, 1.0f);

    // Lamp: lit while the sound card runs
    const auto lamp = juce::Rectangle<float>(10.0f, 10.0f).withCentre({ statusArea.getX() + 18.0f, statusArea.getCentreY() });
    g.setColour(audioRunning ? UiStyle::good : UiStyle::bad);
    g.fillRoundedRectangle(lamp, 2.5f);

    auto meter = masterMeterArea.toFloat();
    g.setColour(UiStyle::inset);
    g.fillRoundedRectangle(meter, 3.0f);
    const float level = juce::jlimit(0.0f, 1.0f,
        juce::jmap(juce::Decibels::gainToDecibels(masterMeter, -60.0f), -60.0f, 0.0f, 0.0f, 1.0f));
    if (level > 0.0f)
    {
        g.setColour(masterMeter > 1.0f ? UiStyle::bad : (masterMeter > 0.7f ? UiStyle::warn : UiStyle::good));
        g.fillRoundedRectangle(meter.withWidth(meter.getWidth() * level), 3.0f);
    }
}

void MainComponent::resized()
{
    auto content = getLocalBounds();
    auto topBar = content.removeFromTop(72);
    topBar.removeFromLeft(60);
    appTitle.setBounds(topBar.removeFromLeft(110).reduced(0, 8));
    topBar.removeFromRight(336);
    tempoBar.setBounds(topBar.removeFromLeft(290).withTrimmedTop(18).withHeight(40));
    topBar.removeFromLeft(8);
    auto masterArea = topBar.removeFromRight(juce::jmin(330, topBar.getWidth())).reduced(0, 12);
    auto meterRow = masterArea.removeFromBottom(6);
    masterLabel.setBounds(masterArea.removeFromLeft(56));
    masterArea.removeFromLeft(4);
    masterSlider.setBounds(masterArea);
    masterMeterArea = meterRow.withLeft(masterArea.getX()).withRight(masterArea.getRight() - 66);
    appSubtitle.setVisible(topBar.getWidth() > 160);
    appSubtitle.setBounds(topBar.removeFromLeft(180).reduced(0, 12));
    audioStatusLabel.setBounds(juce::Rectangle<int>(getWidth() - 296, 18, 278, 36).reduced(8, 6).withTrimmedRight(76));

    auto navigation = content.removeFromLeft(192).reduced(16, 18);
    tracksButton.setBounds(navigation.removeFromTop(42));
    navigation.removeFromTop(7);
    looperButton.setBounds(navigation.removeFromTop(42));
    navigation.removeFromTop(7);
    practiceButton.setBounds(navigation.removeFromTop(42));
    navigation.removeFromTop(7);
    settingsButton.setBounds(navigation.removeFromTop(42));

    tunerComponent.setBounds(24, getHeight() - 178, 144, 150);
    cpuLabel.setBounds(juce::Rectangle<int>(getWidth() - 296, 18, 278, 36).reduced(10, 6).removeFromRight(70));

    if (tunerView != nullptr)
        tunerView->setBounds(getLocalBounds());

    tabs.setTabBarDepth(0);
    tabs.setBounds(content.reduced(16, 12));
}

bool MainComponent::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress('t', 0, 0) || key == juce::KeyPress('T', 0, 0)
        || (tunerView != nullptr && key == juce::KeyPress::escapeKey))
    {
        showTunerView(tunerView == nullptr);
        return true;
    }

    if (looperTabComponent != nullptr && looperTabComponent->handleKeyPress(key))
        return true;

    return tracksWorkspace != nullptr && tracksWorkspace->handleKeyPress(key);
}
