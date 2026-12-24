#include "TrackEngine.h"
#include "../Effects/CabinetEffect.h"
#include "../Effects/DelayEffect.h"
#include "../Effects/DistortionEffect.h"
#include "../Effects/NoiseGateEffect.h"
#include "../Effects/Overdrive.h"
#include "../Effects/PitchEffect.h"
#include "../Effects/ReverbEffect.h"
#include "../Effects/AmpEffect.h"
#include "../Effects/EqEffect.h"
#include "../Effects/CompressorEffect.h"
#include "../Effects/ChorusEffect.h"
#include "../VST/VSTEffect.h"
#include <algorithm>
#include <cmath>

namespace EffectFactory
{
    const std::vector<PedalInfo>& getPedals()
    {
        static const std::vector<PedalInfo> pedals {
            { "gate", "Noise Gate" }, { "compressor", "Compressor" }, { "overdrive", "Overdrive" },
            { "distortion", "Distortion" }, { "amp", "Amp" }, { "cabinet", "Cabinet" }, { "eq", "EQ" },
            { "transpose", "Transpose" }, { "chorus", "Chorus" }, { "delay", "Delay" }, { "reverb", "Reverb" }
        };
        return pedals;
    }

    EffectPtr createPedal(const juce::String& type)
    {
        if (type == "gate")       return std::make_shared<NoiseGateEffect>();
        if (type == "overdrive")  return std::make_shared<OverdriveEffect>();
        if (type == "distortion") return std::make_shared<DistortionEffect>();
        if (type == "transpose")  return std::make_shared<PitchEffect>();
        if (type == "cabinet")    return std::make_shared<CabinetEffect>();
        if (type == "delay")      return std::make_shared<DelayEffect>();
        if (type == "reverb")     return std::make_shared<ReverbEffect>();
        if (type == "amp")        return std::make_shared<AmpEffect>();
        if (type == "eq")         return std::make_shared<EqEffect>();
        if (type == "compressor") return std::make_shared<CompressorEffect>();
        if (type == "chorus")     return std::make_shared<ChorusEffect>();
        return nullptr;
    }

    EffectPtr createFromXml(const juce::XmlElement& xml, VSTPluginManager& manager)
    {
        EffectPtr effect;

        // VST_EFFECT is the tag used before tracks existed.
        if (xml.hasTagName("VST_EFFECT") || xml.getStringAttribute("type") == "vst")
        {
            juce::PluginDescription description;
            if (VSTEffect::readDescription(xml, description))
                effect = std::make_shared<VSTEffect>(manager, description);
        }
        else
        {
            effect = createPedal(xml.getStringAttribute("type"));
        }

        if (effect != nullptr)
            effect->restoreStateFromXml(xml);

        return effect;
    }
}

namespace
{
    juce::Colour trackColour(size_t index)
    {
        static const juce::uint32 colours[] { 0xff3b82f6, 0xffe0565b, 0xff42b883, 0xffe8a33d,
                                              0xffa277e8, 0xff35b8c9, 0xffe274b0, 0xff9aa8b8 };
        return juce::Colour(colours[index % 8]);
    }

    float safeGain(double value)
    {
        return std::isfinite(value) ? (float) juce::jlimit(0.0, 4.0, value) : 1.0f;
    }

    void closeEditors(const Track& track)
    {
        for (const auto& effect : track.effects)
            if (auto* vst = dynamic_cast<VSTEffect*>(effect.get()))
                vst->closePluginEditor();
    }
}

TrackEngine::TrackEngine(VSTPluginManager& manager)
    : pluginManager(manager)
{
    liveGraph = std::make_shared<RenderGraph>();
    prepareToPlay(currentSampleRate, currentBlockSize, 0);
    startTimer(15);
}

TrackEngine::~TrackEngine()
{
    stopTimer();
}

//==============================================================================
// Audio

