#include "VSTEffect.h"

class PluginEditorWindow : public juce::DocumentWindow
{
public:
    PluginEditorWindow(const juce::String& name, juce::AudioProcessorEditor* editor)
        : juce::DocumentWindow(name, juce::Colours::darkgrey, juce::DocumentWindow::closeButton)
    {
        setContentOwned(editor, true);
        setResizable(editor->isResizable(), false);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }

    void closeButtonPressed() override
    {
        setVisible(false);
    }
};

VSTEffect::VSTEffect(VSTPluginManager& manager, const juce::PluginDescription& description)
    : pluginManager(manager)
    , pluginDescription(description)
{
}

VSTEffect::~VSTEffect()
{
    closePluginEditor();
    if (pluginInstance != nullptr)
        pluginInstance->removeListener(this);
}

bool VSTEffect::loadPlugin(double sampleRate, int blockSize)
{
    loadError.clear();
    pluginInstance = pluginManager.createPluginInstance(
        pluginDescription, sampleRate, blockSize, loadError);

    if (pluginInstance == nullptr)
    {
        juce::Logger::writeToLog("Failed to load VST plugin: " + pluginDescription.name + " - " + loadError);
        return false;
    }

    pluginInstance->setPlayHead(playHead);
    configureBuses();
    pluginInstance->addListener(this);
    return true;
}

void VSTEffect::setPlayHead(juce::AudioPlayHead* newPlayHead)
{
    playHead = newPlayHead;
    if (pluginInstance != nullptr)
        pluginInstance->setPlayHead(playHead);
}

// Prefer a stereo chain, but accept whatever the plugin insists on.
void VSTEffect::configureBuses()
{
    pluginInstance->disableNonMainBuses();

    const auto tryLayout = [this](const juce::AudioChannelSet& in, const juce::AudioChannelSet& out)
    {
        auto layout = pluginInstance->getBusesLayout();
        if (layout.inputBuses.size() > 0 && !isInstrument())
            layout.inputBuses.getReference(0) = in;
        if (layout.outputBuses.size() > 0)
            layout.outputBuses.getReference(0) = out;
        return pluginInstance->setBusesLayout(layout);
    };

    const auto mono = juce::AudioChannelSet::mono();
    const auto stereo = juce::AudioChannelSet::stereo();

    if (!tryLayout(stereo, stereo) && !tryLayout(mono, stereo))
        tryLayout(mono, mono);
}

void VSTEffect::prepareToPlay(double sampleRate, int blockSize)
{
    if (pluginInstance == nullptr && !loadPlugin(sampleRate, blockSize))
        return;

    pluginInstance->releaseResources();
    pluginInstance->setRateAndBufferSizeDetails(sampleRate, blockSize);
    pluginInstance->prepareToPlay(sampleRate, blockSize);

    const int channels = juce::jmax(2,
                                    pluginInstance->getTotalNumInputChannels(),
                                    pluginInstance->getTotalNumOutputChannels());
    pluginBuffer.setSize(channels, blockSize);
    midiBuffer.ensureSize(16384);

    applyPendingState();
}

void VSTEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    midiBuffer.clear();
    run(buffer, startSample, numSamples);
}

void VSTEffect::processWithMidi(juce::AudioBuffer<float>& buffer, int numSamples, const juce::MidiBuffer& midi)
{
    midiBuffer.clear();

    if (flushNotes)
    {
        flushNotes = false;
        for (int i = 0; i < 16 * 128; ++i)
            if (heldNotes[(size_t) i])
                midiBuffer.addEvent(juce::MidiMessage::noteOff(i / 128 + 1, i % 128), 0);
        heldNotes.reset();
    }

    if (!isEnabled())
        flushNotes = true;      // a key may be released while the plugin is off

    for (const auto metadata : midi)
    {
        if (metadata.numBytes == 3)
        {
            const int status = metadata.data[0] & 0xf0;
            const size_t index = (size_t) ((metadata.data[0] & 0x0f) * 128 + metadata.data[1]);
            if (status == 0x90 && metadata.data[2] > 0 && isEnabled())
                heldNotes.set(index);
            else if (status == 0x80 || status == 0x90)
                heldNotes.reset(index);
        }
        midiBuffer.addEvent(metadata.data, metadata.numBytes, metadata.samplePosition);
    }

    run(buffer, 0, numSamples);
}

