#pragma once

#include <JuceHeader.h>
#include "../Effects/EffectBase.h"
#include "../VST/VSTPluginManager.h"
#include "../TempoClock.h"
#include <array>
#include <functional>

using EffectPtr = std::shared_ptr<EffectBase>;

namespace EffectFactory
{
    struct PedalInfo { const char* type; const char* name; };
    const std::vector<PedalInfo>& getPedals();
    EffectPtr createPedal(const juce::String& type);
    EffectPtr createFromXml(const juce::XmlElement& xml, VSTPluginManager& manager);
}

struct Track
{
    // Values >= 0 are a mono device input channel.
    enum InputMode { inputNone = -1, inputAuto = -2, inputStereo = -3 };

    // Message thread only
    juce::String name;
    juce::Colour colour;
    std::vector<EffectPtr> effects;
    juce::String midiDevice;                // "" = off, "*" = any, else a device identifier
    juce::String midiDeviceName;
    MidiBindings midiBindings;

    // Shared with the audio thread
    std::atomic<int> input { inputAuto };
    std::atomic<float> gain { 1.0f };
    std::atomic<bool> active { true };      // off: not processed at all
    std::atomic<bool> muted { false };
    std::atomic<bool> solo { false };
    std::atomic<bool> toLooper { true };
    std::atomic<float> peak { 0.0f };
    std::atomic<int> midiSource { 0 };      // 0 = off, 1 = any, else hash of the identifier
    std::atomic<int> midiChannel { 0 };     // 0 = all
    std::atomic<bool> midiReset { false };
    std::atomic<bool> midiActivity { false };

    void setMidi(const juce::String& identifier, const juce::String& name, int channel);

    // Audio thread only
    juce::SmoothedValue<float> smoothedGain;
    bool wasProcessing = false;
};

using TrackPtr = std::shared_ptr<Track>;

// Runs every track, sends the chosen ones through the looper and mixes the result.
// Structure changes happen on the message thread and are published as a new snapshot,
// so the audio thread never sees a half-edited list and never deletes an effect.
class TrackEngine : public juce::MidiInputCallback, private juce::Timer
{
public:
    explicit TrackEngine(VSTPluginManager& manager);
    ~TrackEngine() override;

    // Audio
    void prepareToPlay(double sampleRate, int blockSize, int numInputs);
    void process(const juce::AudioSourceChannelInfo& info);
    void releaseResources();

    TempoClock clock;       // before the tracks: their plugins point to it

    std::function<void()> looperBeginCallback;      // before the tracks are processed
    std::function<void(juce::AudioBuffer<float>&, int)> looperCallback;
    std::function<void(juce::AudioBuffer<float>&, int)> bandCallback;       // after the looper, which does not record it
    std::function<void(const juce::AudioBuffer<float>&, int)> tunerCallback;

    std::atomic<float> masterGain { 1.0f };
    std::atomic<float> masterPeak { 0.0f };
    std::atomic<bool> masterClipped { false };
    std::atomic<int> tunerInput { Track::inputAuto };

    // MIDI
    void handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& message) override;
    void queueMidi(const juce::String& deviceIdentifier, const juce::MidiMessage& message);
    void startMidiLearn(const TrackPtr& track, const EffectPtr& effect, const juce::String& key);
    void startLooperMidiLearn(const juce::String& key);
    void cancelMidiLearn() { learnKey.clear(); learnTrack.reset(); learnEffect.reset(); learnLooper = false; }
    bool isLearningLooperMidi() const { return learnLooper && learnKey.isNotEmpty(); }
    bool isLearningMidi() const { return learnKey.isNotEmpty(); }
    juce::String getLastMidiText() const { return lastMidiText; }
    std::function<void()> onMidiLearned;

    // Looper controls: keys such as "record", "stop", "undo", "clear", "mute1"
    MidiBindings looperBindings;
    std::function<void(const juce::String& key)> onLooperMidi;

    // Message thread
    const std::vector<TrackPtr>& getTracks() const { return tracks; }
    TrackPtr addTrack(const juce::String& name, int input);
    TrackPtr addTrackFromXml(const juce::XmlElement& xml, int index = -1);
    TrackPtr duplicateTrack(const TrackPtr& track);
    void removeTrack(const TrackPtr& track);
    void moveTrack(const TrackPtr& track, int delta);
    void addEffect(const TrackPtr& track, const EffectPtr& effect, int index = -1);
    void removeEffect(const TrackPtr& track, const EffectPtr& effect);
    void moveEffect(const TrackPtr& from, const EffectPtr& effect, const TrackPtr& to, int index);
    void replaceChain(const TrackPtr& track, const juce::XmlElement& presetXml);
    void selectTrackByNumber(int index);

    std::unique_ptr<juce::XmlElement> createTrackXml(const Track& track) const;
    std::unique_ptr<juce::XmlElement> createStateXml() const;
    void restoreStateFromXml(const juce::XmlElement& xml);
    void importLegacyChain(const juce::XmlElement& vstChain);

private:
    struct RenderTrack { TrackPtr track; std::vector<EffectPtr> effects; };
    struct RenderGraph { std::vector<RenderTrack> tracks; };
    using GraphPtr = std::shared_ptr<RenderGraph>;

    void timerCallback() override;
    void publish();
    void prepareTrack(Track& track);
    void restoreEffects(Track& track, const juce::XmlElement& xml);
    void fillInput(juce::AudioBuffer<float>& destination, int mode, int numSamples) const;
    void processChunk(const RenderGraph& graph, int numSamples);
    void collectMidi();
    void handleControlMessage(const juce::MidiMessage& message);
    bool applyBinding(MidiBinding& binding, const juce::MidiMessage& message, float& value, bool& pressed) const;

    struct MidiEvent { juce::uint8 data[3]; int size; int source; };
    struct MidiQueue
    {
        juce::AbstractFifo fifo { 1024 };
        std::array<MidiEvent, 1024> events;
        void push(const MidiEvent& event);
    };

    juce::CriticalSection midiWriteLock;    // several devices can write at once
    MidiQueue audioMidi, controlMidi;
    std::array<MidiEvent, 1024> blockMidi;
    int numBlockMidi = 0;
    juce::MidiBuffer trackMidi;

    juce::String learnKey, lastMidiText;
    std::weak_ptr<Track> learnTrack;
    std::weak_ptr<EffectBase> learnEffect;
    bool learnLooper = false;
    juce::uint32 learnStartMs = 0;

    VSTPluginManager& pluginManager;
    std::vector<TrackPtr> tracks;

    juce::SpinLock graphLock;
    GraphPtr liveGraph;
    std::vector<GraphPtr> retiredGraphs;

    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;
    int numDeviceInputs = 0;

    juce::AudioBuffer<float> inputBuffer, workBuffer, tunerBuffer, looperBus, directBus;
    juce::SmoothedValue<float> smoothedMaster;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackEngine)
};