void TrackEngine::prepareToPlay(double sampleRate, int blockSize, int numInputs)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    currentBlockSize = juce::jmax(16, blockSize);
    numDeviceInputs = juce::jmax(0, numInputs);

    // Drop notes played while the audio was stopped
    const auto waiting = audioMidi.fifo.read(audioMidi.fifo.getNumReady());
    juce::ignoreUnused(waiting);
    trackMidi.ensureSize(16384);

    inputBuffer.setSize(juce::jmax(2, numDeviceInputs), currentBlockSize);
    workBuffer.setSize(2, currentBlockSize);
    tunerBuffer.setSize(2, currentBlockSize);
    looperBus.setSize(2, currentBlockSize);
    directBus.setSize(2, currentBlockSize);

    clock.prepare(currentSampleRate);
    smoothedMaster.reset(currentSampleRate, 0.02);
    smoothedMaster.setCurrentAndTargetValue(masterGain.load());

    for (auto& track : tracks)
    {
        prepareTrack(*track);
        for (auto& effect : track->effects)
            effect->prepareToPlay(currentSampleRate, currentBlockSize);
    }
}

void TrackEngine::prepareTrack(Track& track)
{
    track.smoothedGain.reset(currentSampleRate, 0.02);
    track.smoothedGain.setCurrentAndTargetValue(0.0f);
    track.wasProcessing = false;
}

void TrackEngine::releaseResources()
{
    for (auto& track : tracks)
        for (auto& effect : track->effects)
            effect->releaseResources();
}

void TrackEngine::process(const juce::AudioSourceChannelInfo& info)
{
    juce::ScopedNoDenormals noDenormals;

    GraphPtr graph;
    {
        const juce::SpinLock::ScopedLockType lock(graphLock);
        graph = liveGraph;
    }

    auto& device = *info.buffer;
    const int numInputs = juce::jmin(numDeviceInputs, device.getNumChannels(), inputBuffer.getNumChannels());

    for (int done = 0; done < info.numSamples;)
    {
        const int numSamples = juce::jmin(currentBlockSize, info.numSamples - done);
        const int start = info.startSample + done;

        for (int channel = 0; channel < inputBuffer.getNumChannels(); ++channel)
        {
            if (channel < numInputs)
                inputBuffer.copyFrom(channel, 0, device, channel, start, numSamples);
            else
                inputBuffer.clear(channel, 0, numSamples);
        }

        collectMidi();
        processChunk(*graph, numSamples);

        for (int channel = 0; channel < device.getNumChannels(); ++channel)
            device.clear(channel, start, numSamples);

        if (device.getNumChannels() == 1)
        {
            device.addFrom(0, start, directBus, 0, 0, numSamples, 0.5f);
            device.addFrom(0, start, directBus, 1, 0, numSamples, 0.5f);
        }
        else if (device.getNumChannels() > 1)
        {
            device.copyFrom(0, start, directBus, 0, 0, numSamples);
            device.copyFrom(1, start, directBus, 1, 0, numSamples);
        }

        done += numSamples;
    }
}

void TrackEngine::fillInput(juce::AudioBuffer<float>& destination, int mode, int numSamples) const
{
    int left = -1, right = -1;

    if (mode == Track::inputStereo)
    {
        left = 0;
        right = numDeviceInputs > 1 ? 1 : 0;
    }
    else if (mode == Track::inputAuto)
    {
        // The guitar can be plugged in either of the first two inputs: follow the loudest.
        left = right = inputBuffer.getMagnitude(1, 0, numSamples)
                           > inputBuffer.getMagnitude(0, 0, numSamples) ? 1 : 0;
    }
    else if (mode >= 0 && mode < inputBuffer.getNumChannels())
    {
        left = right = mode;
    }

    if (left < 0)
    {
        destination.clear(0, numSamples);
        return;
    }

    destination.copyFrom(0, 0, inputBuffer, left, 0, numSamples);
    destination.copyFrom(1, 0, inputBuffer, right, 0, numSamples);
}

