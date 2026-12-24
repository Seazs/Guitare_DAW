#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <memory>

class TrackEngine;

class LooperTabComponent : public juce::Component, private juce::Timer
{
public:
    static constexpr int maxTracks = 10;

    enum class TransportMode
    {
        Stopped = 0,
        Playing = 1,
        FirstRecording = 2,
        CountIn = 3         // waiting for the bar where the first recording starts
    };

    struct TrackState
    {
        juce::AudioBuffer<float> buffer;
        std::atomic<int> recordedSamples { 0 };
        std::atomic<float> trimStartPercent { 0.0f };
        std::atomic<float> trimEndPercent { 0.0f };
        std::atomic<float> level { 1.0f };
        std::atomic<bool> ready { false };
        std::atomic<bool> recording { false };
        std::atomic<bool> muted { false };
        std::atomic<int> latencyOffset { 0 };   // samples to read ahead, for layers recorded over a loop

        int recordPosition = 0;
        int playbackPosition = 0;
    };

    explicit LooperTabComponent(const juce::File& loopDirectory);   // Until the user chooses another one
    ~LooperTabComponent() override;

    void prepareToPlay(double sampleRate, int blockSize);
    void beginBlock();      // audio thread, before the tracks: applies commands and sets the tempo
    void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples);
    void releaseResources();
    bool isTempoLocked() const { return tempoLocked.load(); }

    std::unique_ptr<juce::XmlElement> createStateXml() const;
    void restoreStateFromXml(const juce::XmlElement& stateXml);
    bool saveLoopSet(const juce::File& directory, bool writeAudio = true);
    bool loadLoopSet(const juce::File& directory);
    bool openLoopSet(const juce::File& directory);          // load, and remember it for the next save
    bool overwriteLoopSet(const juce::File& directory);     // save over it, or create it
    juce::File getCurrentLoopSet() const { return currentLoopSet; }
    juce::File getAutosaveDirectory() const;
    void setTrackCount(int trackCount);
    int getTrackCount() const { return currentTrackCount; }
    void setTrackLevel(int trackIndex, float level);
    float getTrackLevel(int trackIndex) const;

    bool handleKeyPress(const juce::KeyPress& key);

    // MIDI control, message thread. Keys: record, stop, undo, clear, mute1 ... mute10
    void setEngine(TrackEngine* engineToUse);
    void handleMidiAction(const juce::String& key);
    void setRoundTripLatency(int samples) { roundTripLatency.store(juce::jmax(0, samples)); }

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    class LaneComponent;
    class LoopClock;

    friend class LaneComponent;

    void timerCallback() override;
    void autosave(bool force);
    bool writeAutosaveAudio();
    juce::String getAutosaveParameterSignature() const;
    void markAutosaveUpToDate();
    void chooseLoopDirectory();
    void saveCurrentLoopSet();
    void saveNamedLoopSet();
    void saveLoopSetTo(const juce::File& directory);
    void showLoadLoopSetDialog();
    void pressRecord();
    void undoLastLayer();
    void askClearAll();
    void prepareRecordingMemory();
    void showMidiMenu();
    juce::String getRecordButtonText() const;
    void updateLoopDirectoryLabel();
    bool writeTrackAudio(const juce::File& file, const juce::AudioBuffer<float>& buffer, int numSamples) const;
    bool readTrackAudio(const juce::File& file, juce::AudioBuffer<float>& buffer) const;

    void handlePendingCommands();
    void handleSpaceCommand();
    void handleStopCommand();
    void handleClearCommand();
    void ensureLaneUiExists(int laneIndex);
    void startFirstRecording(bool onGrid);
    void startCountIn();
    void finishOnGrid();
    void completeGridLoop(int lengthSamples, int playPosition);
    int getGridLength(int recordedSamples) const;
    void restartLoopPhase(double ppq);
    void updateTempo();
    bool isDrivableLength(int beats, int lengthSamples) const;
    int guessLoopBeats(int lengthSamples) const;
    void refreshTempoControls();
    void armNextRecording();
    void beginRecordingTrack(int trackIndex, int targetLengthSamples, bool firstRecording);
    void finalizeRecordingTrack(int trackIndex);
    void stopTransport();
    void clearAllTracks();
    void clearTrack(int trackIndex);
    void askRemoveTrack(int trackIndex);
    void removeTrack(int trackIndex);
    void recalculateMasterLoop();
    void autoTrimTrack(int trackIndex);
    void setTrackTrimPercent(int trackIndex, bool startTrim, float percent);
    float getTrackTrimPercent(int trackIndex, bool startTrim) const;
    juce::String getTrackStatusText(int trackIndex) const;
    juce::String getTransportStatusText() const;
    int getTrimStartSamples(const TrackState& track) const;
    int getTrimEndSamples(const TrackState& track) const;
    int getPlaybackLengthSamples(const TrackState& track) const;
    bool isTransportPlaying() const;
    int getNextFreeTrackIndex() const;
    void ensureRecordingCapacity(TrackState& track, int requiredSamples, int channelCount, bool exactSize);
    void recordChunk(TrackState& track, juce::AudioBuffer<float>& buffer, int startSample, int numSamples);
    void mixTrackPlayback(TrackState& track, juce::AudioBuffer<float>& buffer, int startSample, int numSamples);
    void mixSeamPreview(juce::AudioBuffer<float>& buffer, int startSample, int numSamples);
    void processSegment(juce::AudioBuffer<float>& buffer, int startSample, int numSamples);
    void refreshLaneUi();
    int getTrackCountReady() const;

    std::array<TrackState, maxTracks> tracks;
    std::array<std::unique_ptr<LaneComponent>, maxTracks> laneUi;
    juce::CriticalSection processLock;      // taken before trackBufferLock
    juce::CriticalSection trackBufferLock;

    juce::Label headerLabel;
    juce::Label transportLabel;
    juce::TextButton recordArmButton { "Record" };
    juce::TextButton stopButton { "Stop" };
    juce::TextButton undoButton { "Undo layer" };
    juce::TextButton clearButton { "Clear all" };
    juce::TextButton midiButton { "MIDI" };
    std::unique_ptr<LoopClock> loopClock;
    juce::ToggleButton autoTrimCapturedToggle { "Auto-trim first loop" };
    juce::ToggleButton seamAuditionToggle { "Audition seam" };
    juce::Rectangle<int> toolbarArea;
    juce::Label tempoModeLabel;
    juce::ComboBox tempoModeBox;
    juce::ComboBox loopBeatsBox;
    juce::ComboBox gridBarsBox;
    juce::ComboBox seamPreviewLengthBox;
    juce::TextButton saveLoopButton { "Save set" };
    juce::TextButton saveLoopAsButton { "Save as" };
    juce::TextButton loadLoopButton { "Load set" };
    juce::TextButton loadAutosaveButton { "Load autosave" };
    juce::TextButton chooseLoopDirectoryButton { "Save folder" };
    juce::Label loopDirectoryLabel;
    std::unique_ptr<juce::FileChooser> loopFileChooser;
    std::unique_ptr<juce::AlertWindow> loopLoadWindow;
    juce::Viewport lanesViewport;
    std::unique_ptr<juce::Component> lanesContainer;

    juce::TextButton AddLaneButton { "Add Lane" };

    std::atomic<int> pendingSpaceCommands { 0 };
    std::atomic<int> pendingStopCommands { 0 };
    std::atomic<int> pendingClearCommands { 0 };
    std::array<std::atomic<int>, maxTracks> pendingLaneClearCommands {};
    std::atomic<bool> autoTrimCapturedEnabled { true };
    std::atomic<bool> seamAuditionEnabled { false };
    std::atomic<int> seamPreviewLengthMs { 1000 };
    std::atomic<int> seamPreviewPosition { 0 };

    std::atomic<int> transportMode { static_cast<int>(TransportMode::Stopped) };
    std::atomic<int> masterLoopLengthSamples { 0 };
    std::atomic<int> masterTimelinePosition { 0 };
    std::atomic<int> recordingTrackIndex { -1 };
    std::atomic<int> armedTrackIndex { -1 };
    std::atomic<int> masterTrackIndex { -1 };
    std::atomic<int> lastLayerIndex { -1 };
    std::atomic<int> roundTripLatency { 0 };
    TrackEngine* engine = nullptr;

    // Tempo. Free: the first loop sets the tempo. Grid: the tempo sets the length of the loop.
    std::atomic<bool> gridMode { false };
    std::atomic<int> gridBars { 0 };            // 0: until Record is pressed again
    std::atomic<bool> gridLoop { false };       // the current loop was recorded on the grid
    std::atomic<int> loopBeats { 0 };           // 0: too short or long to have a tempo
    std::atomic<int> requestedBeats { -1 };     // -1: nothing asked, 0: guess
    std::atomic<bool> tempoLocked { false };
    // Audio thread, or under processLock
    bool loopBeatsChosen = false;
    int tempoLoopLength = 0;
    double loopStartPpq = 0.0;
    juce::int64 loopsPlayed = 0;
    bool clockRanBeforeCountIn = false;
    bool gridClosedByItself = false;            // at the chosen length, without a press
    bool gridFinishPressed = false;
    // Written by the audio thread, shown by the interface
    std::atomic<double> gridBarSamples { 0.0 };
    std::atomic<int> gridTargetSamples { 0 };   // 0: still open

    juce::uint32 midiClearPressedAt = 0;
    bool clearDialogOpen = false;

    double currentSampleRate = 44100.0;
    int currentBlockSize = 128;
    int currentChannelCount = 2;
    int currentTrackCount = 0;
    // Autosave. Audio changes bump audioRevision (any thread); parameters are compared
    // through a text signature. The message thread writes once the state has settled.
    std::atomic<juce::uint32> audioRevision { 0 };
    juce::uint32 savedAudioRevision = 0;
    juce::String savedParameterSignature;
    juce::uint32 pendingAudioRevision = 0;
    juce::String pendingParameterSignature;
    juce::uint32 pendingChangeSeenAt = 0;
    bool autosaveRotatedThisRun = false;
    juce::File defaultLoopDirectory;
    juce::File currentLoopSet;              // the set that was loaded or saved last. Empty: none
    juce::uint32 loopSetSavedAt = 0;


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LooperTabComponent)
};