void VSTEffect::run(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled() || pluginInstance == nullptr
        || numSamples > pluginBuffer.getNumSamples() || buffer.getNumChannels() < 2)
        return;

    const int numInputs = juce::jmin(pluginInstance->getTotalNumInputChannels(), pluginBuffer.getNumChannels());
    const int numOutputs = juce::jmin(pluginInstance->getTotalNumOutputChannels(), pluginBuffer.getNumChannels());
    const bool generatesSound = isInstrument() || numInputs == 0;

    juce::AudioBuffer<float> block(pluginBuffer.getArrayOfWritePointers(),
                                   pluginBuffer.getNumChannels(), numSamples);
    block.clear();

    if (!generatesSound)
    {
        if (numInputs == 1)
        {
            block.addFrom(0, 0, buffer, 0, startSample, numSamples, 0.5f);
            block.addFrom(0, 0, buffer, 1, startSample, numSamples, 0.5f);
        }
        else
        {
            block.copyFrom(0, 0, buffer, 0, startSample, numSamples);
            block.copyFrom(1, 0, buffer, 1, startSample, numSamples);
        }
    }

    {
        const juce::ScopedLock lock(pluginInstance->getCallbackLock());
        if (pluginInstance->isSuspended())
            return;
        pluginInstance->processBlock(block, midiBuffer);
    }

    if (numOutputs == 0)
        return;

    // A generator adds its sound to the track. An effect replaces it.
    for (int channel = 0; channel < 2; ++channel)
    {
        const int source = juce::jmin(channel, numOutputs - 1);
        if (generatesSound)
            buffer.addFrom(channel, startSample, block, source, 0, numSamples);
        else
            buffer.copyFrom(channel, startSample, block, source, 0, numSamples);
    }
}

void VSTEffect::releaseResources()
{
    if (pluginInstance != nullptr)
        pluginInstance->releaseResources();
}

void VSTEffect::showPluginEditor(const juce::String& title)
{
    if (pluginInstance == nullptr)
        return;

    if (editorWindow == nullptr)
    {
        auto* editor = pluginInstance->createEditorIfNeeded();
        if (editor == nullptr)
            editor = new juce::GenericAudioProcessorEditor(*pluginInstance);

        editorWindow = std::make_unique<PluginEditorWindow>(title, editor);
    }

    editorWindow->setName(title);
    editorWindow->setVisible(true);
    editorWindow->toFront(true);
}

void VSTEffect::closePluginEditor()
{
    editorWindow.reset();
}

std::unique_ptr<juce::XmlElement> VSTEffect::createStateXml() const
{
    auto xml = EffectBase::createStateXml();

    if (auto descriptionXml = pluginDescription.createXml())
        xml->createNewChildElement("PLUGIN_DESCRIPTION")->addChildElement(descriptionXml.release());

    juce::MemoryBlock state;
    if (pluginInstance != nullptr && pendingState.isEmpty())
        pluginInstance->getStateInformation(state);
    else
        state = pendingState;           // plugin missing: keep its settings for later

    if (!state.isEmpty())
        xml->setAttribute("pluginState", juce::Base64::toBase64(state.getData(), state.getSize()));

    return xml;
}

bool VSTEffect::readDescription(const juce::XmlElement& xml, juce::PluginDescription& description)
{
    if (auto* wrapper = xml.getChildByName("PLUGIN_DESCRIPTION"))
        if (auto* descriptionXml = wrapper->getFirstChildElement())
            return description.loadFromXml(*descriptionXml);

    return false;
}

void VSTEffect::restoreStateFromXml(const juce::XmlElement& xml)
{
    EffectBase::restoreStateFromXml(xml);

    pendingState.reset();
    juce::MemoryOutputStream decoded;
    if (juce::Base64::convertFromBase64(decoded, xml.getStringAttribute("pluginState")))
        pendingState = decoded.getMemoryBlock();

    applyPendingState();
}

// Applied once only: a device restart must not bring back old settings.
void VSTEffect::applyPendingState()
{
    if (pluginInstance == nullptr || pendingState.isEmpty())
        return;

    pluginInstance->setStateInformation(pendingState.getData(), static_cast<int>(pendingState.getSize()));
    pendingState.reset();
}

//==============================================================================
// MIDI learn

void VSTEffect::audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int index)
{
    sawGesture.store(true);
    lastMoved.store(index);
}

void VSTEffect::audioProcessorParameterChanged(juce::AudioProcessor*, int index, float)
{
    if (!sawGesture.load())
        lastMoved.store(index);
}

juce::String VSTEffect::getLastMovedKey() const
{
    const int index = lastMoved.load();
    if (pluginInstance == nullptr || index < 0 || index >= pluginInstance->getParameters().size())
        return {};

    if (auto* p = dynamic_cast<juce::HostedAudioProcessorParameter*>(pluginInstance->getParameters()[index]))
        return "vst:" + p->getParameterID();
    return "vst#" + juce::String(index);
}

juce::AudioProcessorParameter* VSTEffect::findControl(const juce::String& key) const
{
    if (pluginInstance == nullptr)
        return nullptr;

    const auto& all = pluginInstance->getParameters();
    if (key.startsWith("vst#"))
        return all[key.substring(4).getIntValue()];

    if (key.startsWith("vst:"))
        for (auto* candidate : all)
            if (auto* p = dynamic_cast<juce::HostedAudioProcessorParameter*>(candidate))
                if (p->getParameterID() == key.substring(4))
                    return candidate;

    return nullptr;
}

juce::String VSTEffect::getControlName(const juce::String& key) const
{
    auto* control = findControl(key);
    return control != nullptr ? control->getName(40) : juce::String();
}

void VSTEffect::applyMidiValue(const juce::String& key, float value)
{
    if (auto* control = findControl(key))
        control->setValueNotifyingHost(value);
}