void TrackEngine::processChunk(const RenderGraph& graph, int numSamples)
{
    // The looper can move the clock, so it goes first: every plugin then sees the same position.
    clock.beginBlock(numSamples);
    if (looperBeginCallback)
        looperBeginCallback();

    if (tunerCallback)
    {
        fillInput(tunerBuffer, tunerInput.load(), numSamples);
        tunerCallback(tunerBuffer, numSamples);
    }

    looperBus.clear(0, numSamples);
    directBus.clear(0, numSamples);

    bool anySolo = false;
    for (const auto& item : graph.tracks)
        anySolo = anySolo || (item.track->solo.load() && item.track->active.load());

    for (const auto& item : graph.tracks)
    {
        auto& track = *item.track;
        const bool active = track.active.load();
        const bool audible = active && !track.muted.load() && (!anySolo || track.solo.load());

        track.smoothedGain.setTargetValue(audible ? track.gain.load() : 0.0f);

        if (!active && !track.smoothedGain.isSmoothing())
        {
            track.smoothedGain.setCurrentAndTargetValue(0.0f);
            track.wasProcessing = false;
            continue;
        }

        if (!track.wasProcessing)
        {
            for (const auto& effect : item.effects)
                effect->reset();
            track.wasProcessing = true;
        }

        fillInput(workBuffer, track.input.load(), numSamples);

        trackMidi.clear();
        const int source = track.midiSource.load();
        const int channel = track.midiChannel.load();
        if (track.midiReset.exchange(false))
            for (const auto& effect : item.effects)
                effect->releaseNotes();

        if (source != 0)
        {
            for (int i = 0; i < numBlockMidi; ++i)
            {
                const auto& event = blockMidi[(size_t) i];
                if ((source == 1 || source == event.source)
                    && (channel == 0 || channel == (event.data[0] & 0x0f) + 1))
                    trackMidi.addEvent(event.data, event.size, 0);
            }
            if (!trackMidi.isEmpty())
                track.midiActivity.store(true);
        }

        for (const auto& effect : item.effects)
            effect->processWithMidi(workBuffer, numSamples, trackMidi);

        track.smoothedGain.applyGain(workBuffer, numSamples);

        const float peak = workBuffer.getMagnitude(0, numSamples);
        if (peak > track.peak.load())
            track.peak.store(peak);

        auto& bus = track.toLooper.load() ? looperBus : directBus;
        for (int channel = 0; channel < 2; ++channel)
            bus.addFrom(channel, 0, workBuffer, channel, 0, numSamples);
    }

    if (looperCallback)
        looperCallback(looperBus, numSamples);

    for (int channel = 0; channel < 2; ++channel)
        directBus.addFrom(channel, 0, looperBus, channel, 0, numSamples);

    if (bandCallback)
        bandCallback(directBus, numSamples);

    clock.addClicks(directBus, numSamples);     // after the looper, which must not record it
    clock.endBlock(numSamples);

    smoothedMaster.setTargetValue(masterGain.load());
    smoothedMaster.applyGain(directBus, numSamples);

    const float peak = directBus.getMagnitude(0, numSamples);
    if (peak > masterPeak.load())
        masterPeak.store(peak);
    if (peak > 1.0f)
        masterClipped.store(true);
}

//==============================================================================
// MIDI

namespace
{
    int midiHash(const juce::String& identifier)
    {
        if (identifier.isEmpty()) return 0;
        if (identifier == "*")    return 1;
        const int hash = identifier.hashCode();
        return hash == 0 || hash == 1 ? hash + 2 : hash;
    }
}

void Track::setMidi(const juce::String& identifier, const juce::String& deviceName, int channel)
{
    midiDevice = identifier;
    midiDeviceName = deviceName;
    midiSource.store(midiHash(identifier));
    midiChannel.store(juce::jlimit(0, 16, channel));
    midiReset.store(true);
}

void TrackEngine::MidiQueue::push(const MidiEvent& event)
{
    const auto scope = fifo.write(1);
    scope.forEach([this, &event](int i) { events[(size_t) i] = event; });
}

void TrackEngine::handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& message)
{
    queueMidi(source != nullptr ? source->getIdentifier() : juce::String(), message);
}

void TrackEngine::queueMidi(const juce::String& identifier, const juce::MidiMessage& message)
{
    const int size = message.getRawDataSize();
    if (size < 2 || size > 3 || message.getChannel() == 0)
        return;     // clock, sysex...

    MidiEvent event {};
    std::copy_n(message.getRawData(), size, event.data);
    event.size = size;
    event.source = midiHash(identifier);

    const juce::ScopedLock lock(midiWriteLock);
    audioMidi.push(event);
    controlMidi.push(event);
}

void TrackEngine::collectMidi()
{
    numBlockMidi = 0;
    const auto scope = audioMidi.fifo.read(audioMidi.fifo.getNumReady());
    scope.forEach([this](int i) { blockMidi[(size_t) numBlockMidi++] = audioMidi.events[(size_t) i]; });
}

void TrackEngine::startMidiLearn(const TrackPtr& track, const EffectPtr& effect, const juce::String& key)
{
    cancelMidiLearn();
    learnTrack = track;
    learnEffect = effect;
    learnKey = key;
    learnStartMs = juce::Time::getMillisecondCounter();
}

