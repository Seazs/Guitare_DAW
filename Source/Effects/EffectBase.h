#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <memory>
#include <vector>

// One value the user can change. Read by the audio thread, written by the UI.
struct EffectParameter
{
    juce::String id, name, suffix;
    float minimum = 0.0f, maximum = 1.0f, step = 0.01f, defaultValue = 0.0f;
    juce::StringArray choices;          // non-empty: the value is an index in this list
    std::atomic<float> value { 0.0f };

    float get() const noexcept { return value.load(); }
    void set(float v) noexcept { value.store(juce::jlimit(minimum, maximum, v)); }
};

// Links one MIDI knob, pad or key to one control.
struct MidiBinding
{
    juce::String key;           // which control
    int channel = 1;
    int number = 0;
    bool isNote = false;
    int lastValue = 0;

    juce::String describe() const
    {
        return (isNote ? "note " : "CC ") + juce::String(number) + ", ch " + juce::String(channel);
    }
};

// Message thread only
struct MidiBindings
{
    std::vector<MidiBinding> list;

    const MidiBinding* find(const juce::String& key) const;
    void set(const MidiBinding& binding);
    void remove(const juce::String& key);
    void writeTo(juce::XmlElement& xml) const;
    void readFrom(const juce::XmlElement& xml);
};

// An audio processor usable in any track chain. The UI is built from its parameters.
class EffectBase
{
public:
    EffectBase() = default;
    virtual ~EffectBase() = default;

    virtual juce::String getTypeId() const = 0;
    virtual juce::String getName() const = 0;
    virtual void prepareToPlay(double sampleRate, int blockSize) = 0;
    virtual void process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples) = 0;
    virtual void releaseResources() = 0;

    // Audio thread. Only plugins use the MIDI.
    virtual void processWithMidi(juce::AudioBuffer<float>& buffer, int numSamples, const juce::MidiBuffer&)
    {
        process(buffer, 0, numSamples);
    }

    // Message thread, before prepareToPlay. Only plugins use it.
    virtual void setPlayHead(juce::AudioPlayHead*) {}

    // Audio thread: release the notes that are still held.
    virtual void releaseNotes() {}

    // Message thread: a MIDI control moved. value is 0..1.
    virtual void applyMidiValue(const juce::String& key, float value);

    MidiBindings midiBindings;

    // Audio thread: forget old audio when a track is switched back on.
    virtual void reset() {}

    virtual std::unique_ptr<juce::Component> createExtraEditor() { return nullptr; }
    virtual std::unique_ptr<juce::XmlElement> createStateXml() const;
    virtual void restoreStateFromXml(const juce::XmlElement& xml);

    bool isEnabled() const { return enabled.load(); }
    void setEnabled(bool e) { enabled.store(e); }

    const std::vector<std::unique_ptr<EffectParameter>>& getParameters() const { return parameters; }

protected:
    EffectParameter& addParameter(const juce::String& id, const juce::String& name,
                                  float minimum, float maximum, float step, float defaultValue,
                                  const juce::String& suffix = {});
    EffectParameter& addChoice(const juce::String& id, const juce::String& name,
                               const juce::StringArray& choices, int defaultIndex);

    std::atomic<bool> enabled { true };

private:
    std::vector<std::unique_ptr<EffectParameter>> parameters;

    JUCE_DECLARE_NON_COPYABLE(EffectBase)
};
