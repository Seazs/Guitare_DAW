#pragma once

#include <JuceHeader.h>
#include "TrackEngine.h"
#include "../VST/VSTPluginManager.h"

// The Tracks page: one row per track, and the settings of the selected effect below.
class TracksWorkspace : public juce::Component,
                        public juce::DragAndDropContainer,
                        private juce::AsyncUpdater,
                        private juce::Timer
{
public:
    TracksWorkspace(TrackEngine& engine, VSTPluginManager& manager, const juce::File& presetFolder);
    ~TracksWorkspace() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool handleKeyPress(const juce::KeyPress& key);

    // Rebuilds the rows after the current event, so a row may safely call it.
    void refresh() { triggerAsyncUpdate(); }
    void setInputNames(const juce::StringArray& names);
    void setMidiDevices(const juce::Array<juce::MidiDeviceInfo>& devices) { midiDevices = devices; }
    const juce::StringArray& getInputNames() const { return inputNames; }

private:
    class EffectChip;
    class ChainView;
    class TrackRow;
    class EffectPicker;
    class EffectPanel;
    friend class EffectPanel;

    void handleAsyncUpdate() override;
    void timerCallback() override;
    void layoutRows();

    void selectTrack(const TrackPtr& track);
    void selectEffect(const TrackPtr& track, const EffectPtr& effect, bool openEditor);
    void showPicker(const TrackPtr& track, juce::Component& anchor);
    void showTrackMenu(const TrackPtr& track, juce::Component& anchor);
    void showMidiMenu(const TrackPtr& track, juce::Component& anchor);
    void showLearnMenu(juce::Component& anchor);
    void learn(const TrackPtr& track, const EffectPtr& effect, const juce::String& key);
    static juce::String bindingText(const MidiBindings& bindings, const juce::String& key);
    void showAddTrackMenu();
    void askPresetName(const TrackPtr& track);
    void writePreset(const TrackPtr& track, const juce::File& file);
    void confirmRemoveTrack(const TrackPtr& track);
    void deleteEffect(const TrackPtr& track, const EffectPtr& effect);
    juce::Array<juce::File> findPresets() const;

    TrackEngine& engine;
    VSTPluginManager& pluginManager;
    juce::File presetFolder;
    juce::StringArray inputNames;
    juce::Array<juce::MidiDeviceInfo> midiDevices;
    juce::uint32 learnStarted = 0;

    TrackPtr selectedTrack;
    EffectPtr selectedEffect;

    juce::Label titleLabel, hintLabel;
    juce::TextButton addTrackButton;
    juce::Viewport viewport;
    juce::Component rowContainer;
    std::vector<std::unique_ptr<TrackRow>> rows;
    std::unique_ptr<EffectPanel> panel;
    std::unique_ptr<juce::AlertWindow> nameWindow;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TracksWorkspace)
};