void TrackEngine::startLooperMidiLearn(const juce::String& key)
{
    cancelMidiLearn();
    learnLooper = true;
    learnKey = key;
    learnStartMs = juce::Time::getMillisecondCounter();
}

// Returns true if the message is for this binding.
bool TrackEngine::applyBinding(MidiBinding& binding, const juce::MidiMessage& m, float& value, bool& pressed) const
{
    if (m.getChannel() != binding.channel)
        return false;

    int raw = 0;
    if (binding.isNote)
    {
        if (!m.isNoteOnOrOff() || m.getNoteNumber() != binding.number)
            return false;
        raw = m.isNoteOn() ? 127 : 0;
    }
    else
    {
        if (!m.isController() || m.getControllerNumber() != binding.number)
            return false;
        raw = m.getControllerValue();
    }

    pressed = raw >= 64 && binding.lastValue < 64;
    binding.lastValue = raw;
    value = (float) raw / 127.0f;
    return true;
}

void TrackEngine::handleControlMessage(const juce::MidiMessage& m)
{
    if (m.isNoteOn())
        lastMidiText = "note " + juce::String(m.getNoteNumber()) + ", ch " + juce::String(m.getChannel());
    else if (m.isController())
        lastMidiText = "CC " + juce::String(m.getControllerNumber()) + " = "
                       + juce::String(m.getControllerValue()) + ", ch " + juce::String(m.getChannel());

    if (learnKey.isNotEmpty() && (m.isNoteOn() || m.isController()))
    {
        MidiBinding binding;
        binding.key = learnKey;
        binding.channel = m.getChannel();
        binding.isNote = m.isNoteOn();
        binding.number = m.isNoteOn() ? m.getNoteNumber() : m.getControllerNumber();
        binding.lastValue = 127;        // the learning press itself does nothing

        if (learnLooper)
            looperBindings.set(binding);
        else if (auto effect = learnEffect.lock())
            effect->midiBindings.set(binding);
        else if (auto track = learnTrack.lock())
            track->midiBindings.set(binding);

        cancelMidiLearn();
        if (onMidiLearned)
            onMidiLearned();
        return;
    }

    for (auto& binding : looperBindings.list)
    {
        float value = 0.0f;
        bool pressed = false;
        if (applyBinding(binding, m, value, pressed) && pressed && onLooperMidi)
            onLooperMidi(binding.key);
    }

    for (size_t i = 0; i < tracks.size(); ++i)
    {
        auto& track = *tracks[i];
        float value = 0.0f;
        bool pressed = false;

        for (auto& binding : track.midiBindings.list)
        {
            if (!applyBinding(binding, m, value, pressed))
                continue;
            if (binding.key == "volume")
                track.gain.store(juce::Decibels::decibelsToGain(-60.0f + value * 72.0f, -60.0f));
            else if (binding.key == "play" && pressed)
                selectTrackByNumber((int) i);
        }

        for (auto& effect : track.effects)
        {
            for (auto& binding : effect->midiBindings.list)
            {
                if (!applyBinding(binding, m, value, pressed))
                    continue;
                if (binding.key == "enabled")
                {
                    if (pressed)
                        effect->setEnabled(!effect->isEnabled());
                }
                else if (!binding.isNote)
                    effect->applyMidiValue(binding.key, value);
                else if (m.isNoteOn())
                    effect->applyMidiValue(binding.key, 1.0f);
                else
                    effect->applyMidiValue(binding.key, 0.0f);
            }
        }
    }
}

//==============================================================================
// Publishing

void TrackEngine::publish()
{
    auto graph = std::make_shared<RenderGraph>();
    for (auto& track : tracks)
        graph->tracks.push_back({ track, track->effects });

    {
        const juce::SpinLock::ScopedLockType lock(graphLock);
        std::swap(liveGraph, graph);
    }

    retiredGraphs.push_back(std::move(graph));
}

// Frees old snapshots here, never on the audio thread.
void TrackEngine::timerCallback()
{
    if (const int ready = controlMidi.fifo.getNumReady())
    {
        const auto scope = controlMidi.fifo.read(ready);
        std::vector<MidiEvent> events;
        scope.forEach([this, &events](int i) { events.push_back(controlMidi.events[(size_t) i]); });
        for (const auto& event : events)
            handleControlMessage(juce::MidiMessage(event.data, event.size));
    }

    if (learnKey.isNotEmpty() && juce::Time::getMillisecondCounter() - learnStartMs > 20000)
    {
        cancelMidiLearn();
        if (onMidiLearned)
            onMidiLearned();
    }

    retiredGraphs.erase(std::remove_if(retiredGraphs.begin(), retiredGraphs.end(),
                            [](const GraphPtr& g) { return g.use_count() == 1; }),
                        retiredGraphs.end());
}

