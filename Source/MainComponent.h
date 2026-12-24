#pragma once

#include <JuceHeader.h>
#include <memory>
#include "Tracks/TrackEngine.h"
#include "Tracks/TracksWorkspace.h"
#include "VST/VSTPluginManager.h"
#include "Looper/LooperTab.h"
#include "Practice/PracticeTab.h"
#include "TunerComponent.h"
#include "TunerView.h"
#include "TempoBar.h"
#include "UiStyle.h"

class MainComponent : public juce::AudioAppComponent, private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override;
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) override;
    void releaseResources() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void loadPersistedState();
    void savePersistedState() const;
    void restoreAudioDeviceState();
    void restoreTracks();
    void restoreLooperState();
    void configureDefaultAudioDevice();
    void setupLoopTab();
    void applyTheme(int index);
    void selectWorkspace(int tabIndex);
    void timerCallback() override;
    void tryRestoreAudioDevice();
    void updateMidiDevices();
    void showTunerView(bool show);

    juce::File getDataDirectory() const;
    juce::File getPersistedStateFile() const;

    UiStyle::GuitarLookAndFeel appLookAndFeel;
    juce::TabbedComponent tabs{ juce::TabbedButtonBar::TabsAtTop };
    juce::Label appTitle;
    juce::Label appSubtitle;
    juce::Label audioStatusLabel;
    juce::TextButton tracksButton { "Tracks" };
    juce::TextButton looperButton { "Looper" };
    juce::TextButton practiceButton { "Practice" };
    juce::TextButton settingsButton { "Settings" };
    juce::Label cpuLabel;
    std::unique_ptr<TunerView> tunerView;
    TunerComponent tunerComponent;
    juce::Label masterLabel;
    juce::Slider masterSlider;
    juce::Rectangle<int> masterMeterArea;
    float masterMeter = 0.0f;
    int clipTicksLeft = 0;
    int midiCheckTicks = 0;
    int stateSaveTicks = 0;
    bool audioRunning = false;
    juce::StringArray triedMidiDevices;
    bool audioDisabled = false;

    std::unique_ptr<juce::Component> audioSettingsComponent;

    VSTPluginManager vstPluginManager;
    TrackEngine engine { vstPluginManager };
    TempoBar tempoBar { engine.clock };
    std::unique_ptr<TracksWorkspace> tracksWorkspace;
    juce::TooltipWindow tooltipWindow { this };

    std::unique_ptr<LooperTabComponent> looperTabComponent;
    std::unique_ptr<PracticeTab> practiceTab;
    std::unique_ptr<juce::XmlElement> persistedStateXml;

    std::atomic<bool> audioDeviceNeedsRecovery { false };
    bool restoringAudioDevice = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