//==============================================================================
// Editing

TrackPtr TrackEngine::addTrack(const juce::String& name, int input)
{
    auto track = std::make_shared<Track>();
    track->name = name;
    track->colour = trackColour(tracks.size());
    track->input.store(input);
    if (input == Track::inputNone)
        track->setMidi("*", {}, 0);
    prepareTrack(*track);
    tracks.push_back(track);
    publish();
    return track;
}

TrackPtr TrackEngine::addTrackFromXml(const juce::XmlElement& xml, int index)
{
    auto track = std::make_shared<Track>();
    track->name = xml.getStringAttribute("name", "Track");
    track->colour = juce::Colour::fromString(
        xml.getStringAttribute("colour", trackColour(tracks.size()).toString()));
    track->input.store(juce::jlimit((int) Track::inputStereo, 63,
                                    xml.getIntAttribute("input", Track::inputAuto)));
    track->gain.store(safeGain(xml.getDoubleAttribute("gain", 1.0)));
    track->active.store(xml.getBoolAttribute("active", true));
    track->muted.store(xml.getBoolAttribute("muted", false));
    track->solo.store(xml.getBoolAttribute("solo", false));
    track->toLooper.store(xml.getBoolAttribute("toLooper", true));
    // Saved before MIDI existed: instrument tracks listen to every device.
    track->setMidi(xml.getStringAttribute("midiDevice", track->input.load() == Track::inputNone ? "*" : ""),
                   xml.getStringAttribute("midiDeviceName"), xml.getIntAttribute("midiChannel"));
    track->midiBindings.readFrom(xml);
    prepareTrack(*track);
    restoreEffects(*track, xml);

    if (index < 0 || index > (int) tracks.size())
        index = (int) tracks.size();
    tracks.insert(tracks.begin() + index, track);
    publish();
    return track;
}

void TrackEngine::restoreEffects(Track& track, const juce::XmlElement& xml)
{
    for (auto* child : xml.getChildIterator())
    {
        if (auto effect = EffectFactory::createFromXml(*child, pluginManager))
        {
            effect->setPlayHead(&clock);
            effect->prepareToPlay(currentSampleRate, currentBlockSize);
            track.effects.push_back(std::move(effect));
        }
    }
}

TrackPtr TrackEngine::duplicateTrack(const TrackPtr& track)
{
    auto xml = createTrackXml(*track);
    xml->setAttribute("name", track->name + " 2");
    xml->setAttribute("colour", trackColour(tracks.size()).toString());

    const auto position = std::find(tracks.begin(), tracks.end(), track);
    return addTrackFromXml(*xml, (int) (position - tracks.begin()) + 1);
}

void TrackEngine::removeTrack(const TrackPtr& track)
{
    closeEditors(*track);
    tracks.erase(std::remove(tracks.begin(), tracks.end(), track), tracks.end());
    publish();
}

void TrackEngine::moveTrack(const TrackPtr& track, int delta)
{
    const auto position = std::find(tracks.begin(), tracks.end(), track);
    if (position == tracks.end())
        return;

    const int from = (int) (position - tracks.begin());
    const int to = from + delta;
    if (to < 0 || to >= (int) tracks.size())
        return;

    std::swap(tracks[(size_t) from], tracks[(size_t) to]);
    publish();
}

void TrackEngine::addEffect(const TrackPtr& track, const EffectPtr& effect, int index)
{
    effect->setPlayHead(&clock);
    effect->prepareToPlay(currentSampleRate, currentBlockSize);

    auto& list = track->effects;
    if (index < 0 || index > (int) list.size())
        index = (int) list.size();
    list.insert(list.begin() + index, effect);
    publish();
}

void TrackEngine::removeEffect(const TrackPtr& track, const EffectPtr& effect)
{
    if (auto* vst = dynamic_cast<VSTEffect*>(effect.get()))
        vst->closePluginEditor();

    auto& list = track->effects;
    list.erase(std::remove(list.begin(), list.end(), effect), list.end());
    publish();
}

void TrackEngine::moveEffect(const TrackPtr& from, const EffectPtr& effect, const TrackPtr& to, int index)
{
    const EffectPtr moved = effect;     // keep it alive while it is in no list
    auto& source = from->effects;
    const auto position = std::find(source.begin(), source.end(), moved);
    if (position == source.end())
        return;

    const int oldIndex = (int) (position - source.begin());
    if (from == to && index > oldIndex)
        --index;

    source.erase(position);

    auto& destination = to->effects;
    index = juce::jlimit(0, (int) destination.size(), index);
    destination.insert(destination.begin() + index, moved);
    publish();
}

void TrackEngine::replaceChain(const TrackPtr& track, const juce::XmlElement& presetXml)
{
    closeEditors(*track);

    // The old effects stay alive in the retired snapshot until the audio thread is done.
    track->effects.clear();
    restoreEffects(*track, presetXml);
    track->gain.store(safeGain(presetXml.getDoubleAttribute("gain", track->gain.load())));
    publish();
}

// Guitar tracks: play only this one. Tracks without input: switch on or off.
void TrackEngine::selectTrackByNumber(int index)
{
    if (index < 0 || index >= (int) tracks.size())
        return;

    auto& chosen = tracks[(size_t) index];
    if (chosen->input.load() == Track::inputNone)
    {
        chosen->active.store(!chosen->active.load());
        return;
    }

    for (auto& track : tracks)
        if (track->input.load() != Track::inputNone)
            track->active.store(track == chosen);
}

//==============================================================================
// Saving

std::unique_ptr<juce::XmlElement> TrackEngine::createTrackXml(const Track& track) const
{
    auto xml = std::make_unique<juce::XmlElement>("TRACK");
    xml->setAttribute("name", track.name);
    xml->setAttribute("colour", track.colour.toString());
    xml->setAttribute("input", track.input.load());
    xml->setAttribute("gain", track.gain.load());
    xml->setAttribute("active", track.active.load());
    xml->setAttribute("muted", track.muted.load());
    xml->setAttribute("solo", track.solo.load());
    xml->setAttribute("toLooper", track.toLooper.load());
    xml->setAttribute("midiDevice", track.midiDevice);
    xml->setAttribute("midiDeviceName", track.midiDeviceName);
    xml->setAttribute("midiChannel", track.midiChannel.load());
    track.midiBindings.writeTo(*xml);

    for (const auto& effect : track.effects)
        xml->addChildElement(effect->createStateXml().release());

    return xml;
}

std::unique_ptr<juce::XmlElement> TrackEngine::createStateXml() const
{
    auto xml = std::make_unique<juce::XmlElement>("TRACKS");
    xml->setAttribute("masterGain", masterGain.load());
    xml->setAttribute("bpm", clock.getBpm());
    xml->setAttribute("metronome", clock.metronome.load());

    for (const auto& track : tracks)
        xml->addChildElement(createTrackXml(*track).release());

    looperBindings.writeTo(*xml->createNewChildElement("LOOPER_MIDI"));
    return xml;
}

void TrackEngine::restoreStateFromXml(const juce::XmlElement& xml)
{
    masterGain.store(safeGain(xml.getDoubleAttribute("masterGain", 1.0)));
    clock.setBpm(xml.getDoubleAttribute("bpm", 120.0));
    clock.metronome.store(xml.getBoolAttribute("metronome", false));

    for (auto* child : xml.getChildWithTagNameIterator("TRACK"))
        addTrackFromXml(*child);

    if (auto* looperXml = xml.getChildByName("LOOPER_MIDI"))
        looperBindings.readFrom(*looperXml);
}

// Before tracks existed there was one VST chain. Instruments get their own track
// because they do not need the guitar.
void TrackEngine::importLegacyChain(const juce::XmlElement& vstChain)
{
    auto guitar = addTrack("Guitar", Track::inputAuto);

    for (auto* child : vstChain.getChildIterator())
    {
        auto effect = EffectFactory::createFromXml(*child, pluginManager);
        if (effect == nullptr)
            continue;

        auto* vst = dynamic_cast<VSTEffect*>(effect.get());
        const bool instrument = vst != nullptr && vst->isInstrument();
        addEffect(instrument ? addTrack(effect->getName(), Track::inputNone) : guitar, effect);
    }
}
